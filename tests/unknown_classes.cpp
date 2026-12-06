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
        bool caught_bool = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                         \
        }                                                                                          \
        if (!caught_bool)                                                                               \
            throw std::runtime_error("expected exception: " #__VA_ARGS__);                         \
    } while (false)
struct CBehavior : CObject {
    int m_rank = 1;
    virtual int score() const = 0;
    LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(CBehavior, CObject);
};
struct CUnknownBehavior : CBehavior {
    int score() const override {
        return -1;
    }
    LO6RS_DECLARE_CLASS(CUnknownBehavior, CBehavior);
};
struct CKnownBehavior : CBehavior {
    std::string m_label = "future";
    int score() const override {
        return m_rank;
    }
    LO6RS_DECLARE_CLASS(CKnownBehavior, CBehavior);
};
struct CWorld : CObject {
    std::vector<std::shared_ptr<CBehavior>> m_behaviors;
    std::shared_ptr<CBehavior> m_pAlias;
    LO6RS_DECLARE_CLASS(CWorld, CObject);
};
struct CMixedWorld : CObject {
    std::shared_ptr<CObject> m_pBroad;
    std::shared_ptr<CBehavior> m_pNarrow;
    LO6RS_DECLARE_CLASS(CMixedWorld, CObject);
};
LO6RS_REGISTER_UNKNOWN(CBehavior, CUnknownBehavior)
LO6RS_BEGIN_CLASS_NAMED(CBehavior, "Behavior", "Behavior") LO6RS_PROPERTY_NAMED(m_rank, "rank", "Rank", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CUnknownBehavior, "UnknownBehavior", "Unknown Behavior")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CKnownBehavior, "KnownBehavior", "Known Behavior") LO6RS_PROPERTY_NAMED(m_label, "label", "Label", string_type());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CWorld, "World", "World")
LO6RS_PROPERTY_NAMED(m_behaviors, "behaviors", "Behaviors",
               sequence_type<std::shared_ptr<CBehavior>>(shared_object_type<CBehavior>()));
