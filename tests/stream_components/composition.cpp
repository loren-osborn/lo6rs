#include "fixture.hpp"

// Consumer-defined piece: no new core enum, dispatch branch or serializer.
class ReversedQuoted final : public StreamStringCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::text_compatible;
    }
    void write(std::ostream& out, std::string_view value, const Context&,
               const StreamStringServices&) const override {
        std::string reversed(value.rbegin(), value.rend());
        quoted_string()->write(out, reversed, Context{}, {});
    }
    std::string read(std::istream& in, const Context& c,
                     const StreamStringServices&) const override {
        auto value = quoted_string()->read(in, c, {});
        std::reverse(value.begin(), value.end());
        return value;
    }
};
void format_cases() {
    Record a, b;
    a.next = &b;
    b.next = &a;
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
    bin.value_components->roles[static_cast<std::size_t>(StreamStringRole::class_name)] =
        dictionary_string();
    bin.value_components->roles[static_cast<std::size_t>(StreamStringRole::schema)] =
        dictionary_string();
    THROWS(
        CompiledBinaryFormat(bin)); // decimal tokens cannot be concatenated in a positional stream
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
