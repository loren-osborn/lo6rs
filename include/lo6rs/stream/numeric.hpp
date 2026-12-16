/** @file
 * @brief Configurable fixed-width bit and byte numeric encodings.
 */
#pragma once
#include <lo6rs/stream/bit_components.hpp>
#include <lo6rs/stream/integers.hpp>
#include <lo6rs/stream/integer_values.hpp>
#include <bit>
#include <limits>

namespace lo6rs::serialization {

/** Two's-complement signed integer encoding with a physical width of 1–64 bits.
 * The cursor owns physical packing order, while the codec owns significance
 * order. Reject out-of-range values before writing; failed reads leave the
 * result unchanged. Memory-cursor validation is atomic; a stream transport
 * failure is terminal and may consume input. No implicit alignment.
 */
class CBitSignedCodec final {
    CBitUnsignedCodec m_unsigned;
    unsigned m_width;

    template <class Writer> StreamBitError writeValue(Writer& writer, std::int64_t value) const {
        const auto bits = std::bit_cast<std::uint64_t>(value);
        if (!stream_detail::fits_width(bits, m_width, true))
            return StreamBitError::VALUE_OUT_OF_RANGE;
        return m_unsigned.write(writer, bits & stream_detail::width_mask(m_width));
    }
    template <class Reader> StreamBitError readValue(Reader& reader, std::int64_t& value) const {
        std::uint64_t bits = 0;
        const auto error = m_unsigned.read(reader, bits);
        if (error == StreamBitError::NONE)
            value = std::bit_cast<std::int64_t>(stream_detail::extend_signed(bits, m_width));
        return error;
    }

public:
    CBitSignedCodec(unsigned width, StreamValueBitOrder order)
        : m_unsigned(width, order), m_width(width) {}
    StreamRepresentation representation() const noexcept {
        return m_unsigned.representation();
    }
    CStreamBoundary boundaryContract() const noexcept {
        return m_unsigned.boundaryContract();
    }
    StreamBitError write(CBitWriter& writer, std::int64_t value) const noexcept {
        return writeValue(writer, value);
    }
    StreamBitError read(CBitReader& reader, std::int64_t& value) const noexcept {
        return readValue(reader, value);
    }
    StreamBitError skip(CBitReader& reader) const noexcept {
        return m_unsigned.skip(reader);
    }
    StreamBitError write(CStreamBitWriter& writer, std::int64_t value) const {
        return writeValue(writer, value);
    }
    StreamBitError read(CStreamBitReader& reader, std::int64_t& value) const {
        return readValue(reader, value);
    }
    StreamBitError skip(CStreamBitReader& reader) const {
        return m_unsigned.skip(reader);
    }
};

/** Fixed-width Boolean with two distinct configurable bit patterns.
 * Width and significance are independent of the cursor's packing order.
 * Other patterns are invalid: a read consumes the field but does not change
 * the output Boolean. Skip ignores the pattern. No implicit alignment.
 */
class CBitBooleanCodec final {
    CBitUnsignedCodec m_unsigned;
    std::uint64_t m_false;
    std::uint64_t m_true;

    template <class Reader> StreamBitError readValue(Reader& reader, bool& value) const {
        std::uint64_t bits = 0;
        const auto error = m_unsigned.read(reader, bits);
        if (error != StreamBitError::NONE)
            return error;
        if (bits != m_false && bits != m_true)
            return StreamBitError::VALUE_OUT_OF_RANGE;
        value = bits == m_true;
        return StreamBitError::NONE;
    }

public:
    CBitBooleanCodec(unsigned width, StreamValueBitOrder order, std::uint64_t false_bits = 0,
                     std::uint64_t true_bits = 1)
        : m_unsigned(width, order), m_false(false_bits), m_true(true_bits) {
        if (m_false == m_true || !stream_detail::fits_width(m_false, width, false) ||
            !stream_detail::fits_width(m_true, width, false))
            throw CLegacyException("invalid fixed bit Boolean patterns");
    }
    StreamRepresentation representation() const noexcept {
        return m_unsigned.representation();
    }
    CStreamBoundary boundaryContract() const noexcept {
        return m_unsigned.boundaryContract();
    }
    StreamBitError write(CBitWriter& writer, bool value) const noexcept {
        return m_unsigned.write(writer, value ? m_true : m_false);
    }
    StreamBitError read(CBitReader& reader, bool& value) const noexcept {
        return readValue(reader, value);
    }
    StreamBitError skip(CBitReader& reader) const noexcept {
        return m_unsigned.skip(reader);
    }
    StreamBitError write(CStreamBitWriter& writer, bool value) const {
        return m_unsigned.write(writer, value ? m_true : m_false);
    }
    StreamBitError read(CStreamBitReader& reader, bool& value) const {
        return readValue(reader, value);
    }
    StreamBitError skip(CStreamBitReader& reader) const {
        return m_unsigned.skip(reader);
    }
};

/** Exact IEEE binary32/binary64 bit pattern on a shared bit cursor.
 * The codec owns significance order and the cursor owns physical packing.
 * No rounding, semantic validation or implicit alignment; callers retain
 * responsibility for CType bounds and nonfinite-value policy. Failed reads
 * leave the result unchanged; transport failures remain terminal.
 */
template <std::floating_point T>
    requires(sizeof(T) == 4 || sizeof(T) == 8)
class CBitFloatingCodec final {
    static_assert(std::numeric_limits<T>::is_iec559);
    using Bits = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
    CBitUnsignedCodec m_unsigned;

