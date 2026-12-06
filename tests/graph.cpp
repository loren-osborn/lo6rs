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
        bool caught_bool = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                         \
        }                                                                                          \
        CHECK(caught_bool);                                                                             \
    } while (false)
struct CTestNode : CObject {
    static inline int sm_constructions = 0;
    CTestNode() {
        ++sm_constructions;
    }
    int m_n = 0;
    CTestNode* m_pNext = nullptr;
    std::vector<CTestNode*> m_edges;
    LO6RS_DECLARE_CLASS(CTestNode, CObject);
};
struct CSpecial : CTestNode {
    std::string m_label = "special";
    LO6RS_DECLARE_CLASS(CSpecial, CTestNode);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CTestNode, CUnknownNode, "UnknownNode", "Unknown Node")
LO6RS_BEGIN_CLASS_NAMED(CTestNode, "Node", "Graph Node")
LO6RS_PROPERTY_NAMED(m_n, "n", "Number", integer_type<int>(0, 100));
LO6RS_PROPERTY_NAMED(m_pNext, "next", "Next", object_pointer_type<CTestNode>());
LO6RS_PROPERTY_NAMED(m_edges, "edges", "Edges", sequence_type<CTestNode*>(object_pointer_type<CTestNode>()));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CSpecial, "Special", "Special Node")
LO6RS_PROPERTY_NAMED(m_label, "label", "Label", string_type());
LO6RS_PROFILE_NAMED("legacy", "Legacy", "old_special", "Old Special", {{"label", "Old Label"}});
LO6RS_END_CLASS()
struct CInline : CObject {
    int m_value = 3;
    LO6RS_DECLARE_CLASS(CInline, CObject);
};
struct CEnvelope : CObject {
    CInline m_nested;
    CTestNode* m_pReference = nullptr;
    LO6RS_DECLARE_CLASS(CEnvelope, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CInline, "Inline", "Inline") LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CEnvelope, "Envelope", "Envelope") LO6RS_PROPERTY_NAMED(m_nested, "nested", "Nested", object_type<CInline>());
