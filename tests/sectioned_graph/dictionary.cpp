#include "fixture.hpp"

struct CAssetTag {
    using Dependencies = resources::CDependencies<>;
};
using AssetCatalog = resources::DynamicResourceList<int, CAssetTag>;
static AssetCatalog* g_pActiveCatalog = nullptr;
// A reflected class has external linkage; its resource-index template
// argument must have matching linkage when this file is included by unity.
namespace sectioned_graph_dictionary {
AssetCatalog& assets() {
    return *g_pActiveCatalog;
}
} // namespace sectioned_graph_dictionary
using AssetRef = resources::CResourceIndex<sectioned_graph_dictionary::assets, true>;
struct CResourceNode : CObject {
    AssetRef m_resource;
    std::shared_ptr<CResourceNode> m_pNext;
    void set(int i) {
        LO6RS_SET_RESOURCE(m_resource, i);
    }
    LO6RS_DECLARE_CLASS(CResourceNode, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CResourceNode, CUnknownResourceNode, "UnknownResourceNode",
                                  "Unknown Resource Node")
LO6RS_BEGIN_CLASS_NAMED(CResourceNode, "ResourceNode", "Resource Node")
LO6RS_RESOURCE_PROPERTY_NAMED(m_resource, "resource", "Resource");
LO6RS_PROPERTY_NAMED(m_pNext, "next", "Next", shared_object_type<CResourceNode>());
LO6RS_END_CLASS()
// The fixture owns one table per operation. Start with a known dictionary
// independent of catalog order; the envelope writes it before its records.
struct CDictionaryState {
    std::vector<std::string> m_names;
};
static CDictionaryState& dictionary(const CContext& c) {
    auto state_ptr = lo6rs::memory::any_cast<std::shared_ptr<CDictionaryState>>(&c.formatState());
    if (!state_ptr || !*state_ptr)
        throw CLegacyException("missing document dictionary");
    return **state_ptr;
}
void CDictionaryGraph::resourceNameWrite(std::ostream& s, const CListBase& list,
                                         std::string_view name, const CContext& c) {
    LO6RS_TEST_CHECK(&list == g_pActiveCatalog);
    if (name.empty()) {
        detail::put(s, 0);
        return;
    }
    auto it = std::find(dictionary(c).m_names.begin(), dictionary(c).m_names.end(), name);
    if (it == dictionary(c).m_names.end())
        throw CLegacyException("name missing from dictionary");
    detail::put(s, static_cast<char>(it - dictionary(c).m_names.begin() + 1));
}
std::string CDictionaryGraph::resourceNameRead(std::istream& s, const CListBase& list,
                                               const CContext& c) {
    LO6RS_TEST_CHECK(&list == g_pActiveCatalog);
    auto slot = static_cast<unsigned char>(detail::get(s));
    if (slot > dictionary(c).m_names.size())
        throw CLegacyException("unknown resource slot");
    return slot ? dictionary(c).m_names[slot - 1] : std::string{};
}
void CDictionaryGraph::graphEnvelopeWrite(std::ostream& s,
                                          std::span<const CInlineGraphRecord> records,
                                          const CContext& c) {
    detail::put(s, 'D');
    detail::put(s, static_cast<char>(dictionary(c).m_names.size()));
    for (auto& name : dictionary(c).m_names) {
        detail::put(s, static_cast<char>(name.size()));
        detail::literal(s, name);
    }
    detail::put(s, static_cast<char>(records.size()));
    for (auto& record : records) {
        if (record.m_reference.m_name != "ResourceNode")
            throw CLegacyException("invalid class");
        detail::put(s, static_cast<char>(record.m_body.size()));
        detail::literal(s, record.m_body);
    }
    (void)c;
}
memory::Vector<CInlineGraphRecord> CDictionaryGraph::graphEnvelopeRead(std::istream& s,
                                                                       const CContext& c) {
    if (detail::get(s) != 'D')
        throw CLegacyException("invalid dictionary header");
    const auto count = static_cast<unsigned char>(detail::get(s));
    if (count > c.limits().m_maxCollection)
        throw CLegacyException("dictionary count limit");
    dictionary(c).m_names.clear();
    for (unsigned i = 0; i < count; ++i) {
        auto len = static_cast<unsigned char>(detail::get(s));
        if (!len || len > c.limits().m_maxString)
            throw CLegacyException("invalid dictionary name length");
        std::string name(len, '\0');
        if (!s.read(name.data(), len))
            throw CLegacyException("truncated dictionary");
        if (std::find(dictionary(c).m_names.begin(), dictionary(c).m_names.end(), name) !=
            dictionary(c).m_names.end())
            throw CLegacyException("duplicate dictionary name");
        dictionary(c).m_names.push_back(std::move(name));
    }
    const auto n = static_cast<unsigned char>(detail::get(s));
    if (!n || n > c.limits().m_maxCollection)
        throw CLegacyException("record count limit");
    memory::Vector<CInlineGraphRecord> records;
    for (unsigned i = 0; i < n; ++i) {
        const auto len = static_cast<unsigned char>(detail::get(s));
        std::string body(len, '\0');
        if (!s.read(body.data(), len))
            throw CLegacyException("truncated body");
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
    auto state_ptr = std::make_shared<CDictionaryState>(CDictionaryState{{"B", "A"}});
    CContext c;
    c.formatState() = state_ptr;
    {
        AssetCatalog catalog({"asset", "Asset"});
        g_pActiveCatalog = &catalog;
        auto a = catalog.append({"a", "A"}, load), b = catalog.append({"b", "B"}, load);
        auto first_ptr = std::make_shared<CResourceNode>(),
             second_ptr = std::make_shared<CResourceNode>();
        first_ptr->set(a);
        second_ptr->set(b);
        first_ptr->m_pNext = second_ptr;
        second_ptr->m_pNext = first_ptr;
        std::ostringstream out;
        write_graph(out, *first_ptr, f, c);
        LO6RS_TEST_CHECK(out.str() == expected);
        LO6RS_TEST_CHECK(catalog.count(a) == 1 && catalog.count(b) == 1 && loads == 0);
        second_ptr->m_pNext.reset();
    }
    {
        AssetCatalog catalog({"asset", "Asset"});
        g_pActiveCatalog = &catalog;
        auto b = catalog.append({"b", "B"}, load), a = catalog.append({"a", "A"}, load);
        state_ptr->m_names.clear();
        {
            std::istringstream in(expected + "tail");
            auto graph = read_graph(in, f, c);
            auto& first = dynamic_cast<CResourceNode&>(graph.root());
            LO6RS_TEST_CHECK(first.m_resource.index() == a &&
                             first.m_pNext->m_resource.index() == b);
            LO6RS_TEST_CHECK(first.m_pNext->m_pNext.get() == &first && in.get() == 't');
            LO6RS_TEST_CHECK(catalog.count(a) == 1 && catalog.count(b) == 1 && loads == 0);
            std::ostringstream out;
            write_graph(out, graph, f, c);
            LO6RS_TEST_CHECK(out.str() == expected);
            first.m_pNext->m_pNext.reset();
        }
        LO6RS_TEST_CHECK(catalog.count(a) == 0 && catalog.count(b) == 0);
        for (auto [pos, ch] : {std::pair{5, 'B'}, std::pair{8, char(3)}, std::pair{15, char(3)},
                               std::pair{5, 'x'}}) {
            auto bad = expected;
            bad[pos] = ch;
            std::istringstream in(bad);
            bool failed_bool = false;
            try {
                (void)read_graph(in, f, c);
            } catch (const std::exception&) {
                failed_bool = true;
            }
            LO6RS_TEST_CHECK(failed_bool && catalog.count(a) == 0 && catalog.count(b) == 0 &&
                             loads == 0);
        }
        for (std::size_t len = 0; len < expected.size(); ++len) {
            std::istringstream in(expected.substr(0, len));
            LO6RS_TEST_THROWS(read_graph(in, f, c));
            LO6RS_TEST_CHECK(catalog.count(a) == 0 && catalog.count(b) == 0);
        }
    }
    g_pActiveCatalog = nullptr;
}
