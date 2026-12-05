#include "fixture.hpp"

// Shared boundary contracts and reusable payload framing, independent of CType.
class UnboundedString final : public CStreamStringCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::text_compatible;
    }
    CStreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::remaining_extent};
    }
    void write(std::ostream& out, std::string_view v, const Context&,
               const CStreamStringServices&) const override {
        out << v;
    }
    std::string read(std::istream& in, const Context&, const CStreamStringServices&) const override {
        return {std::istreambuf_iterator<char>(in), {}};
    }
};
class MissingContinuation final : public CStreamFieldCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::supported;
    }
    void write(std::ostream&, const Context&,
               const std::function<void(std::ostream&)>&) const override {}
    void read(std::istream&, const Context&,
              const std::function<void(std::istream&)>&) const override {}
    void skip(std::istream&, const Context&) const override {}
};
class UnboundedIndex final : public CStreamIndexCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::text_compatible;
    }
    CStreamBoundary boundary_contract() const noexcept override {
        return {StreamBoundaryKind::schema_extent};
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
    CHECK(network_index32()->boundary_contract().fixed_bytes == 4);
    CHECK(varuint_index()->boundary_contract().kind == StreamBoundaryKind::intrinsic);
    CHECK(decimal_integer()->boundary_contract().kind == StreamBoundaryKind::grammar_separator);
    CHECK(little_endian_integer()->boundary_contract().kind == StreamBoundaryKind::schema_extent);
    CHECK(quoted_string()->boundary_contract().kind == StreamBoundaryKind::enclosure);
    CHECK(terminated_string()->boundary_contract().kind == StreamBoundaryKind::terminator);
    CHECK(length_prefixed_string(network_index32())->boundary_contract().kind ==
          StreamBoundaryKind::byte_length_prefix);
    CHECK(positional_field()->boundary_contract().kind == StreamBoundaryKind::delegated);
    CHECK(length_framed_field(network_index32())->boundary_contract().kind ==
          StreamBoundaryKind::byte_length_prefix);
    Context c;
    auto config = CStreamValueConfiguration::packed();
    config.strings = std::make_shared<UnboundedString>();
    THROWS(
        CCompiledStreamValues(config, StreamDocumentKind::binary, StreamPoolAvailability::absent));
    config = CStreamValueConfiguration::text();
    config.strings = std::make_shared<UnboundedString>();
    THROWS(CCompiledStreamValues(config, StreamDocumentKind::text, StreamPoolAvailability::absent));
    // The same frame can delimit a raw string, integer, or arbitrary payload.
    auto frame = escaped_terminator_field(';', '\\');
    auto strings = framed_string(frame);
    auto integers = framed_integer(decimal_integer(), frame);
    auto shape = CStreamIntegerShape{4, StreamSignedness::signed_value};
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
    limited.max_string = 2;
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
    THROWS(length_framed_field(std::make_shared<UnboundedIndex>()));
    THROWS(counted_collection(std::make_shared<UnboundedIndex>()));
    THROWS(length_prefixed_string(std::make_shared<UnboundedIndex>()));
    auto no_callback = std::make_shared<MissingContinuation>();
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
    config.strings = strings;
    config.integers = integers;
    auto bin = CBinaryConfiguration::packed();
    bin.value_components = config;
    CCompiledBinaryFormat custom(bin);
    Record a, b;
    a.next = &b;
    b.next = &a;
    std::stringstream document;
    custom.write_graph(document, a);
    auto graph = custom.read_graph_strict(document);
    auto& r = dynamic_cast<Record&>(graph.root());
    CHECK(r.words == a.words && r.samples == a.samples && r.number == a.number &&
          r.next->next == &r);
}