LO6RS_PROPERTY_NAMED(m_pReference, "reference", "Reference", object_pointer_type<CTestNode>());
LO6RS_END_CLASS()
// An embedded object is a value, not a separately addressable graph node.
struct CEmbeddedAlias : CObject {
    std::map<int, CInline> m_values{{1, CInline{}}};
    CInline* m_pAlias = nullptr;
    LO6RS_DECLARE_CLASS(CEmbeddedAlias, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CEmbeddedAlias, "EmbeddedAlias", "Embedded alias")
LO6RS_PROPERTY_NAMED(m_values, "values", "Values", map_type<int, CInline>(integer_type<int>(), object_type<CInline>()));
LO6RS_PROPERTY_NAMED(m_pAlias, "alias", "Alias", object_pointer_type<CInline>());
LO6RS_PROFILE("alias_first", "Alias first", {{"alias", "Alias"}, {"values", "Values"}});
LO6RS_END_CLASS()
void test_embedded_alias() {
    CEmbeddedAlias root;
    CInline separate;
    for (auto f_ptr : formats()) {
        for (bool alias_first_bool : {false, true}) {
            CContext c;
            if (alias_first_bool)
                c.select(CEmbeddedAlias::staticClassInfo(), "alias_first");
            root.m_pAlias = &separate;
            std::stringstream ordinary;
            write_graph(ordinary, root, *f_ptr, c);
            auto graph = read_graph(ordinary, *f_ptr, c);
            const auto& decoded = dynamic_cast<const CEmbeddedAlias&>(graph.root());
            CHECK(decoded.m_pAlias && decoded.m_pAlias != &decoded.m_values.at(1) && graph.size() == 2);
            root.m_pAlias = &root.m_values.at(1);
            std::ostringstream rejected;
            THROWS(write_graph(rejected, root, *f_ptr, c));
            CHECK(rejected.str().empty());
        }
    }
}
int main() {
    try {
        test_embedded_alias();
        CTestNode root;
        CSpecial child;
        root.m_n = 3;
        child.m_n = 7;
        root.m_pNext = &child;
        root.m_edges = {&child, &root, nullptr};
        child.m_pNext = &root;
        for (auto f_ptr : formats()) {
            std::stringstream s;
            write_graph(s, root, *f_ptr);
            auto bytes = s.str();
            if (f_ptr->m_bHumanReadable) {
                CHECK(bytes.find("Special Node") != std::string::npos);
                CHECK(bytes.find("\"Number\" = 3") != std::string::npos);
                CHECK(bytes.find("\\\"Number") == std::string::npos);
            }
            auto graph = read_graph(s, *f_ptr);
            CHECK(graph.size() == 2);
            auto& r = dynamic_cast<CTestNode&>(graph.root());
            auto* c_ptr = dynamic_cast<CSpecial*>(r.m_pNext);
            CHECK(c_ptr && c_ptr->m_n == 7 && c_ptr->m_label == "special");
            CHECK(r.m_n == 3 && r.m_edges.size() == 3 && r.m_edges[0] == c_ptr && r.m_edges[1] == &r &&
                  r.m_edges[2] == nullptr && c_ptr->m_pNext == &r);
            std::stringstream again;
            write_graph(again, r, *f_ptr);
            CHECK(again.str() == bytes);
            CContext legacy;
            legacy.select(CSpecial::staticClassInfo(), "legacy");
            std::stringstream old;
            write_graph(old, root, *f_ptr, legacy);
            if (f_ptr->m_bHumanReadable)
                CHECK(old.str().find("Old Special") != std::string::npos);
            std::istringstream old_without_profile(old.str());
            THROWS(read_graph(old_without_profile, *f_ptr));
            auto old_graph = read_graph(old, *f_ptr, legacy);
            CHECK(dynamic_cast<CSpecial&>(*dynamic_cast<CTestNode&>(old_graph.root()).m_pNext).m_label ==
                  "special");
            CContext bytes_limit;
            bytes_limit.m_maxGraphBytes = bytes.size() / 2;
            std::stringstream limited_out;
            THROWS(write_graph(limited_out, root, *f_ptr, bytes_limit));
            std::istringstream limited_in(bytes);
            THROWS(read_graph(limited_in, *f_ptr, bytes_limit));
            std::stringstream concat;
            write_graph(concat, root, *f_ptr);
            write_graph(concat, root, *f_ptr);
            CHECK(read_graph(concat, *f_ptr).size() == 2);
            CHECK(read_graph(concat, *f_ptr).size() == 2);
            CContext limit;
            limit.m_maxCollection = 1;
            std::stringstream out;
            THROWS(write_graph(out, root, *f_ptr, limit));
            std::stringstream in(bytes);
            THROWS(read_graph(in, *f_ptr, limit));
            std::stringstream truncated(bytes.substr(0, bytes.size() / 2));
            THROWS(read_graph(truncated, *f_ptr));
            CContext policy;
            policy.m_allowGraphClass = [](const CClassInfo& cls) {
                return &cls != &CSpecial::staticClassInfo();
            };
            std::stringstream denied(bytes);
            auto constructed = CTestNode::sm_constructions;
            THROWS(read_graph(denied, *f_ptr, policy));
            CHECK(CTestNode::sm_constructions == constructed);
            // No factory runs for a known-invalid body-count header either.
            if (f_ptr == &format<CLegacyText>()) {
                auto bad = bytes;
                auto pos = bad.find("\"Objects\" = [2;");
                CHECK(pos != std::string::npos);
                bad[pos + 13] = '1';
                std::istringstream invalid(bad);
                THROWS(read_graph(invalid, *f_ptr));
                CHECK(CTestNode::sm_constructions == constructed);
            }
        }
        // A known graph class can contain an inline object with opaque references.
        // Root-only traversal cannot discover a node reachable solely through them.
        CEnvelope envelope;
        CTestNode hidden;
        envelope.m_pReference = &hidden;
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
        CHECK(!restored.m_pReference && restored.m_nested.genericProperties().size() == 1 &&
              original.size() == 2);
        std::ostringstream incomplete;
        THROWS(write_graph(incomplete, restored, format<CLegacyText>(), preserve));
        CHECK(incomplete.str().empty());
        std::stringstream complete;
        write_graph(complete, original, format<CLegacyText>(), preserve);
        auto reconstructed = read_graph(complete, format<CLegacyText>(), preserve);
        CHECK(reconstructed.size() == 2 && dynamic_cast<CEnvelope&>(reconstructed.root())
                                                   .m_nested.genericProperties()[0]
                                                   .m_value.render() == "\"2\"");
        std::cout << "graph: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
