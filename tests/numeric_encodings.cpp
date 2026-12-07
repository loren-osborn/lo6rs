#include <lo6rs/stream/numeric.hpp>
#include <lo6rs/stream/framed_values.hpp>
#include <lo6rs/stream/base64.hpp>
#include <array>
#include <iostream>
#include <limits>

using namespace lo6rs::serialization;
namespace {
void check(bool condition, const char* message_ptr) {
    if (!condition)
        throw std::runtime_error(message_ptr);
}
template <class Action> void rejects(Action action, const char* message_ptr) {
    try {
        action();
    } catch (const CError&) {
        return;
    }
    throw std::runtime_error(message_ptr);
}
constexpr auto OK = StreamBitError::NONE;
constexpr auto MSB = StreamBitOrder::MOST_SIGNIFICANT_FIRST;
constexpr auto LSB = StreamBitOrder::LEAST_SIGNIFICANT_FIRST;
constexpr auto HIGH = StreamValueBitOrder::MOST_SIGNIFICANT_FIRST;
constexpr auto LOW = StreamValueBitOrder::LEAST_SIGNIFICANT_FIRST;
constexpr auto LE = StreamByteOrder::LITTLE_ENDIAN_ORDER;
constexpr auto BE = StreamByteOrder::BIG_ENDIAN_ORDER;
constexpr auto SIGNED = StreamSignedness::SIGNED_VALUE;
constexpr auto UNSIGNED = StreamSignedness::UNSIGNED_VALUE;
void signed_bits() {
    for (unsigned width = 1; width <= 64; ++width) {
        const auto max = std::numeric_limits<std::int64_t>::max() >> (64 - width);
        const auto min = -max - 1;
        for (const auto packing : {MSB, LSB}) {
            for (const auto order : {HIGH, LOW}) {
                const CBitSignedCodec codec(width, order);
                for (unsigned offset = 0; offset < 8; ++offset) {
                    std::array<std::byte, 9> bytes{};
                    for (const auto value : {min, std::int64_t{-1}, std::int64_t{0}, max}) {
                        CBitWriter writer(bytes, offset + width, packing);
                        check(writer.writeBits(0, offset, HIGH) == OK &&
                                  codec.write(writer, value) == OK,
                              "signed bit write");
                        CBitReader reader(bytes, offset + width, packing);
                        std::int64_t result = 9;
                        check(reader.skipBits(offset) == OK && codec.read(reader, result) == OK &&
                                  result == value && reader.remaining() == 0,
                              "signed bit roundtrip");
                        CBitReader skipping(bytes, offset + width, packing);
                        check(skipping.skipBits(offset) == OK && codec.skip(skipping) == OK &&
                                  skipping.remaining() == 0,
                              "signed bit skip");
                    }
                    if (width != 64) {
                        CBitWriter writer(bytes, offset + width, packing);
                        const auto original = bytes;
                        check(codec.write(writer, max + 1) == StreamBitError::VALUE_OUT_OF_RANGE &&
                                  codec.write(writer, min - 1) ==
                                      StreamBitError::VALUE_OUT_OF_RANGE &&
                                  writer.position() == 0 && bytes == original,
                              "signed overflow atomicity");
                    }
                }
            }
        }
    }
    const CBitSignedCodec codec(3, HIGH);
    std::array<std::byte, 1> bytes{};
    CBitWriter writer(bytes, 3, MSB);
    check(codec.write(writer, -3) == OK && bytes[0] == std::byte{0xa0}, "signed golden bits");
    CBitReader short_reader(bytes, 2, MSB);
    std::int64_t result = 99;
    check(codec.read(short_reader, result) == StreamBitError::OUT_OF_BOUNDS && result == 99 &&
              short_reader.position() == 0,
          "failed signed read changed result");
    rejects([] { (void)CBitSignedCodec(0, HIGH); }, "zero width accepted");
    rejects([] { (void)CBitSignedCodec(65, HIGH); }, "large width accepted");
    rejects([] { (void)CBitSignedCodec(3, static_cast<StreamValueBitOrder>(-1)); },
            "bad order accepted");
}
void fixed_bytes() {
    for (unsigned width = 1; width <= 8; ++width) {
        const auto mask = UINT64_MAX >> (64 - width * 8);
        const auto signed_max = mask >> 1;
        for (const auto order : {LE, BE}) {
            const auto codec_ptr = fixed_width_integer(width, order);
            check(codec_ptr->boundaryContract().m_fixedBytes == width, "fixed byte contract");
            for (const auto sign : {SIGNED, UNSIGNED}) {
                for (const auto value : {UINT64_C(0), sign == SIGNED ? UINT64_MAX : mask,
                                         signed_max, sign == SIGNED ? ~signed_max : mask}) {
                    std::ostringstream out;
                    codec_ptr->write(out, value, {8, sign});
                    check(out.str().size() == width, "physical extent");
                    std::istringstream in(out.str() + "!");
                    check(codec_ptr->read(in, {8, sign}) == value && in.get() == '!',
                          "byte roundtrip");
                }
            }
            std::ostringstream out;
            codec_ptr->write(out, 0xff, {1, SIGNED});
            check(out.str() == std::string(width, '\xff'), "sign extension on write");
            std::istringstream in(out.str());
            check(codec_ptr->read(in, {1, SIGNED}) == 0xff, "narrow signed read");
        }
    }
    const auto be_ptr = fixed_width_integer(3, BE);
    const auto le_ptr = fixed_width_integer(3, LE);
    std::ostringstream out;
    be_ptr->write(out, 0x123456, {4, UNSIGNED});
    le_ptr->write(out, 0x123456, {4, UNSIGNED});
    check(out.str() == "\x12\x34\x56\x56\x34\x12", "24-bit golden bytes");
    std::ostringstream bad;
    rejects([&] { be_ptr->write(bad, 0x1000000, {4, UNSIGNED}); }, "unsigned overflow");
    rejects([&] { be_ptr->write(bad, 0x800000, {4, SIGNED}); }, "signed positive overflow");
    rejects([&] { be_ptr->write(bad, 0xff7fffff, {4, SIGNED}); }, "signed negative overflow");
    rejects([&] { be_ptr->write(bad, 0x100, {1, SIGNED}); }, "native bits overflow");
    rejects([&] { be_ptr->write(bad, 0, {3, SIGNED}); }, "invalid native width");
    check(bad.str().empty(), "invalid writes published bytes");
    std::istringstream unsigned_overflow(std::string("\x01\x00\x00!", 4));
    rejects([&] { (void)be_ptr->read(unsigned_overflow, {2, UNSIGNED}); }, "read overflow");
    check(unsigned_overflow.get() == '!', "read crossed boundary");
    std::istringstream signed_overflow(std::string("\x00\x80\x00", 3));
    rejects([&] { (void)be_ptr->read(signed_overflow, {2, SIGNED}); }, "signed read overflow");
    std::istringstream truncated("\x12\x34");
    rejects([&] { (void)be_ptr->read(truncated, {4, UNSIGNED}); }, "truncated read");
    rejects([] { (void)fixed_width_integer(0, BE); }, "zero bytes accepted");
    rejects([] { (void)fixed_width_integer(9, BE); }, "large bytes accepted");
    rejects([] { (void)fixed_width_integer(3, static_cast<StreamByteOrder>(-1)); },
            "bad byte order");
    const auto framed_ptr = framed_integer(be_ptr, base64_field(quoted_field()));
    std::ostringstream framed;
    framed_ptr->write(framed, 0x123456, {4, UNSIGNED});
    check(framed.str() == "\"EjRW\"", "framed 24-bit integer");
    std::istringstream framed_input(framed.str());
    check(framed_ptr->read(framed_input, {4, UNSIGNED}) == 0x123456, "framed read");
}
} // namespace
int main() {
    try {
        signed_bits();
        fixed_bytes();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