    template <class Writer> StreamBitError writeValue(Writer& writer, const T& value) const {
        return m_unsigned.write(writer, std::bit_cast<Bits>(value));
    }
    template <class Reader> StreamBitError readValue(Reader& reader, T& value) const {
        std::uint64_t bits = 0;
        const auto error = m_unsigned.read(reader, bits);
        if (error == StreamBitError::NONE)
            value = std::bit_cast<T>(static_cast<Bits>(bits));
        return error;
    }

public:
    explicit CBitFloatingCodec(StreamValueBitOrder order) : m_unsigned(sizeof(T) * 8, order) {}
    StreamRepresentation representation() const noexcept {
        return m_unsigned.representation();
    }
    CStreamBoundary boundaryContract() const noexcept {
        return m_unsigned.boundaryContract();
    }
    StreamBitError write(CBitWriter& writer, const T& value) const noexcept {
        return writeValue(writer, value);
    }
    StreamBitError read(CBitReader& reader, T& value) const noexcept {
        return readValue(reader, value);
    }
    StreamBitError skip(CBitReader& reader) const noexcept {
        return m_unsigned.skip(reader);
    }
    StreamBitError write(CStreamBitWriter& writer, const T& value) const {
        return writeValue(writer, value);
    }
    StreamBitError read(CStreamBitReader& reader, T& value) const {
        return readValue(reader, value);
    }
    StreamBitError skip(CStreamBitReader& reader) const {
        return m_unsigned.skip(reader);
    }
};

namespace stream_detail {
class CFixedWidthInteger final : public CStreamIntegerCodec {
    unsigned m_bytes;
    StreamByteOrder m_order;

    CFixedWidthInteger(unsigned bytes, StreamByteOrder order) noexcept
        : m_bytes(bytes), m_order(order) {}

public:
    static CResult<std::shared_ptr<const CStreamIntegerCodec>> createImpl(
        unsigned bytes, StreamByteOrder order, CCallStackDebugContext& ctx) {
        if (!bytes || bytes > 8)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_INTEGER_SHAPE,
                                   "invalid fixed integer byte width"));
        if (order != StreamByteOrder::LITTLE_ENDIAN_ORDER &&
            order != StreamByteOrder::BIG_ENDIAN_ORDER)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                   "invalid fixed integer byte order"));
        return std::shared_ptr<const CStreamIntegerCodec>(new CFixedWidthInteger(bytes, order));
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::FIXED_BYTES, m_bytes};
    }
    CResult<std::monostate> writeImpl(std::ostream& out, std::uint64_t bits,
                                      CStreamIntegerShape shape,
                                      CCallStackDebugContext& context) const override {
        return write_fixed_width_integer_impl(out, bits, shape, m_bytes, m_order, context);
    }
    CResult<std::uint64_t> readImpl(std::istream& in, CStreamIntegerShape shape,
                                    CCallStackDebugContext& context) const override {
        return read_fixed_width_integer_impl(in, shape, m_bytes, m_order, context);
    }
};
} // namespace stream_detail

/** Create an integer codec with an independent physical width of 1–8 octets.
 * Native shapes remain 1, 2, 4 or 8 octets. Signed values use two's complement
 * and are sign extended when widened; narrowing is checked in both directions.
 * Invalid values are rejected before publication; transport failures may leave
 * partial output or consumed input, as with existing stream codecs.
 */
[[nodiscard]] inline CResult<std::shared_ptr<const CStreamIntegerCodec>>
tryFixedWidthInteger(unsigned bytes, StreamByteOrder order) {
    CCallStackDebugContext ctx;
    return stream_detail::CFixedWidthInteger::createImpl(bytes, order, ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::shared_ptr<const CStreamIntegerCodec> fixed_width_integer(unsigned bytes,
                                                                      StreamByteOrder order) {
    return detail::legacy_result_value(tryFixedWidthInteger(bytes, order));
}
#endif

} // namespace lo6rs::serialization
