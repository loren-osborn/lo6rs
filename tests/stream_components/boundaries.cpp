#include "fixture.hpp"

// Shared boundary contracts and reusable payload framing, independent of CType.
class CUnboundedString final : public stream_detail::CLegacyStringCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::TEXT_COMPATIBLE;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::REMAINING_EXTENT};
    }
    void write(std::ostream& out, std::string_view v, const CContext&,
               const CStreamStringServices&) const override {
        out << v;
    }
    std::string read(std::istream& in, const CContext&,
                     const CStreamStringServices&) const override {
        return {std::istreambuf_iterator<char>(in), {}};
    }
};
class CMissingContinuation final : public CStreamFieldCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::SUPPORTED;
    }
    void write(std::ostream&, const CContext&,
               const std::function<void(std::ostream&)>&) const override {}
    void read(std::istream&, const CContext&,
              const std::function<void(std::istream&)>&) const override {}
    void skip(std::istream&, const CContext&) const override {}
};
class CUnboundedIndex final : public stream_detail::CLegacyIndexCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::TEXT_COMPATIBLE;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::SCHEMA_EXTENT};
    }
    void write(std::ostream& out, std::size_t n) const override {
        out << n;
    }
    std::size_t read(std::istream& in) const override {
        std::size_t n{};
        in >> n;
        return n;
    }
};
void boundaries() {
    LO6RS_TEST_CHECK(network_index32()->boundaryContract().m_fixedBytes == 4);
    LO6RS_TEST_CHECK(varuint_index()->boundaryContract().m_kind == StreamBoundaryKind::INTRINSIC);
    LO6RS_TEST_CHECK(decimal_integer()->boundaryContract().m_kind ==
                     StreamBoundaryKind::GRAMMAR_SEPARATOR);
    LO6RS_TEST_CHECK(little_endian_integer()->boundaryContract().m_kind ==
                     StreamBoundaryKind::SCHEMA_EXTENT);
    LO6RS_TEST_CHECK(quoted_string()->boundaryContract().m_kind == StreamBoundaryKind::ENCLOSURE);
    LO6RS_TEST_CHECK(terminated_string()->boundaryContract().m_kind ==
                     StreamBoundaryKind::TERMINATOR);
    LO6RS_TEST_CHECK(length_prefixed_string(network_index32())->boundaryContract().m_kind ==
                     StreamBoundaryKind::BYTE_LENGTH_PREFIX);
    LO6RS_TEST_CHECK(positional_field()->boundaryContract().m_kind ==
                     StreamBoundaryKind::DELEGATED);
    LO6RS_TEST_CHECK(length_framed_field(network_index32())->boundaryContract().m_kind ==
                     StreamBoundaryKind::BYTE_LENGTH_PREFIX);
    CContext c;
    auto config = CStreamValueConfiguration::packed();
    config.m_pStrings = std::make_shared<CUnboundedString>();
    LO6RS_TEST_THROWS(
        CCompiledStreamValues(config, StreamDocumentKind::BINARY, StreamPoolAvailability::ABSENT));
    config = CStreamValueConfiguration::text();
    config.m_pStrings = std::make_shared<CUnboundedString>();
    LO6RS_TEST_THROWS(
        CCompiledStreamValues(config, StreamDocumentKind::TEXT, StreamPoolAvailability::ABSENT));
    // The same frame can delimit a raw string, integer, or arbitrary payload.
    auto frame_ptr = escaped_terminator_field(';', '\\');
    auto strings_ptr = framed_string(frame_ptr);
    auto integers_ptr = framed_integer(decimal_integer(), frame_ptr);
    auto shape = CStreamIntegerShape{4, StreamSignedness::SIGNED_VALUE};
    std::stringstream stream;
    const std::string original("a;\\b\0", 5);
    strings_ptr->write(stream, original, c, {});
    integers_ptr->write(stream, 12, shape);
    integers_ptr->write(stream, 34, shape);
    LO6RS_TEST_CHECK(strings_ptr->read(stream, c, {}) == original);
    LO6RS_TEST_CHECK(integers_ptr->read(stream, shape) == 12 &&
                     integers_ptr->read(stream, shape) == 34);
    LO6RS_TEST_CHECK(stream.rdbuf()->sgetc() == EOF);
    std::stringstream skip;
    strings_ptr->write(skip, original, c, {});
    integers_ptr->write(skip, 56, shape);
    frame_ptr->skip(skip, c);
    LO6RS_TEST_CHECK(integers_ptr->read(skip, shape) == 56);
    std::istringstream malformed("bad\\q;");
    LO6RS_TEST_THROWS(frame_ptr->skip(malformed, c));
    std::istringstream truncated("bad\\");
    LO6RS_TEST_THROWS(frame_ptr->skip(truncated, c));
    LO6RS_TEST_THROWS(escaped_terminator_field(';', ';'));
    auto fixed_ptr = fixed_byte_field(3);
    auto fixed_string_ptr = framed_string(fixed_ptr);
    std::stringstream bytes;
    fixed_string_ptr->write(bytes, "abc", c, {});
    fixed_string_ptr->write(bytes, "def", c, {});
    LO6RS_TEST_CHECK(bytes.str() == "abcdef");
    fixed_ptr->skip(bytes, c);
    LO6RS_TEST_CHECK(fixed_string_ptr->read(bytes, c, {}) == "def");
    LO6RS_TEST_THROWS(fixed_string_ptr->write(bytes, "ab", c, {}));
    LO6RS_TEST_THROWS(fixed_string_ptr->write(bytes, "abcd", c, {}));
    std::istringstream short_fixed("ab");
    LO6RS_TEST_THROWS(fixed_ptr->skip(short_fixed, c));
    auto limited = c;
    limited.limits().m_maxString = 2;
    std::istringstream oversized("abc;");
    LO6RS_TEST_THROWS(strings_ptr->read(oversized, limited, {}));
    auto terminal_ptr = terminator_field(';');
    auto raw_ptr = framed_string(terminal_ptr);
    LO6RS_TEST_THROWS(raw_ptr->write(bytes, "a;b", c, {}));
    std::istringstream partial("abc;");
    LO6RS_TEST_THROWS(terminal_ptr->read(partial, c, [](std::istream& in) { (void)in.get(); }));
    auto q_ptr = quoted_field();
    auto framed_decimal_ptr = framed_integer(decimal_integer(), q_ptr);
    std::stringstream quoted;
    framed_decimal_ptr->write(quoted, 123, shape);
    LO6RS_TEST_CHECK(quoted.str() == "\"123\"");
    LO6RS_TEST_CHECK(framed_decimal_ptr->read(quoted, shape) == 123);
    std::istringstream bad_quote("\"12 junk\"");
    LO6RS_TEST_THROWS(framed_decimal_ptr->read(bad_quote, shape));
    LO6RS_TEST_THROWS(framed_integer(decimal_integer(), positional_field()));
    LO6RS_TEST_THROWS(length_framed_field(std::make_shared<CUnboundedIndex>()));
    LO6RS_TEST_THROWS(counted_collection(std::make_shared<CUnboundedIndex>()));
    LO6RS_TEST_THROWS(length_prefixed_string(std::make_shared<CUnboundedIndex>()));
    auto no_callback_ptr = std::make_shared<CMissingContinuation>();
    auto bad_string_ptr = framed_string(no_callback_ptr);
    auto bad_int_ptr = framed_integer(decimal_integer(), no_callback_ptr);
    LO6RS_TEST_THROWS(bad_string_ptr->write(bytes, "x", c, {}));
    LO6RS_TEST_THROWS(bad_string_ptr->read(bytes, c, {}));
    LO6RS_TEST_THROWS(bad_int_ptr->write(bytes, 1, shape));
    LO6RS_TEST_THROWS(bad_int_ptr->read(bytes, shape));
    std::string alphabet;
    for (unsigned i = 0; i < 256; ++i)
        alphabet.push_back(static_cast<char>(i));
    std::stringstream all_bytes;
    strings_ptr->write(all_bytes, alphabet, c, {});
    LO6RS_TEST_CHECK(strings_ptr->read(all_bytes, c, {}) == alphabet);
    auto prefixed_ptr = framed_string(length_framed_field(decimal_index()));
    std::stringstream len;
    prefixed_ptr->write(len, alphabet, c, {});
    LO6RS_TEST_CHECK(prefixed_ptr->read(len, c, {}) == alphabet);
    // A custom framing strategy is exercised by the actual reflected traversal.
    config = CStreamValueConfiguration::packed();
    config.m_pStrings = strings_ptr;
    config.m_pIntegers = integers_ptr;
    auto bin = CBinaryConfiguration::packed();
    bin.m_valueComponents = config;
    CCompiledBinaryFormat custom(bin);
    CRecord a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    std::stringstream document;
    custom.writeGraph(document, a);
    auto graph = custom.readGraphStrict(document);
    auto& r = dynamic_cast<CRecord&>(graph.root());
    LO6RS_TEST_CHECK(r.m_words == a.m_words && r.m_samples == a.m_samples &&
                     r.m_number == a.m_number && r.m_pNext->m_pNext == &r);
}
