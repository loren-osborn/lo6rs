#include <lo6rs/graph.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

struct CPreflightNode : CObject {
    static inline int constructed = 0;
    CPreflightNode() {
        ++constructed;
    }
    LO6RS_DECLARE_CLASS(CPreflightNode, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CPreflightNode, "PreflightNode", "Preflight Node")
LO6RS_END_CLASS()

// A nested inline definition repeats its label in the staged body and header.
// A valid graph at the exact physical byte limit must still round-trip.
struct CLongNamedNode : CObject {
    std::shared_ptr<CLongNamedNode> child;
    LO6RS_DECLARE_CLASS(CLongNamedNode, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CLongNamedNode, "LongNamedNode", "Very long class name used to expose duplicate staging charge")
LO6RS_PROPERTY(child, "Child", shared_object_type<CLongNamedNode>());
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
static Input input = Input::VALID;
const CInlineGraphFraming& CInlinePreflight::inlineGraphCodec() {
    static const CInlineGraphFraming codec{
        CText::inlineGraphCodec().m_pWriteReference, CText::inlineGraphCodec().m_pReadReference,
        CText::inlineGraphCodec().m_pDefinitionSeparator,
        [](std::istream& in, const CContext&) -> memory::Vector<CInlineGraphRecord> {
            if (in.get() != 'x')
                throw CError("missing synthetic document");
            if (input == Input::FAILED_STREAM)
                in.setstate(std::ios::failbit);
            memory::Vector<CInlineGraphRecord> records{{{"Preflight Node", "1"}, "{}"}};
            if (input == Input::DUPLICATE_IDENTITY)
                records.push_back(records.front());
            if (input == Input::UNKNOWN_NAME_LIMIT)
                records.front().m_reference.m_name = "Never Registered";
            if (input == Input::EMPTY_NAME)
                records.front().m_reference.m_name.clear();
            if (input == Input::INVALID_IDENTITY)
                records.front().m_reference.m_identity = "01";
            if (input == Input::BODY_LIMIT)
                records.front().m_body = std::string(17, ' ') + "{}";
            return records;
        }};
    return codec;
}

static void run(Input mode) {
    input = mode;
    CContext c;
    if (mode == Input::VALID)
        c.m_maxGraphBytes = 17;
    if (mode == Input::NAME_LIMIT || mode == Input::UNKNOWN_NAME_LIMIT)
        c.m_maxString = 2;
    if (mode == Input::NODE_LIMIT)
        c.m_maxCollection = 0;
    if (mode == Input::STAGING_LIMIT)
        c.m_maxGraphBytes = 14; // one physical byte, but 15 decoded header bytes
    if (mode == Input::BODY_LIMIT)
        c.m_maxGraphBytes = 17;
    int authorized = 0, loaded = 0;
    c.m_allowGraphClass = [&](const CClassInfo&) {
        ++authorized;
        return true;
    };
    c.m_loadGraphClass = [&](std::string_view, const CFormat&) { ++loaded; };
    CPreflightNode::constructed = 0;
    std::istringstream in("x!");
    bool rejected = false;
    try {
        auto graph = read_graph(in, format<CInlinePreflight>(), c);
        CHECK(graph.size() == 1 && graph.identity(0) == "1");
    } catch (const CError&) {
        rejected = true;
    }
    CHECK(rejected == (mode != Input::VALID));
    CHECK(CPreflightNode::constructed == (mode == Input::VALID ? 1 : 0));
    CHECK(authorized == (mode == Input::VALID ? 1 : 0));
    CHECK(loaded == 0);
    CHECK(in.rdbuf()->sgetc() == '!');
}
int main(int argc, char** argv) try {
    (void)CPreflightNode::staticClassInfo();
    for (int i = 0; i <= static_cast<int>(Input::NODE_LIMIT); ++i)
        if (argc == 1 || std::stoi(argv[1]) == i)
            run(static_cast<Input>(i));
    if (argc == 1) {
        CPreflightNode node;
        std::ostringstream out;
        write_graph(out, node, format<CText>());
        CContext c;
        c.m_maxString = std::string_view("Preflight Node").size();
        c.m_maxGraphBytes = out.str().size();
        std::istringstream in(out.str());
        auto graph = read_graph(in, format<CText>(), c);
        CHECK(graph.size() == 1 && graph.identity(0) == "1");
        CLongNamedNode root;
        root.child = std::make_shared<CLongNamedNode>();
        std::ostringstream nested;
        write_graph(nested, root, format<CText>());
        c.m_maxString =
            std::string_view("Very long class name used to expose duplicate staging charge").size();
        c.m_maxGraphBytes = nested.str().size();
        std::istringstream replay(nested.str());
        auto nested_graph = read_graph(replay, format<CText>(), c);
        CHECK(nested_graph.size() == 2);
        CHECK(dynamic_cast<const CLongNamedNode&>(nested_graph.root()).child.get() ==
              &nested_graph.at(1));
    }
    std::cout << "graph envelope preflight PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
