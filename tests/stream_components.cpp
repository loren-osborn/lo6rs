#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...) do { if (!(__VA_ARGS__)) throw std::runtime_error(#__VA_ARGS__); } while (false)
#define THROWS(...) do { bool caught = false; try { (void)(__VA_ARGS__); } catch (const Error&) { caught = true; } CHECK(caught); } while (false)
struct Record : CObject {
    std::string name = "repeated";
    int number = -123;
    std::vector<std::string> words{"repeated", std::string("a\0b", 3)};
    std::uint64_t wide = UINT64_MAX;
    std::vector<int> samples{12, -34, 56, INT32_MIN, INT32_MAX};
    Record* next = nullptr;
    LO6RS_DECLARE_CLASS(Record, CObject);
};
LO6RS_BEGIN_CLASS(Record, "Record")
LO6RS_PROPERTY(name, "Name", string_type());
LO6RS_PROPERTY(number, "Number", integer_type<int>());
LO6RS_PROPERTY(words, "Words", sequence_type<std::string>(string_type()));
LO6RS_PROPERTY(wide, "Wide", integer_type<std::uint64_t>());
LO6RS_PROPERTY(samples, "Samples", sequence_type<int>(integer_type<int>()));
LO6RS_PROPERTY(next, "Next", object_pointer_type<Record>());
LO6RS_END_CLASS()
// Consumer-defined piece: no new core enum, dispatch branch or serializer.
class ReversedQuoted final : public StreamStringCodec {
public:
    StreamRepresentation representation() const noexcept override { return StreamRepresentation::text_compatible; }
    void write(std::ostream& out, std::string_view value, const Context&, const StreamStringServices&) const override {
        std::string reversed(value.rbegin(), value.rend());
        quoted_string()->write(out, reversed, Context{}, {});
    }
    std::string read(std::istream& in, const Context& c, const StreamStringServices&) const override {
        auto value = quoted_string()->read(in, c, {});
        std::reverse(value.begin(), value.end());
        return value;
    }
};
static void sections() {
    StreamSectionPlan plan({{"objects", {"classes", "strings"}}, {"strings", {}}, {"classes", {"strings"}}});
    CHECK(plan.read_order() == (memory::Vector<std::size_t>{1,2,0}));
    CHECK(plan.finalization_order() == (memory::Vector<std::size_t>{0,2,1}));
    THROWS(StreamSectionPlan({{"a", {"missing"}}}));
    THROWS(StreamSectionPlan({{"a", {"b"}}, {"b", {"a"}}}));
    THROWS(StreamSectionPlan({{"a", {}}, {"a", {}}}));
    StreamDictionary<int> entries;
    CHECK(entries.append(7, 2) == 0 && entries.append(3, 2) == 1);
    CHECK(entries.find(7) == 0 && !entries.find(4));
    THROWS(entries.append(9, 2));
}
static void primitive_validation() {
    auto text = StreamValueConfiguration::text();
    text.strings = length_prefixed_string(network_index32());
    THROWS(CompiledStreamValues(text, StreamDocumentKind::text, StreamPoolAvailability::absent));
    text.strings = dictionary_string();
    THROWS(CompiledStreamValues(text, StreamDocumentKind::text, StreamPoolAvailability::absent));
    text.strings = hex_text_string(length_prefixed_string(network_index32()));
    CompiledStreamValues compiled(text, StreamDocumentKind::text, StreamPoolAvailability::absent);
    StreamValueSession session(compiled);
    Context c;
    std::stringstream out;
    session.write_string(out, "a", c);
    CHECK(out.str() == "\"0000000161\"");
    CHECK(session.read_string(out, c) == "a");
    std::istringstream bad("\"000000016161\"");
    THROWS(session.read_string(bad, c));
    std::istringstream invalid("\"0g\"");
    THROWS(session.read_string(invalid, c));
    auto n = network_index32();
    std::stringstream index;
    n->write(index, 0x01020304);
    CHECK(index.str() == std::string("\x01\x02\x03\x04", 4));
    CHECK(n->read(index) == 0x01020304);
    std::istringstream truncated("\x01\x02");
    THROWS(n->read(truncated));
    std::stringstream indices;
    decimal_index()->write(indices, 12);
    decimal_index()->write(indices, 34);
    CHECK(indices.str() == "12;34;");
    CHECK(decimal_index()->read(indices) == 12 && decimal_index()->read(indices) == 34);
    auto limits = c; limits.max_string = 1;
    std::ostringstream too_long;
    THROWS(session.write_string(too_long, "ab", limits));
    std::istringstream too_long_input("\"000000026162\"");
    THROWS(session.read_string(too_long_input, limits));
    THROWS(session.write_integer(too_long, 256, {1, StreamSignedness::unsigned_value}));
    THROWS(session.write_integer(too_long, 0, {3, StreamSignedness::unsigned_value}));
}
static void check(Record& r) {
    CHECK(r.name == "repeated" && r.number == -123 && r.wide == UINT64_MAX);
    CHECK(r.words == (std::vector<std::string>{"repeated", std::string("a\0b",3)}));
    CHECK(r.samples == (std::vector<int>{12, -34, 56, INT32_MIN, INT32_MAX}));
    CHECK(r.next && r.next->next == &r);
}
static void format_cases() {
    Record a,b; a.next = &b; b.next = &a;
    for (auto grammar : {StreamGrammar::text, StreamGrammar::wire}) {
        auto config = StreamConfiguration::native(grammar);
        CompiledStreamFormat f(config);
        std::ostringstream expected;
        write_graph(expected, a, grammar == StreamGrammar::text ? format<Text>() : format<Wire>());
        std::stringstream actual;
        f.write_graph(actual, a);
        CHECK(actual.str() == expected.str());
        auto graph = f.read_graph_strict(actual);
        check(dynamic_cast<Record&>(graph.root()));
    }
    auto config = StreamConfiguration::native(StreamGrammar::text);
    config.values.strings = std::make_shared<ReversedQuoted>();
    CompiledStreamFormat custom(config);
    std::stringstream text;
    custom.write_graph(text, a);
    CHECK(text.str().find("detaeper") != std::string::npos);
    auto graph = custom.read_graph_strict(text);
    check(dynamic_cast<Record&>(graph.root()));
    // Binary grammar can use the very same consumer-defined textual piece.
    auto bin = BinaryConfiguration::dictionary();
    bin.revision = 2;
    bin.value_components = config.values;
    // Schema roles continue to use their dictionary-specific bindings.
    bin.value_components->roles[static_cast<std::size_t>(StreamStringRole::class_name)] = dictionary_string();
    bin.value_components->roles[static_cast<std::size_t>(StreamStringRole::schema)] = dictionary_string();
    THROWS(CompiledBinaryFormat(bin)); // decimal tokens cannot be concatenated in a positional stream
    bin.value_components->integers = delimited_decimal_integer();
    CompiledBinaryFormat hybrid(bin);
    std::stringstream data;
    hybrid.write_graph(data, a);
    CHECK(data.str().find("detaeper") != std::string::npos);
    auto h = hybrid.read_graph_strict(data);
    check(dynamic_cast<Record&>(h.root()));
    // Externally identified bare streams may also use custom representations.
    auto bare = BinaryConfiguration::packed();
    bare.value_components = StreamValueConfiguration::packed();
    bare.value_components->strings = length_prefixed_string(network_index32());
    bare.count_component = network_index32();
    CompiledBinaryFormat external(bare);
    std::stringstream bare_data;
    external.write_graph(bare_data, a);
    auto bare_graph = external.read_graph_strict(bare_data);
    check(dynamic_cast<Record&>(bare_graph.root()));
    auto bad = BinaryConfiguration::dictionary();
    bad.value_components = config.values;
    THROWS(CompiledBinaryFormat(bad)); // never mislabel a custom layout as revision 1
}
// Independently implemented dictionary section and a codec referencing it.
class ExtraDictionaryState final : public StreamSectionState {
    StreamDictionary<std::string> ids_;
    memory::Vector<std::string> entries_;
public:
    std::size_t intern(std::string_view value, const Context& c) {
        if (auto id = ids_.find(std::string(value))) return *id;
        auto id = ids_.append(std::string(value), c.max_collection);
        entries_.emplace_back(value);
        return id;
    }
    const std::string& lookup(std::size_t id) const {
        if (id >= entries_.size()) throw Error("invalid extra dictionary index");
        return entries_[id];
    }
    void write(std::ostream& out, const Context& c, const StreamStringServices&) override {
        auto count = network_index32();
        auto codec = length_prefixed_string(count);
        count->write(out, entries_.size());
        for (const auto& entry : entries_) codec->write(out, entry, c, {});
    }
    void read(std::istream& in, const Context& c, const StreamStringServices&) override {
        auto count = network_index32();
        auto codec = length_prefixed_string(count);
        auto n = count->read(in);
        if (n > c.max_collection) throw Error("extra dictionary limit");
        for (std::size_t i = 0; i < n; ++i) {
            auto value = codec->read(in, c, {});
            if (ids_.find(value)) throw Error("duplicate extra dictionary value");
            (void)intern(value, c);
        }
    }
};
class ExtraDictionary final : public StreamSectionComponent {
    std::string name_;
    memory::Vector<std::string> dependencies_;
public:
    explicit ExtraDictionary(std::string name = "extra", memory::Vector<std::string> deps = {})
        : name_(std::move(name)), dependencies_(std::move(deps)) {}
    StreamSectionSpec specification() const override { return {name_, dependencies_}; }
    StreamRepresentation representation() const noexcept override { return StreamRepresentation::binary_only; }
    std::unique_ptr<StreamSectionState> create(StreamDirection, const Context&) const override {
        return std::make_unique<ExtraDictionaryState>();
    }
};
class ExtraDictionaryCodec final : public StreamStringCodec {
    static ExtraDictionaryState& state(const StreamStringServices& s) {
        auto* result = dynamic_cast<ExtraDictionaryState*>(&s.section("extra"));
        if (!result) throw Error("wrong extra dictionary state type");
        return *result;
    }
public:
    StreamRepresentation representation() const noexcept override { return StreamRepresentation::binary_only; }
    memory::Vector<std::string> section_dependencies() const override { return {"extra"}; }
    void write(std::ostream& out, std::string_view value, const Context& c, const StreamStringServices& s) const override {
        network_index32()->write(out, state(s).intern(value, c));
    }
    std::string read(std::istream& in, const Context&, const StreamStringServices& s) const override {
        return state(s).lookup(network_index32()->read(in));
    }
};
static void external_sections() {
    Record a,b; a.next = &b; b.next = &a;
    auto config = BinaryConfiguration::dictionary();
    config.revision = 2;
    auto values = StreamValueConfiguration::packed();
    values.strings = std::make_shared<ExtraDictionaryCodec>();
    values.roles[static_cast<std::size_t>(StreamStringRole::class_name)] = dictionary_string();
    values.roles[static_cast<std::size_t>(StreamStringRole::schema)] = dictionary_string();
    config.value_components = values;
    config.index_component = network_index32();
    config.count_component = network_index32();
    THROWS(CompiledBinaryFormat(config));
    config.extra_sections.push_back(std::make_shared<ExtraDictionary>());
    config.section_order = {"objects", "extra", "classes", "strings"};
    config.field_component = length_framed_field(network_index32());
    CompiledBinaryFormat format(config);
    std::stringstream out;
    format.write_graph(out, a);
    auto bytes = out.str();
    auto graph = format.read_graph_strict(out);
    check(dynamic_cast<Record&>(graph.root()));
    std::istringstream metadata(bytes);
    auto info = format.inspect(metadata);
    CHECK(info.section_offsets[2] < info.extra_section_offsets.at("extra"));
    CHECK(info.extra_section_offsets.at("extra") < info.section_offsets[1]);
    std::stringstream again;
    format.write_graph(again, a);
    CHECK(bytes == again.str()); // no stale dictionary state
    for (std::size_t n = 0; n < bytes.size(); ++n) {
        std::istringstream truncated(bytes.substr(0, n));
        THROWS(format.read_graph_strict(truncated));
    }
    auto corrupt = bytes;
    // First custom section offset is at byte 48. Make it point into the header.
    for (std::size_t i = 48; i < 56; ++i) corrupt[i] = 0;
    std::istringstream invalid_offset(corrupt);
    THROWS(format.read_graph_strict(invalid_offset));
    // A dictionary cannot depend on the very objects that require it.
    config.extra_sections[0] = std::make_shared<ExtraDictionary>("extra", memory::Vector<std::string>{"objects"});
    THROWS(CompiledBinaryFormat(config));
    config.extra_sections[0] = std::make_shared<ExtraDictionary>("strings");
    THROWS(CompiledBinaryFormat(config));
}
int main() {
    try { sections(); primitive_validation(); format_cases(); external_sections(); std::cout << "stream component tests passed\n"; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
