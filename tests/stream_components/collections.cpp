#include "fixture.hpp"

void collection_boundaries() {
    auto marked_ptr = marked_collection('[', '+', ']');
    LO6RS_TEST_CHECK(marked_ptr->boundaryContract().m_kind == StreamBoundaryKind::ENCLOSURE);
    LO6RS_TEST_CHECK(counted_collection(varuint_index())->boundaryContract().m_kind ==
                     StreamBoundaryKind::ELEMENT_COUNT);
    LO6RS_TEST_THROWS(marked_collection('[', ']', ']'));
    CRecord a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    auto bin = CBinaryConfiguration::dictionary();
    bin.m_revision = 2;
    bin.m_pCollectionComponent = marked_ptr;
    bin.m_pFieldComponent = escaped_terminator_field(';', '\\');
    CCompiledBinaryFormat custom(bin);
    std::stringstream document;
    custom.writeGraph(document, a);
    auto graph = custom.readGraphStrict(document);
    check(dynamic_cast<CRecord&>(graph.root()));
    auto wire = CStreamConfiguration::native(StreamGrammar::WIRE);
    wire.m_pCollections = marked_ptr;
    CCompiledStreamFormat custom_wire(wire);
    std::stringstream bytes;
    custom_wire.writeGraph(bytes, a);
    auto w = custom_wire.readGraphStrict(bytes);
    check(dynamic_cast<CRecord&>(w.root()));
    auto text = CStreamConfiguration::native(StreamGrammar::TEXT);
    text.m_pCollections = marked_ptr;
    LO6RS_TEST_THROWS(CCompiledStreamFormat(
        text)); // retained text discovery grammar cannot scan custom collection markers
    // Raw and descriptor-directed collection paths use the same contract.
    CContext c;
    lo6rs::serialization::detail::context_execution(c).m_pStreamCollections = marked_ptr.get();
    using Nested = std::vector<std::vector<std::uint8_t>>;
    Nested v{{}, {static_cast<std::uint8_t>(']'), static_cast<std::uint8_t>('+')}, {0}};
    std::stringstream values;
    CCodec<Nested, CBinary>::write(values, v, c);
    LO6RS_TEST_CHECK(CCodec<Nested, CBinary>::read(values, c) == v);
    auto encoded = values.str();
    for (std::size_t n = 0; n < encoded.size(); ++n) {
        std::istringstream truncated(encoded.substr(0, n));
        LO6RS_TEST_THROWS((CCodec<Nested, CBinary>::read(truncated, c)));
    }
    std::istringstream bad("[?");
    LO6RS_TEST_THROWS((CCodec<Nested, CBinary>::read(bad, c)));
    c.limits().m_maxCollection = 2;
    std::istringstream too_many(encoded);
    LO6RS_TEST_THROWS((CCodec<Nested, CBinary>::read(too_many, c)));
    std::istringstream wrong_size("[+a]");
    LO6RS_TEST_THROWS((CCodec<std::array<std::uint8_t, 2>, CBinary>::read(wrong_size, c)));
    std::istringstream extra("[+a+b]");
    LO6RS_TEST_THROWS((CCodec<std::optional<std::uint8_t>, CBinary>::read(extra, c)));
}
