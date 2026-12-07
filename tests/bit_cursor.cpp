#include <lo6rs/stream/bit_cursor.hpp>
#include <array>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <type_traits>

using namespace lo6rs::serialization;

namespace {
void check(bool condition_bool, const char* message_ptr) {
    if (!condition_bool) {
        std::cerr << message_ptr << '\n';
        std::abort();
    }
}
constexpr auto MSB = StreamBitOrder::MOST_SIGNIFICANT_FIRST;
constexpr auto LSB = StreamBitOrder::LEAST_SIGNIFICANT_FIRST;
constexpr auto HIGH = StreamValueBitOrder::MOST_SIGNIFICANT_FIRST;
constexpr auto LOW = StreamValueBitOrder::LEAST_SIGNIFICANT_FIRST;
constexpr auto ZERO = StreamPaddingBit::ZERO;
constexpr auto ONE = StreamPaddingBit::ONE;
constexpr auto OK = StreamBitError::NONE;

void mixed_operations() {
    std::array bytes{std::byte{0xff}, std::byte{0xff}, std::byte{0xff}, std::byte{0xee}};
    CBitWriter writer(bytes, 21, MSB);
    check(writer.writeBits(5, 3, HIGH) == OK, "write three bits");
    check(writer.writeBits(0x16, 5, HIGH) == OK, "write five bits");
    const std::array payload{std::byte{0x82}};
    check(writer.writeBytes(payload) == OK, "aligned byte write");
    check(writer.writeBits(0x1a, 5, HIGH) == OK, "write final five bits");
    check(writer.position() == 21 && writer.remaining() == 0, "wrong extent");
    check(writer.finish(ONE) == OK, "finish with one padding");
    check(bytes == std::array{std::byte{0xb6}, std::byte{0x82}, std::byte{0xd7}, std::byte{0xee}},
          "wrong bytes or trailing byte overwritten");
    check(writer.writeBits(0, 0, HIGH) == StreamBitError::FINISHED, "write after finish");
    check(writer.finish(ZERO) == StreamBitError::FINISHED, "finish twice");
    CBitReader reader(bytes, 21, MSB);
    std::uint64_t value = 0;
    std::array<std::byte, 1> decoded{};
    check(reader.readBits(value, 3, HIGH) == OK && value == 5, "read three bits");
    check(reader.readBits(value, 5, HIGH) == OK && value == 0x16, "read five bits");
    check(reader.readBytes(decoded) == OK && decoded == payload, "aligned byte read");
    check(reader.readBits(value, 5, HIGH) == OK && value == 0x1a, "read last five bits");
    check(reader.verifyFinalPadding(ONE) == OK, "valid final padding rejected");
    check(reader.verifyFinalPadding(ZERO) == StreamBitError::INVALID_PADDING,
          "wrong final padding accepted");
    check(reader.readBits(value, 1, HIGH) == StreamBitError::OUT_OF_BOUNDS && value == 0x1a,
          "read past meaningful extent");
}

void ordering() {
    // Three-bit 6 = 110 in high-to-low significance, 011 in low-to-high.
    for (const auto packing : {MSB, LSB}) {
        for (const auto significance : {HIGH, LOW}) {
            std::array<std::byte, 1> bytes{};
            CBitWriter writer(bytes, 3, packing);
            check(writer.writeBits(6, 3, significance) == OK && writer.finish(ZERO) == OK,
                  "ordered write");
            const auto expected = packing == MSB ? (significance == HIGH ? 0xc0 : 0x60)
                                                 : (significance == HIGH ? 0x03 : 0x06);
            check(bytes[0] == static_cast<std::byte>(expected), "ordering mismatch");
            CBitReader reader(bytes, 3, packing);
            std::uint64_t value = 0;
            check(reader.readBits(value, 3, significance) == OK && value == 6 &&
                      reader.verifyFinalPadding(ZERO) == OK,
                  "ordered read");
        }
    }
}

void packed_fields() {
    std::array<std::byte, 2> bytes{};
    CBitWriter writer(bytes, 15, MSB);
    check(writer.writeBits(1, 1, HIGH) == OK && writer.writeBits(5, 3, HIGH) == OK &&
              writer.writeBits(19, 5, HIGH) == OK && writer.writeBits(25, 6, HIGH) == OK &&
              writer.finish(ZERO) == OK,
          "packed field write");
    check(bytes == std::array{std::byte{0xd9}, std::byte{0xb2}}, "packed field golden bytes");
    CBitReader reader(bytes, 15, MSB);
    std::uint64_t value = 0;
    check(reader.readBits(value, 1, HIGH) == OK && value == 1, "packed Boolean");
    check(reader.readBits(value, 3, HIGH) == OK && value == 5, "packed enum");
    check(reader.readBits(value, 5, HIGH) == OK && value == 19, "packed cross-byte field");
    check(reader.readBits(value, 6, HIGH) == OK && value == 25 &&
              reader.verifyFinalPadding(ZERO) == OK,
          "packed final field");
}

void crossing_boundaries() {
    constexpr auto MAX = std::numeric_limits<std::uint64_t>::max();
    constexpr std::uint64_t PATTERN = 0x123456789abcdef0ULL;
    for (const auto packing : {MSB, LSB}) {
        for (const auto significance : {HIGH, LOW}) {
            for (unsigned offset = 0; offset < 8; ++offset) {
                for (unsigned width = 0; width <= 64; ++width) {
                    std::array<std::byte, 9> bytes{};
                    const auto extent = static_cast<std::size_t>(offset + width);
                    CBitWriter writer(bytes, extent, packing);
                    const auto value =
                        width == 64 ? PATTERN : PATTERN & ((std::uint64_t{1} << width) - 1);
                    check(writer.writeBits(0, offset, HIGH) == OK, "offset write");
                    check(writer.writeBits(value, width, significance) == OK,
                          "cross-boundary write");
                    check(writer.finish(ZERO) == OK, "cross-boundary finish");
                    CBitReader reader(bytes, extent, packing);
                    std::uint64_t decoded = MAX;
                    check(reader.readBits(decoded, offset, HIGH) == OK && decoded == 0,
                          "offset read");
                    check(reader.readBits(decoded, width, significance) == OK && decoded == value,
                          "cross-boundary read");
                    check(reader.position() == extent && reader.verifyFinalPadding(ZERO) == OK,
                          "cross-boundary extent");
                }
            }
        }
    }
    std::array<std::byte, 8> bytes{};
    CBitWriter writer(bytes, 64, MSB);
    check(writer.writeBits(MAX, 64, HIGH) == OK && writer.finish(ZERO) == OK, "uint64 max write");
    CBitReader reader(bytes, 64, MSB);
    std::uint64_t decoded = 0;
    check(reader.readBits(decoded, 64, HIGH) == OK && decoded == MAX, "uint64 max read");
}

void alignment_and_errors() {
    std::array bytes{std::byte{0xaa}, std::byte{0xbb}};
    const auto original = bytes;
    CBitWriter invalid(bytes, 17, MSB);
    CBitReader invalid_reader(bytes, 17, MSB);
    CBitWriter invalid_order(bytes, 16, static_cast<StreamBitOrder>(-1));
    std::uint64_t value = 99;
    check(invalid.writeBits(0, 1, HIGH) == StreamBitError::INVALID_EXTENT && bytes == original,
          "invalid writer extent");
    check(invalid_reader.readBits(value, 1, HIGH) == StreamBitError::INVALID_EXTENT && value == 99,
          "invalid reader extent");
    check(invalid_order.writeBits(0, 1, HIGH) == StreamBitError::INVALID_ORDER && bytes == original,
          "invalid packing order");
    CBitWriter writer(bytes, 12, MSB);
    check(writer.writeBits(8, 3, HIGH) == StreamBitError::VALUE_OUT_OF_RANGE, "overflow accepted");
    check(writer.writeBits(1, 0, HIGH) == StreamBitError::VALUE_OUT_OF_RANGE,
          "nonzero zero-width value accepted");
    check(writer.writeBits(0, 65, HIGH) == StreamBitError::INVALID_WIDTH, "invalid width accepted");
    check(writer.writeBits(0, 1, static_cast<StreamValueBitOrder>(-1)) ==
              StreamBitError::INVALID_ORDER,
          "invalid significance order accepted");
    check(writer.writeBits(0, 13, HIGH) == StreamBitError::OUT_OF_BOUNDS && bytes == original &&
              writer.position() == 0,
          "failed writes mutated buffer or position");
    check(writer.writeBits(2, 3, HIGH) == OK, "valid write after error");
    const std::array payload{std::byte{0x12}};
    const auto before_alignment = bytes;
    check(writer.writeBytes(payload) == StreamBitError::UNALIGNED && bytes == before_alignment &&
              writer.position() == 3,
          "unaligned byte write changed state");
    check(writer.alignToByte(ONE) == OK && writer.position() == 8 && bytes[0] == std::byte{0x5f},
          "internal alignment padding");
    check(writer.writeBytes(payload) == StreamBitError::OUT_OF_BOUNDS,
          "aligned byte write crossed bit extent");
    check(writer.writeBits(9, 4, HIGH) == OK && writer.finish(ZERO) == OK, "remaining write");
    CBitReader reader(bytes, 12, MSB);
    check(reader.verifyFinalPadding(ZERO) == StreamBitError::NOT_AT_END, "premature final check");
    check(reader.readBits(value, 13, HIGH) == StreamBitError::OUT_OF_BOUNDS && value == 99 &&
              reader.position() == 0,
          "failed read changed result or position");
    check(reader.readBits(value, 65, HIGH) == StreamBitError::INVALID_WIDTH, "invalid read width");
    check(reader.readBits(value, 3, HIGH) == OK && value == 2, "read valid value");
    std::array decoded{std::byte{0xab}};
    check(reader.readBytes(decoded) == StreamBitError::UNALIGNED && decoded[0] == std::byte{0xab},
          "unaligned byte read changed output");
    check(reader.alignToByte(ZERO) == StreamBitError::INVALID_PADDING && reader.position() == 3,
          "invalid padding consumed input");
    check(reader.alignToByte(ONE) == OK && reader.position() == 8, "alignment read");
    check(reader.readBytes(decoded) == StreamBitError::OUT_OF_BOUNDS &&
              decoded[0] == std::byte{0xab},
          "byte read crossed bound");
    check(reader.readBits(value, 4, HIGH) == OK && value == 9 &&
              reader.verifyFinalPadding(ZERO) == OK,
          "remaining read");
    CBitWriter short_writer(bytes, 3, LSB);
    check(short_writer.writeBits(1, 1, LOW) == OK, "short write");
    check(short_writer.alignToByte(ONE) == StreamBitError::OUT_OF_BOUNDS &&
              short_writer.position() == 1,
          "alignment crossed bound");
    check(short_writer.finish(static_cast<StreamPaddingBit>(-1)) ==
                  StreamBitError::INVALID_PADDING &&
              short_writer.position() == 1,
          "invalid finish padding");
    check(short_writer.finish(ONE) == OK && short_writer.position() == 1 &&
              bytes[0] == std::byte{0xff},
          "partial extent finish");
    CBitReader short_reader(bytes, 1, LSB);
    check(short_reader.alignToByte(ONE) == OK, "already aligned");
    check(short_reader.readBits(value, 1, LOW) == OK && value == 1, "short read");
    check(short_reader.alignToByte(ONE) == StreamBitError::OUT_OF_BOUNDS,
          "reader alignment crossed meaningful extent");
    check(short_reader.verifyFinalPadding(ONE) == OK, "short final padding");
}

void skip_and_overlap() {
    std::array bytes{std::byte{0x11}, std::byte{0x22}, std::byte{0x33}, std::byte{0x44}};
    CBitWriter writer(bytes, 24, LSB);
    check(writer.writeBytes(std::span(bytes).subspan(1, 3)) == OK && writer.finish(ZERO) == OK,
          "overlapping byte write");
    check(bytes == std::array{std::byte{0x22}, std::byte{0x33}, std::byte{0x44}, std::byte{0x44}},
          "overlapping write corrupted data");
    CBitReader reader(bytes, 24, LSB);
    check(reader.skipBits(25) == StreamBitError::OUT_OF_BOUNDS && reader.position() == 0,
          "failed skip consumed bits");
    check(reader.skipBits(8) == OK, "skip one byte");
    check(reader.readBytes(std::span(bytes).first(2)) == OK && bytes[0] == std::byte{0x33} &&
              bytes[1] == std::byte{0x44},
          "overlapping byte read");
    check(reader.skipBits(0) == OK && reader.verifyFinalPadding(ZERO) == OK, "skip at end");
    CBitReader bit_reader(bytes, 8, MSB);
    std::uint64_t value = 0;
    check(bit_reader.skipBits(3) == OK && bit_reader.readBits(value, 5, HIGH) == OK && value == 19,
          "skip at a bit boundary");
}

void empty_extent() {
    CBitWriter writer({}, 0, MSB);
    CBitReader reader({}, 0, MSB);
    std::uint64_t value = 99;
    check(writer.writeBits(0, 0, HIGH) == OK && writer.writeBytes({}) == OK &&
              writer.alignToByte(ZERO) == OK && writer.finish(ZERO) == OK,
          "empty write");
    check(reader.readBits(value, 0, HIGH) == OK && value == 0 && reader.readBytes({}) == OK &&
              reader.alignToByte(ZERO) == OK && reader.verifyFinalPadding(ZERO) == OK,
          "empty read");
    check(reader.readBits(value, 1, HIGH) == StreamBitError::OUT_OF_BOUNDS, "empty read past end");
}
} // namespace

static_assert(!std::is_copy_constructible_v<CBitWriter>);
static_assert(!std::is_copy_constructible_v<CBitReader>);

int main() {
    mixed_operations();
    ordering();
    packed_fields();
    crossing_boundaries();
    alignment_and_errors();
    skip_and_overlap();
    empty_extent();
}
