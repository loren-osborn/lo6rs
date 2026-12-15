#include <lo6rs/stream/bit_components.hpp>
#include <lo6rs/stream/base64.hpp>
#include <lo6rs/stream/framed_values.hpp>
#include <array>
#include <iostream>

using namespace lo6rs::serialization;
namespace {
constexpr auto MSB = StreamBitOrder::MOST_SIGNIFICANT_FIRST;
constexpr auto LSB = StreamBitOrder::LEAST_SIGNIFICANT_FIRST;
constexpr auto HIGH = StreamValueBitOrder::MOST_SIGNIFICANT_FIRST;
constexpr auto LOW = StreamValueBitOrder::LEAST_SIGNIFICANT_FIRST;
constexpr auto ZERO = StreamPaddingBit::ZERO;
constexpr auto OK = StreamBitError::NONE;
void check(bool condition_bool, const char* message_ptr) {
    if (!condition_bool)
        throw std::runtime_error(message_ptr);
}
template <class Action> void rejects(Action action, const char* message_ptr) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error(message_ptr);
}

// A legacy byte codec cannot gain bit-awareness merely by declaring a bit extent.
class CBitDeclaredIndex final : public stream_detail::CLegacyIndexCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::FIXED_BITS, {}, 3};
    }
    void write(std::ostream&, std::size_t) const override {
        throw CLegacyException("unexpected write");
    }
    std::size_t read(std::istream&) const override {
        throw CLegacyException("unexpected read");
    }
};
class CBitDeclaredInteger final : public CStreamIntegerCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::FIXED_BITS, {}, 3};
    }
    lo6rs::CResult<std::monostate> writeImpl(std::ostream&, std::uint64_t, CStreamIntegerShape,
                                            lo6rs::CCallStackDebugContext& context) const override {
        LO6RS_FAIL(context, CError("unexpected write"));
    }
    lo6rs::CResult<std::uint64_t> readImpl(std::istream&, CStreamIntegerShape,
                                          lo6rs::CCallStackDebugContext& context) const override {
        LO6RS_FAIL(context, CError("unexpected read"));
    }
};

void boundaries() {
    const CBitUnsignedCodec small(3, HIGH);
    const auto boundary = small.boundaryContract();
    check(boundary.m_kind == StreamBoundaryKind::FIXED_BITS && boundary.m_fixedBits == 3 &&
              !boundary.m_fixedBytes && small.representation() == StreamRepresentation::BINARY_ONLY,
          "wrong fixed bit contract");
    validate_stream_boundary(boundary);
    const auto index_ptr = std::make_shared<CBitDeclaredIndex>();
    rejects([&] { (void)length_prefixed_string(index_ptr); }, "legacy string accepted bit count");
    rejects([&] { (void)length_framed_field(index_ptr); }, "legacy field accepted bit count");
    rejects([] { (void)framed_integer(std::make_shared<CBitDeclaredInteger>(), quoted_field()); },
            "legacy integer adapter accepted bit extent");
    rejects([&] { require_stream_index_boundary(boundary); }, "legacy index accepted bits");
    rejects([&] { require_stream_boundary(boundary, StreamBoundaryContext::PAYLOAD_FRAME); },
            "legacy payload accepted bits");
    rejects([] { validate_stream_boundary({StreamBoundaryKind::FIXED_BITS}); }, "missing bits");
    rejects([] { validate_stream_boundary({StreamBoundaryKind::FIXED_BITS, {}, 0}); }, "zero bits");
    rejects([] { validate_stream_boundary({StreamBoundaryKind::FIXED_BITS, 1, 8}); },
            "mixed units");
    rejects([] { validate_stream_boundary({StreamBoundaryKind::FIXED_BYTES, 1, 8}); },
            "mixed units");
    rejects([] { validate_stream_boundary({StreamBoundaryKind::INTRINSIC, {}, 8}); }, "stray bits");
    rejects([] { (void)CBitUnsignedCodec(0, HIGH); }, "zero width codec");
    rejects([] { (void)CBitUnsignedCodec(65, HIGH); }, "oversized codec");
    rejects([] { (void)CBitUnsignedCodec(3, static_cast<StreamValueBitOrder>(99)); }, "bad order");
}

