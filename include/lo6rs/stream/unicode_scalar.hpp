/** @file
 * @brief Result-first strict Unicode scalar encoding, independent of reflection.
 */
#pragma once
#include <lo6rs/formats/primitive_read.hpp>
#include <lo6rs/formats/primitive_write.hpp>
#include <array>
#include <cstdint>

namespace lo6rs::serialization {
/// Explicit character encoding; no BOM insertion, removal, or byte-order detection.
enum class StreamCharacterEncoding { UTF8, UTF16_LE, UTF16_BE };
/// Length of the encoded payload, not of the native UTF-8 string or grapheme clusters.
enum class StreamCharacterLengthUnit { BYTES, CODE_UNITS, SCALAR_VALUES };
namespace stream_detail {
inline constexpr std::size_t unicode_unit_bytes(StreamCharacterEncoding encoding) noexcept {
    switch (encoding) {
    case StreamCharacterEncoding::UTF8:
        return 1;
    case StreamCharacterEncoding::UTF16_LE:
    case StreamCharacterEncoding::UTF16_BE:
        return 2;
    }
    return 0;
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::size_t character_unit_bytes(StreamCharacterEncoding encoding) {
    const auto bytes = unicode_unit_bytes(encoding);
    if (!bytes)
        throw CLegacyException("invalid character encoding");
    return bytes;
}
#endif
inline bool valid_unicode_scalar(std::uint32_t value) noexcept {
    return value <= 0x10ffff && (value < 0xd800 || value > 0xdfff);
}
inline CResult<unsigned> unicode_byte(std::istream& in, std::size_t& remaining,
                                      CCallStackDebugContext& context) {
    if (!remaining)
        LO6RS_FAIL(context, CError("Unicode scalar exceeds byte extent"));
    auto byte = detail::read_byte_impl(in, context);
    if (byte.encounteredError())
        return CResult<unsigned>::propagateFailure(byte);
    --remaining;
    return static_cast<unsigned char>(byte.value());
}
inline CResult<unsigned> unicode_word(std::istream& in, StreamCharacterEncoding encoding,
                                      std::size_t& remaining, CCallStackDebugContext& context) {
    if (remaining < 2)
        LO6RS_FAIL(context, CError("UTF-16 code unit exceeds byte extent"));
    const auto first = unicode_byte(in, remaining, context);
    if (first.encounteredError())
        return first;
    const auto second = unicode_byte(in, remaining, context);
    if (second.encounteredError())
        return second;
    return encoding == StreamCharacterEncoding::UTF16_LE ? first.value() | (second.value() << 8)
                                                         : (first.value() << 8) | second.value();
}
/// Read one scalar, decrementing the remaining budget only for consumed bytes.
/// Failure does not rewind; the supplied extent is never exceeded.
inline CResult<char32_t> read_unicode_scalar_impl(std::istream& in,
                                                  StreamCharacterEncoding encoding,
                                                  std::size_t& remaining,
                                                  CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"Unicode scalar"});
    const auto unit_bytes = unicode_unit_bytes(encoding);
    if (!unit_bytes)
        LO6RS_FAIL(context, CError("invalid character encoding"));
    std::uint32_t value;
    if (unit_bytes == 1) {
        const auto first_result = unicode_byte(in, remaining, context);
        if (first_result.encounteredError())
            return CResult<char32_t>::propagateFailure(first_result);
        const auto first = first_result.value();
        unsigned trailing;
        std::uint32_t minimum;
        if (first <= 0x7f)
            return static_cast<char32_t>(first);
        if (first >= 0xc2 && first <= 0xdf) {
            value = first & 0x1f;
            trailing = 1;
            minimum = 0x80;
        } else if (first >= 0xe0 && first <= 0xef) {
            value = first & 0x0f;
            trailing = 2;
            minimum = 0x800;
        } else if (first >= 0xf0 && first <= 0xf4) {
            value = first & 0x07;
            trailing = 3;
            minimum = 0x10000;
        } else {
            LO6RS_FAIL(context, CError("invalid UTF-8 leading byte"));
        }
        if (trailing > remaining)
            LO6RS_FAIL(context, CError("UTF-8 scalar exceeds byte extent"));
        for (unsigned i = 0; i < trailing; ++i) {
            const auto byte_result = unicode_byte(in, remaining, context);
            if (byte_result.encounteredError())
                return CResult<char32_t>::propagateFailure(byte_result);
            const auto byte = byte_result.value();
            if ((byte & 0xc0) != 0x80)
                LO6RS_FAIL(context, CError("invalid UTF-8 continuation byte"));
            value = (value << 6) | (byte & 0x3f);
        }
        if (value < minimum)
            LO6RS_FAIL(context, CError("overlong UTF-8 scalar"));
    } else {
        const auto first = unicode_word(in, encoding, remaining, context);
        if (first.encounteredError())
            return CResult<char32_t>::propagateFailure(first);
        value = first.value();
        if (value >= 0xd800 && value <= 0xdbff) {
            const auto second = unicode_word(in, encoding, remaining, context);
            if (second.encounteredError())
                return CResult<char32_t>::propagateFailure(second);
            const auto low = second.value();
            if (low < 0xdc00 || low > 0xdfff)
                LO6RS_FAIL(context, CError("invalid UTF-16 surrogate pair"));
            value = 0x10000 + ((value - 0xd800) << 10) + (low - 0xdc00);
        }
    }
    if (!valid_unicode_scalar(value))
        LO6RS_FAIL(context, CError("invalid Unicode scalar"));
    return static_cast<char32_t>(value);
}
inline CResult<std::monostate> write_unicode_scalar_impl(std::ostream& out,
                                                         StreamCharacterEncoding encoding,
                                                         char32_t scalar,
                                                         CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"Unicode scalar output"});
    const auto unit_bytes = unicode_unit_bytes(encoding);
    if (!unit_bytes)
        LO6RS_FAIL(context, CError("invalid character encoding"));
    auto value = static_cast<std::uint32_t>(scalar);
    if (!valid_unicode_scalar(value))
        LO6RS_FAIL(context, CError("invalid Unicode scalar"));
    std::array<char, 4> bytes{};
    std::size_t count = 0;
    const auto byte = [&](std::uint32_t b) { bytes[count++] = static_cast<char>(b); };
    if (unit_bytes == 1) {
        if (value <= 0x7f) {
            byte(value);
        } else if (value <= 0x7ff) {
            byte(0xc0 | (value >> 6));
            byte(0x80 | (value & 0x3f));
        } else if (value <= 0xffff) {
            byte(0xe0 | (value >> 12));
            byte(0x80 | ((value >> 6) & 0x3f));
            byte(0x80 | (value & 0x3f));
        } else {
            byte(0xf0 | (value >> 18));
            byte(0x80 | ((value >> 12) & 0x3f));
            byte(0x80 | ((value >> 6) & 0x3f));
            byte(0x80 | (value & 0x3f));
        }
    } else {
        const auto word = [&](std::uint32_t w) {
            if (encoding == StreamCharacterEncoding::UTF16_LE) {
                byte(w & 0xff);
                byte(w >> 8);
            } else {
                byte(w >> 8);
                byte(w & 0xff);
            }
        };
        if (value <= 0xffff) {
            word(value);
        } else {
            value -= 0x10000;
            word(0xd800 | (value >> 10));
            word(0xdc00 | (value & 0x3ff));
        }
    }
    return detail::write_bytes_impl(out, {bytes.data(), count}, context);
}
} // namespace stream_detail
[[nodiscard]] inline CResult<char32_t>
tryReadUnicodeScalar(std::istream& in, StreamCharacterEncoding encoding, std::size_t& remaining) {
    CCallStackDebugContext context;
    return stream_detail::read_unicode_scalar_impl(in, encoding, remaining, context);
}
[[nodiscard]] inline CResult<std::monostate>
tryWriteUnicodeScalar(std::ostream& out, StreamCharacterEncoding encoding, char32_t scalar) {
    CCallStackDebugContext context;
    return stream_detail::write_unicode_scalar_impl(out, encoding, scalar, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
inline char32_t readUnicodeScalar(std::istream& in, StreamCharacterEncoding encoding,
                                  std::size_t& remaining) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return lo6rs::detail::take_fresh_success(
        stream_detail::read_unicode_scalar_impl(in, encoding, remaining, context));
}
/// @throwingoptin
inline void writeUnicodeScalar(std::ostream& out, StreamCharacterEncoding encoding,
                               char32_t scalar) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    (void)lo6rs::detail::take_fresh_success(
        stream_detail::write_unicode_scalar_impl(out, encoding, scalar, context));
}
#endif
#if LO6RS_HAS_EXCEPTIONS
// Temporary migration adapters for legacy string codec and existing consumers.
/// @exceptionsonly
inline char32_t read_unicode_scalar(std::istream& in, StreamCharacterEncoding encoding,
                                    std::size_t& remaining) {
    return detail::legacy_result_value(tryReadUnicodeScalar(in, encoding, remaining));
}
/// @exceptionsonly
inline void write_unicode_scalar(std::ostream& out, StreamCharacterEncoding encoding,
                                 char32_t scalar) {
    (void)detail::legacy_result_value(tryWriteUnicodeScalar(out, encoding, scalar));
}
#endif
} // namespace lo6rs::serialization
