/** @file
 * @brief Result-first configurable fixed-width and base-128 physical integer I/O.
 */
#pragma once
#include <lo6rs/formats/integer_shape.hpp>
#include <lo6rs/formats/primitive_read.hpp>
#include <lo6rs/formats/primitive_write.hpp>

namespace lo6rs::serialization {
namespace stream_detail {
// All callers validate widths in [1, 64]. Use unsigned arithmetic throughout.
inline constexpr std::uint64_t width_mask(unsigned width) noexcept {
    return UINT64_MAX >> (64 - width);
}
inline constexpr std::uint64_t extend_signed(std::uint64_t bits, unsigned width) noexcept {
    const auto mask = width_mask(width);
    return (bits & (UINT64_C(1) << (width - 1))) != 0 ? bits | ~mask : bits;
}
inline constexpr bool fits_width(std::uint64_t bits, unsigned width, bool b_signed) noexcept {
    const auto narrowed = bits & width_mask(width);
    return (b_signed ? extend_signed(narrowed, width) : narrowed) == bits;
}

inline CResult<std::uint64_t> integer_max_impl(CStreamIntegerShape shape,
                                               CCallStackDebugContext& context) {
    if (shape.m_signedness != StreamSignedness::SIGNED_VALUE &&
        shape.m_signedness != StreamSignedness::UNSIGNED_VALUE)
        LO6RS_FAIL(context,
                   CError(ErrorCode::INVALID_INTEGER_SHAPE, "invalid stream integer signedness"));
    switch (shape.m_bytes) {
    case 1:
    case 2:
    case 4:
    case 8:
        return width_mask(shape.m_bytes * 8);
    default:
        LO6RS_FAIL(context,
                   CError(ErrorCode::INVALID_INTEGER_SHAPE, "invalid stream integer width"));
    }
}
inline bool valid_integer_order(StreamByteOrder order) noexcept {
    return order == StreamByteOrder::LITTLE_ENDIAN_ORDER ||
           order == StreamByteOrder::BIG_ENDIAN_ORDER;
}
inline CResult<std::monostate> validate_fixed_integer(unsigned bytes, StreamByteOrder order,
                                                      CCallStackDebugContext& context) {
    if (!bytes || bytes > 8)
        LO6RS_FAIL(context, CError(ErrorCode::INVALID_INTEGER_REPRESENTATION,
                                   "invalid fixed integer byte width"));
    if (!valid_integer_order(order))
        LO6RS_FAIL(context, CError(ErrorCode::INVALID_INTEGER_REPRESENTATION,
                                   "invalid fixed integer byte order"));
    return std::monostate{};
}
inline unsigned integer_shift(unsigned index, unsigned bytes, StreamByteOrder order) noexcept {
    return (order == StreamByteOrder::LITTLE_ENDIAN_ORDER ? index : bytes - 1 - index) * 8;
}
inline CResult<std::monostate> write_fixed_width_integer_impl(std::ostream& out, std::uint64_t bits,
                                                              CStreamIntegerShape shape,
                                                              unsigned bytes, StreamByteOrder order,
                                                              CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"fixed width integer output", 0});
    const auto config = validate_fixed_integer(bytes, order, context);
    if (config.encounteredError())
        return config;
    const auto maximum = integer_max_impl(shape, context);
    if (maximum.encounteredError())
        return CResult<std::monostate>::propagateFailure(maximum);
    if (bits > maximum.value())
        LO6RS_FAIL(context,
                   CError(ErrorCode::INTEGER_WIDTH_EXCEEDED, "stream integer width exceeded"));
    const bool b_signed = shape.m_signedness == StreamSignedness::SIGNED_VALUE;
    if (b_signed)
        bits = extend_signed(bits, shape.m_bytes * 8);
    if (!fits_width(bits, bytes * 8, b_signed))
        LO6RS_FAIL(context, CError(ErrorCode::INTEGER_WIDTH_EXCEEDED,
                                   "fixed integer physical width exceeded"));
    if (!detail::output_configuration_supported(out))
        LO6RS_FAIL(context, detail::output_error(out));
    for (unsigned i = 0; i < bytes; ++i) {
        if (!detail::write_byte(
                out, static_cast<char>((bits >> integer_shift(i, bytes, order)) & 0xffu)))
            LO6RS_FAIL(context, detail::output_error(out));
        frame.setBytesConsumed(i + 1);
    }
    return std::monostate{};
}
inline CResult<std::uint64_t> read_fixed_width_integer_impl(std::istream& in,
                                                            CStreamIntegerShape shape,
                                                            unsigned bytes, StreamByteOrder order,
                                                            CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"fixed width integer", 0});
    const auto config = validate_fixed_integer(bytes, order, context);
    if (config.encounteredError())
        return CResult<std::uint64_t>::propagateFailure(config);
    const auto maximum = integer_max_impl(shape, context);
    if (maximum.encounteredError())
        return maximum;
    std::uint64_t bits = 0;
    for (unsigned i = 0; i < bytes; ++i) {
        char c{};
        if (!detail::read_byte(in, c))
            LO6RS_FAIL(context, detail::byte_read_error(in));
        frame.setBytesConsumed(i + 1);
        bits |= static_cast<std::uint64_t>(static_cast<unsigned char>(c))
                << integer_shift(i, bytes, order);
    }
    const bool b_signed = shape.m_signedness == StreamSignedness::SIGNED_VALUE;
    if (b_signed)
        bits = extend_signed(bits, bytes * 8);
    if (!fits_width(bits, shape.m_bytes * 8, b_signed))
        LO6RS_FAIL(context, CError(ErrorCode::INTEGER_WIDTH_EXCEEDED,
                                   "fixed integer exceeds semantic width"));
    return bits & maximum.value();
}
inline CResult<std::monostate> write_base128_integer_impl(std::ostream& out, std::uint64_t bits,
                                                          CStreamIntegerShape shape,
                                                          StreamByteOrder order,
                                                          CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"base128 integer output", 0});
    if (!valid_integer_order(order))
        LO6RS_FAIL(context, CError(ErrorCode::INVALID_INTEGER_REPRESENTATION,
                                   "invalid base128 group order"));
    const auto maximum = integer_max_impl(shape, context);
    if (maximum.encounteredError())
        return CResult<std::monostate>::propagateFailure(maximum);
    const auto mask = maximum.value();
    if (bits > mask)
        LO6RS_FAIL(context,
                   CError(ErrorCode::INTEGER_WIDTH_EXCEEDED, "stream integer width exceeded"));
    if (shape.m_signedness == StreamSignedness::SIGNED_VALUE) {
        const bool b_negative = (bits & (UINT64_C(1) << (shape.m_bytes * 8 - 1))) != 0;
        bits = ((bits << 1) ^ (b_negative ? mask : 0)) & mask;
    }
    if (order == StreamByteOrder::LITTLE_ENDIAN_ORDER)
        return detail::write_varint_impl(out, bits, context);
    if (!detail::output_configuration_supported(out))
        LO6RS_FAIL(context, detail::output_error(out));
    unsigned shift = 0;
    for (auto remaining = bits; remaining >= 128; remaining >>= 7)
        shift += 7;
    std::size_t count = 0;
    for (; shift != 0; shift -= 7) {
        if (!detail::write_byte(out, static_cast<char>(((bits >> shift) & 127) | 128)))
            LO6RS_FAIL(context, detail::output_error(out));
        frame.setBytesConsumed(++count);
    }
    if (!detail::write_byte(out, static_cast<char>(bits & 127)))
        LO6RS_FAIL(context, detail::output_error(out));
    return std::monostate{};
}
inline CResult<std::uint64_t> read_base128_integer_impl(std::istream& in, CStreamIntegerShape shape,
                                                        StreamByteOrder order,
                                                        CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"base128 integer", 0});
    if (!valid_integer_order(order))
        LO6RS_FAIL(context, CError(ErrorCode::INVALID_INTEGER_REPRESENTATION,
                                   "invalid base128 group order"));
    const auto maximum = integer_max_impl(shape, context);
    if (maximum.encounteredError())
        return maximum;
    const auto mask = maximum.value();
    const auto groups = (shape.m_bytes * 8 + 6) / 7;
    std::uint64_t bits = 0;
    for (unsigned i = 0; i < groups; ++i) {
        char c{};
        if (!detail::read_byte(in, c))
            LO6RS_FAIL(context, detail::byte_read_error(in));
        frame.setBytesConsumed(i + 1);
        const auto byte = static_cast<unsigned char>(c);
        const auto chunk = static_cast<std::uint64_t>(byte & 127);
        const bool b_more = (byte & 128) != 0;
        if (order == StreamByteOrder::LITTLE_ENDIAN_ORDER) {
            const unsigned shift = i * 7;
            if (chunk > (mask >> shift))
                LO6RS_FAIL(context, CError(ErrorCode::VARINT_OVERFLOW, "base128 overflow"));
            bits |= chunk << shift;
            if (i != 0 && !b_more && chunk == 0)
                LO6RS_FAIL(context,
                           CError(ErrorCode::NONCANONICAL_VARINT, "noncanonical base128 integer"));
        } else {
            if (i == 0 && b_more && chunk == 0)
                LO6RS_FAIL(context,
                           CError(ErrorCode::NONCANONICAL_VARINT, "noncanonical base128 integer"));
            if (bits > ((mask - chunk) >> 7))
                LO6RS_FAIL(context, CError(ErrorCode::VARINT_OVERFLOW, "base128 overflow"));
            bits = (bits << 7) | chunk;
        }
        if (!b_more) {
            if (shape.m_signedness == StreamSignedness::SIGNED_VALUE)
                bits = (bits >> 1) ^ ((bits & 1) != 0 ? mask : 0);
            return bits;
        }
    }
    LO6RS_FAIL(context, CError(ErrorCode::VARINT_OVERFLOW, "base128 overflow"));
}
} // namespace stream_detail

