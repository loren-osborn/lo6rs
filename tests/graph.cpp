#include <lo6rs/lo6rs.hpp>
#include <iostream>
#include <sstream>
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
struct CTestNode : CObject {
    static inline int constructions = 0;
    CTestNode() {
        ++constructions;
    }
    int n = 0;
    CTestNode* next = nullptr;
    std::vector<CTestNode*> edges;
    LO6RS_DECLARE_CLASS(CTestNode, CObject);
};
struct CSpecial : CTestNode {
    std::string label = "special";
    LO6RS_DECLARE_CLASS(CSpecial, CTestNode);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CTestNode, CUnknownNode, "UnknownNode", "Unknown Node")
LO6RS_BEGIN_CLASS_NAMED(CTestNode, "Node", "Graph Node")
LO6RS_PROPERTY(n, "Number", integer_type<int>(0, 100));
LO6RS_PROPERTY(next, "Next", object_pointer_type<CTestNode>());
LO6RS_PROPERTY(edges, "Edges", sequence_type<CTestNode*>(object_pointer_type<CTestNode>()));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CSpecial, "Special", "Special Node")
LO6RS_PROPERTY(label, "Label", string_type());
LO6RS_PROFILE_NAMED("legacy", "Legacy", "old_special", "Old Special", {{"label", "Old Label"}});
LO6RS_END_CLASS()
struct CInline : CObject {
    int value = 3;
    LO6RS_DECLARE_CLASS(CInline, CObject);
};
struct CEnvelope : CObject {
    CInline nested;
    CTestNode* reference = nullptr;
    LO6RS_DECLARE_CLASS(CEnvelope, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CInline, "Inline", "Inline") LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CEnvelope, "Envelope", "Envelope") LO6RS_PROPERTY(nested, "Nested", object_type<CInline>());
