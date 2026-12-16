#include <lo6rs/graph.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

struct CPreflightNode : CObject {
    static inline int sm_constructed = 0;
    CPreflightNode() {
        ++sm_constructed;
    }
    LO6RS_DECLARE_CLASS(CPreflightNode, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CPreflightNode, "PreflightNode", "Preflight Node")
LO6RS_END_CLASS()

// A nested inline definition repeats its label in the staged body and header.
// A valid graph at the exact physical byte limit must still round-trip.
struct CLongNamedNode : CObject {
    std::shared_ptr<CLongNamedNode> m_pChild;
    LO6RS_DECLARE_CLASS(CLongNamedNode, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CLongNamedNode, "LongNamedNode",
                        "Very long class name used to expose duplicate staging charge")
LO6RS_PROPERTY_NAMED(m_pChild, "child", "Child", shared_object_type<CLongNamedNode>());
LO6RS_END_CLASS()

enum class Input {
    VALID,
    NAME_LIMIT,
    STAGING_LIMIT,
    FAILED_STREAM,
    DUPLICATE_IDENTITY,
    UNKNOWN_NAME_LIMIT,
    EMPTY_NAME,
    INVALID_IDENTITY,
    BODY_LIMIT,
    NODE_LIMIT
};
static Input g_input = Input::VALID;
const CInlineGraphFraming& CInlinePreflight::inlineGraphCodec() {
    static const CInlineGraphFraming codec{
        CText::inlineGraphCodec().m_pWriteReference, CText::inlineGraphCodec().m_pReadReference,
        CText::inlineGraphCodec().m_pDefinitionSeparator,
        [](std::istream& in, const CContext&) -> memory::Vector<CInlineGraphRecord> {
            if (in.get() != 'x')
                throw CLegacyException("missing synthetic document");
            if (g_input == Input::FAILED_STREAM)
                in.setstate(std::ios::failbit);
            memory::Vector<CInlineGraphRecord> records{{{"Preflight Node", "1"}, "{}"}};
            if (g_input == Input::DUPLICATE_IDENTITY)
                records.push_back(records.front());
            if (g_input == Input::UNKNOWN_NAME_LIMIT)
                records.front().m_reference.m_name = "Never Registered";
            if (g_input == Input::EMPTY_NAME)
                records.front().m_reference.m_name.clear();
            if (g_input == Input::INVALID_IDENTITY)
                records.front().m_reference.m_identity = "01";
            if (g_input == Input::BODY_LIMIT)
                records.front().m_body = std::string(17, ' ') + "{}";
            return records;
        }};
    return codec;
}

static void run(Input mode) {
    g_input = mode;
    CContext c;
    if (mode == Input::VALID)
        c.limits().m_maxGraphBytes = 17;
    if (mode == Input::NAME_LIMIT || mode == Input::UNKNOWN_NAME_LIMIT)
        c.limits().m_maxString = 2;
    if (mode == Input::NODE_LIMIT)
        c.limits().m_maxCollection = 0;
    if (mode == Input::STAGING_LIMIT)
        c.limits().m_maxGraphBytes = 14; // one physical byte, but 15 decoded header bytes
    if (mode == Input::BODY_LIMIT)
        c.limits().m_maxGraphBytes = 17;
    int authorized = 0, loaded = 0;
    c.policy().m_allowGraphClass = [&](const CClassInfo&) {
        ++authorized;
        return true;
    };
    c.policy().m_loadGraphClass = [&](std::string_view, const CFormat&) { ++loaded; };
    CPreflightNode::sm_constructed = 0;
    std::istringstream in("x!");
    bool rejected_bool = false;
    try {
        auto graph = read_graph(in, format<CInlinePreflight>(), c);
        LO6RS_TEST_CHECK(graph.size() == 1 && graph.identity(0) == "1");
    } catch (const CLegacyException& error) {
        rejected_bool = true;
        // Even legacy physical callbacks return their successfully staged
        // records to the same native graph population preflight.
        LO6RS_TEST_CHECK(error.context() &&
                         error.context()->m_operation == "prepare graph population");
    }
    LO6RS_TEST_CHECK(rejected_bool == (mode != Input::VALID));
    LO6RS_TEST_CHECK(CPreflightNode::sm_constructed == (mode == Input::VALID ? 1 : 0));
    LO6RS_TEST_CHECK(authorized == (mode == Input::VALID ? 1 : 0));
    LO6RS_TEST_CHECK(loaded == 0);
    LO6RS_TEST_CHECK(in.rdbuf()->sgetc() == '!');
}
int main(int argc, char** argv_ptr) try {
    (void)CPreflightNode::GetStaticClassInfo();
    for (int i = 0; i <= static_cast<int>(Input::NODE_LIMIT); ++i)
        if (argc == 1 || std::stoi(argv_ptr[1]) == i)
            run(static_cast<Input>(i));
    if (argc == 1) {
        // A real inline grammar failure retains the envelope and outer
        // population frames, before loader, authorization or construction.
        std::istringstream invalid("\"Preflight Node\" 0x00000001 {");
        CContext rejected;
        rejected.policy().m_loadGraphClass = [](std::string_view, const CFormat&) { std::abort(); };
        rejected.policy().m_allowGraphClass = [](const CClassInfo&) -> bool { std::abort(); };
        bool caught = false;
        const auto before = CPreflightNode::sm_constructed;
        try {
            (void)read_graph(invalid, format<CText>(), rejected);
        } catch (const CLegacyException& error) {
            caught = true;
            LO6RS_TEST_CHECK(
                error.context() && error.context()->m_operation == "prepare graph population" &&
                error.context()->m_pInner &&
                error.context()->m_pInner->m_operation == "read inline graph envelope");
        }
        LO6RS_TEST_CHECK(caught && CPreflightNode::sm_constructed == before);
        CPreflightNode node;
        std::ostringstream out;
        write_graph(out, node, format<CText>());
        CContext c;
        c.limits().m_maxString = std::string_view("Preflight Node").size();
        c.limits().m_maxGraphBytes = out.str().size();
        std::istringstream in(out.str());
        auto graph = read_graph(in, format<CText>(), c);
        LO6RS_TEST_CHECK(graph.size() == 1 && graph.identity(0) == "1");
        CLongNamedNode root;
        root.m_pChild = std::make_shared<CLongNamedNode>();
        std::ostringstream nested;
        write_graph(nested, root, format<CText>());
        c.limits().m_maxString =
            std::string_view("Very long class name used to expose duplicate staging charge").size();
        c.limits().m_maxGraphBytes = nested.str().size();
        std::istringstream replay(nested.str());
        auto nested_graph = read_graph(replay, format<CText>(), c);
        LO6RS_TEST_CHECK(nested_graph.size() == 2);
        LO6RS_TEST_CHECK(dynamic_cast<const CLongNamedNode&>(nested_graph.root()).m_pChild.get() ==
                         &nested_graph.at(1));
    }
    std::cout << "graph envelope preflight PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
