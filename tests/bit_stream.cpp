#include <lo6rs/stream/bit_stream.hpp>
#include <array>
#include <cstdlib>
#include <iostream>
#include <sstream>

using namespace lo6rs::serialization;
namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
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

class CNonseekableInput final : public std::stringbuf {
public:
    explicit CNonseekableInput(std::string bytes)
        : std::stringbuf(std::move(bytes), std::ios::in) {}

protected:
    pos_type seekoff(off_type, std::ios_base::seekdir, std::ios_base::openmode) override {
        return pos_type(off_type(-1));
    }
    pos_type seekpos(pos_type, std::ios_base::openmode) override {
        return pos_type(off_type(-1));
    }
};
class CRejectOutput final : public std::streambuf {
protected:
    int_type overflow(int_type) override {
        return traits_type::eof();
    }
};

void cross_check() {
    for (const auto packing : {MSB, LSB})
        for (const auto significance : {HIGH, LOW})
            for (unsigned offset = 0; offset < 8; ++offset)
                for (unsigned width = 0; width <= 64; ++width) {
                    const auto extent = static_cast<std::size_t>(offset + width);
                    const auto value =
                        width == 0 ? 0 : UINT64_C(0xabcdef1234567890) >> (64 - width);
                    std::array<std::byte, 9> expected{};
                    CBitWriter memory(expected, extent, packing);
                    std::ostringstream output;
                    CStreamBitWriter writer(output, extent, packing);
                    check(memory.writeBits(0, offset, HIGH) == OK &&
                              memory.writeBits(value, width, significance) == OK &&
                              memory.finish(ONE) == OK,
                          "memory fixture");
                    check(writer.writeBits(0, offset, HIGH) == OK &&
                              writer.writeBits(value, width, significance) == OK &&
                              writer.finish(ONE) == OK && writer.position() == extent,
                          "stream write");
                    const auto count = (extent + 7) / 8;
                    check(output.str() ==
                              std::string(reinterpret_cast<const char*>(expected.data()), count),
                          "stream differs from memory");
                    CNonseekableInput buffer(output.str() + "!");
                    std::istream input(&buffer);
                    CStreamBitReader reader(input, extent, packing);
                    std::uint64_t decoded = 99;
                    check(reader.skipBits(offset) == OK &&
                              reader.readBits(decoded, width, significance) == OK &&
                              decoded == value && reader.verifyFinalPadding(ONE) == OK &&
                              input.get() == '!',
                          "stream read or overread");
                }
}
void mixed_and_errors() {
    std::ostringstream output;
    CStreamBitWriter writer(output, 21, MSB);
    const std::array bytes{std::byte{0x82}};
    check(writer.writeBits(8, 3, HIGH) == StreamBitError::VALUE_OUT_OF_RANGE &&
              writer.position() == 0,
          "bad value changed position");
    check(writer.writeBits(5, 3, HIGH) == OK && output.str().empty(), "partial byte published");
    check(writer.writeBytes(bytes) == StreamBitError::UNALIGNED && writer.position() == 3,
          "unaligned write accepted");
    check(writer.alignToByte(ZERO) == OK && writer.writeBytes(bytes) == OK &&
              writer.writeBits(26, 5, HIGH) == OK && writer.finish(ONE) == OK &&
              output.str() == std::string("\xa0\x82\xd7", 3),
          "mixed golden bytes");
    check(writer.writeBits(0, 0, HIGH) == StreamBitError::FINISHED, "write after finish");
    CNonseekableInput buffer(output.str() + "!");
    std::istream input(&buffer);
    CStreamBitReader reader(input, 21, MSB);
    std::uint64_t value = 99;
    std::array<std::byte, 1> decoded{};
    check(reader.readBits(value, 3, HIGH) == OK && value == 5, "read prefix");
    check(reader.alignToByte(ONE) == StreamBitError::INVALID_PADDING && reader.position() == 3,
          "bad alignment consumed bits");
    check(reader.alignToByte(ZERO) == OK && reader.readBytes(decoded) == OK && decoded == bytes &&
              reader.verifyFinalPadding(ONE) == StreamBitError::NOT_AT_END &&
              reader.readBits(value, 5, HIGH) == OK && value == 26 &&
              reader.verifyFinalPadding(ZERO) == StreamBitError::INVALID_PADDING &&
              reader.verifyFinalPadding(ONE) == OK && input.get() == '!',
          "mixed read");
    std::istringstream truncated("x");
    CStreamBitReader short_reader(truncated, 16, MSB);
    value = 99;
    check(short_reader.readBits(value, 16, HIGH) == StreamBitError::IO_FAILURE && value == 99 &&
              short_reader.readBits(value, 0, HIGH) == StreamBitError::IO_FAILURE,
          "truncated read");
    CRejectOutput reject;
    std::ostream failed(&reject);
    CStreamBitWriter bad_writer(failed, 8, MSB);
    check(bad_writer.writeBits(255, 8, HIGH) == StreamBitError::IO_FAILURE &&
              bad_writer.finish(ZERO) == StreamBitError::IO_FAILURE,
          "failed output not terminal");
    CStreamBitReader invalid(input, 0, static_cast<StreamBitOrder>(99));
    check(invalid.readBits(value, 0, HIGH) == StreamBitError::INVALID_ORDER, "bad order");
}
} // namespace
int main() {
    cross_check();
    mixed_and_errors();
}