/// Write a native-width bit pattern with an independent 1–8 byte physical width.
/// Validate both widths, order and signedness before output; transport failure
/// may leave a prefix. Signed values are two's complement.
[[nodiscard]] inline CResult<std::monostate>
tryWriteFixedWidthInteger(std::ostream& out, std::uint64_t bits, CStreamIntegerShape shape,
                          unsigned bytes, StreamByteOrder order) {
    CCallStackDebugContext context;
    return stream_detail::write_fixed_width_integer_impl(out, bits, shape, bytes, order, context);
}
/// Read exactly the physical width; reject values exceeding the semantic width.
/// Failure does not rewind input.
[[nodiscard]] inline CResult<std::uint64_t> tryReadFixedWidthInteger(std::istream& in,
                                                                     CStreamIntegerShape shape,
                                                                     unsigned bytes,
                                                                     StreamByteOrder order) {
    CCallStackDebugContext context;
    return stream_detail::read_fixed_width_integer_impl(in, shape, bytes, order, context);
}
/// Write a canonical base-128 integer using the requested group order; signed
/// native bit patterns use ZigZag encoding.
[[nodiscard]] inline CResult<std::monostate> tryWriteBase128Integer(std::ostream& out,
                                                                    std::uint64_t bits,
                                                                    CStreamIntegerShape shape,
                                                                    StreamByteOrder order) {
    CCallStackDebugContext context;
    return stream_detail::write_base128_integer_impl(out, bits, shape, order, context);
}
/// Read at most ceil(native bits / 7) octets. Reject truncation, nonminimal
/// forms and overflow; no rewind or implicit recovery.
[[nodiscard]] inline CResult<std::uint64_t>
tryReadBase128Integer(std::istream& in, CStreamIntegerShape shape, StreamByteOrder order) {
    CCallStackDebugContext context;
    return stream_detail::read_base128_integer_impl(in, shape, order, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
inline void writeFixedWidthInteger(std::ostream& out, std::uint64_t bits, CStreamIntegerShape shape,
                                   unsigned bytes, StreamByteOrder order) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result =
        stream_detail::write_fixed_width_integer_impl(out, bits, shape, bytes, order, context);
    (void)result.value();
}
/// @throwingoptin
inline std::uint64_t readFixedWidthInteger(std::istream& in, CStreamIntegerShape shape,
                                           unsigned bytes, StreamByteOrder order) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result =
        stream_detail::read_fixed_width_integer_impl(in, shape, bytes, order, context);
    return result.value();
}
/// @throwingoptin
inline void writeBase128Integer(std::ostream& out, std::uint64_t bits, CStreamIntegerShape shape,
                                StreamByteOrder order) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = stream_detail::write_base128_integer_impl(out, bits, shape, order, context);
    (void)result.value();
}
/// @throwingoptin
inline std::uint64_t readBase128Integer(std::istream& in, CStreamIntegerShape shape,
                                        StreamByteOrder order) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = stream_detail::read_base128_integer_impl(in, shape, order, context);
    return result.value();
}
#endif
} // namespace lo6rs::serialization
