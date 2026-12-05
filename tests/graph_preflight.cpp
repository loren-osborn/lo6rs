#include <lo6rs/graph.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

struct PreflightNode : CObject {
    static inline int constructed = 0;
    PreflightNode() {
        ++constructed;
    }
    LO6RS_DECLARE_CLASS(PreflightNode, CObject);
};
LO6RS_BEGIN_CLASS(PreflightNode, "Preflight Node")
LO6RS_END_CLASS()

// A nested inline definition repeats its label in the staged body and header.
// A valid graph at the exact physical byte limit must still round-trip.
struct LongNamedNode : CObject {
    std::shared_ptr<LongNamedNode> child;
    LO6RS_DECLARE_CLASS(LongNamedNode, CObject);
};
LO6RS_BEGIN_CLASS(LongNamedNode, "Very long class name used to expose duplicate staging charge")
LO6RS_PROPERTY(child, "Child", shared_object_type<LongNamedNode>());
LO6RS_END_CLASS()

enum class Input {
    valid,
    name_limit,
    staging_limit,
    failed_stream,
    duplicate_identity,
    unknown_name_limit,
    empty_name,
    invalid_identity,
    body_limit,
    node_limit
};
static Input input = Input::valid;
const CInlineGraphFraming& InlinePreflight::inlineGraphCodec() {
    static const CInlineGraphFraming codec{
        CText::inlineGraphCodec().m_pWriteReference, CText::inlineGraphCodec().m_pReadReference,
        CText::inlineGraphCodec().m_pDefinitionSeparator,
        [](std::istream& in, const CContext&) -> memory::Vector<CInlineGraphRecord> {
            if (in.get() != 'x')
                throw CError("missing synthetic document");
            if (input == Input::failed_stream)
                in.setstate(std::ios::failbit);
            memory::Vector<CInlineGraphRecord> records{{{"Preflight Node", "1"}, "{}"}};
            if (input == Input::duplicate_identity)
                records.push_back(records.front());
            if (input == Input::unknown_name_limit)
                records.front().m_reference.m_name = "Never Registered";
            if (input == Input::empty_name)
                records.front().m_reference.m_name.clear();
            if (input == Input::invalid_identity)
                records.front().m_reference.m_identity = "01";
            if (input == Input::body_limit)
                records.front().m_body = std::string(17, ' ') + "{}";
            return records;
        }};
    return codec;
}

static void run(Input mode) {
    input = mode;
    CContext c;
    if (mode == Input::valid)
        c.m_maxGraphBytes = 17;
    if (mode == Input::name_limit || mode == Input::unknown_name_limit)
        c.m_maxString = 2;
    if (mode == Input::node_limit)
        c.m_maxCollection = 0;
    if (mode == Input::staging_limit)
        c.m_maxGraphBytes = 14; // one physical byte, but 15 decoded header bytes
    if (mode == Input::body_limit)
        c.m_maxGraphBytes = 17;
    int authorized = 0, loaded = 0;
    c.m_allowGraphClass = [&](const CClassInfo&) {
        ++authorized;
        return true;
    };
    c.m_loadGraphClass = [&](std::string_view, const CFormat&) { ++loaded; };
    PreflightNode::constructed = 0;
    std::istringstream in("x!");
    bool rejected = false;
    try {
        auto graph = read_graph(in, format<InlinePreflight>(), c);
        CHECK(graph.size() == 1 && graph.identity(0) == "1");
    } catch (const CError&) {
        rejected = true;
    }
    CHECK(rejected == (mode != Input::valid));
    CHECK(PreflightNode::constructed == (mode == Input::valid ? 1 : 0));
    CHECK(authorized == (mode == Input::valid ? 1 : 0));
    CHECK(loaded == 0);
    CHECK(in.rdbuf()->sgetc() == '!');
}
int main(int argc, char** argv) try {
    (void)PreflightNode::staticClassInfo();
    for (int i = 0; i <= static_cast<int>(Input::node_limit); ++i)
        if (argc == 1 || std::stoi(argv[1]) == i)
            run(static_cast<Input>(i));
    if (argc == 1) {
        PreflightNode node;
        std::ostringstream out;
        write_graph(out, node, format<CText>());
        CContext c;
        c.m_maxString = std::string_view("Preflight Node").size();
        c.m_maxGraphBytes = out.str().size();
        std::istringstream in(out.str());
        auto graph = read_graph(in, format<CText>(), c);
        CHECK(graph.size() == 1 && graph.identity(0) == "1");
        LongNamedNode root;
        root.child = std::make_shared<LongNamedNode>();
        std::ostringstream nested;
        write_graph(nested, root, format<CText>());
        c.m_maxString =
            std::string_view("Very long class name used to expose duplicate staging charge").size();
        c.m_maxGraphBytes = nested.str().size();
        std::istringstream replay(nested.str());
        auto nested_graph = read_graph(replay, format<CText>(), c);
        CHECK(nested_graph.size() == 2);
        CHECK(dynamic_cast<const LongNamedNode&>(nested_graph.root()).child.get() ==
              &nested_graph.at(1));
    }
    std::cout << "graph envelope preflight PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
