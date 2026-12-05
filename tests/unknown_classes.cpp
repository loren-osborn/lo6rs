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
struct CBehavior : CObject {
    int rank = 1;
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
    std::string label = "future";
    int score() const override {
        return rank;
    }
    LO6RS_DECLARE_CLASS(CKnownBehavior, CBehavior);
};
struct CWorld : CObject {
    std::vector<std::shared_ptr<CBehavior>> behaviors;
    std::shared_ptr<CBehavior> alias;
    LO6RS_DECLARE_CLASS(CWorld, CObject);
};
struct CMixedWorld : CObject {
    std::shared_ptr<CObject> broad;
    std::shared_ptr<CBehavior> narrow;
    LO6RS_DECLARE_CLASS(CMixedWorld, CObject);
};
LO6RS_REGISTER_UNKNOWN(CBehavior, CUnknownBehavior)
LO6RS_BEGIN_CLASS_NAMED(CBehavior, "Behavior", "Behavior") LO6RS_PROPERTY(rank, "Rank", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CUnknownBehavior, "UnknownBehavior", "Unknown Behavior")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CKnownBehavior, "KnownBehavior", "Known Behavior") LO6RS_PROPERTY(label, "Label", string_type());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CWorld, "World", "World")
LO6RS_PROPERTY(behaviors, "Behaviors",
               sequence_type<std::shared_ptr<CBehavior>>(shared_object_type<CBehavior>()));
LO6RS_PROPERTY(alias, "Alias", shared_object_type<CBehavior>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CMixedWorld, "MixedWorld", "Mixed world")
LO6RS_PROPERTY(broad, "Broad", shared_object_type<CObject>());
LO6RS_PROPERTY(narrow, "Narrow", shared_object_type<CBehavior>());
LO6RS_END_CLASS()
int main() {
    try {
        CWorld w;
        auto pB = std::make_shared<CKnownBehavior>();
        pB->rank = 7;
        w.behaviors = {pB, pB};
        w.alias = pB;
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
        auto pP = std::dynamic_pointer_cast<CUnknownBehavior>(world.alias);
        CHECK(pP && pP->rank == 7 && pP->score() == -1);
        CHECK(world.behaviors[0] == pP && world.behaviors[1] == pP);
        CHECK(pP->genericProperties().size() == 1 && pP->genericProperties()[0].m_key == "Label");
        CHECK(pP->genericData()->m_unknownClassName == "Future Behavior");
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
        write_graph(root, *pB, format<CLegacyText>());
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
        edit.select(*pP);
        edit.eraseGeneric("Label");
        CHECK(pP->genericProperties().empty() &&
              pP->genericData()->m_unknownClassName == "Future Behavior");
        edit.addGenericText("New field", "[1; 7;]");
        std::stringstream changed;
        write_graph(changed, graph, format<CLegacyText>(), specific);
        auto changed_graph = read_graph(changed, format<CLegacyText>(), specific);
        auto pChangedP = dynamic_cast<CWorld&>(changed_graph.root()).alias;
        CHECK(pChangedP->genericProperties().size() == 1 &&
              pChangedP->genericProperties()[0].m_key == "New field");
        CHECK(edit.undo() && edit.undo() && pP->genericProperties()[0].m_key == "Label");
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
        tree_policy.m_promoteUnknownProperties = true;
        int calls = 0;
        tree_policy.m_loadGraphClass = [&](auto name, const CFormat&) {
            CHECK(name == "Missing");
            ++calls;
        };
        auto tree = read_nested(tree_policy, tree_text);
        auto& recovered = dynamic_cast<CWorld&>(*tree);
        CHECK(calls == 1 && recovered.behaviors.size() == 2 && !recovered.alias);
        auto pFirst = std::dynamic_pointer_cast<CUnknownBehavior>(recovered.behaviors[0]);
        auto pSecond = std::dynamic_pointer_cast<CUnknownBehavior>(recovered.behaviors[1]);
        CHECK(pFirst && pSecond && pFirst->rank == 7 && pSecond->rank == 1);
        auto pData = pFirst->genericData();
        CHECK(pData && pData->m_unknownClassName == "Missing" &&
              pData->m_pUnknownBase == &CBehavior::staticClassInfo());
        CHECK(pData->m_pUnknownClass && pData->m_pUnknownClass == pSecond->genericData()->m_pUnknownClass);
        CHECK(pData->m_pUnknownDefinitions->m_instanceCount == 2);
        CHECK(pData->m_pUnknownDefinitions->find("Weight")->m_observedInstances == 2);
        CHECK(pFirst->genericProperties()[0].m_pPromoted && pSecond->genericProperties()[0].m_pPromoted);
        CHECK(write_nested(*tree, tree_policy) == tree_text);
        THROWS(write_nested(*tree, strict));
        auto pNext = read_nested(tree_policy, tree_text);
        CHECK(dynamic_cast<CWorld&>(*pNext).behaviors[0]->genericData()->m_pUnknownClass !=
              pData->m_pUnknownClass);
        CContext tree_denied = tree_policy;
        tree_denied.m_allowGraphClass = [](auto&) { return true; };
        THROWS(read_nested(tree_denied, tree_text));
        tree_denied.m_allowUnknownGraphClass = [](auto, auto&) { return false; };
        THROWS(read_nested(tree_denied, tree_text));
        THROWS(write_nested(*tree, tree_denied));
        tree_denied.m_allowUnknownGraphClass = [](auto name, auto& base) {
            return name == "Missing" && &base == &CBehavior::staticClassInfo();
        };
        CHECK(write_nested(*read_nested(tree_denied, tree_text), tree_denied) == tree_text);
        std::istringstream tree_root(R"("Missing" { "Rank" = 5; })");
        auto pRecoveredRoot =
            read_tree(tree_root, format<CText>(), tree_policy, CBehavior::staticClassInfo());
        CHECK(dynamic_cast<CUnknownBehavior&>(*pRecoveredRoot).rank == 5);
        std::ostringstream cross;
        THROWS(write_tree(cross, *tree, format<CBinary>(), tree_policy));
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
        CHECK(dynamic_cast<CMixedWorld&>(*read_nested(tree_policy, mixed)).narrow->rank == 8);
        CContext hint = tree_policy;
        hint.m_unknownBaseFor = [](auto) { return &CBehavior::staticClassInfo(); };
        auto pMixedOwner = read_nested(hint, mixed);
        auto& mixed_world = dynamic_cast<CMixedWorld&>(*pMixedOwner);
        CHECK(dynamic_cast<CUnknownBehavior*>(mixed_world.broad.get()));
        CHECK(mixed_world.narrow->rank == 8);
        CHECK(mixed_world.broad->genericData()->m_pUnknownClass ==
              mixed_world.narrow->genericData()->m_pUnknownClass);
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
        auto pKnownRecovered = read_nested(field_policy, known_tree);
        CHECK(dynamic_cast<CKnownBehavior&>(*pKnownRecovered).rank == 7);
        CHECK(!pKnownRecovered->genericData()->m_pUnknownClass);
        CHECK(pKnownRecovered->genericData()->m_pUnknownDefinitions->find("Extra")->m_pSuggestedType);
        CHECK(write_nested(*pKnownRecovered, field_policy) == known_tree);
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
