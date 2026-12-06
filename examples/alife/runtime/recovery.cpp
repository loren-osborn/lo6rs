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
    require(!g_pBehaviorHost, "recovery requires definitions to be withheld");
    require(&file_format(input) == &format<CText>() && &file_format(output) == &format<CText>(),
            "recovery requires Text input and output");
    std::ifstream in(input, std::ios::binary);
    require(bool(in), "cannot open recovery input");
    require(fs::file_size(input) <= MAX_SAVE_BYTES, "input too large");
    auto c = context();
    c.m_allowUnknownGraphClass = [](std::string_view name, const CClassInfo& base) {
        return behavior_definition(name, true) && &base == &CCreature::staticClassInfo();
    };
    c.m_unknownClasses = UnknownClassPolicy::PRESERVE;
    c.m_unknownFields = UnknownFieldPolicy::PRESERVE;
    c.m_unknownPropertyCandidates = [](const CUnknownPropertySet&, const CUnknownProperty&,
                                       const CFormat&) -> memory::Vector<TypePtr> {
        return {boolean_type(), integer_type<int>(), string_type()};
    };
    c.m_bPromoteUnknownProperties = true;
    auto graph = read_graph_permissive<CCreature>(in, format<CText>(), c);
    in >> std::ws;
    require(in.peek() == EOF, "trailing file data");
    auto* game_ptr = dynamic_cast<CGame*>(&graph.root());
    require(game_ptr != nullptr, "wrong document root");
    validate(*game_ptr);
    require(!graph.unknownClasses().empty(), "no unresolved behavior classes");
    for (std::size_t i = 0; i < graph.size(); ++i) {
        const auto& object = graph.at(i);
        if (auto data_ptr = object.genericData(); data_ptr && data_ptr->m_unknownClassName)
            require(object.genericData() && object.genericData()->m_unknownClassName,
                    "unexpected directly serialized placeholder");
    }
    for (const auto& set : graph.unknownPropertySets())
        require(set->m_bUnresolvedClass, "unexpected unknown property on native class");
    for (const auto& cls : graph.unknownClasses()) {
        std::cout << "soft error: unresolved class " << cls->name()
                  << " instances=" << cls->m_pDefinitions->m_instanceCount << '\n';
        for (const auto& p : cls->m_pDefinitions->m_properties)
            std::cout << "  property " << p.m_name << " samples=" << p.m_observedInstances
                      << (p.m_pSuggestedType ? " promoted" : " opaque") << '\n';
    }
    std::ostringstream out(std::ios::binary);
    c.m_objectIdentity = graph.identityEncoding();
    write_graph(out, graph, format<CText>(), c);
    write_new(output, out.str());
}
// Controlled, playable example: two resting grazers form a mutual aid network.
} // namespace alife