void mixed() {
    const CBitUnsignedCodec first(3, HIGH), second(5, HIGH), last(6, LOW);
    std::array<std::byte, 7> bytes{};
    CBitWriter writer(bytes, 46, MSB);
    check(first.write(writer, 5) == OK && second.write(writer, 22) == OK, "packed codecs");
    write_aligned_payload(writer, 4,
                          [](std::ostream& out) { network_index32()->write(out, 0x12345678); });
    check(last.write(writer, 19) == OK && writer.finish(ZERO) == OK, "final codec");
    check(bytes == std::array{std::byte{0xb6}, std::byte{0x12}, std::byte{0x34}, std::byte{0x56},
                              std::byte{0x78}, std::byte{0xc8}, std::byte{0}},
          "mixed golden bytes");
    CBitReader reader(bytes, 46, MSB);
    std::uint64_t value = 0;
    check(first.read(reader, value) == OK && value == 5, "read first");
    check(second.skip(reader) == OK, "skip second");
    std::size_t decoded = 0;
    read_aligned_payload(reader, 4,
                         [&](std::istream& in) { decoded = network_index32()->read(in); });
    check(decoded == 0x12345678 && last.read(reader, value) == OK && value == 19 &&
              reader.verifyFinalPadding(ZERO) == OK,
          "read byte and bit codecs");
    CBitReader skipping(bytes, 46, MSB);
    check(first.skip(skipping) == OK && second.skip(skipping) == OK &&
              skipping.skipBits(32) == OK && last.read(skipping, value) == OK && value == 19,
          "independent skipping");
}

void errors() {
    const CBitUnsignedCodec small(3, HIGH), full(64, LOW);
    std::array<std::byte, 8> bytes{};
    CBitWriter writer(bytes, 64, LSB);
    check(small.write(writer, 8) == StreamBitError::VALUE_OUT_OF_RANGE && writer.position() == 0,
          "overflow changed writer");
    check(small.write(writer, 5) == OK, "initial bits");
    const auto original = bytes;
    bool called_bool = false;
    auto callback = [&](std::ostream& out) {
        called_bool = true;
        out.put('x');
    };
    rejects([&] { write_aligned_payload(writer, 1, callback); }, "unaligned bridge");
    check(!called_bool && writer.position() == 3 && bytes == original, "unaligned modified state");
    check(writer.alignToByte(ZERO) == OK, "align writer");
    rejects([&] { write_aligned_payload(writer, 8, callback); }, "over budget");
    check(!called_bool, "over budget invoked callback");
    const auto aligned = bytes;
    rejects([&] { write_aligned_payload(writer, 2, callback); }, "short write accepted");
    rejects([&] { write_aligned_payload(writer, 1, [](std::ostream& out) { out << "xx"; }); },
            "long write accepted");
    rejects(
        [&] {
            write_aligned_payload(writer, 1, [](std::ostream& out) {
                out.put('x');
                throw CLegacyException("fail");
            });
        },
        "throw accepted");
    check(writer.position() == 8 && bytes == aligned, "failed write published bytes");
    check(full.write(writer, 0) == StreamBitError::OUT_OF_BOUNDS, "large field accepted");
    write_aligned_payload(writer, 0, [](std::ostream&) {});
    write_aligned_payload(writer, 1, callback);
    check(writer.finish(ZERO) == OK, "finish");
    called_bool = false;
    rejects([&] { write_aligned_payload(writer, 0, callback); }, "finished bridge accepted");
    check(!called_bool, "finished callback");
    CBitReader reader(bytes, 16, LSB);
    std::uint64_t value = 99;
    check(small.read(reader, value) == OK && value == 5, "initial read");
    auto read_callback = [&](std::istream& in) {
        called_bool = true;
        (void)in.get();
    };
    rejects([&] { read_aligned_payload(reader, 1, read_callback); }, "unaligned read");
    check(!called_bool && reader.position() == 3, "failed preflight consumed");
    check(reader.alignToByte(ZERO) == OK, "align reader");
    rejects([&] { read_aligned_payload(reader, 2, read_callback); }, "over budget read");
    check(!called_bool, "over budget callback");
    rejects([&] { read_aligned_payload(reader, 1, [](std::istream&) {}); }, "unconsumed read");
    rejects(
        [&] {
            read_aligned_payload(reader, 1, [](std::istream& in) {
                (void)in.get();
                (void)in.get();
            });
        },
        "overread");
    rejects(
        [&] {
            read_aligned_payload(reader, 1, [](std::istream& in) {
                (void)in.get();
                throw CLegacyException("fail");
            });
        },
        "throwing read");
    check(reader.position() == 8, "failed read consumed");
    read_aligned_payload(reader, 0, [](std::istream& in) {
        check(in.rdbuf()->sgetc() == EOF, "nonempty zero extent");
    });
    read_aligned_payload(reader, 1,
                         [](std::istream& in) { check(in.get() == 'x', "retry value"); });
    check(reader.remaining() == 0 && small.read(reader, value) == StreamBitError::OUT_OF_BOUNDS &&
              value == 5,
          "failed bit read modified value");
}