LO6RS_PROPERTY(reference, "Reference", object_pointer_type<CTestNode>());
LO6RS_END_CLASS()
// An embedded object is a value, not a separately addressable graph node.
struct CEmbeddedAlias : CObject {
    std::map<int, CInline> values{{1, CInline{}}};
    CInline* alias = nullptr;
    LO6RS_DECLARE_CLASS(CEmbeddedAlias, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CEmbeddedAlias, "EmbeddedAlias", "Embedded alias")
LO6RS_PROPERTY(values, "Values", map_type<int, CInline>(integer_type<int>(), object_type<CInline>()));
LO6RS_PROPERTY(alias, "Alias", object_pointer_type<CInline>());
LO6RS_PROFILE("alias_first", "Alias first", {{"alias", "Alias"}, {"values", "Values"}});
LO6RS_END_CLASS()
void test_embedded_alias() {
    CEmbeddedAlias root;
    CInline separate;
    for (auto pF : formats()) {
        for (bool alias_first : {false, true}) {
            CContext c;
            if (alias_first)
                c.select(CEmbeddedAlias::staticClassInfo(), "alias_first");
            root.alias = &separate;
            std::stringstream ordinary;
            write_graph(ordinary, root, *pF, c);
            auto graph = read_graph(ordinary, *pF, c);
            const auto& decoded = dynamic_cast<const CEmbeddedAlias&>(graph.root());
            CHECK(decoded.alias && decoded.alias != &decoded.values.at(1) && graph.size() == 2);
            root.alias = &root.values.at(1);
            std::ostringstream rejected;
            THROWS(write_graph(rejected, root, *pF, c));
            CHECK(rejected.str().empty());
        }
    }
}
int main() {
    try {
        test_embedded_alias();
        CTestNode root;
        CSpecial child;
        root.n = 3;
        child.n = 7;
        root.next = &child;
        root.edges = {&child, &root, nullptr};
        child.next = &root;
        for (auto pF : formats()) {
            std::stringstream s;
            write_graph(s, root, *pF);
            auto bytes = s.str();
            if (pF->m_humanReadable) {
                CHECK(bytes.find("Special Node") != std::string::npos);
                CHECK(bytes.find("\"Number\" = 3") != std::string::npos);
                CHECK(bytes.find("\\\"Number") == std::string::npos);
            }
            auto graph = read_graph(s, *pF);
            CHECK(graph.size() == 2);
            auto& r = dynamic_cast<CTestNode&>(graph.root());
            auto* pC = dynamic_cast<CSpecial*>(r.next);
            CHECK(pC && pC->n == 7 && pC->label == "special");
            CHECK(r.n == 3 && r.edges.size() == 3 && r.edges[0] == pC && r.edges[1] == &r &&
                  r.edges[2] == nullptr && pC->next == &r);
            std::stringstream again;
            write_graph(again, r, *pF);
            CHECK(again.str() == bytes);
            CContext legacy;
            legacy.select(CSpecial::staticClassInfo(), "legacy");
            std::stringstream old;
            write_graph(old, root, *pF, legacy);
            if (pF->m_humanReadable)
                CHECK(old.str().find("Old Special") != std::string::npos);
            std::istringstream old_without_profile(old.str());
            THROWS(read_graph(old_without_profile, *pF));
            auto old_graph = read_graph(old, *pF, legacy);
            CHECK(dynamic_cast<CSpecial&>(*dynamic_cast<CTestNode&>(old_graph.root()).next).label ==
                  "special");
            CContext bytes_limit;
            bytes_limit.m_maxGraphBytes = bytes.size() / 2;
            std::stringstream limited_out;
            THROWS(write_graph(limited_out, root, *pF, bytes_limit));
            std::istringstream limited_in(bytes);
            THROWS(read_graph(limited_in, *pF, bytes_limit));
            std::stringstream concat;
            write_graph(concat, root, *pF);
            write_graph(concat, root, *pF);
            CHECK(read_graph(concat, *pF).size() == 2);
            CHECK(read_graph(concat, *pF).size() == 2);
            CContext limit;
            limit.m_maxCollection = 1;
            std::stringstream out;
            THROWS(write_graph(out, root, *pF, limit));
            std::stringstream in(bytes);
            THROWS(read_graph(in, *pF, limit));
            std::stringstream truncated(bytes.substr(0, bytes.size() / 2));
            THROWS(read_graph(truncated, *pF));
            CContext policy;
            policy.m_allowGraphClass = [](const CClassInfo& cls) {
                return &cls != &CSpecial::staticClassInfo();
            };
            std::stringstream denied(bytes);
            auto constructed = CTestNode::constructions;
            THROWS(read_graph(denied, *pF, policy));
            CHECK(CTestNode::constructions == constructed);
            // No factory runs for a known-invalid body-count header either.
            if (pF == &format<CLegacyText>()) {
                auto bad = bytes;
                auto pos = bad.find("\"Objects\" = [2;");
                CHECK(pos != std::string::npos);
                bad[pos + 13] = '1';
                std::istringstream invalid(bad);
                THROWS(read_graph(invalid, *pF));
                CHECK(CTestNode::constructions == constructed);
            }
        }
        // A known graph class can contain an inline object with opaque references.
        // Root-only traversal cannot discover a node reachable solely through them.
        CEnvelope envelope;
        CTestNode hidden;
        envelope.reference = &hidden;
        std::stringstream serialized;
        write_graph(serialized, envelope, format<CLegacyText>());
        auto opaque = serialized.str();
        auto position = opaque.find("\"Value\" = 3;");
        CHECK(position != std::string::npos);
        opaque.insert(position + std::string("\"Value\" = 3;").size(),
                      "\n\t\"Future reference\" = \"2\";");
        position = opaque.find("\"Reference\" = \"2\"");
        CHECK(position != std::string::npos);
        opaque.replace(position, std::string("\"Reference\" = \"2\"").size(),
                       "\"Reference\" = \"\"");
        CContext preserve;
        preserve.m_unknownFields = UnknownFieldPolicy::PRESERVE;
        std::istringstream unknown(opaque);
        auto original = read_graph(unknown, format<CLegacyText>(), preserve);
        auto& restored = dynamic_cast<CEnvelope&>(original.root());
        CHECK(!restored.reference && restored.nested.genericProperties().size() == 1 &&
              original.size() == 2);
        std::ostringstream incomplete;
        THROWS(write_graph(incomplete, restored, format<CLegacyText>(), preserve));
        CHECK(incomplete.str().empty());
        std::stringstream complete;
        write_graph(complete, original, format<CLegacyText>(), preserve);
        auto reconstructed = read_graph(complete, format<CLegacyText>(), preserve);
        CHECK(reconstructed.size() == 2 && dynamic_cast<CEnvelope&>(reconstructed.root())
                                                   .nested.genericProperties()[0]
                                                   .m_value.render() == "\"2\"");
        std::cout << "graph: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
