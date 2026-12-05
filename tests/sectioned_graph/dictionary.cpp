#include "fixture.hpp"

struct CAssetTag {
    using dependencies = resources::CDependencies<>;
};
using AssetCatalog = resources::DynamicResourceList<int, CAssetTag>;
static AssetCatalog* active_catalog = nullptr;
static AssetCatalog& assets() {
    return *active_catalog;
}
using AssetRef = resources::CResourceIndex<assets, true>;
struct CResourceNode : CObject {
    AssetRef resource;
    std::shared_ptr<CResourceNode> next;
    void set(int i) {
        LO6RS_SET_RESOURCE(resource, i);
    }
    LO6RS_DECLARE_CLASS(CResourceNode, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CResourceNode, CUnknownResourceNode, "UnknownResourceNode", "Unknown Resource Node")
LO6RS_BEGIN_CLASS_NAMED(CResourceNode, "ResourceNode", "Resource Node")
LO6RS_RESOURCE_PROPERTY(resource, "Resource");
LO6RS_PROPERTY(next, "Next", shared_object_type<CResourceNode>());
LO6RS_END_CLASS()
// The fixture owns one table per operation. Start with a known dictionary
// independent of catalog order; the envelope writes it before its records.
struct CDictionaryState {
    std::vector<std::string> names;
};
static CDictionaryState& dictionary(const CContext& c) {
    auto state = lo6rs::memory::any_cast<std::shared_ptr<CDictionaryState>>(&c.m_formatState);
    if (!state || !*state)
        throw CError("missing document dictionary");
    return **state;
}
void CDictionaryGraph::resourceNameWrite(std::ostream& s, const CListBase& list,
                                          std::string_view name, const CContext& c) {
    CHECK(&list == active_catalog);
    if (name.empty()) {
        detail::put(s, 0);
        return;
    }
    auto it = std::find(dictionary(c).names.begin(), dictionary(c).names.end(), name);
    if (it == dictionary(c).names.end())
        throw CError("name missing from dictionary");
    detail::put(s, static_cast<char>(it - dictionary(c).names.begin() + 1));
}
std::string CDictionaryGraph::resourceNameRead(std::istream& s, const CListBase& list,
                                                const CContext& c) {
    CHECK(&list == active_catalog);
    auto slot = static_cast<unsigned char>(detail::get(s));
    if (slot > dictionary(c).names.size())
        throw CError("unknown resource slot");
    return slot ? dictionary(c).names[slot - 1] : std::string{};
}
void CDictionaryGraph::graphEnvelopeWrite(std::ostream& s,
                                           std::span<const CInlineGraphRecord> records,
                                           const CContext& c) {
    detail::put(s, 'D');
    detail::put(s, static_cast<char>(dictionary(c).names.size()));
    for (auto& name : dictionary(c).names) {
        detail::put(s, static_cast<char>(name.size()));
        detail::literal(s, name);
    }
    detail::put(s, static_cast<char>(records.size()));
    for (auto& record : records) {
        if (record.m_reference.m_name != "ResourceNode")
            throw CError("invalid class");
        detail::put(s, static_cast<char>(record.m_body.size()));
        detail::literal(s, record.m_body);
    }
    (void)c;
}
memory::Vector<CInlineGraphRecord> CDictionaryGraph::graphEnvelopeRead(std::istream& s,
                                                                       const CContext& c) {
    if (detail::get(s) != 'D')
        throw CError("invalid dictionary header");
    const auto count = static_cast<unsigned char>(detail::get(s));
    if (count > c.m_maxCollection)
        throw CError("dictionary count limit");
    dictionary(c).names.clear();
    for (unsigned i = 0; i < count; ++i) {
        auto len = static_cast<unsigned char>(detail::get(s));
        if (!len || len > c.m_maxString)
            throw CError("invalid dictionary name length");
        std::string name(len, '\0');
        if (!s.read(name.data(), len))
            throw CError("truncated dictionary");
        if (std::find(dictionary(c).names.begin(), dictionary(c).names.end(), name) !=
            dictionary(c).names.end())
            throw CError("duplicate dictionary name");
        dictionary(c).names.push_back(std::move(name));
    }
    const auto n = static_cast<unsigned char>(detail::get(s));
    if (!n || n > c.m_maxCollection)
        throw CError("record count limit");
    memory::Vector<CInlineGraphRecord> records;
    for (unsigned i = 0; i < n; ++i) {
        const auto len = static_cast<unsigned char>(detail::get(s));
        std::string body(len, '\0');
        if (!s.read(body.data(), len))
            throw CError("truncated body");
        records.push_back({{"ResourceNode", std::to_string(i + 1)}, std::move(body)});
    }
    return records;
}
void dictionary_test() {
    const auto& f = format<CDictionaryGraph>();
    // Binary graph reference is a length-prefixed string (32-bit length).
    const char raw[] = {'D', 2, 1, 'B', 1, 'A', 2, 6, 2, 1, 0, 0, 0, '2', 6, 1, 1, 0, 0, 0, '1'};
    const std::string expected(raw, sizeof raw);
    int loads = 0;
    auto load = [&] {
        ++loads;
        return std::make_unique<int>(1);
    };
    auto state = std::make_shared<CDictionaryState>(CDictionaryState{{"B", "A"}});
    CContext c;
    c.m_formatState = state;
    {
        AssetCatalog catalog({"asset", "Asset"});
        active_catalog = &catalog;
        auto a = catalog.append({"a", "A"}, load), b = catalog.append({"b", "B"}, load);
        auto first = std::make_shared<CResourceNode>(), second = std::make_shared<CResourceNode>();
        first->set(a);
        second->set(b);
        first->next = second;
        second->next = first;
        std::ostringstream out;
        write_graph(out, *first, f, c);
        CHECK(out.str() == expected);
        CHECK(catalog.count(a) == 1 && catalog.count(b) == 1 && loads == 0);
        second->next.reset();
    }
    {
        AssetCatalog catalog({"asset", "Asset"});
        active_catalog = &catalog;
        auto b = catalog.append({"b", "B"}, load), a = catalog.append({"a", "A"}, load);
        state->names.clear();
        {
            std::istringstream in(expected + "tail");
            auto graph = read_graph(in, f, c);
            auto& first = dynamic_cast<CResourceNode&>(graph.root());
            CHECK(first.resource.index() == a && first.next->resource.index() == b);
            CHECK(first.next->next.get() == &first && in.get() == 't');
            CHECK(catalog.count(a) == 1 && catalog.count(b) == 1 && loads == 0);
            std::ostringstream out;
            write_graph(out, graph, f, c);
            CHECK(out.str() == expected);
            first.next->next.reset();
        }
        CHECK(catalog.count(a) == 0 && catalog.count(b) == 0);
        for (auto [pos, ch] : {std::pair{5, 'B'}, std::pair{8, char(3)}, std::pair{15, char(3)},
                               std::pair{5, 'x'}}) {
            auto bad = expected;
            bad[pos] = ch;
            std::istringstream in(bad);
            bool failed = false;
            try {
                (void)read_graph(in, f, c);
            } catch (const std::exception&) {
                failed = true;
            }
            CHECK(failed && catalog.count(a) == 0 && catalog.count(b) == 0 && loads == 0);
        }
        for (std::size_t len = 0; len < expected.size(); ++len) {
            std::istringstream in(expected.substr(0, len));
            THROWS(read_graph(in, f, c));
            CHECK(catalog.count(a) == 0 && catalog.count(b) == 0);
        }
    }
    active_catalog = nullptr;
}
