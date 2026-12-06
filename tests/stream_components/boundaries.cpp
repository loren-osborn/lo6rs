#include "fixture.hpp"

// Shared boundary contracts and reusable payload framing, independent of CType.
class CUnboundedString final : public CStreamStringCodec {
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
    std::string read(std::istream& in, const CContext&, const CStreamStringServices&) const override {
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
class CUnboundedIndex final : public CStreamIndexCodec {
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
    CHECK(network_index32()->boundaryContract().m_fixedBytes == 4);
    CHECK(varuint_index()->boundaryContract().m_kind == StreamBoundaryKind::INTRINSIC);
    CHECK(decimal_integer()->boundaryContract().m_kind == StreamBoundaryKind::GRAMMAR_SEPARATOR);
    CHECK(little_endian_integer()->boundaryContract().m_kind == StreamBoundaryKind::SCHEMA_EXTENT);
    CHECK(quoted_string()->boundaryContract().m_kind == StreamBoundaryKind::ENCLOSURE);
    CHECK(terminated_string()->boundaryContract().m_kind == StreamBoundaryKind::TERMINATOR);
    CHECK(length_prefixed_string(network_index32())->boundaryContract().m_kind ==
          StreamBoundaryKind::BYTE_LENGTH_PREFIX);
    CHECK(positional_field()->boundaryContract().m_kind == StreamBoundaryKind::DELEGATED);
    CHECK(length_framed_field(network_index32())->boundaryContract().m_kind ==
          StreamBoundaryKind::BYTE_LENGTH_PREFIX);
    CContext c;
    auto config = CStreamValueConfiguration::packed();
    config.m_pStrings = std::make_shared<CUnboundedString>();
    THROWS(
        CCompiledStreamValues(config, StreamDocumentKind::BINARY, StreamPoolAvailability::ABSENT));
    config = CStreamValueConfiguration::text();
    config.m_pStrings = std::make_shared<CUnboundedString>();
    THROWS(CCompiledStreamValues(config, StreamDocumentKind::TEXT, StreamPoolAvailability::ABSENT));
    // The same frame can delimit a raw string, integer, or arbitrary payload.
    auto frame = escaped_terminator_field(';', '\\');
    auto strings = framed_string(frame);
    auto integers = framed_integer(decimal_integer(), frame);
    auto shape = CStreamIntegerShape{4, StreamSignedness::SIGNED_VALUE};
    std::stringstream stream;
    const std::string original("a;\\b\0", 5);
    strings->write(stream, original, c, {});
    integers->write(stream, 12, shape);
    integers->write(stream, 34, shape);
    CHECK(strings->read(stream, c, {}) == original);
    CHECK(integers->read(stream, shape) == 12 && integers->read(stream, shape) == 34);
    CHECK(stream.rdbuf()->sgetc() == EOF);
    std::stringstream skip;
    strings->write(skip, original, c, {});
    integers->write(skip, 56, shape);
    frame->skip(skip, c);
    CHECK(integers->read(skip, shape) == 56);
    std::istringstream malformed("bad\\q;");
    THROWS(frame->skip(malformed, c));
    std::istringstream truncated("bad\\");
    THROWS(frame->skip(truncated, c));
    THROWS(escaped_terminator_field(';', ';'));
    auto fixed = fixed_byte_field(3);
    auto fixed_string = framed_string(fixed);
    std::stringstream bytes;
    fixed_string->write(bytes, "abc", c, {});
    fixed_string->write(bytes, "def", c, {});
    CHECK(bytes.str() == "abcdef");
    fixed->skip(bytes, c);
    CHECK(fixed_string->read(bytes, c, {}) == "def");
    THROWS(fixed_string->write(bytes, "ab", c, {}));
    THROWS(fixed_string->write(bytes, "abcd", c, {}));
    std::istringstream short_fixed("ab");
    THROWS(fixed->skip(short_fixed, c));
    auto limited = c;
    limited.m_maxString = 2;
    std::istringstream oversized("abc;");
    THROWS(strings->read(oversized, limited, {}));
    auto terminal = terminator_field(';');
    auto raw = framed_string(terminal);
    THROWS(raw->write(bytes, "a;b", c, {}));
    std::istringstream partial("abc;");
    THROWS(terminal->read(partial, c, [](std::istream& in) { (void)in.get(); }));
    auto q = quoted_field();
    auto framed_decimal = framed_integer(decimal_integer(), q);
    std::stringstream quoted;
    framed_decimal->write(quoted, 123, shape);
    CHECK(quoted.str() == "\"123\"");
    CHECK(framed_decimal->read(quoted, shape) == 123);
    std::istringstream bad_quote("\"12 junk\"");
    THROWS(framed_decimal->read(bad_quote, shape));
    THROWS(framed_integer(decimal_integer(), positional_field()));
    THROWS(length_framed_field(std::make_shared<CUnboundedIndex>()));
    THROWS(counted_collection(std::make_shared<CUnboundedIndex>()));
    THROWS(length_prefixed_string(std::make_shared<CUnboundedIndex>()));
    auto no_callback = std::make_shared<CMissingContinuation>();
    auto bad_string = framed_string(no_callback);
    auto bad_int = framed_integer(decimal_integer(), no_callback);
    THROWS(bad_string->write(bytes, "x", c, {}));
    THROWS(bad_string->read(bytes, c, {}));
    THROWS(bad_int->write(bytes, 1, shape));
    THROWS(bad_int->read(bytes, shape));
    std::string alphabet;
    for (unsigned i = 0; i < 256; ++i)
        alphabet.push_back(static_cast<char>(i));
    std::stringstream all_bytes;
    strings->write(all_bytes, alphabet, c, {});
    CHECK(strings->read(all_bytes, c, {}) == alphabet);
    auto prefixed = framed_string(length_framed_field(decimal_index()));
    std::stringstream len;
    prefixed->write(len, alphabet, c, {});
    CHECK(prefixed->read(len, c, {}) == alphabet);
    // A custom framing strategy is exercised by the actual reflected traversal.
    config = CStreamValueConfiguration::packed();
    config.m_pStrings = strings;
    config.m_pIntegers = integers;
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
    CHECK(r.m_words == a.m_words && r.m_samples == a.m_samples && r.m_number == a.m_number &&
          r.m_pNext->m_pNext == &r);
}
