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
        if (!caught)                                                                               \
            throw std::runtime_error("expected exception: " #__VA_ARGS__);                         \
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
struct MixedWorld : CObject {
    std::shared_ptr<CObject> broad;
    std::shared_ptr<Behavior> narrow;
    LO6RS_DECLARE_CLASS(MixedWorld, CObject);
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
LO6RS_BEGIN_CLASS(MixedWorld, "Mixed world")
LO6RS_PROPERTY(broad, "Broad", shared_object_type<CObject>());
LO6RS_PROPERTY(narrow, "Narrow", shared_object_type<Behavior>());
LO6RS_END_CLASS()
int main() {
    try {
        World w;
        auto b = std::make_shared<KnownBehavior>();
        b->rank = 7;
        w.behaviors = {b, b};
        w.alias = b;
        std::stringstream s;
        write_graph(s, w, format<CLegacyText>());
        auto text = s.str();
        auto i = text.find("Known Behavior");
        CHECK(i != std::string::npos);
        text.replace(i, 14, "Future Behavior");
        Context strict;
        std::istringstream bad(text);
        THROWS(read_graph(bad, format<CLegacyText>(), strict));
        Context preserve;
        preserve.unknown_classes = UnknownClassPolicy::preserve;
        std::istringstream input(text);
        auto graph = read_graph_permissive<Behavior>(input, format<CLegacyText>(), preserve);
        auto& world = dynamic_cast<World&>(graph.root());
        auto p = std::dynamic_pointer_cast<UnknownBehavior>(world.alias);
        CHECK(p && p->rank == 7 && p->score() == -1);
        CHECK(world.behaviors[0] == p && world.behaviors[1] == p);
        CHECK(p->generic_properties().size() == 1 && p->generic_properties()[0].key == "Label");
        CHECK(p->generic_data()->unknown_class_name == "Future Behavior");
        std::stringstream round;
        write_graph(round, graph, format<CLegacyText>(), preserve);
        CHECK(round.str() == text);
        std::stringstream binary;
        THROWS(write_graph(binary, graph, format<Binary>(), preserve));
        THROWS(write_graph(binary, graph.root(), format<CLegacyText>(), preserve));
        Context only_unknown = preserve;
        only_unknown.allow_unknown_graph_class = [](std::string_view, auto&) { return false; };
        std::stringstream denied_output;
        THROWS(write_graph(denied_output, graph, format<CLegacyText>(), only_unknown));
        CHECK(denied_output.str().empty());
        Context specific = preserve;
        specific.allow_unknown_graph_class = [](std::string_view name, const CClassInfo& base) {
            return name == "Future Behavior" && &base == &Behavior::static_class_info();
        };
        std::istringstream accepted(text);
        auto accepted_graph = read_graph(accepted, format<CLegacyText>(), specific);
        std::stringstream accepted_out;
        write_graph(accepted_out, accepted_graph, format<CLegacyText>(), specific);
        CHECK(accepted_out.str() == text);
        Context denied = preserve;
        denied.allow_graph_class = [](auto&) { return true; };
        std::istringstream untrusted(text);
        THROWS(read_graph(untrusted, format<CLegacyText>(), denied));
        std::stringstream root;
        write_graph(root, *b, format<CLegacyText>());
        auto roottext = root.str();
        roottext.replace(roottext.find("Known Behavior"), 14, "Future Behavior");
        std::istringstream ri(roottext);
        preserve.unknown_root_base = &Behavior::static_class_info();
        auto rg = read_graph(ri, format<CLegacyText>(), preserve);
        CHECK(dynamic_cast<UnknownBehavior*>(&rg.root()));
        std::stringstream rr;
        write_graph(rr, rg, format<CLegacyText>(), preserve);
        CHECK(rr.str() == roottext);
        editor::Session edit(nullptr, nullptr, &format<CLegacyText>());
        edit.select(*p);
        edit.erase_generic("Label");
        CHECK(p->generic_properties().empty() &&
              p->generic_data()->unknown_class_name == "Future Behavior");
        edit.add_generic_text("New field", "[1; 7;]");
        std::stringstream changed;
        write_graph(changed, graph, format<CLegacyText>(), specific);
        auto changed_graph = read_graph(changed, format<CLegacyText>(), specific);
        auto changed_p = dynamic_cast<World&>(changed_graph.root()).alias;
        CHECK(changed_p->generic_properties().size() == 1 &&
              changed_p->generic_properties()[0].key == "New field");
        CHECK(edit.undo() && edit.undo() && p->generic_properties()[0].key == "Label");
        // A missing specialization in an owning tree has no graph identities.
        const std::string tree_text = R"("World" {
    "Behaviors" = [
        "Missing" {
            "Rank" = 7;
            "Weight" = 0012;
        };
        "Missing" {
            "Weight" = 2.5;
        };
    ];
    "Alias" = "";
}
)";
        auto read_nested = [&](const Context& c, std::string_view bytes) {
            std::istringstream in{std::string(bytes)};
            return read_tree(in, format<Text>(), c);
        };
        auto write_nested = [&](const CObject& obj, const Context& c) {
            std::ostringstream out;
            write_tree(out, obj, format<Text>(), c);
            return out.str();
        };
        THROWS(read_nested(strict, tree_text));
        Context tree_policy;
        tree_policy.unknown_classes = UnknownClassPolicy::preserve;
        tree_policy.unknown_property_candidates = [](const auto&, const auto&, const auto&) {
            return memory::Vector<TypePtr>{integer_type<int>(), float_type<double>()};
        };
        tree_policy.promote_unknown_properties = true;
        int calls = 0;
        tree_policy.load_graph_class = [&](auto name, const Format&) {
            CHECK(name == "Missing");
            ++calls;
        };
        auto tree = read_nested(tree_policy, tree_text);
        auto& recovered = dynamic_cast<World&>(*tree);
        CHECK(calls == 1 && recovered.behaviors.size() == 2 && !recovered.alias);
        auto first = std::dynamic_pointer_cast<UnknownBehavior>(recovered.behaviors[0]);
        auto second = std::dynamic_pointer_cast<UnknownBehavior>(recovered.behaviors[1]);
        CHECK(first && second && first->rank == 7 && second->rank == 1);
        auto data = first->generic_data();
        CHECK(data && data->unknown_class_name == "Missing" &&
              data->unknown_base == &Behavior::static_class_info());
        CHECK(data->unknown_class && data->unknown_class == second->generic_data()->unknown_class);
        CHECK(data->unknown_definitions->instance_count == 2);
        CHECK(data->unknown_definitions->find("Weight")->observed_instances == 2);
        CHECK(first->generic_properties()[0].promoted && second->generic_properties()[0].promoted);
        CHECK(write_nested(*tree, tree_policy) == tree_text);
        THROWS(write_nested(*tree, strict));
        auto next = read_nested(tree_policy, tree_text);
        CHECK(dynamic_cast<World&>(*next).behaviors[0]->generic_data()->unknown_class !=
              data->unknown_class);
        Context tree_denied = tree_policy;
        tree_denied.allow_graph_class = [](auto&) { return true; };
        THROWS(read_nested(tree_denied, tree_text));
        tree_denied.allow_unknown_graph_class = [](auto, auto&) { return false; };
        THROWS(read_nested(tree_denied, tree_text));
        THROWS(write_nested(*tree, tree_denied));
        tree_denied.allow_unknown_graph_class = [](auto name, auto& base) {
            return name == "Missing" && &base == &Behavior::static_class_info();
        };
        CHECK(write_nested(*read_nested(tree_denied, tree_text), tree_denied) == tree_text);
        std::istringstream tree_root(R"("Missing" { "Rank" = 5; })");
        auto recovered_root =
            read_tree(tree_root, format<Text>(), tree_policy, Behavior::static_class_info());
        CHECK(dynamic_cast<UnknownBehavior&>(*recovered_root).rank == 5);
        std::ostringstream cross;
        THROWS(write_tree(cross, *tree, format<Binary>(), tree_policy));
        CHECK(cross.str().empty());
        for (std::size_t prefix_length = 0; prefix_length <= tree_text.find_last_of('}');
             ++prefix_length)
            THROWS(read_nested(tree_policy, std::string_view(tree_text).substr(0, prefix_length)));
        const std::string mixed = R"("Mixed world" {
    "Broad" = "Missing" {
        "Weight" = 3;
    };
    "Narrow" = "Missing" {
        "Rank" = 8;
    };
}
)";
        CHECK(dynamic_cast<MixedWorld&>(*read_nested(tree_policy, mixed)).narrow->rank == 8);
        Context hint = tree_policy;
        hint.unknown_base_for = [](auto) { return &Behavior::static_class_info(); };
        auto mixed_owner = read_nested(hint, mixed);
        auto& mixed_world = dynamic_cast<MixedWorld&>(*mixed_owner);
        CHECK(dynamic_cast<UnknownBehavior*>(mixed_world.broad.get()));
        CHECK(mixed_world.narrow->rank == 8);
        CHECK(mixed_world.broad->generic_data()->unknown_class ==
              mixed_world.narrow->generic_data()->unknown_class);
        CHECK(write_nested(mixed_world, hint) == mixed);
        hint.unknown_base_for = [](auto) { return &CObject::static_class_info(); };
        THROWS(read_nested(hint, mixed));
        const std::string forest = R"("Missing" {
    "Weight" = 1;
}
"Missing" {
    "Weight" = 2;
}
)";
        std::istringstream bounded(forest + "tail");
        auto roots = read_tree_section(bounded, forest.size(), format<Text>(), tree_policy,
                                       Behavior::static_class_info());
        CHECK(roots.size() == 2 &&
              roots[0]->generic_data()->unknown_class == roots[1]->generic_data()->unknown_class);
        CHECK(roots[0]->generic_data()->unknown_definitions->instance_count == 2);
        CHECK(std::string(std::istreambuf_iterator<char>(bounded), {}) == "tail");
        const CObject* root_ptrs[] = {roots[0].get(), roots[1].get()};
        CHECK(encode_tree_section(root_ptrs, format<Text>(), tree_policy) == forest);
        auto malformed = tree_text;
        malformed.replace(malformed.find("\"Rank\" = 7"), 10, "\"Rank\" = invalid");
        THROWS(read_nested(tree_policy, malformed));
        std::istringstream graph_input(R"("Missing" 0x00000001 { "Weight" = 1; })");
        auto opaque_graph = read_graph(graph_input, format<Text>(), tree_policy);
        THROWS(write_nested(opaque_graph.root(), tree_policy));
        // Known classes with opaque fields have the same population support,
        // but graph-origin fields must not escape their identity context.
        Context field_policy;
        field_policy.unknown_fields = UnknownFieldPolicy::preserve;
        field_policy.unknown_property_candidates = tree_policy.unknown_property_candidates;
        const std::string known_tree = R"("Known Behavior" {
    "Rank" = 7;
    "Label" = "future";
    "Extra" = 0012;
}
)";
        auto known_recovered = read_nested(field_policy, known_tree);
        CHECK(dynamic_cast<KnownBehavior&>(*known_recovered).rank == 7);
        CHECK(!known_recovered->generic_data()->unknown_class);
        CHECK(known_recovered->generic_data()->unknown_definitions->find("Extra")->suggested_type);
        CHECK(write_nested(*known_recovered, field_policy) == known_tree);
        std::istringstream known_graph(R"("Known Behavior" 0x00000001 {
            "Rank" = 7; "Label" = "future"; "Extra" = 0012;
        })");
        auto field_graph = read_graph(known_graph, format<Text>(), field_policy);
        THROWS(write_nested(field_graph.root(), field_policy));
        std::ostringstream positional;
        Codec<std::string, Binary>::write(positional, "Missing", tree_policy);
        std::istringstream positional_input(positional.str());
        THROWS(read_tree(positional_input, format<Binary>(), tree_policy));
        std::cout << "unknown class preservation PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
