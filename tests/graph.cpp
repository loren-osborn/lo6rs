#include <lo6rs/lo6rs.hpp>
#include <iostream>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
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
LO6RS_PROPERTY_NAMED(m_edges, "edges", "Edges",
                     sequence_type<CTestNode*>(object_pointer_type<CTestNode>()));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CSpecial, "Special", "Special Node")
LO6RS_PROPERTY_NAMED(m_label, "label", "Label", string_type());
LO6RS_PROFILE_NAMED("legacy", "Legacy", "old_special", "Old Special", {{"label", "Old Label"}});
LO6RS_PROFILE_NAMED("collision", "Collision", "Node", "Graph Node", {});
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
LO6RS_BEGIN_CLASS_NAMED(CInline, "Inline", "Inline")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CEnvelope, "Envelope", "Envelope")
LO6RS_PROPERTY_NAMED(m_nested, "nested", "Nested", object_type<CInline>());
LO6RS_PROPERTY_NAMED(m_pReference, "reference", "Reference", object_pointer_type<CTestNode>());
LO6RS_END_CLASS()
// An embedded object is a value, not a separately addressable graph node.
struct CEmbeddedAlias : CObject {
    std::map<int, CInline> m_values{{1, CInline{}}};
    CInline* m_pAlias = nullptr;
    LO6RS_DECLARE_CLASS(CEmbeddedAlias, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CEmbeddedAlias, "EmbeddedAlias", "Embedded alias")
LO6RS_PROPERTY_NAMED(m_values, "values", "Values",
                     map_type<int, CInline>(integer_type<int>(), object_type<CInline>()));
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
                c.select(CEmbeddedAlias::GetStaticClassInfo(), "alias_first");
            root.m_pAlias = &separate;
            std::stringstream ordinary;
            write_graph(ordinary, root, *f_ptr, c);
            auto graph = read_graph(ordinary, *f_ptr, c);
            const auto& decoded = dynamic_cast<const CEmbeddedAlias&>(graph.root());
            LO6RS_TEST_CHECK(decoded.m_pAlias && decoded.m_pAlias != &decoded.m_values.at(1) &&
                             graph.size() == 2);
            root.m_pAlias = &root.m_values.at(1);
            std::ostringstream rejected;
            LO6RS_TEST_THROWS(write_graph(rejected, root, *f_ptr, c));
            LO6RS_TEST_CHECK(rejected.str().empty());
        }
    }
}
void test_result_preflight() {
    using namespace lo6rs::serialization::detail;
    CCallStackDebugContext ctx;
    CContext c;
    const auto& f = format<CLegacyText>();
    const CGraphOperationPlan plan{GraphEnvelope::FORMAT_RECORDS,
                                   ObjectIdentityEncoding::SEQUENTIAL};
    memory::Vector<CInlineGraphRecord> records;
    auto empty = validate_graph_records_impl(records, c, plan, ctx);
    LO6RS_TEST_CHECK(empty.encounteredError() &&
                     empty.getError()->code() == ErrorCode::INVALID_GRAPH_ENVELOPE);
    records.push_back({{"Graph Node", "1"}, "{}"});
    LO6RS_TEST_CHECK(!validate_graph_records_impl(records, c, plan, ctx).encounteredError());
    c.limits().m_maxGraphBytes = 1;
    auto oversized = validate_graph_records_impl(records, c, plan, ctx);
    LO6RS_TEST_CHECK(oversized.encounteredError() &&
                     oversized.getError()->code() == ErrorCode::INVALID_GRAPH_ENVELOPE);
    c = CContext{};
    const auto constructed = CTestNode::sm_constructions;
    memory::Vector<std::string> names{"Graph Node", "Missing graph class"};
    unsigned requests = 0;
    c.policy().m_loadGraphClass = [&](std::string_view name, const CFormat&) {
        LO6RS_TEST_CHECK(name == "Missing graph class");
        ++requests;
    };
    auto missing = authorize_graph_classes_impl(names, f, c, ctx);
    LO6RS_TEST_CHECK(missing.encounteredError() &&
                     missing.getError()->code() == ErrorCode::UNKNOWN_GRAPH_CLASS);
    LO6RS_TEST_CHECK(missing.getError()->describe().find("Missing graph class") !=
                     std::string::npos);
    LO6RS_TEST_CHECK(requests == 1 && CTestNode::sm_constructions == constructed);
    c.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
    auto preserved = authorize_graph_classes_impl(names, f, c, ctx);
    LO6RS_TEST_CHECK(!preserved.encounteredError() &&
                     preserved.value()[0] == &CTestNode::GetStaticClassInfo() &&
                     !preserved.value()[1]);
    c.policy().m_allowGraphClass = [](const CClassInfo&) { return false; };
    auto denied = authorize_graph_classes_impl(names, f, c, ctx);
    LO6RS_TEST_CHECK(denied.encounteredError() &&
                     denied.getError()->code() == ErrorCode::REJECTED_GRAPH_CLASS);
    LO6RS_TEST_CHECK(CTestNode::sm_constructions == constructed);
    CContext aliases;
    aliases.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
    unsigned loads = 0;
    aliases.policy().m_loadGraphClass = [&](std::string_view, const CFormat&) { ++loads; };
    aliases.select(CSpecial::GetStaticClassInfo(), "legacy");
    const auto alias = graph_class_impl("Old Special", f, aliases, ctx);
    LO6RS_TEST_CHECK(alias.hasValue() && alias.value() == &CSpecial::GetStaticClassInfo());
    const auto excluded = authorize_graph_classes_impl({"Special Node"}, f, aliases, ctx);
    LO6RS_TEST_CHECK(excluded.encounteredError() &&
                     excluded.getError()->code() == ErrorCode::REJECTED_GRAPH_CLASS);
    LO6RS_TEST_CHECK(loads == 0 && excluded.context());
    aliases.select(CSpecial::GetStaticClassInfo(), "collision");
    const auto ambiguous = authorize_graph_classes_impl({"Graph Node"}, f, aliases, ctx);
    LO6RS_TEST_CHECK(ambiguous.encounteredError() &&
                     ambiguous.getError()->code() == ErrorCode::REJECTED_GRAPH_CLASS);
    LO6RS_TEST_CHECK(loads == 0);
    aliases.knowledge().m_profiles[CClassReference(&CSpecial::GetStaticClassInfo())] =
        "no such profile";
    const auto invalid = authorize_graph_classes_impl({"Graph Node"}, f, aliases, ctx);
    LO6RS_TEST_CHECK(invalid.encounteredError() &&
                     invalid.getError()->code() == ErrorCode::UNKNOWN_COMPATIBILITY_PROFILE);
    LO6RS_TEST_CHECK(loads == 0);
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    try {
        (void)authorize_graph_classes_impl(names, f, c, throwing);
        LO6RS_TEST_CHECK(false);
    } catch (const CException& error) {
        LO6RS_TEST_CHECK(error.error().code() == ErrorCode::REJECTED_GRAPH_CLASS);
    }
#endif
}
int main() {
    try {
        test_result_preflight();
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
                LO6RS_TEST_CHECK(bytes.find("Special Node") != std::string::npos);
                LO6RS_TEST_CHECK(bytes.find("\"Number\" = 3") != std::string::npos);
                LO6RS_TEST_CHECK(bytes.find("\\\"Number") == std::string::npos);
            }
            auto graph = read_graph(s, *f_ptr);
            LO6RS_TEST_CHECK(graph.size() == 2);
            auto& r = dynamic_cast<CTestNode&>(graph.root());
            auto* c_ptr = dynamic_cast<CSpecial*>(r.m_pNext);
            LO6RS_TEST_CHECK(c_ptr && c_ptr->m_n == 7 && c_ptr->m_label == "special");
            LO6RS_TEST_CHECK(r.m_n == 3 && r.m_edges.size() == 3 && r.m_edges[0] == c_ptr &&
                             r.m_edges[1] == &r && r.m_edges[2] == nullptr && c_ptr->m_pNext == &r);
            std::stringstream again;
            write_graph(again, r, *f_ptr);
            LO6RS_TEST_CHECK(again.str() == bytes);
            CContext legacy;
            legacy.select(CSpecial::GetStaticClassInfo(), "legacy");
            std::stringstream old;
            write_graph(old, root, *f_ptr, legacy);
            if (f_ptr->m_bHumanReadable)
                LO6RS_TEST_CHECK(old.str().find("Old Special") != std::string::npos);
            std::istringstream old_without_profile(old.str());
            LO6RS_TEST_THROWS(read_graph(old_without_profile, *f_ptr));
            auto old_graph = read_graph(old, *f_ptr, legacy);
            LO6RS_TEST_CHECK(
                dynamic_cast<CSpecial&>(*dynamic_cast<CTestNode&>(old_graph.root()).m_pNext)
                    .m_label == "special");
            CContext bytes_limit;
            bytes_limit.limits().m_maxGraphBytes = bytes.size() / 2;
            std::stringstream limited_out;
            LO6RS_TEST_THROWS(write_graph(limited_out, root, *f_ptr, bytes_limit));
            std::istringstream limited_in(bytes);
            LO6RS_TEST_THROWS(read_graph(limited_in, *f_ptr, bytes_limit));
            std::stringstream concat;
            write_graph(concat, root, *f_ptr);
            write_graph(concat, root, *f_ptr);
            LO6RS_TEST_CHECK(read_graph(concat, *f_ptr).size() == 2);
            LO6RS_TEST_CHECK(read_graph(concat, *f_ptr).size() == 2);
            CContext limit;
            limit.limits().m_maxCollection = 1;
            std::stringstream out;
            LO6RS_TEST_THROWS(write_graph(out, root, *f_ptr, limit));
            std::stringstream in(bytes);
            LO6RS_TEST_THROWS(read_graph(in, *f_ptr, limit));
            std::stringstream truncated(bytes.substr(0, bytes.size() / 2));
            LO6RS_TEST_THROWS(read_graph(truncated, *f_ptr));
            CContext policy;
            policy.policy().m_allowGraphClass = [](const CClassInfo& cls) {
                return &cls != &CSpecial::GetStaticClassInfo();
            };
            std::stringstream denied(bytes);
            auto constructed = CTestNode::sm_constructions;
            LO6RS_TEST_THROWS(read_graph(denied, *f_ptr, policy));
            LO6RS_TEST_CHECK(CTestNode::sm_constructions == constructed);
            // No factory runs for a known-invalid body-count header either.
            if (f_ptr == &format<CLegacyText>()) {
                auto bad = bytes;
                auto pos = bad.find("\"Objects\" = [2;");
                LO6RS_TEST_CHECK(pos != std::string::npos);
                bad[pos + 13] = '1';
                std::istringstream invalid(bad);
                LO6RS_TEST_THROWS(read_graph(invalid, *f_ptr));
                LO6RS_TEST_CHECK(CTestNode::sm_constructions == constructed);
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
        LO6RS_TEST_CHECK(position != std::string::npos);
        opaque.insert(position + std::string("\"Value\" = 3;").size(),
                      "\n\t\"Future reference\" = \"2\";");
        position = opaque.find("\"Reference\" = \"2\"");
        LO6RS_TEST_CHECK(position != std::string::npos);
        opaque.replace(position, std::string("\"Reference\" = \"2\"").size(),
                       "\"Reference\" = \"\"");
        CContext preserve;
        preserve.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
        std::istringstream unknown(opaque);
        auto original = read_graph(unknown, format<CLegacyText>(), preserve);
        auto& restored = dynamic_cast<CEnvelope&>(original.root());
        LO6RS_TEST_CHECK(!restored.m_pReference &&
                         restored.m_nested.genericProperties().size() == 1 && original.size() == 2);
        std::ostringstream incomplete;
        LO6RS_TEST_THROWS(write_graph(incomplete, restored, format<CLegacyText>(), preserve));
        LO6RS_TEST_CHECK(incomplete.str().empty());
        std::stringstream complete;
        write_graph(complete, original, format<CLegacyText>(), preserve);
        auto reconstructed = read_graph(complete, format<CLegacyText>(), preserve);
        LO6RS_TEST_CHECK(reconstructed.size() == 2 && dynamic_cast<CEnvelope&>(reconstructed.root())
                                                              .m_nested.genericProperties()[0]
                                                              .m_value.render() == "\"2\"");
        std::cout << "graph: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
