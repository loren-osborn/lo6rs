#include <lo6rs/configured_stream.hpp>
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
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const Error&) {                                                                   \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct Base : CObject {
    int number = 5;
    LO6RS_DECLARE_CLASS(Base, CObject);
};
struct Entry : Base {
    static inline int getter_calls = 0;
    std::string name = "repeat";
    std::string future = "future-default";
    std::shared_ptr<Entry> future_link;
    std::vector<std::string> words{"repeat", "", std::string("a\0b", 3)};
    Entry* next = nullptr;
    LO6RS_DECLARE_CLASS(Entry, Base);
};
LO6RS_BEGIN_CLASS(Base, "Base")
LO6RS_PROPERTY(number, "Number", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Entry, "Entry")
LO6RS_PROPERTY(name, "Name", string_type());
LO6RS_PROPERTY(words, "Words", sequence_type<std::string>(string_type()));
LO6RS_PROPERTY(next, "Next", object_pointer_type<Entry>());
LO6RS_PROFILE("reordered", "Reordered", {{"next", "Next"}, {"words", "Words"}, {"name", "Name"}});
LO6RS_PROFILE("old", "Old", {{"name", "Name"}, {"next", "Next"}});
LO6RS_PROFILE("counted", "Counted",
              {CSerializedField::adapt<Entry, std::string>(
                   "Name", string_type(),
                   [](const Entry& e) {
                       ++Entry::getter_calls;
                       return e.name;
                   },
                   [](Entry& e, std::string v) { e.name = std::move(v); }),
               {"words", "Words"},
               {"next", "Next"}});
LO6RS_PROFILE("future", "Future",
              {{"name", "Name"},
               {"words", "Words"},
               CSerializedField::adapt<Entry, std::string>(
                   "Future Value", string_type(), [](const Entry& e) { return e.future; },
                   [](Entry& e, std::string v) { e.future = std::move(v); }),
               {"next", "Next"}});
LO6RS_PROFILE("future-graph", "Future graph",
              {{"name", "Name"},
               {"words", "Words"},
               {"next", "Next"},
               CSerializedField::adapt<Entry, std::shared_ptr<Entry>>(
                   "Future Link", shared_object_type<Entry>(),
                   [](const Entry& e) { return e.future_link; },
                   [](Entry& e, std::shared_ptr<Entry> v) { e.future_link = std::move(v); })});
LO6RS_PROFILE("wrong", "Wrong",
              {CSerializedField::adapt<Entry, int>(
                   "Name", integer_type<int>(), [](const Entry& e) { return e.number; },
                   [](Entry& e, int v) { e.number = v; }),
               {"words", "Words"},
               {"next", "Next"}});
LO6RS_END_CLASS()
struct TreeRoot : CObject {
    Entry embedded;
    std::shared_ptr<Base> child;
    std::shared_ptr<Base> empty;
    LO6RS_DECLARE_CLASS(TreeRoot, CObject);
};
LO6RS_BEGIN_CLASS(TreeRoot, "Tree root")
LO6RS_PROPERTY(embedded, "Embedded", object_type<Entry>());
LO6RS_PROPERTY(child, "Child", shared_object_type<Base>());
LO6RS_PROPERTY(empty, "Empty", shared_object_type<Base>());
LO6RS_END_CLASS()
class Nonseekable : public std::streambuf {
    std::string bytes_;

public:
    explicit Nonseekable(std::string bytes) : bytes_(std::move(bytes)) {
        setg(bytes_.data(), bytes_.data(), bytes_.data() + bytes_.size());
    }
};
static std::string graph_bytes(const CompiledBinaryFormat& f, const CObject& root,
                               const Context& c = {}) {
    std::ostringstream out;
    f.write_graph(out, root, c);
    return out.str();
}
static ObjectGraph load_graph(const CompiledBinaryFormat& f, const std::string& bytes,
                              const Context& c = {}) {
    std::istringstream in(bytes);
    auto g = f.read_graph(in, c);
    CHECK(in.rdbuf()->sgetc() == EOF);
    return g;
}
static BinaryDocumentInfo inspect(const CompiledBinaryFormat& f, const std::string& bytes,
                                  const Context& c = {}) {
    std::istringstream in(bytes);
    auto info = f.inspect(in, c);
    CHECK(in.rdbuf()->sgetc() == EOF);
    return info;
}
static void patch64(std::string& bytes, std::size_t pos, std::uint64_t value) {
    for (unsigned i = 0; i < 8; ++i)
        bytes.at(pos + i) = static_cast<char>(value >> (i * 8));
}
static void check_graph(ObjectGraph& g, const Entry& a, const Entry& b) {
    auto& root = dynamic_cast<Entry&>(g.root());
    CHECK(g.size() == 2 && root.next->next == &root && root.next->number == b.number);
    CHECK(root.name == a.name && root.words == a.words && root.number == a.number);
}
static void graph_and_schema() {
    Entry a, b;
    a.next = &b;
    b.next = &a;
    b.number = -8;
    a.words.push_back("last");
    const auto& f = default_binary_format();
    Context counted;
    counted.select(Entry::static_class_info(), "counted");
    Entry::getter_calls = 0;
    auto bytes = graph_bytes(f, a, counted);
    CHECK(Entry::getter_calls == 2); // exactly once per object's selected property
    auto info = inspect(f, bytes);
    CHECK(info.classes.size() == 3);
    CHECK(info.classes[1].name == "Base" && info.classes[2].name == "Entry");
    CHECK(info.classes[1].parent == 0 && info.classes[2].parent == 1);
    CHECK(info.classes[1].properties.size() == 1 && info.classes[2].properties.size() == 3);
    CHECK(info.classes[2].properties[1].type.tag == "sequence");
    CHECK(info.classes[2].properties[1].type.children.at(0).tag == "string");
    CHECK(std::count(info.strings.begin(), info.strings.end(), "repeat") == 1);
    CHECK(std::count(info.strings.begin(), info.strings.end(), std::string("a\0b", 3)) == 1);
    CHECK(std::find(info.strings.begin(), info.strings.end(), "1") == info.strings.end());
    CHECK(info.section_offsets[0] == 44 && info.section_offsets[0] < info.section_offsets[1] &&
          info.section_offsets[1] < info.section_offsets[2]);
    CHECK(info.size == bytes.size());
    auto g = load_graph(f, bytes);
    check_graph(g, a, b);
    CHECK(graph_bytes(f, g.root()) == bytes);
    Context reordered;
    reordered.select(Entry::static_class_info(), "reordered");
    auto reordered_graph = load_graph(f, bytes, reordered);
    check_graph(reordered_graph, a, b);
    auto exact_config = BinaryConfiguration::dictionary();
    exact_config.evolution = BinarySchemaEvolution::exact;
    CompiledBinaryFormat exact(exact_config);
    THROWS(load_graph(exact, bytes, reordered));
    Context old;
    old.select(Entry::static_class_info(), "old");
    auto old_bytes = graph_bytes(f, a, old);
    auto new_graph = load_graph(f, old_bytes);
    CHECK(dynamic_cast<Entry&>(new_graph.root()).words ==
          Entry{}.words); // new field retains default
    THROWS(load_graph(exact, old_bytes));
    THROWS(load_graph(f, bytes, old));
    old.unknown_fields = UnknownFieldPolicy::preserve;
    THROWS(load_graph(f, bytes, old)); // preservation is not yet implemented
    old.unknown_fields = UnknownFieldPolicy::ignore;
    auto ignored = load_graph(f, bytes, old);
    CHECK(dynamic_cast<Entry&>(ignored.root()).words == Entry{}.words);
    Context wrong;
    wrong.select(Entry::static_class_info(), "wrong");
    THROWS(load_graph(f, bytes, wrong));
    // Multiple documents on a non-seekable stream, no session state leaking.
    Nonseekable buf(bytes + old_bytes);
    std::istream stream(&buf);
    check_graph(g = f.read_graph(stream), a, b);
    CHECK(f.read_graph(stream).size() == 2 && stream.rdbuf()->sgetc() == EOF);
    Context addresses;
    addresses.object_identity = ObjectIdentityEncoding::address32;
    auto address_bytes = graph_bytes(f, a, addresses);
    auto addressed = load_graph(f, address_bytes, addresses);
    check_graph(addressed, a, b);
    THROWS(load_graph(f, address_bytes));
    CHECK(inspect(f, address_bytes).classes.size() == 3); // no identity context needed to inspect
}
static void independent_field_boundaries() {
    Entry a, b;
    a.next = &b;
    b.next = &a;
    a.words = {"semi;colon", "back\\slash", std::string("a\0b", 3)};
    auto cfg = BinaryConfiguration::dictionary();
    cfg.revision = 2;
    cfg.collection_component = marked_collection('[', '+', ']');
    cfg.field_component = escaped_terminator_field(';', '\\');
    CompiledBinaryFormat f(cfg);
    auto bytes = graph_bytes(f, a);
    auto g = load_graph(f, bytes);
    check_graph(g, a, b);
    Context old;
    old.select(Entry::static_class_info(), "old");
    THROWS(load_graph(f, bytes, old));
    old.unknown_fields = UnknownFieldPolicy::ignore;
    g = load_graph(f, bytes, old);
    auto& restored = dynamic_cast<Entry&>(g.root());
    CHECK(restored.words == Entry{}.words && restored.name == a.name &&
          restored.next->next == &restored);
    THROWS(load_graph(default_binary_format(), bytes));
    cfg.revision = 1;
    THROWS(CompiledBinaryFormat(cfg));
}
static void composition() {
    Entry a, b;
    a.next = &b;
    b.next = &a;
    a.number = INT32_MIN;
    b.number = INT32_MAX;
    auto packed = CompiledBinaryFormat(BinaryConfiguration::packed());
    std::ostringstream old;
    write_graph(old, a, format<Binary>());
    CHECK(old.str() == graph_bytes(packed, a));
    auto legacy = load_graph(packed, old.str());
    check_graph(legacy, a, b);
    for (auto order : {memory::Vector<BinarySection>{BinarySection::objects, BinarySection::strings,
                                                     BinarySection::classes},
                       memory::Vector<BinarySection>{BinarySection::classes, BinarySection::objects,
                                                     BinarySection::strings}}) {
        auto cfg = BinaryConfiguration::dictionary();
        cfg.sections = order;
        cfg.integers = BinaryIntegerEncoding::zigzag_varuint;
        cfg.string_offsets = BinaryOffsetEncoding::fixed64;
        cfg.indices = BinaryIndexEncoding::fixed32;
        cfg.collection_counts = BinaryIndexEncoding::fixed32;
        cfg.framing = BinaryFieldFraming::positional;
        CompiledBinaryFormat f(cfg);
        auto bytes = graph_bytes(f, a);
        auto g = load_graph(f, bytes);
        check_graph(g, a, b);
        CHECK(inspect(f, bytes).section_offsets[binary_detail::slot(order.front())] == 44);
        Context old_schema;
        old_schema.select(Entry::static_class_info(), "old");
        old_schema.unknown_fields = UnknownFieldPolicy::ignore;
        THROWS(load_graph(f, bytes, old_schema)); // cannot skip unknown positional payload
    }
    for (auto mode : {StringRepresentation::length32, StringRepresentation::length_varuint,
                      StringRepresentation::terminated}) {
        auto cfg = BinaryConfiguration::packed();
        cfg.strings = mode;
        cfg.class_names = StringRepresentation::terminated;
        CompiledBinaryFormat f(cfg);
        if (mode == StringRepresentation::terminated) {
            std::ostringstream destination;
            THROWS(f.write_graph(destination, a)); // embedded NUL isn't representable
            CHECK(destination.str().empty());
            a.words.pop_back();
            b.words.pop_back();
        }
        auto g = load_graph(f, graph_bytes(f, a));
        check_graph(g, a, b);
    }
    auto mixed_config = BinaryConfiguration::dictionary();
    mixed_config.strings = StringRepresentation::length_varuint;
    mixed_config.schema_strings = StringRepresentation::terminated;
    mixed_config.class_names = StringRepresentation::dictionary;
    CompiledBinaryFormat mixed(mixed_config);
    auto mixed_bytes = graph_bytes(mixed, a);
    auto mixed_info = inspect(mixed, mixed_bytes);
    CHECK(mixed_info.strings.size() == 3 && mixed_info.strings.back() == "Entry");
    auto mixed_graph = load_graph(mixed, mixed_bytes);
    check_graph(mixed_graph, a, b);
    auto version_config = BinaryConfiguration::packed();
    version_config.schemas = BinarySchemaSource::versioned_external;
    version_config.class_versions.emplace("Entry", 42);
    CompiledBinaryFormat versioned(version_config);
    auto version_bytes = graph_bytes(versioned, a);
    auto version_graph = load_graph(versioned, version_bytes);
    check_graph(version_graph, a, b);
    version_config.class_versions["Entry"] = 43;
    THROWS(load_graph(CompiledBinaryFormat(version_config), version_bytes));
    version_config.class_versions.clear();
    version_config.class_version = [](const CClassInfo&) { return 42; };
    auto supplied = load_graph(CompiledBinaryFormat(version_config), version_bytes);
    check_graph(supplied, a, b);
    // Dictionary overhead is amortized with repeated strings.
    Entry repetitive;
    repetitive.words.assign(1000, "Repeated persistent resource or application name");
    const auto dense = graph_bytes(default_binary_format(), repetitive);
    const auto positional = graph_bytes(packed, repetitive);
    CHECK(dense.size() < positional.size() / 4);
    auto dense_roundtrip = load_graph(default_binary_format(), dense);
    CHECK(dynamic_cast<Entry&>(dense_roundtrip.root()).words == repetitive.words);
    std::cout << "Repeated string fixture: " << dense.size() << " bytes vs " << positional.size()
              << " packed\n";
}
static void tree_and_errors() {
    TreeRoot tree;
    tree.child = memory::make_shared<Entry>();
    dynamic_cast<Entry&>(*tree.child).number = -1234;
    tree.embedded.name = "embedded";
    auto& f = default_binary_format();
    std::ostringstream out;
    f.write_tree(out, tree);
    auto bytes = out.str();
    std::istringstream in(bytes);
    auto root = std::dynamic_pointer_cast<TreeRoot>(f.read_tree(in));
    CHECK(root && root->embedded.name == "embedded" &&
          root->child->class_info().name().programmatic == "Entry");
    CHECK(root->child->number == -1234 && !root->empty);
    THROWS(load_graph(f, bytes)); // tree/graph mode mismatch
    tree.empty = tree.child;
    std::ostringstream rejected;
    THROWS(f.write_tree(rejected, tree));
    CHECK(rejected.str().empty());
    tree.empty.reset();
    tree.embedded.next = dynamic_cast<Entry*>(tree.child.get());
    THROWS(f.write_tree(rejected, tree));
    CHECK(rejected.str().empty());
    tree.embedded.next = nullptr;
    auto packed = CompiledBinaryFormat(BinaryConfiguration::packed());
    std::ostringstream packed_out, old_out;
    packed.write_tree(packed_out, tree);
    write_tree(old_out, tree, format<Binary>());
    CHECK(packed_out.str() == old_out.str());
    Entry a;
    auto graph = graph_bytes(f, a);
    auto info = inspect(f, graph);
    for (std::size_t i = 0; i < graph.size(); ++i)
        THROWS(load_graph(f, graph.substr(0, i)));
    for (auto pos : {std::size_t(0), std::size_t(4), std::size_t(8)}) {
        auto bad = graph;
        bad.at(pos) ^= 1;
        THROWS(load_graph(f, bad));
    }
    auto bad = graph;
    patch64(bad, 12, 43);
    THROWS(load_graph(f, bad));
    bad = graph;
    patch64(bad, 20, info.section_offsets[0]);
    THROWS(load_graph(f, bad));
    bad = graph;
    patch64(bad, 36, UINT64_MAX);
    THROWS(load_graph(f, bad));
    bad = graph;
    bad.at(info.section_offsets[0] + 1) = 1;
    THROWS(load_graph(f, bad)); // first string starts at zero
    bad = graph;
    bad.at(info.section_offsets[2] + 1) = 127;
    THROWS(load_graph(f, bad)); // invalid class index
    bad = graph;
    bad.push_back('x');
    patch64(bad, 36, bad.size());
    THROWS(load_graph(f, bad));
    Context low;
    low.max_graph_bytes = graph.size() - 1;
    THROWS(load_graph(f, graph, low));
    THROWS(f.write_graph(rejected, a, low));
    CHECK(rejected.str().empty());
    low = {};
    low.max_string = 2;
    THROWS(load_graph(f, graph, low));
    auto invalid = BinaryConfiguration::dictionary();
    invalid.sections = {BinarySection::objects};
    THROWS(CompiledBinaryFormat(invalid));
    invalid = BinaryConfiguration::dictionary();
    invalid.sections.push_back(BinarySection::strings);
    THROWS(CompiledBinaryFormat(invalid));
    invalid = BinaryConfiguration::packed();
    invalid.schemas = BinarySchemaSource::versioned_external;
    THROWS(CompiledBinaryFormat(invalid));
    invalid = BinaryConfiguration::packed();
    invalid.class_names = StringRepresentation::dictionary;
    THROWS(CompiledBinaryFormat(invalid));
}
// An independent consumer header with a different order and byte order.
class NetworkHeader final : public StreamBinaryHeaderCodec {
public:
    std::size_t extent(std::size_t extra) const override {
        return 20 + 4 * (3 + extra);
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    void write(std::ostream& out, const StreamBinaryHeader& h) const override {
        auto index = network_index32();
        out.write(h.magic.data(), static_cast<std::streamsize>(h.magic.size()));
        index->write(out, h.total);
        index->write(out, h.flags);
        index->write(out, h.revision);
        index->write(out, h.offsets.size());
        for (auto i : h.offsets)
            index->write(out, i);
    }
    StreamBinaryHeader read(std::istream& in, std::size_t extra) const override {
        auto index = network_index32();
        StreamBinaryHeader h;
        h.magic.resize(4);
        if (!in.read(h.magic.data(), 4))
            throw Error("truncated header magic");
        h.total = index->read(in);
        h.flags = static_cast<std::uint32_t>(index->read(in));
        h.revision = static_cast<std::uint32_t>(index->read(in));
        if (index->read(in) != 3 + extra)
            throw Error("header count mismatch");
        for (std::size_t i = 0; i < 3 + extra; ++i)
            h.offsets.push_back(index->read(in));
        return h;
    }
};
class ShortHeader final : public StreamBinaryHeaderCodec {
public:
    std::size_t extent(std::size_t) const override {
        return 8;
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    void write(std::ostream&, const StreamBinaryHeader&) const override {}
    StreamBinaryHeader read(std::istream&, std::size_t) const override {
        return {};
    }
};
static void independent_header() {
    auto cfg = BinaryConfiguration::dictionary();
    cfg.magic = "TEST";
    cfg.revision = 2;
    cfg.header_component = std::make_shared<NetworkHeader>();
    cfg.sections = {BinarySection::objects, BinarySection::strings, BinarySection::classes};
    CompiledBinaryFormat custom(cfg);
    Entry a, b;
    a.next = &b;
    b.next = &a;
    auto bytes = graph_bytes(custom, a);
    CHECK(bytes.substr(0, 4) == "TEST");
    auto info = inspect(custom, bytes);
    CHECK(info.section_offsets[2] == 32 && info.size == bytes.size());
    auto g = load_graph(custom, bytes);
    check_graph(g, a, b);
    for (std::size_t i = 0; i < bytes.size(); ++i)
        THROWS(load_graph(custom, bytes.substr(0, i)));
    auto bad = bytes;
    bad[19] = 2;
    THROWS(load_graph(custom, bad));
    bad = bytes;
    bad[31] = 0;
    THROWS(load_graph(custom, bad));
    std::istringstream concatenated(bytes + bytes);
    auto first = custom.read_graph_strict(concatenated);
    auto second = custom.read_graph_strict(concatenated);
    check_graph(first, a, b);
    check_graph(second, a, b);
    cfg.revision = 1;
    THROWS(CompiledBinaryFormat(cfg));
    cfg.revision = 2;
    cfg.header_component = std::make_shared<ShortHeader>();
    CompiledBinaryFormat broken(cfg);
    std::ostringstream out;
    THROWS(broken.write_graph(out, a));
    CHECK(out.str().empty());
    THROWS(load_graph(broken, bytes));
    auto bare = BinaryConfiguration::packed();
    bare.header_component = std::make_shared<NetworkHeader>();
    THROWS(CompiledBinaryFormat(bare));
}
static void recover_known_tree_fields() {
    const auto& f = default_binary_format();
    Context future;
    future.select(Entry::static_class_info(), "future");
    TreeRoot root;
    root.embedded.future = "original hidden text";
    root.child = memory::make_shared<Entry>();
    dynamic_cast<Entry&>(*root.child).future = "second hidden text";
    std::stringstream original;
    f.write_tree(original, root, future);
    const auto original_bytes = original.str();
    auto original_info = inspect(f, original_bytes);
    std::istringstream strict(original_bytes);
    THROWS(f.read_tree_strict(strict));
    Context preserve;
    preserve.unknown_fields = UnknownFieldPolicy::preserve;
    auto recovered = std::dynamic_pointer_cast<TreeRoot>(f.read_tree(original, preserve));
    CHECK(recovered && recovered->embedded.generic_properties().size() == 1);
    auto& child = dynamic_cast<Entry&>(*recovered->child);
    CHECK(child.generic_properties().size() == 1);
    CHECK(recovered->embedded.generic_properties()[0].key == "Future Value");
    THROWS(recovered->embedded.edit_generic_property("Future Value",
                                                     parse_generic_value("42", format<Text>())));
    std::istringstream facade_input(original_bytes);
    auto facade_tree = default_stream_binary().read_tree_permissive<Entry, TreeRoot>(facade_input);
    std::ostringstream facade_output;
    default_stream_binary().write_tree(facade_output, *facade_tree);
    CHECK(facade_output.str() == original_bytes);
    // Re-export unedited data exactly, then append a newly encountered string.
    std::stringstream identical;
    f.write_tree(identical, *recovered);
    CHECK(identical.str() == original_bytes);
    recovered->embedded.name = "new pooled string";
    std::stringstream changed;
    f.write_tree(changed, *recovered);
    auto changed_info = inspect(f, changed.str());
    CHECK(changed_info.strings.size() == original_info.strings.size() + 1);
    CHECK(std::equal(original_info.strings.begin(), original_info.strings.end(),
                     changed_info.strings.begin()));
    auto authoritative = std::dynamic_pointer_cast<TreeRoot>(f.read_tree_strict(changed, future));
    CHECK(authoritative->embedded.name == "new pooled string" &&
          authoritative->embedded.future == root.embedded.future);
    CHECK(dynamic_cast<Entry&>(*authoritative->child).future ==
          dynamic_cast<Entry&>(*root.child).future);
    // A newly created native instance cannot synthesize an absent opaque field.
    recovered->child = memory::make_shared<Entry>();
    std::ostringstream missing;
    THROWS(f.write_tree(missing, *recovered));
    CHECK(missing.str().empty());
    // Mixing opaque values from independent input documents is not safe.
    std::istringstream other_input(original_bytes);
    auto other = std::dynamic_pointer_cast<TreeRoot>(f.read_tree(other_input, preserve));
    recovered->child = other->child;
    std::ostringstream mixed;
    THROWS(f.write_tree(mixed, *recovered));
    CHECK(mixed.str().empty());
    // Every truncated input must reject, rather than install partial provenance.
    for (std::size_t i = 0; i < original_bytes.size(); ++i) {
        std::istringstream truncated(original_bytes.substr(0, i));
        THROWS(f.read_tree(truncated, preserve));
    }
    auto incompatible = BinaryConfiguration::dictionary();
    incompatible.framing = BinaryFieldFraming::positional;
    CompiledBinaryFormat unframed(incompatible);
    std::stringstream unframed_bytes;
    unframed.write_tree(unframed_bytes, root, future);
    THROWS(unframed.read_tree(unframed_bytes, preserve));
}
static void recover_known_graph_fields() {
    auto& f = default_binary_format();
    Entry a;
    a.future_link = memory::make_shared<Entry>();
    a.future_link->name = "opaque-only target";
    for (auto identity : {ObjectIdentityEncoding::sequential, ObjectIdentityEncoding::address32}) {
        Context future;
        future.select(Entry::static_class_info(), "future-graph");
        future.object_identity = identity;
        auto bytes = graph_bytes(f, a, future);
        Context preserve;
        preserve.object_identity = identity;
        preserve.unknown_fields = UnknownFieldPolicy::preserve;
        std::istringstream facade_input(bytes);
        auto graph = default_stream_binary().read_graph_permissive<Entry>(facade_input, preserve);
        CHECK(graph.size() == 2 && graph.root().generic_properties().size() == 1);
        CHECK(dynamic_cast<Entry&>(graph.at(1)).name == "opaque-only target");
        CHECK(graph.root().generic_data()->graph_identity_context);
        std::ostringstream invalid;
        THROWS(f.write_graph(invalid, graph.root(), preserve));
        CHECK(invalid.str().empty());
        THROWS(f.write_tree(invalid, graph.root(), preserve));
        CHECK(invalid.str().empty());
        std::stringstream same;
        f.write_graph(same, graph, preserve);
        CHECK(same.str() == bytes);
        dynamic_cast<Entry&>(graph.root()).name = "new graph name";
        std::stringstream edited;
        f.write_graph(edited, graph, preserve);
        auto authoritative = f.read_graph_strict(edited, future);
        auto& restored = dynamic_cast<Entry&>(authoritative.root());
        CHECK(restored.name == "new graph name" &&
              restored.future_link.get() == &authoritative.at(1));
        CHECK(authoritative.identity(1) == graph.identity(1));
    }
}
static void recover_bounded_objects_and_forests() {
    const auto& f = default_stream_binary();
    Context future;
    future.select(Entry::static_class_info(), "future");
    Entry a, b;
    a.name = "first known";
    a.future = "first hidden";
    b.future = "second hidden";
    const auto bytes = f.encode_object(a, future);
    Entry target;
    Nonseekable source(bytes + "tail");
    std::istream input(&source);
    f.read_object_permissive<Entry>(input, bytes.size(), target);
    CHECK(input.peek() == 't');
    CHECK(target.name == a.name && target.generic_properties().size() == 1);
    CHECK(f.encode_object(target) == bytes);
    // Failed loads must preserve both native and retained opaque data.
    for (std::size_t n = 0; n < bytes.size(); ++n) {
        std::istringstream truncated(bytes.substr(0, n));
        THROWS(f.read_object_permissive<Entry>(truncated, bytes.size(), target));
        CHECK(f.encode_object(target) == bytes);
    }
    std::istringstream trailing(bytes + "!");
    THROWS(f.read_object_permissive<Entry>(trailing, bytes.size() + 1, target));
    CHECK(f.encode_object(target) == bytes);
    Context reject_metadata;
    reject_metadata.capture_unknown_metadata =
        [](const auto&, const auto*, const auto&) -> memory::Vector<SerializedMetadata> {
        throw Error("injected metadata failure");
    };
    std::istringstream rejected(bytes);
    THROWS(f.read_object_permissive<Entry>(rejected, bytes.size(), target, reject_metadata));
    CHECK(f.encode_object(target) == bytes);
    target.name = "new understood value";
    auto edited = f.encode_object(target);
    Entry authoritative;
    std::istringstream edited_input(edited);
    f.read_object_strict(edited_input, edited.size(), authoritative, future);
    CHECK(authoritative.name == target.name && authoritative.future == a.future);
    Context external;
    external.bind("external", b);
    std::istringstream external_input(bytes);
    THROWS(f.read_object_permissive<Entry>(external_input, bytes.size(), target, external));
    CHECK(f.encode_object(target) == edited);
    THROWS(f.encode_object(target, external));
    // An unknown reference must not become an unvalidated external ID merely
    // because the caller omitted the original reference context on recovery.
    Entry referencing;
    referencing.future_link = memory::make_shared<Entry>();
    Context reference_profile;
    reference_profile.select(Entry::static_class_info(), "future-graph");
    reference_profile.bind("1", *referencing.future_link);
    auto reference_bytes = f.encode_object(referencing, reference_profile);
    std::istringstream reference_input(reference_bytes);
    THROWS(f.read_object_permissive<Entry>(reference_input, reference_bytes.size(), target));
    CHECK(f.encode_object(target) == edited);
    Entry resolved;
    std::istringstream reference_strict(reference_bytes);
    f.read_object_strict(reference_strict, reference_bytes.size(), resolved, reference_profile);
    CHECK(resolved.future_link == referencing.future_link);

    std::ostringstream cross_mode;
    THROWS(f.write_tree(cross_mode, target));
    CHECK(cross_mode.str().empty());

    // Even if only an embedded object captured a field, the direct root must
    // own provenance. Attach it within the destination rollback boundary.
    TreeRoot parent, restored_parent;
    parent.embedded.future = "embedded hidden value";
    auto embedded = f.encode_object(parent, future);
    std::istringstream embedded_input(embedded);
    f.read_object_permissive<Entry, TreeRoot>(embedded_input, embedded.size(), restored_parent);
    CHECK(restored_parent.generic_data() && restored_parent.generic_data()->stream_provenance);
    CHECK(f.encode_object(restored_parent) == embedded);

    Base ordinary;
    const CObject* roots[] = {&ordinary, &a, &b};
    auto forest = f.encode_tree_section(roots, future);
    Nonseekable forest_source(forest + "tail");
    std::istream forest_input(&forest_source);
    auto recovered = f.read_tree_section_permissive<Entry, Base>(forest_input, forest.size());
    CHECK(forest_input.peek() == 't' && recovered.size() == 3);
    const CObject* replay[] = {recovered[0].get(), recovered[1].get(), recovered[2].get()};
    CHECK(f.encode_tree_section(replay) == forest);
    CHECK(recovered[0]->generic_data() && recovered[0]->generic_data()->stream_provenance);
    CHECK(recovered[0]->generic_data()->stream_provenance ==
          recovered[2]->generic_data()->stream_provenance);
    dynamic_cast<Entry&>(*recovered[2]).name = "new forest value";
    auto forest_edited = f.encode_tree_section(replay);
    std::istringstream forest_read(forest_edited);
    auto real = f.read_tree_section_strict(forest_read, forest_edited.size(), future);
    CHECK(dynamic_cast<Entry&>(*real[1]).future == a.future);
    CHECK(dynamic_cast<Entry&>(*real[2]).future == b.future);
    CHECK(dynamic_cast<Entry&>(*real[2]).name == "new forest value");
    std::istringstream independent(forest);
    auto other = f.read_tree_section_permissive<Entry, Base>(independent, forest.size());
    replay[0] = other[0].get(); // even an opaque-free root has provenance
    THROWS(f.encode_tree_section(replay));
    std::istringstream short_forest(forest.substr(0, forest.size() - 1));
    THROWS(f.read_tree_section_permissive<Entry, Base>(short_forest, forest.size()));
    auto empty = f.encode_tree_section({});
    std::istringstream empty_input(empty);
    CHECK(f.read_tree_section_permissive<Entry>(empty_input, empty.size()).empty());
}
static void dynamic_properties() {
    configure_dynamic_properties({{"int", integer_type<int>()}, {"text", string_type()}});
    Entry entry;
    entry.add_dynamic_property("Learned", "int", 12);
    entry.add_dynamic_property("Label", "text", std::string("repeat"));
    auto& f = default_binary_format();
    auto bytes = graph_bytes(f, entry);
    auto info = inspect(f, bytes);
    CHECK(info.dynamic_types.size() == 2);
    auto g = load_graph(f, bytes);
    CHECK(g.root().dynamic_property("Learned").value.get<int>() == 12);
    CHECK(g.root().dynamic_property("Label").value.get<std::string>() == "repeat");
    auto cfg = BinaryConfiguration::dictionary();
    cfg.describe_type = [](const CType& t) -> std::optional<BinaryTypeLayout> {
        if (t.native_type() == typeid(int))
            return BinaryTypeLayout{"incompatible-custom-int", {}, {}};
        return std::nullopt;
    };
    THROWS(load_graph(CompiledBinaryFormat(cfg), bytes));
}
int main() {
    try {
        graph_and_schema();
        independent_field_boundaries();
        composition();
        tree_and_errors();
        independent_header();
        recover_known_tree_fields();
        recover_known_graph_fields();
        recover_bounded_objects_and_forests();
        dynamic_properties();
        std::cout << "configured binary: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