LO6RS_PROPERTY_NAMED(m_pAlias, "alias", "Alias", shared_object_type<CBehavior>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CMixedWorld, "MixedWorld", "Mixed world")
LO6RS_PROPERTY_NAMED(m_pBroad, "broad", "Broad", shared_object_type<CObject>());
LO6RS_PROPERTY_NAMED(m_pNarrow, "narrow", "Narrow", shared_object_type<CBehavior>());
LO6RS_END_CLASS()
int main() {
    try {
        CWorld w;
        auto b_ptr = std::make_shared<CKnownBehavior>();
        b_ptr->m_rank = 7;
        w.m_behaviors = {b_ptr, b_ptr};
        w.m_pAlias = b_ptr;
        std::stringstream s;
        write_graph(s, w, format<CLegacyText>());
        auto text = s.str();
        auto i = text.find("Known Behavior");
        CHECK(i != std::string::npos);
        text.replace(i, 14, "Future Behavior");
        CContext strict;
        std::istringstream bad(text);
        THROWS(read_graph(bad, format<CLegacyText>(), strict));
        CContext preserve;
        preserve.m_unknownClasses = UnknownClassPolicy::PRESERVE;
        std::istringstream input(text);
        auto graph = read_graph_permissive<CBehavior>(input, format<CLegacyText>(), preserve);
        auto& world = dynamic_cast<CWorld&>(graph.root());
        auto p_ptr = std::dynamic_pointer_cast<CUnknownBehavior>(world.m_pAlias);
        CHECK(p_ptr && p_ptr->m_rank == 7 && p_ptr->score() == -1);
        CHECK(world.m_behaviors[0] == p_ptr && world.m_behaviors[1] == p_ptr);
        CHECK(p_ptr->genericProperties().size() == 1 && p_ptr->genericProperties()[0].m_key == "Label");
        CHECK(p_ptr->genericData()->m_unknownClassName == "Future Behavior");
        std::stringstream round;
        write_graph(round, graph, format<CLegacyText>(), preserve);
        CHECK(round.str() == text);
        std::stringstream binary;
        THROWS(write_graph(binary, graph, format<CBinary>(), preserve));
        THROWS(write_graph(binary, graph.root(), format<CLegacyText>(), preserve));
        CContext only_unknown = preserve;
        only_unknown.m_allowUnknownGraphClass = [](std::string_view, auto&) { return false; };
        std::stringstream denied_output;
        THROWS(write_graph(denied_output, graph, format<CLegacyText>(), only_unknown));
        CHECK(denied_output.str().empty());
        CContext specific = preserve;
        specific.m_allowUnknownGraphClass = [](std::string_view name, const CClassInfo& base) {
            return name == "Future Behavior" && &base == &CBehavior::staticClassInfo();
        };
        std::istringstream accepted(text);
        auto accepted_graph = read_graph(accepted, format<CLegacyText>(), specific);
        std::stringstream accepted_out;
        write_graph(accepted_out, accepted_graph, format<CLegacyText>(), specific);
        CHECK(accepted_out.str() == text);
        CContext denied = preserve;
        denied.m_allowGraphClass = [](auto&) { return true; };
        std::istringstream untrusted(text);
        THROWS(read_graph(untrusted, format<CLegacyText>(), denied));
        std::stringstream root;
        write_graph(root, *b_ptr, format<CLegacyText>());
        auto roottext = root.str();
        roottext.replace(roottext.find("Known Behavior"), 14, "Future Behavior");
        std::istringstream ri(roottext);
        preserve.m_pUnknownRootBase = &CBehavior::staticClassInfo();
        auto rg = read_graph(ri, format<CLegacyText>(), preserve);
        CHECK(dynamic_cast<CUnknownBehavior*>(&rg.root()));
        std::stringstream rr;
        write_graph(rr, rg, format<CLegacyText>(), preserve);
        CHECK(rr.str() == roottext);
        editor::CSession edit(nullptr, nullptr, &format<CLegacyText>());
        edit.select(*p_ptr);
        edit.eraseGeneric("Label");
        CHECK(p_ptr->genericProperties().empty() &&
              p_ptr->genericData()->m_unknownClassName == "Future Behavior");
        edit.addGenericText("New field", "[1; 7;]");
        std::stringstream changed;
        write_graph(changed, graph, format<CLegacyText>(), specific);
        auto changed_graph = read_graph(changed, format<CLegacyText>(), specific);
        auto changed_p_ptr = dynamic_cast<CWorld&>(changed_graph.root()).m_pAlias;
        CHECK(changed_p_ptr->genericProperties().size() == 1 &&
              changed_p_ptr->genericProperties()[0].m_key == "New field");
        CHECK(edit.undo() && edit.undo() && p_ptr->genericProperties()[0].m_key == "Label");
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
        auto read_nested = [&](const CContext& c, std::string_view bytes) {
            std::istringstream in{std::string(bytes)};
            return read_tree(in, format<CText>(), c);
        };
        auto write_nested = [&](const CObject& obj, const CContext& c) {
            std::ostringstream out;
            write_tree(out, obj, format<CText>(), c);
            return out.str();
        };
        THROWS(read_nested(strict, tree_text));
        CContext tree_policy;
        tree_policy.m_unknownClasses = UnknownClassPolicy::PRESERVE;
        tree_policy.m_unknownPropertyCandidates = [](const auto&, const auto&, const auto&) {
            return memory::Vector<TypePtr>{integer_type<int>(), float_type<double>()};
        };
        tree_policy.m_bPromoteUnknownProperties = true;
        int calls = 0;
        tree_policy.m_loadGraphClass = [&](auto name, const CFormat&) {
            CHECK(name == "Missing");
            ++calls;
        };
        auto tree_ptr = read_nested(tree_policy, tree_text);
        auto& recovered = dynamic_cast<CWorld&>(*tree_ptr);
        CHECK(calls == 1 && recovered.m_behaviors.size() == 2 && !recovered.m_pAlias);
        auto first_ptr = std::dynamic_pointer_cast<CUnknownBehavior>(recovered.m_behaviors[0]);
        auto second_ptr = std::dynamic_pointer_cast<CUnknownBehavior>(recovered.m_behaviors[1]);
        CHECK(first_ptr && second_ptr && first_ptr->m_rank == 7 && second_ptr->m_rank == 1);
        auto data_ptr = first_ptr->genericData();
        CHECK(data_ptr && data_ptr->m_unknownClassName == "Missing" &&
              data_ptr->m_pUnknownBase == &CBehavior::staticClassInfo());
        CHECK(data_ptr->m_pUnknownClass && data_ptr->m_pUnknownClass == second_ptr->genericData()->m_pUnknownClass);
        CHECK(data_ptr->m_pUnknownDefinitions->m_instanceCount == 2);
        CHECK(data_ptr->m_pUnknownDefinitions->find("Weight")->m_observedInstances == 2);
        CHECK(first_ptr->genericProperties()[0].m_pPromoted && second_ptr->genericProperties()[0].m_pPromoted);
        CHECK(write_nested(*tree_ptr, tree_policy) == tree_text);
        THROWS(write_nested(*tree_ptr, strict));
        auto next_ptr = read_nested(tree_policy, tree_text);
        CHECK(dynamic_cast<CWorld&>(*next_ptr).m_behaviors[0]->genericData()->m_pUnknownClass !=
              data_ptr->m_pUnknownClass);
        CContext tree_denied = tree_policy;
        tree_denied.m_allowGraphClass = [](auto&) { return true; };
        THROWS(read_nested(tree_denied, tree_text));
        tree_denied.m_allowUnknownGraphClass = [](auto, auto&) { return false; };
        THROWS(read_nested(tree_denied, tree_text));
        THROWS(write_nested(*tree_ptr, tree_denied));
        tree_denied.m_allowUnknownGraphClass = [](auto name, auto& base) {
            return name == "Missing" && &base == &CBehavior::staticClassInfo();
        };
        CHECK(write_nested(*read_nested(tree_denied, tree_text), tree_denied) == tree_text);
        std::istringstream tree_root(R"("Missing" { "Rank" = 5; })");
        auto recovered_root_ptr =
            read_tree(tree_root, format<CText>(), tree_policy, CBehavior::staticClassInfo());
        CHECK(dynamic_cast<CUnknownBehavior&>(*recovered_root_ptr).m_rank == 5);
        std::ostringstream cross;
        THROWS(write_tree(cross, *tree_ptr, format<CBinary>(), tree_policy));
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
        CHECK(dynamic_cast<CMixedWorld&>(*read_nested(tree_policy, mixed)).m_pNarrow->m_rank == 8);
        CContext hint = tree_policy;
        hint.m_unknownBaseFor = [](auto) { return &CBehavior::staticClassInfo(); };
        auto mixed_owner_ptr = read_nested(hint, mixed);
        auto& mixed_world = dynamic_cast<CMixedWorld&>(*mixed_owner_ptr);
        CHECK(dynamic_cast<CUnknownBehavior*>(mixed_world.m_pBroad.get()));
        CHECK(mixed_world.m_pNarrow->m_rank == 8);
        CHECK(mixed_world.m_pBroad->genericData()->m_pUnknownClass ==
              mixed_world.m_pNarrow->genericData()->m_pUnknownClass);
        CHECK(write_nested(mixed_world, hint) == mixed);
        hint.m_unknownBaseFor = [](auto) { return &CObject::staticClassInfo(); };
        THROWS(read_nested(hint, mixed));
        const std::string forest = R"("Missing" {
    "Weight" = 1;
}
"Missing" {
    "Weight" = 2;
}
)";
        std::istringstream bounded(forest + "tail");
        auto roots = read_tree_section(bounded, forest.size(), format<CText>(), tree_policy,
                                       CBehavior::staticClassInfo());
        CHECK(roots.size() == 2 &&
              roots[0]->genericData()->m_pUnknownClass == roots[1]->genericData()->m_pUnknownClass);
        CHECK(roots[0]->genericData()->m_pUnknownDefinitions->m_instanceCount == 2);
        CHECK(std::string(std::istreambuf_iterator<char>(bounded), {}) == "tail");
        const CObject* root_ptrs[] = {roots[0].get(), roots[1].get()};
        CHECK(encode_tree_section(root_ptrs, format<CText>(), tree_policy) == forest);
        auto malformed = tree_text;
        malformed.replace(malformed.find("\"Rank\" = 7"), 10, "\"Rank\" = invalid");
        THROWS(read_nested(tree_policy, malformed));
        std::istringstream graph_input(R"("Missing" 0x00000001 { "Weight" = 1; })");
        auto opaque_graph = read_graph(graph_input, format<CText>(), tree_policy);
        THROWS(write_nested(opaque_graph.root(), tree_policy));
        // Known classes with opaque fields have the same population support,
        // but graph-origin fields must not escape their identity context.
        CContext field_policy;
        field_policy.m_unknownFields = UnknownFieldPolicy::PRESERVE;
        field_policy.m_unknownPropertyCandidates = tree_policy.m_unknownPropertyCandidates;
        const std::string known_tree = R"("Known Behavior" {
    "Rank" = 7;
    "Label" = "future";
    "Extra" = 0012;
}
)";
        auto known_recovered_ptr = read_nested(field_policy, known_tree);
        CHECK(dynamic_cast<CKnownBehavior&>(*known_recovered_ptr).m_rank == 7);
        CHECK(!known_recovered_ptr->genericData()->m_pUnknownClass);
        CHECK(known_recovered_ptr->genericData()->m_pUnknownDefinitions->find("Extra")->m_pSuggestedType);
        CHECK(write_nested(*known_recovered_ptr, field_policy) == known_tree);
        std::istringstream known_graph(R"("Known Behavior" 0x00000001 {
            "Rank" = 7; "Label" = "future"; "Extra" = 0012;
        })");
        auto field_graph = read_graph(known_graph, format<CText>(), field_policy);
        THROWS(write_nested(field_graph.root(), field_policy));
        std::ostringstream positional;
        CCodec<std::string, CBinary>::write(positional, "Missing", tree_policy);
        std::istringstream positional_input(positional.str());
        THROWS(read_tree(positional_input, format<CBinary>(), tree_policy));
        std::cout << "unknown class preservation PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
