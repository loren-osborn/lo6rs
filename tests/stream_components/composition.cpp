#include "fixture.hpp"

// Consumer-defined piece: no new core enum, dispatch branch or serializer.
class CReversedQuoted final : public stream_detail::CLegacyStringCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::TEXT_COMPATIBLE;
    }
    void write(std::ostream& out, std::string_view value, const CContext&,
               const CStreamStringServices&) const override {
        std::string reversed(value.rbegin(), value.rend());
        quoted_string()->write(out, reversed, CContext{}, {});
    }
    std::string read(std::istream& in, const CContext& c,
                     const CStreamStringServices&) const override {
        auto value = quoted_string()->read(in, c, {});
        std::reverse(value.begin(), value.end());
        return value;
    }
};
void format_cases() {
    CRecord a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    for (auto grammar : {StreamGrammar::TEXT, StreamGrammar::WIRE}) {
        auto config = CStreamConfiguration::native(grammar);
        CCompiledStreamFormat f(config);
        std::ostringstream expected;
        write_graph(expected, a,
                    grammar == StreamGrammar::TEXT ? format<CText>() : format<CWire>());
        std::stringstream actual;
        f.writeGraph(actual, a);
        LO6RS_TEST_CHECK(actual.str() == expected.str());
        auto graph = f.readGraphStrict(actual);
        check(dynamic_cast<CRecord&>(graph.root()));
    }
    auto config = CStreamConfiguration::native(StreamGrammar::TEXT);
    config.m_values.m_pStrings = std::make_shared<CReversedQuoted>();
    CCompiledStreamFormat custom(config);
    std::stringstream text;
    custom.writeGraph(text, a);
    LO6RS_TEST_CHECK(text.str().find("detaeper") != std::string::npos);
    auto graph = custom.readGraphStrict(text);
    check(dynamic_cast<CRecord&>(graph.root()));
    // Binary grammar can use the very same consumer-defined textual piece.
    auto bin = CBinaryConfiguration::dictionary();
    bin.m_revision = 2;
    bin.m_valueComponents = config.m_values;
    // Schema roles continue to use their dictionary-specific bindings.
    bin.m_valueComponents->m_roles[static_cast<std::size_t>(StreamStringRole::CLASS_NAME)] =
        dictionary_string();
    bin.m_valueComponents->m_roles[static_cast<std::size_t>(StreamStringRole::SCHEMA)] =
        dictionary_string();
    LO6RS_TEST_THROWS(
        CCompiledBinaryFormat(bin)); // decimal tokens cannot be concatenated in a positional stream
    bin.m_valueComponents->m_pIntegers = delimited_decimal_integer();
    CCompiledBinaryFormat hybrid(bin);
    std::stringstream data;
    hybrid.writeGraph(data, a);
    LO6RS_TEST_CHECK(data.str().find("detaeper") != std::string::npos);
    auto h = hybrid.readGraphStrict(data);
    check(dynamic_cast<CRecord&>(h.root()));
    // Externally identified bare streams may also use custom representations.
    auto bare = CBinaryConfiguration::packed();
    bare.m_valueComponents = CStreamValueConfiguration::packed();
    bare.m_valueComponents->m_pStrings = length_prefixed_string(network_index32());
    bare.m_pCountComponent = network_index32();
    CCompiledBinaryFormat external(bare);
    std::stringstream bare_data;
    external.writeGraph(bare_data, a);
    auto bare_graph = external.readGraphStrict(bare_data);
    check(dynamic_cast<CRecord&>(bare_graph.root()));
    auto bad = CBinaryConfiguration::dictionary();
    bad.m_valueComponents = config.m_values;
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(bad)); // never mislabel a custom layout as revision 1
}
