/** @file
 * @brief Canonical base-128 integers and Unicode scalar index encodings.
 */
#pragma once
#include <lo6rs/stream/numeric.hpp>
#include <lo6rs/stream/unicode.hpp>

namespace lo6rs::serialization {
namespace stream_detail {
class CBase128Integer final : public CStreamIntegerCodec {
    StreamByteOrder m_order;

public:
    explicit CBase128Integer(StreamByteOrder order) : m_order(order) {
        if (order != StreamByteOrder::LITTLE_ENDIAN_ORDER &&
            order != StreamByteOrder::BIG_ENDIAN_ORDER)
            throw CError("invalid base128 group order");
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::INTRINSIC};
    }
    void write(std::ostream& out, std::uint64_t bits, CStreamIntegerShape shape) const override {
        detail::legacy_result_value(tryWriteBase128Integer(out, bits, shape, m_order));
    }
    std::uint64_t read(std::istream& in, CStreamIntegerShape shape) const override {
        return detail::legacy_result_value(tryReadBase128Integer(in, shape, m_order));
    }
};
class CBase128Index final : public CStreamIndexCodec {
    StreamByteOrder m_order;

public:
    explicit CBase128Index(StreamByteOrder order) : m_order(order) {
        if (!valid_integer_order(order))
            throw CError("invalid base128 group order");
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::INTRINSIC};
    }
    CResult<std::monostate> writeImpl(std::ostream& out, std::size_t value,
                                     CCallStackDebugContext& context) const override {
        if (value > UINT32_MAX)
            LO6RS_FAIL(context, CError(ErrorCode::INTEGER_WIDTH_EXCEEDED,
                                      "stream index exceeds 32 bits"));
        return write_base128_integer_impl(out, value, {4, StreamSignedness::UNSIGNED_VALUE},
                                          m_order, context);
    }
    CResult<std::size_t> readImpl(std::istream& in,
                                  CCallStackDebugContext& context) const override {
        const auto result = read_base128_integer_impl(in, {4, StreamSignedness::UNSIGNED_VALUE},
                                                      m_order, context);
        if (result.encounteredError())
            return CResult<std::size_t>::propagateFailure(result);
        return static_cast<std::size_t>(result.value());
    }
};
class CUnicodeScalarIndex final : public CLegacyIndexCodec {
    StreamCharacterEncoding m_encoding;

public:
    explicit CUnicodeScalarIndex(StreamCharacterEncoding encoding) : m_encoding(encoding) {
        (void)character_unit_bytes(encoding);
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::INTRINSIC};
    }
    void write(std::ostream& out, std::size_t value) const override {
        if (value > 0x10ffff || !valid_unicode_scalar(static_cast<std::uint32_t>(value)))
            throw CError("index is not a Unicode scalar");
        write_unicode_scalar(out, m_encoding, static_cast<char32_t>(value));
    }
    std::size_t read(std::istream& in) const override {
        std::size_t remaining = 4;
        return static_cast<std::size_t>(read_unicode_scalar(in, m_encoding, remaining));
    }
};
} // namespace stream_detail

/** Encode integers as canonical base-128 groups with the high bit indicating
 * continuation. Order selects least-significant or most-significant group
 * first. Signed shapes use ZigZag before group encoding; unsigned shapes use
 * their value directly. LE is compatible with the existing Wire integer codec.
 * Reject nonminimal encodings, truncation and native-width overflow; a failed
 * read need not rewind, but reads at most ceil(native bits / 7) octets.
 */
inline std::shared_ptr<const CStreamIntegerCodec> base128_integer(StreamByteOrder order) {
    return std::make_shared<stream_detail::CBase128Integer>(order);
}
/// Canonical unsigned base-128 index/count with the existing 32-bit index range.
inline std::shared_ptr<const CStreamIndexCodec> base128_index(StreamByteOrder order) {
    return std::make_shared<stream_detail::CBase128Index>(order);
}
/** Direct numerical interpretation of one strict Unicode scalar, using the
 * selected UTF-8/UTF-16 representation. Only 0..0x10ffff excluding surrogates
 * are representable; this is not a dense count range or a general varint.
 * Binary-only because arbitrary scalar values include control characters.
 */
inline std::shared_ptr<const CStreamIndexCodec>
unicode_scalar_index(StreamCharacterEncoding encoding) {
    return std::make_shared<stream_detail::CUnicodeScalarIndex>(encoding);
}
} // namespace lo6rs::serialization
