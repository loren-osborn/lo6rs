#include <lo6rs/lo6rs.hpp>
#include <span>
#include <iostream>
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
        } catch (const Error&) {                                                                   \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct SectionNode : CObject {
    static inline int live = 0;
    std::uint8_t value = 0;
    std::uint8_t width = 1;
    std::shared_ptr<SectionNode> next;
    SectionNode* alias = nullptr;
    explicit SectionNode(std::uint8_t w = 1) : width(w) {
        ++live;
    }
    ~SectionNode() override {
        --live;
    }
    LO6RS_DECLARE_CLASS(SectionNode, CObject);
};
LO6RS_BEGIN_CLASS(SectionNode, "Section Node")
LO6RS_PROPERTY(value, "Value", integer_type<std::uint8_t>());
LO6RS_PROPERTY(next, "Next", shared_object_type<SectionNode>());
LO6RS_PROPERTY(alias, "Alias", object_pointer_type<SectionNode>());
LO6RS_END_CLASS()
LO6RS_DEFINE_UNKNOWN_OBJECT(SectionNode, UnknownSectionNode, "Unknown Section Node")
static bool duplicate_ids = false;
std::string SectionedGraph::graph_allocate_identity(const CObject&, std::size_t index,
                                                    const Context&) {
    if (index >= 254)
        throw Error("slot limit");
    return "record/" + std::to_string(duplicate_ids ? 1 : index + 1);
}
void SectionedGraph::graph_reference_write(std::ostream& s, std::string_view id, const Context&) {
    if (id.empty()) {
        detail::put(s, 0);
        return;
    }
    if (!id.starts_with("record/"))
        throw Error("invalid record identity");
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
void SectionedGraph::graph_envelope_write(std::ostream& s,
                                          std::span<const InlineGraphRecord> records,
                                          const Context& c) {
    if (records.empty() || records.size() > 254)
        throw Error("invalid record count");
    detail::put(s, 'S');
    detail::put(s, static_cast<char>(records.size()));
    for (auto i = records.rbegin(); i != records.rend(); ++i) {
        if (i->body.size() > 254)
            throw Error("body limit");
        detail::put(s, static_cast<char>(i->body.size()));
        detail::literal(s, i->body);
    }
    for (auto i = records.rbegin(); i != records.rend(); ++i) {
        if (i->reference.name != "SectionNode")
            throw Error("unknown class tag");
        detail::put(s, static_cast<char>(0xa7));
        graph_reference_write(s, i->reference.identity, c);
    }
    detail::put(s, 'E');
}
memory::Vector<InlineGraphRecord> SectionedGraph::graph_envelope_read(std::istream& s,
                                                                      const Context& c) {
    if (detail::get(s) != 'S')
        throw Error("missing envelope");
    auto n = static_cast<unsigned char>(detail::get(s));
    if (!n || n > c.max_collection)
        throw Error("record count limit");
    memory::Vector<InlineGraphRecord> result(n);
    for (auto i = result.rbegin(); i != result.rend(); ++i) {
        auto len = static_cast<unsigned char>(detail::get(s));
        if (len > c.max_graph_bytes)
            throw Error("body limit");
        i->body.resize(len);
        if (!s.read(i->body.data(), len))
            throw Error("truncated body");
    }
    for (auto i = result.rbegin(); i != result.rend(); ++i) {
        if (static_cast<unsigned char>(detail::get(s)) != 0xa7)
            throw Error("invalid class tag");
        i->reference = {"SectionNode", graph_reference_read(s, c)};
    }
    if (detail::get(s) != 'E')
        throw Error("missing envelope end");
    return result;
}
static int factory_calls = 0;
static int body_mode = 0;
void ParameterizedGraph::graph_parameters_write(std::ostream& s, const CObject& o, const Context&) {
    detail::put(s, static_cast<char>(dynamic_cast<const SectionNode&>(o).width));
}
std::unique_ptr<CObject>
ParameterizedGraph::graph_construct_read(std::istream& s, const CClassInfo& cls, const Context&) {
    ++factory_calls;
    auto width = static_cast<std::uint8_t>(detail::get(s));
    if (&cls != &SectionNode::static_class_info() || !width)
        throw Error("invalid width or class");
    if (width == 99)
        return {};
    if (width == 98)
        return std::make_unique<SectionNode>(0); // invalid preview below
    return std::make_unique<SectionNode>(width);
}
void ParameterizedGraph::graph_body_write(std::ostream& s, const CObject& o, const Context&,
                                          const std::function<void()>& next) {
    detail::put(s, static_cast<char>(dynamic_cast<const SectionNode&>(o).width ^ 0x55));
    if (body_mode != 1)
        next();
    if (body_mode == 2) {
        try {
            next();
        } catch (const Error&) {
        }
    }
    detail::put(s, 'T');
}
void ParameterizedGraph::graph_body_read(std::istream& s, CObject& o, const Context&,
                                         const std::function<void()>& next) {
    if (static_cast<std::uint8_t>(detail::get(s)) != (dynamic_cast<SectionNode&>(o).width ^ 0x55))
        throw Error("invalid preview");
    if (body_mode != 1)
        next();
    if (body_mode == 2) {
        try {
            next();
        } catch (const Error&) {
        }
    }
    if (detail::get(s) != 'T')
        throw Error("invalid trailer");
}
static int field_mode = 0;
static char field_tag(const Context& c) {
    CHECK(c.field.owner == &SectionNode::static_class_info() && c.field.property && c.field.type);
    if (c.field.name == "Value")
        return 'V';
    if (c.field.name == "Next")
        return 'N';
    if (c.field.name == "Alias")
        return 'A';
    throw Error("invalid field tag");
}
void ParameterizedGraph::field_payload_write(std::ostream& s, const Context& c,
                                             const std::function<void()>& next) {
    auto tag = field_tag(c);
    detail::put(s, tag);
    if (field_mode != 1)
        next();
    if (field_mode == 2) {
        try {
            next();
        } catch (const Error&) {
        }
    }
    detail::put(s, static_cast<char>(tag + 32));
}
void ParameterizedGraph::field_payload_read(std::istream& s, const Context& c,
                                            const std::function<void()>& next) {
    auto tag = field_tag(c);
    if (detail::get(s) != tag)
        throw Error("invalid field prefix");
    if (field_mode != 1)
        next();
    if (field_mode == 2) {
        try {
            next();
        } catch (const Error&) {
        }
    }
    if (detail::get(s) != tag + 32)
        throw Error("invalid field suffix");
}
static void parameterized_test() {
    const auto& f = format<ParameterizedGraph>();
    std::string expected;
    for (unsigned char ch : {0x53, 2,    12,   9,    0x5c, 0x56, 22,   0x76, 0x4e, 1,    0x6e,
                             0x41, 1,    0x61, 0x54, 12,   7,    0x52, 0x56, 11,   0x76, 0x4e,
                             2,    0x6e, 0x41, 2,    0x61, 0x54, 0xa7, 2,    0xa7, 1,    0x45})
        expected.push_back(static_cast<char>(ch));
    {
        auto a = std::make_shared<SectionNode>(7), b = std::make_shared<SectionNode>(9);
        a->value = 11;
        b->value = 22;
        a->next = b;
        a->alias = b.get();
        b->next = a;
        b->alias = a.get();
        std::ostringstream out;
        write_graph(out, *a, f);
        CHECK(out.str() == expected);
        for (int mode : {1, 2}) {
            body_mode = mode;
            std::ostringstream invalid;
            THROWS(write_graph(invalid, *a, f));
        }
        body_mode = 0;
        for (int mode : {1, 2}) {
            field_mode = mode;
            std::ostringstream invalid;
            THROWS(write_graph(invalid, *a, f));
        }
        field_mode = 0;
        a->next.reset();
        b->next.reset();
    }
    CHECK(SectionNode::live == 0);
    {
        std::istringstream in(expected + "tail");
        auto graph = read_graph(in, f);
        auto& a = dynamic_cast<SectionNode&>(graph.root());
        CHECK(a.width == 7 && a.next->width == 9 && a.next->next.get() == &a);
        CHECK(a.value == 11 && a.next->value == 22 && a.alias == a.next.get());
        CHECK(in.get() == 't');
        std::ostringstream out;
        write_graph(out, graph, f);
        CHECK(out.str() == expected);
        a.next->next.reset();
    }
    CHECK(SectionNode::live == 0);
    for (std::size_t len = 0; len < expected.size(); ++len) {
        std::istringstream in(expected.substr(0, len));
        THROWS(read_graph(in, f));
        CHECK(SectionNode::live == 0);
    }
    for (auto [position, byte] :
         {std::pair{3, 0}, std::pair{3, 99}, std::pair{3, 98}, std::pair{4, 0}, std::pair{5, 0},
          std::pair{7, 0}, std::pair{14, 0}, std::pair{27, 0}}) {
        auto bad = expected;
        bad[position] = static_cast<char>(byte);
        std::istringstream in(bad);
        THROWS(read_graph(in, f));
        CHECK(SectionNode::live == 0);
    }
    for (int mode : {1, 2}) {
        body_mode = mode;
        std::istringstream in(expected);
        THROWS(read_graph(in, f));
        CHECK(SectionNode::live == 0);
    }
    body_mode = 0;
    for (int mode : {1, 2}) {
        field_mode = mode;
        std::istringstream in(expected);
        THROWS(read_graph(in, f));
        CHECK(SectionNode::live == 0);
    }
    field_mode = 0;
    // Direct-object failure after a successfully staged field must not commit.
    {
        SectionNode destination;
        destination.value = 42;
        const char invalid[] = {'V', 1, 'v', 'N', 0, 'n', 'A', 0, '!'};
        std::istringstream in(std::string(invalid, sizeof invalid));
        THROWS(read_object(in, destination, f));
        CHECK(destination.value == 42 && !destination.next && !destination.alias);
    }
    Context denied;
    denied.allow_graph_class = [](const CClassInfo&) { return false; };
    factory_calls = 0;
    std::istringstream in(expected);
    THROWS(read_graph(in, f, denied));
    CHECK(factory_calls == 0);
}
struct AssetTag {
    using dependencies = resources::Dependencies<>;
};
using AssetCatalog = resources::DynamicResourceList<int, AssetTag>;
static AssetCatalog* active_catalog = nullptr;
static AssetCatalog& assets() {
    return *active_catalog;
}
using AssetRef = resources::ResourceIndex<assets, true>;
struct ResourceNode : CObject {
    AssetRef resource;
    std::shared_ptr<ResourceNode> next;
    void set(int i) {
        LO6RS_SET_RESOURCE(resource, i);
    }
    LO6RS_DECLARE_CLASS(ResourceNode, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT(ResourceNode, UnknownResourceNode, "Unknown Resource Node")
LO6RS_BEGIN_CLASS(ResourceNode, "Resource Node")
LO6RS_RESOURCE_PROPERTY(resource, "Resource");
LO6RS_PROPERTY(next, "Next", shared_object_type<ResourceNode>());
LO6RS_END_CLASS()
// The fixture owns one table per operation. Start with a known dictionary
// independent of catalog order; the envelope writes it before its records.
struct DictionaryState {
    std::vector<std::string> names;
};
static DictionaryState& dictionary(const Context& c) {
    auto state = std::any_cast<std::shared_ptr<DictionaryState>>(&c.format_state);
    if (!state || !*state)
        throw Error("missing document dictionary");
    return **state;
}
void DictionaryGraph::resource_name_write(std::ostream& s, const CListBase& list,
                                          std::string_view name, const Context& c) {
    CHECK(&list == active_catalog);
    if (name.empty()) {
        detail::put(s, 0);
        return;
    }
    auto it = std::find(dictionary(c).names.begin(), dictionary(c).names.end(), name);
    if (it == dictionary(c).names.end())
        throw Error("name missing from dictionary");
    detail::put(s, static_cast<char>(it - dictionary(c).names.begin() + 1));
}
std::string DictionaryGraph::resource_name_read(std::istream& s, const CListBase& list,
                                                const Context& c) {
    CHECK(&list == active_catalog);
    auto slot = static_cast<unsigned char>(detail::get(s));
    if (slot > dictionary(c).names.size())
        throw Error("unknown resource slot");
    return slot ? dictionary(c).names[slot - 1] : std::string{};
}
void DictionaryGraph::graph_envelope_write(std::ostream& s,
                                           std::span<const InlineGraphRecord> records,
                                           const Context& c) {
    detail::put(s, 'D');
    detail::put(s, static_cast<char>(dictionary(c).names.size()));
    for (auto& name : dictionary(c).names) {
        detail::put(s, static_cast<char>(name.size()));
        detail::literal(s, name);
    }
    detail::put(s, static_cast<char>(records.size()));
    for (auto& record : records) {
        if (record.reference.name != "ResourceNode")
            throw Error("invalid class");
        detail::put(s, static_cast<char>(record.body.size()));
        detail::literal(s, record.body);
    }
    (void)c;
}
memory::Vector<InlineGraphRecord> DictionaryGraph::graph_envelope_read(std::istream& s,
                                                                       const Context& c) {
    if (detail::get(s) != 'D')
        throw Error("invalid dictionary header");
    const auto count = static_cast<unsigned char>(detail::get(s));
    if (count > c.max_collection)
        throw Error("dictionary count limit");
    dictionary(c).names.clear();
    for (unsigned i = 0; i < count; ++i) {
        auto len = static_cast<unsigned char>(detail::get(s));
        if (!len || len > c.max_string)
            throw Error("invalid dictionary name length");
        std::string name(len, '\0');
        if (!s.read(name.data(), len))
            throw Error("truncated dictionary");
        if (std::find(dictionary(c).names.begin(), dictionary(c).names.end(), name) !=
            dictionary(c).names.end())
            throw Error("duplicate dictionary name");
        dictionary(c).names.push_back(std::move(name));
    }
    const auto n = static_cast<unsigned char>(detail::get(s));
    if (!n || n > c.max_collection)
        throw Error("record count limit");
    memory::Vector<InlineGraphRecord> records;
    for (unsigned i = 0; i < n; ++i) {
        const auto len = static_cast<unsigned char>(detail::get(s));
        std::string body(len, '\0');
        if (!s.read(body.data(), len))
            throw Error("truncated body");
        records.push_back({{"ResourceNode", std::to_string(i + 1)}, std::move(body)});
    }
    return records;
}
static void dictionary_test() {
    const auto& f = format<DictionaryGraph>();
    // Binary graph reference is a length-prefixed string (32-bit length).
    const char raw[] = {'D', 2, 1, 'b', 1, 'a', 2, 6, 2, 1, 0, 0, 0, '2', 6, 1, 1, 0, 0, 0, '1'};
    const std::string expected(raw, sizeof raw);
    int loads = 0;
    auto load = [&] {
        ++loads;
        return std::make_unique<int>(1);
    };
    auto state = std::make_shared<DictionaryState>(DictionaryState{{"b", "a"}});
    Context c;
    c.format_state = state;
    {
        AssetCatalog catalog({"asset", "Asset"});
        active_catalog = &catalog;
        auto a = catalog.append({"a", "A"}, load), b = catalog.append({"b", "B"}, load);
        auto first = std::make_shared<ResourceNode>(), second = std::make_shared<ResourceNode>();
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
            auto& first = dynamic_cast<ResourceNode&>(graph.root());
            CHECK(first.resource.index() == a && first.next->resource.index() == b);
            CHECK(first.next->next.get() == &first && in.get() == 't');
            CHECK(catalog.count(a) == 1 && catalog.count(b) == 1 && loads == 0);
            std::ostringstream out;
            write_graph(out, graph, f, c);
            CHECK(out.str() == expected);
            first.next->next.reset();
        }
        CHECK(catalog.count(a) == 0 && catalog.count(b) == 0);
        for (auto [pos, ch] : {std::pair{5, 'b'}, std::pair{8, char(3)}, std::pair{15, char(3)},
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
int main() try {
    parameterized_test();
    dictionary_test();
    const auto& f = format<SectionedGraph>();
    CHECK(f.graph_envelope_write && f.graph_envelope_read);
    std::string expected;
    for (unsigned char ch :
         {0x53, 0x02, 0x03, 0x16, 0x01, 0x01, 0x03, 0x0b, 0x02, 0x02, 0xa7, 0x02, 0xa7, 0x01, 0x45})
        expected.push_back(static_cast<char>(ch));
    {
        auto a = std::make_shared<SectionNode>();
        auto b = std::make_shared<SectionNode>();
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
    for (auto [position, byte] :
         {std::pair{13, 2}, std::pair{11, 0}, std::pair{5, 9}, std::pair{10, 0}}) {
        auto bad = expected;
        bad[position] = static_cast<char>(byte);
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
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
