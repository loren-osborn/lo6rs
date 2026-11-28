#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct Behavior : CObject {
    int rank = 1;
    virtual int score() const = 0;
    LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(Behavior, CObject);
};
struct UnknownBehavior : Behavior {
    int score() const override {
        return -1;
    }
    LO6RS_DECLARE_CLASS(UnknownBehavior, Behavior);
};
struct KnownBehavior : Behavior {
    std::string label = "future";
    int score() const override {
        return rank;
    }
    LO6RS_DECLARE_CLASS(KnownBehavior, Behavior);
};
struct World : CObject {
    std::vector<std::shared_ptr<Behavior>> behaviors;
    std::shared_ptr<Behavior> alias;
    LO6RS_DECLARE_CLASS(World, CObject);
};
LO6RS_REGISTER_UNKNOWN(Behavior, UnknownBehavior)
LO6RS_BEGIN_CLASS(Behavior, "Behavior") LO6RS_PROPERTY(rank, "Rank", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(UnknownBehavior, "Unknown Behavior")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(KnownBehavior, "Known Behavior") LO6RS_PROPERTY(label, "Label", string_type());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(World, "World")
LO6RS_PROPERTY(behaviors, "Behaviors",
               sequence_type<std::shared_ptr<Behavior>>(shared_object_type<Behavior>()));
LO6RS_PROPERTY(alias, "Alias", shared_object_type<Behavior>());
LO6RS_END_CLASS()
int main() {
    try {
        World w;
        auto b = std::make_shared<KnownBehavior>();
        b->rank = 7;
        w.behaviors = {b, b};
        w.alias = b;
        std::stringstream s;
        write_graph(s, w, format<LegacyText>());
        auto text = s.str();
        auto i = text.find("Known Behavior");
        CHECK(i != std::string::npos);
        text.replace(i, 14, "Future Behavior");
        Context strict;
        std::istringstream bad(text);
        THROWS(read_graph(bad, format<LegacyText>(), strict));
        Context preserve;
        preserve.unknown_classes = UnknownClassPolicy::preserve;
        std::istringstream input(text);
        auto graph = read_graph(input, format<LegacyText>(), preserve);
        auto& world = dynamic_cast<World&>(graph.root());
        auto p = std::dynamic_pointer_cast<UnknownBehavior>(world.alias);
        CHECK(p && p->rank == 7 && p->score() == -1);
        CHECK(world.behaviors[0] == p && world.behaviors[1] == p);
        CHECK(p->generic_properties().size() == 1 && p->generic_properties()[0].key == "Label");
        CHECK(p->generic_data()->unknown_class_name == "Future Behavior");
        std::stringstream round;
        write_graph(round, graph, format<LegacyText>(), preserve);
        CHECK(round.str() == text);
        std::stringstream binary;
        THROWS(write_graph(binary, graph, format<Binary>(), preserve));
        THROWS(write_graph(binary, graph.root(), format<LegacyText>(), preserve));
        Context only_unknown = preserve;
        only_unknown.allow_unknown_graph_class = [](std::string_view, auto&) { return false; };
        std::stringstream denied_output;
        THROWS(write_graph(denied_output, graph, format<LegacyText>(), only_unknown));
        CHECK(denied_output.str().empty());
        Context specific = preserve;
        specific.allow_unknown_graph_class = [](std::string_view name, const CClassInfo& base) {
            return name == "Future Behavior" && &base == &Behavior::static_class_info();
        };
        std::istringstream accepted(text);
        auto accepted_graph = read_graph(accepted, format<LegacyText>(), specific);
        std::stringstream accepted_out;
        write_graph(accepted_out, accepted_graph, format<LegacyText>(), specific);
        CHECK(accepted_out.str() == text);
        Context denied = preserve;
        denied.allow_graph_class = [](auto&) { return true; };
        std::istringstream untrusted(text);
        THROWS(read_graph(untrusted, format<LegacyText>(), denied));
        std::stringstream root;
        write_graph(root, *b, format<LegacyText>());
        auto roottext = root.str();
        roottext.replace(roottext.find("Known Behavior"), 14, "Future Behavior");
        std::istringstream ri(roottext);
        preserve.unknown_root_base = &Behavior::static_class_info();
        auto rg = read_graph(ri, format<LegacyText>(), preserve);
        CHECK(dynamic_cast<UnknownBehavior*>(&rg.root()));
        std::stringstream rr;
        write_graph(rr, rg, format<LegacyText>(), preserve);
        CHECK(rr.str() == roottext);
        editor::Session edit(nullptr, nullptr, &format<LegacyText>());
        edit.select(*p);
        edit.erase_generic("Label");
        CHECK(p->generic_properties().empty() &&
              p->generic_data()->unknown_class_name == "Future Behavior");
        edit.add_generic_text("New field", "[1; 7;]");
        std::stringstream changed;
        write_graph(changed, graph, format<LegacyText>(), specific);
        auto changed_graph = read_graph(changed, format<LegacyText>(), specific);
        auto changed_p = dynamic_cast<World&>(changed_graph.root()).alias;
        CHECK(changed_p->generic_properties().size() == 1 &&
              changed_p->generic_properties()[0].key == "New field");
        CHECK(edit.undo() && edit.undo() && p->generic_properties()[0].key == "Label");
        std::cout << "unknown class preservation PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
