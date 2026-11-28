#include <lo6rs/lo6rs.hpp>
#include <span>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...) do { if (!(__VA_ARGS__)) throw std::runtime_error(#__VA_ARGS__); } while (false)
#define THROWS(...) do { bool caught = false; try { (void)(__VA_ARGS__); } \
    catch (const Error&) { caught = true; } CHECK(caught); } while (false)
struct SectionNode : CObject {
    static inline int live = 0;
    std::uint8_t value = 0;
    std::shared_ptr<SectionNode> next;
    SectionNode* alias = nullptr;
    SectionNode() { ++live; }
    ~SectionNode() override { --live; }
    LO6RS_DECLARE_CLASS(SectionNode, CObject);
};
LO6RS_BEGIN_CLASS(SectionNode, "Section Node")
LO6RS_PROPERTY(value, "Value", integer_type<std::uint8_t>());
LO6RS_PROPERTY(next, "Next", shared_object_type<SectionNode>());
LO6RS_PROPERTY(alias, "Alias", object_pointer_type<SectionNode>());
LO6RS_END_CLASS()
LO6RS_DEFINE_UNKNOWN_OBJECT(SectionNode, UnknownSectionNode, "Unknown Section Node")
static bool duplicate_ids = false;
std::string SectionedGraph::graph_allocate_identity(const CObject&, std::size_t index, const Context&) {
    if (index >= 254) throw Error("slot limit");
    return "record/" + std::to_string(duplicate_ids ? 1 : index + 1);
}
void SectionedGraph::graph_reference_write(std::ostream& s, std::string_view id, const Context&) {
    if (id.empty()) { detail::put(s, 0); return; }
    if (!id.starts_with("record/")) throw Error("invalid record identity");
    unsigned n{};
    auto suffix = id.substr(7);
    auto parsed = std::from_chars(suffix.data(), suffix.data() + suffix.size(), n);
    if (parsed.ec != std::errc{} || parsed.ptr != suffix.data() + suffix.size() || !n || n > 254)
        throw Error("invalid record slot");
    detail::put(s, static_cast<char>(n));
}
std::string SectionedGraph::graph_reference_read(std::istream& s, const Context&) {
    unsigned n = static_cast<unsigned char>(detail::get(s));
    return n ? "record/" + std::to_string(n) : std::string{};
}
void SectionedGraph::graph_envelope_write(std::ostream& s, std::span<const InlineGraphRecord> records,
                                          const Context& c) {
    if (records.empty() || records.size() > 254) throw Error("invalid record count");
    detail::put(s, 'S'); detail::put(s, static_cast<char>(records.size()));
    for (auto i = records.rbegin(); i != records.rend(); ++i) {
        if (i->body.size() > 254) throw Error("body limit");
        detail::put(s, static_cast<char>(i->body.size()));
        detail::literal(s, i->body);
    }
    for (auto i = records.rbegin(); i != records.rend(); ++i) {
        if (i->reference.name != "SectionNode") throw Error("unknown class tag");
        detail::put(s, static_cast<char>(0xa7));
        graph_reference_write(s, i->reference.identity, c);
    }
    detail::put(s, 'E');
}
memory::Vector<InlineGraphRecord> SectionedGraph::graph_envelope_read(std::istream& s, const Context& c) {
    if (detail::get(s) != 'S') throw Error("missing envelope");
    auto n = static_cast<unsigned char>(detail::get(s));
    if (!n || n > c.max_collection) throw Error("record count limit");
    memory::Vector<InlineGraphRecord> result(n);
    for (auto i = result.rbegin(); i != result.rend(); ++i) {
        auto len = static_cast<unsigned char>(detail::get(s));
        if (len > c.max_graph_bytes) throw Error("body limit");
        i->body.resize(len);
        if (!s.read(i->body.data(), len)) throw Error("truncated body");
    }
    for (auto i = result.rbegin(); i != result.rend(); ++i) {
        if (static_cast<unsigned char>(detail::get(s)) != 0xa7) throw Error("invalid class tag");
        i->reference = {"SectionNode", graph_reference_read(s, c)};
    }
    if (detail::get(s) != 'E') throw Error("missing envelope end");
    return result;
}
int main() try {
    const auto& f = format<SectionedGraph>();
    CHECK(f.graph_envelope_write && f.graph_envelope_read);
    std::string expected;
    for (unsigned char ch : {0x53, 0x02, 0x03, 0x16, 0x01, 0x01,
                            0x03, 0x0b, 0x02, 0x02, 0xa7, 0x02, 0xa7, 0x01, 0x45})
        expected.push_back(static_cast<char>(ch));
    {
        auto a = std::make_shared<SectionNode>();
        auto b = std::make_shared<SectionNode>();
        a->value = 11; b->value = 22;
        a->next = b; a->alias = b.get(); b->next = a; b->alias = a.get();
        std::ostringstream out;
        write_graph(out, *a, f);
        CHECK(out.str() == expected);
        duplicate_ids = true;
        std::ostringstream invalid;
        THROWS(write_graph(invalid, *a, f));
        duplicate_ids = false;
        a->next.reset(); b->next.reset();
    }
    CHECK(SectionNode::live == 0);
    {
        std::istringstream in(expected + "tail");
        auto graph = read_graph(in, f);
        CHECK(graph.identity_encoding() == ObjectIdentityEncoding::format_defined);
        CHECK(graph.identity_format() == f.id);
        std::ostringstream wrong_format;
        THROWS(write_graph(wrong_format, graph, format<Binary>()));
        CHECK(graph.identity(0) == "record/1" && graph.identity(1) == "record/2");
        auto& a = dynamic_cast<SectionNode&>(graph.root());
        CHECK(a.value == 11 && a.next->value == 22 && a.alias == a.next.get());
        CHECK(a.next->next.get() == &a && a.next->alias == &a);
        std::ostringstream roundtrip;
        write_graph(roundtrip, graph, f);
        CHECK(roundtrip.str() == expected);
        CHECK(in.get() == 't');
        a.next->next.reset();
    }
    CHECK(SectionNode::live == 0);
    for (std::size_t len = 0; len < expected.size(); ++len) {
        std::istringstream truncated(expected.substr(0, len));
        THROWS(read_graph(truncated, f));
        CHECK(SectionNode::live == 0);
    }
    for (auto [position, byte] : {std::pair{13, 2}, std::pair{11, 0}, std::pair{5, 9}, std::pair{10, 0}}) {
        auto bad = expected; bad[position] = static_cast<char>(byte);
        std::istringstream in(bad);
        THROWS(read_graph(in, f));
        CHECK(SectionNode::live == 0);
    }
    for (auto limit : {std::size_t(0), std::size_t(1)}) {
        Context limited;
        limited.max_collection = limit;
        std::istringstream in(expected);
        THROWS(read_graph(in, f, limited));
        CHECK(SectionNode::live == 0);
    }
    Context limited;
    limited.max_graph_bytes = expected.size() - 1;
    std::istringstream oversized(expected);
    THROWS(read_graph(oversized, f, limited));
    CHECK(SectionNode::live == 0);
    Context denied;
    denied.allow_graph_class = [](const CClassInfo&) { return false; };
    std::istringstream unauthorized(expected);
    THROWS(read_graph(unauthorized, f, denied));
    CHECK(SectionNode::live == 0);
    std::cout << "sectioned graph: pass\n";
    return 0;
} catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
