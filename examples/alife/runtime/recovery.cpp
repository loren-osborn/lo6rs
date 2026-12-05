/** @file
 * @brief Recovery-only graph inspection and opaque re-export.
 */
#include "runtime/recovery.hpp"
#include "runtime/behavior.hpp"
#include "persistence.hpp"
#include "simulation.hpp"
#include <iostream>
#include <sstream>

namespace alife {
// Recovery is deliberately a separate non-simulating command. Keep the
// original ObjectGraph so opaque fields retain their original identity context.
void recover_game(const fs::path& input, const fs::path& output) {
    require(!behavior_host, "recovery requires definitions to be withheld");
    require(&file_format(input) == &format<CText>() && &file_format(output) == &format<CText>(),
            "recovery requires Text input and output");
    std::ifstream in(input, std::ios::binary);
    require(bool(in), "cannot open recovery input");
    require(fs::file_size(input) <= max_save_bytes, "input too large");
    auto c = context();
    c.allow_unknown_graph_class = [](std::string_view name, const CClassInfo& base) {
        return behavior_definition(name, true) && &base == &Creature::staticClassInfo();
    };
    c.unknown_classes = UnknownClassPolicy::PRESERVE;
    c.unknown_fields = UnknownFieldPolicy::PRESERVE;
    c.unknown_property_candidates = [](const CUnknownPropertySet&, const CUnknownProperty&,
                                       const CFormat&) -> memory::Vector<TypePtr> {
        return {boolean_type(), integer_type<int>(), string_type()};
    };
    c.promote_unknown_properties = true;
    auto graph = read_graph_permissive<Creature>(in, format<CText>(), c);
    in >> std::ws;
    require(in.peek() == EOF, "trailing file data");
    auto* game = dynamic_cast<Game*>(&graph.root());
    require(game != nullptr, "wrong document root");
    validate(*game);
    require(!graph.unknown_classes().empty(), "no unresolved behavior classes");
    for (std::size_t i = 0; i < graph.size(); ++i) {
        const auto& object = graph.at(i);
        if (auto data = object.genericData(); data && data->unknown_class_name)
            require(object.genericData() && object.genericData()->unknown_class_name,
                    "unexpected directly serialized placeholder");
    }
    for (const auto& set : graph.unknown_property_sets())
        require(set->unresolved_class, "unexpected unknown property on native class");
    for (const auto& cls : graph.unknown_classes()) {
        std::cout << "soft error: unresolved class " << cls->name()
                  << " instances=" << cls->definitions->instance_count << '\n';
        for (const auto& p : cls->definitions->properties)
            std::cout << "  property " << p.name << " samples=" << p.observed_instances
                      << (p.suggested_type ? " promoted" : " opaque") << '\n';
    }
    std::ostringstream out(std::ios::binary);
    c.object_identity = graph.identity_encoding();
    write_graph(out, graph, format<CText>(), c);
    write_new(output, out.str());
}
// Controlled, playable example: two resting grazers form a mutual aid network.
} // namespace alife
