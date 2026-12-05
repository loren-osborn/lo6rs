#include "fixture.hpp"

void collection_boundaries() {
    auto marked = marked_collection('[', '+', ']');
    CHECK(marked->boundaryContract().m_kind == StreamBoundaryKind::ENCLOSURE);
    CHECK(counted_collection(varuint_index())->boundaryContract().m_kind ==
          StreamBoundaryKind::ELEMENT_COUNT);
    THROWS(marked_collection('[', ']', ']'));
    CRecord a, b;
    a.next = &b;
    b.next = &a;
    auto bin = CBinaryConfiguration::dictionary();
    bin.m_revision = 2;
    bin.m_pCollectionComponent = marked;
    bin.m_pFieldComponent = escaped_terminator_field(';', '\\');
    CCompiledBinaryFormat custom(bin);
    std::stringstream document;
    custom.write_graph(document, a);
    auto graph = custom.read_graph_strict(document);
    check(dynamic_cast<CRecord&>(graph.root()));
    auto wire = CStreamConfiguration::native(StreamGrammar::WIRE);
    wire.m_pCollections = marked;
    CCompiledStreamFormat custom_wire(wire);
    std::stringstream bytes;
    custom_wire.write_graph(bytes, a);
    auto w = custom_wire.read_graph_strict(bytes);
    check(dynamic_cast<CRecord&>(w.root()));
    auto text = CStreamConfiguration::native(StreamGrammar::TEXT);
    text.m_pCollections = marked;
    THROWS(CCompiledStreamFormat(
        text)); // retained text discovery grammar cannot scan custom collection markers
    // Raw and descriptor-directed collection paths use the same contract.
    CContext c;
    c.m_pStreamCollections = marked.get();
    using Nested = std::vector<std::vector<std::uint8_t>>;
    Nested v{{}, {static_cast<std::uint8_t>(']'), static_cast<std::uint8_t>('+')}, {0}};
    std::stringstream values;
    CCodec<Nested, CBinary>::write(values, v, c);
    CHECK(CCodec<Nested, CBinary>::read(values, c) == v);
    auto encoded = values.str();
    for (std::size_t n = 0; n < encoded.size(); ++n) {
        std::istringstream truncated(encoded.substr(0, n));
        THROWS((CCodec<Nested, CBinary>::read(truncated, c)));
    }
    std::istringstream bad("[?");
    THROWS((CCodec<Nested, CBinary>::read(bad, c)));
    c.m_maxCollection = 2;
    std::istringstream too_many(encoded);
    THROWS((CCodec<Nested, CBinary>::read(too_many, c)));
    std::istringstream wrong_size("[+a]");
    THROWS((CCodec<std::array<std::uint8_t, 2>, CBinary>::read(wrong_size, c)));
    std::istringstream extra("[+a+b]");
    THROWS((CCodec<std::optional<std::uint8_t>, CBinary>::read(extra, c)));
}
