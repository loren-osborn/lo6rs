#include <lo6rs/stream/variable_integers.hpp>
#include <lo6rs/stream/framed_values.hpp>
#include <lo6rs/stream/base64.hpp>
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
constexpr auto LE = StreamByteOrder::LITTLE_ENDIAN_ORDER;
constexpr auto BE = StreamByteOrder::BIG_ENDIAN_ORDER;
constexpr auto SIGNED = StreamSignedness::SIGNED_VALUE;
constexpr auto UNSIGNED = StreamSignedness::UNSIGNED_VALUE;
void base128() {
    for (const auto order : {LE, BE}) {
        const auto codec_ptr = base128_integer(order);
        check(codec_ptr->boundaryContract().m_kind == StreamBoundaryKind::INTRINSIC &&
                  codec_ptr->representation() == StreamRepresentation::BINARY_ONLY,
              "base128 contract");
        for (const unsigned width : {1u, 2u, 4u, 8u}) {
            const auto mask = UINT64_MAX >> (64 - width * 8);
            for (const auto sign : {SIGNED, UNSIGNED}) {
                for (const auto value : {UINT64_C(0), UINT64_C(1), mask >> 1,
                                         (mask >> 1) + 1, mask}) {
                    std::ostringstream out;
                    codec_ptr->write(out, value, {width, sign});
                    std::istringstream in(out.str() + "!");
                    check(codec_ptr->read(in, {width, sign}) == value && in.get() == '!',
                          "integer roundtrip");
                    if (order == LE) {
                        std::ostringstream legacy;
                        zigzag_integer()->write(legacy, value, {width, sign});
                        check(out.str() == legacy.str(), "existing wire integer compatibility");
                    }
                }
            }
        }
        for (unsigned shift = 0; shift < 64; ++shift) {
            const auto edge = UINT64_C(1) << shift;
            for (const auto value : {edge - 1, edge, edge + 1}) {
                std::ostringstream out;
                codec_ptr->write(out, value, {8, UNSIGNED});
                std::istringstream in(out.str());
                check(codec_ptr->read(in, {8, UNSIGNED}) == value, "group boundary roundtrip");
            }
        }
        std::ostringstream golden;
        codec_ptr->write(golden, 624485, {4, UNSIGNED});
        check(golden.str() == (order == LE ? "\xe5\x8e\x26" : "\xa6\x8e\x65"),
              "base128 golden bytes");
        std::ostringstream signed_golden;
        codec_ptr->write(signed_golden, 0xff, {1, SIGNED});
        codec_ptr->write(signed_golden, 0x80, {1, SIGNED});
        check(signed_golden.str() == (order == LE ? "\x01\xff\x01" : "\x01\x81\x7f"),
              "ZigZag golden bytes");
        std::ostringstream rejected;
        rejects([&] { codec_ptr->write(rejected, 256, {1, UNSIGNED}); }, "native overflow");
        rejects([&] { codec_ptr->write(rejected, 0, {3, SIGNED}); }, "invalid width");
        check(rejected.str().empty(), "failed write published data");
        for (const auto& bytes : {std::string("\x80", 1), std::string("\x80\x00", 2),
                                  std::string(10, '\xff') + "!"}) {
            std::istringstream in(bytes);
            rejects([&] { (void)codec_ptr->read(in, {8, UNSIGNED}); }, "malformed base128");
        }
        std::istringstream overflow(order == LE ? std::string("\x80\x02!", 3)
                                               : std::string("\x82\x00!", 3));
        rejects([&] { (void)codec_ptr->read(overflow, {1, UNSIGNED}); }, "read native overflow");
        check(overflow.get() == '!', "overflow read crossed maximum extent");
        const auto excessive = order == LE ? std::string(9, '\x80') + "\x02!"
                                           : std::string("\x82") + std::string(8, '\x80') + std::string("\x00!", 2);
        std::istringstream wide_overflow(excessive);
        rejects([&] { (void)codec_ptr->read(wide_overflow, {8, UNSIGNED}); }, "64-bit overflow");
        check(wide_overflow.get() == '!', "64-bit overflow read crossed maximum extent");
        const auto index_ptr = base128_index(order);
        std::ostringstream count;
        index_ptr->write(count, UINT32_MAX);
        std::istringstream input(count.str() + "!");
        check(index_ptr->read(input) == UINT32_MAX && input.get() == '!', "index roundtrip");
        if constexpr (sizeof(std::size_t) > 4)
            rejects([&] { index_ptr->write(rejected, static_cast<std::size_t>(UINT64_C(0x100000000))); },
                    "index overflow");
        check(rejected.str().empty(), "index overflow published data");
    }
    rejects([] { (void)base128_integer(static_cast<StreamByteOrder>(-1)); }, "invalid order");
}
void unicode_indices() {
    for (const auto encoding : {StreamCharacterEncoding::UTF8, StreamCharacterEncoding::UTF16_LE,
                                StreamCharacterEncoding::UTF16_BE}) {
        const auto codec_ptr = unicode_scalar_index(encoding);
        check(codec_ptr->representation() == StreamRepresentation::BINARY_ONLY &&
                  codec_ptr->boundaryContract().m_kind == StreamBoundaryKind::INTRINSIC,
              "Unicode index contract");
        for (const std::size_t value : {0u, 127u, 128u, 0x7ffu, 0x800u, 0xd7ffu,
                                       0xe000u, 0xffffu, 0x10000u, 0x10ffffu}) {
            std::ostringstream out;
            codec_ptr->write(out, value);
            std::istringstream in(out.str() + "!");
            check(codec_ptr->read(in) == value && in.get() == '!', "Unicode index roundtrip");
        }
        std::ostringstream bad;
        for (const std::size_t value : {0xd800u, 0xdfffu, 0x110000u})
            rejects([&] { codec_ptr->write(bad, value); }, "invalid scalar index");
        check(bad.str().empty(), "invalid scalar index published data");
        if (encoding != StreamCharacterEncoding::UTF8) {
            std::istringstream isolated(encoding == StreamCharacterEncoding::UTF16_LE
                                            ? std::string("\x00\xdc!", 3)
                                            : std::string("\xdc\x00!", 3));
            rejects([&] { (void)codec_ptr->read(isolated); }, "isolated UTF-16 low surrogate");
            check(isolated.get() == '!', "invalid surrogate consumed following data");
        }
    }
    const auto codec_ptr = unicode_scalar_index(StreamCharacterEncoding::UTF8);
    std::ostringstream golden;
    codec_ptr->write(golden, 0x1f600);
    check(golden.str() == "\xf0\x9f\x98\x80", "UTF-8 numerical golden bytes");
    for (const auto bytes : {"\xc0\x80", "\xed\xa0\x80", "\xf4\x90\x80\x80", "\xe2\x82"}) {
        std::istringstream in(bytes);
        rejects([&] { (void)codec_ptr->read(in); }, "invalid UTF-8 index");
    }
    const auto string_ptr = length_prefixed_string(framed_index(codec_ptr, base64_field(quoted_field())));
    const CContext context;
    std::ostringstream out;
    string_ptr->write(out, "Hello", context, {});
    check(out.str() == "\"BQ==\"Hello", "composed Unicode count");
    std::istringstream input(out.str() + "!");
    check(string_ptr->read(input, context, {}) == "Hello" && input.get() == '!', "composed read");
    rejects([] { (void)unicode_scalar_index(static_cast<StreamCharacterEncoding>(-1)); },
            "invalid character encoding");
}
} // namespace
int main() {
    try {
        base128();
        unicode_indices();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
