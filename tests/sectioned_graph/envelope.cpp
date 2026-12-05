#include "fixture.hpp"

LO6RS_BEGIN_CLASS_NAMED(CSectionNode, "SectionNode", "Section Node")
LO6RS_PROPERTY(value, "Value", integer_type<std::uint8_t>());
LO6RS_PROPERTY(next, "Next", shared_object_type<CSectionNode>());
LO6RS_PROPERTY(alias, "Alias", object_pointer_type<CSectionNode>());
LO6RS_END_CLASS()
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CSectionNode, CUnknownSectionNode, "UnknownSectionNode", "Unknown Section Node")
static bool duplicate_ids = false;
std::string CSectionedGraph::graphAllocateIdentity(const CObject&, std::size_t index,
                                                    const CContext&) {
    if (index >= 254)
        throw CError("slot limit");
    return "record/" + std::to_string(duplicate_ids ? 1 : index + 1);
}
void CSectionedGraph::graphReferenceWrite(std::ostream& s, std::string_view identity,
                                           const CContext&) {
    if (identity.empty()) {
        detail::put(s, 0);
        return;
    }
    if (!identity.starts_with("record/"))
        throw CError("invalid record identity");
    unsigned n{};
    auto suffix = identity.substr(7);
    auto parsed = std::from_chars(suffix.data(), suffix.data() + suffix.size(), n);
    if (parsed.ec != std::errc{} || parsed.ptr != suffix.data() + suffix.size() || !n || n > 254)
        throw CError("invalid record slot");
    detail::put(s, static_cast<char>(n));
}
std::string CSectionedGraph::graphReferenceRead(std::istream& s, const CContext&) {
    unsigned n = static_cast<unsigned char>(detail::get(s));
    return n ? "record/" + std::to_string(n) : std::string{};
}
void CSectionedGraph::graphEnvelopeWrite(std::ostream& s,
                                          std::span<const CInlineGraphRecord> records,
                                          const CContext& c) {
    if (records.empty() || records.size() > 254)
        throw CError("invalid record count");
    detail::put(s, 'S');
    detail::put(s, static_cast<char>(records.size()));
    for (auto i = records.rbegin(); i != records.rend(); ++i) {
        if (i->m_body.size() > 254)
            throw CError("body limit");
        detail::put(s, static_cast<char>(i->m_body.size()));
        detail::literal(s, i->m_body);
    }
    for (auto i = records.rbegin(); i != records.rend(); ++i) {
        if (i->m_reference.m_name != "SectionNode")
            throw CError("unknown class tag");
        detail::put(s, static_cast<char>(0xa7));
        graphReferenceWrite(s, i->m_reference.m_identity, c);
    }
    detail::put(s, 'E');
}
memory::Vector<CInlineGraphRecord> CSectionedGraph::graphEnvelopeRead(std::istream& s,
                                                                      const CContext& c) {
    if (detail::get(s) != 'S')
        throw CError("missing envelope");
    auto n = static_cast<unsigned char>(detail::get(s));
    if (!n || n > c.m_maxCollection)
        throw CError("record count limit");
    memory::Vector<CInlineGraphRecord> result(n);
    for (auto i = result.rbegin(); i != result.rend(); ++i) {
        auto len = static_cast<unsigned char>(detail::get(s));
        if (len > c.m_maxGraphBytes)
            throw CError("body limit");
        i->m_body.resize(len);
        if (!s.read(i->m_body.data(), len))
            throw CError("truncated body");
    }
    for (auto i = result.rbegin(); i != result.rend(); ++i) {
        if (static_cast<unsigned char>(detail::get(s)) != 0xa7)
            throw CError("invalid class tag");
        i->m_reference = {"SectionNode", graphReferenceRead(s, c)};
    }
    if (detail::get(s) != 'E')
        throw CError("missing envelope end");
    return result;
}

void sectioned_test() {
    const auto& f = format<CSectionedGraph>();
    CHECK(f.m_pGraphEnvelopeWrite && f.m_pGraphEnvelopeRead);
    const auto plan = lo6rs::serialization::detail::graph_plan(f, {});
    CHECK(plan.m_envelope == lo6rs::serialization::detail::GraphEnvelope::FORMAT_RECORDS &&
          plan.stagedBodies());
    CHECK(plan.m_identity == ObjectIdentityEncoding::FORMAT_DEFINED &&
          plan.budgetsExplicitTableIds());
    std::string expected;
    for (int ch :
         {0x53, 0x02, 0x03, 0x16, 0x01, 0x01, 0x03, 0x0b, 0x02, 0x02, 0xa7, 0x02, 0xa7, 0x01, 0x45})
        expected.push_back(static_cast<char>(ch));
    {
        auto a = std::make_shared<CSectionNode>();
        auto b = std::make_shared<CSectionNode>();
        a->value = 11;
        b->value = 22;
        a->next = b;
        a->alias = b.get();
        b->next = a;
        b->alias = a.get();
        std::ostringstream out;
        write_graph(out, *a, f);
        CHECK(out.str() == expected);
        duplicate_ids = true;
        std::ostringstream invalid;
        THROWS(write_graph(invalid, *a, f));
        duplicate_ids = false;
        a->next.reset();
        b->next.reset();
    }
    CHECK(CSectionNode::live == 0);
    {
        std::istringstream in(expected + "tail");
        auto graph = read_graph(in, f);
        CHECK(graph.identityEncoding() == ObjectIdentityEncoding::FORMAT_DEFINED);
        CHECK(graph.identityFormat() == f.m_id);
        std::ostringstream wrong_format;
        THROWS(write_graph(wrong_format, graph, format<CBinary>()));
        CHECK(graph.identity(0) == "record/1" && graph.identity(1) == "record/2");
        auto& a = dynamic_cast<CSectionNode&>(graph.root());
        CHECK(a.value == 11 && a.next->value == 22 && a.alias == a.next.get());
        CHECK(a.next->next.get() == &a && a.next->alias == &a);
        std::ostringstream roundtrip;
        write_graph(roundtrip, graph, f);
        CHECK(roundtrip.str() == expected);
        CHECK(in.get() == 't');
        a.next->next.reset();
    }
    CHECK(CSectionNode::live == 0);
    for (std::size_t len = 0; len < expected.size(); ++len) {
        std::istringstream truncated(expected.substr(0, len));
        THROWS(read_graph(truncated, f));
        CHECK(CSectionNode::live == 0);
    }
    for (auto [position, byte] :
         {std::pair{13, 2}, std::pair{11, 0}, std::pair{5, 9}, std::pair{10, 0}}) {
        auto bad = expected;
        bad[position] = static_cast<char>(byte);
        std::istringstream in(bad);
        THROWS(read_graph(in, f));
        CHECK(CSectionNode::live == 0);
    }
    for (auto limit : {std::size_t(0), std::size_t(1)}) {
        CContext limited;
        limited.m_maxCollection = limit;
        std::istringstream in(expected);
        THROWS(read_graph(in, f, limited));
        CHECK(CSectionNode::live == 0);
    }
    CContext limited;
    limited.m_maxGraphBytes = expected.size() - 1;
    std::istringstream oversized(expected);
    THROWS(read_graph(oversized, f, limited));
    CHECK(CSectionNode::live == 0);
    CContext denied;
    denied.m_allowGraphClass = [](const CClassInfo&) { return false; };
    std::istringstream unauthorized(expected);
    THROWS(read_graph(unauthorized, f, denied));
    CHECK(CSectionNode::live == 0);
}