void invalid_and_full_width() {
    const CBitUnsignedCodec full(64, HIGH);
    std::array<std::byte, 8> bytes{};
    CBitWriter invalid_writer(bytes, 65, MSB);
    CBitReader invalid_reader(bytes, 65, MSB);
    rejects([&] { write_aligned_payload(invalid_writer, 0, [](std::ostream&) {}); },
            "invalid writer accepted");
    rejects([&] { read_aligned_payload(invalid_reader, 0, [](std::istream&) {}); },
            "invalid reader accepted");
    CBitWriter writer(bytes, 64, MSB);
    check(full.write(writer, UINT64_MAX) == OK && writer.finish(ZERO) == OK, "full width write");
    CBitReader reader(bytes, 64, MSB);
    std::uint64_t value = 0;
    check(full.read(reader, value) == OK && value == UINT64_MAX, "full width read");
    check(full.skip(reader) == StreamBitError::OUT_OF_BOUNDS && reader.position() == 64,
          "failed skip consumed bits");
    CBitReader partial(bytes, 7, MSB);
    std::span<const std::byte> view(bytes);
    check(partial.peekBytes(1, view) == StreamBitError::OUT_OF_BOUNDS && view.size() == 8 &&
              partial.position() == 0,
          "peek changed output on error");
}

void nested_frame() {
    // An unchanged byte-oriented frame can occupy a bounded aligned window.
    const CBitUnsignedCodec tag(4, HIGH);
    std::array<std::byte, 16> bytes{};
    const auto frame_ptr = base64_field(quoted_field());
    const auto integer_ptr = framed_integer(little_endian_integer(), frame_ptr);
    const CStreamIntegerShape shape{4, StreamSignedness::UNSIGNED_VALUE};
    CBitWriter writer(bytes, 92, MSB);
    check(tag.write(writer, 7) == OK && writer.alignToByte(ZERO) == OK, "tag alignment");
    write_aligned_payload(writer, 10,
                          [&](std::ostream& out) { integer_ptr->write(out, 123456, shape); });
    check(tag.write(writer, 9) == OK && writer.finish(ZERO) == OK, "trailing tag");
    CBitReader reader(bytes, 92, MSB);
    std::uint64_t value = 0;
    check(tag.read(reader, value) == OK && value == 7 && reader.alignToByte(ZERO) == OK,
          "read tag");
    read_aligned_payload(reader, 10, [&](std::istream& in) {
        check(integer_ptr->read(in, shape) == 123456, "nested integer");
    });
    check(tag.read(reader, value) == OK && value == 9 && reader.verifyFinalPadding(ZERO) == OK,
          "trailing tag");
}
} // namespace

int main() {
    try {
        boundaries();
        mixed();
        errors();
        invalid_and_full_width();
        nested_frame();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
