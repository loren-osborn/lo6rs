/** @file
 * @brief Canonical base-128 integers and Unicode scalar index encodings.
 */
#pragma once
#include <lo6rs/stream/numeric.hpp>
#include <lo6rs/stream/unicode.hpp>
#include <lo6rs/stream/unicode_index.hpp>

namespace lo6rs::serialization {
namespace stream_detail {
class CBase128Integer final : public CStreamIntegerCodec {
    StreamByteOrder m_order;

public:
    explicit CBase128Integer(StreamByteOrder order) : m_order(order) {
        if (order != StreamByteOrder::LITTLE_ENDIAN_ORDER &&
            order != StreamByteOrder::BIG_ENDIAN_ORDER)
            throw CLegacyException("invalid base128 group order");
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::INTRINSIC};
    }
    CResult<std::monostate> writeImpl(std::ostream& out, std::uint64_t bits,
                                      CStreamIntegerShape shape,
                                      CCallStackDebugContext& context) const override {
        return write_base128_integer_impl(out, bits, shape, m_order, context);
    }
    CResult<std::uint64_t> readImpl(std::istream& in, CStreamIntegerShape shape,
                                    CCallStackDebugContext& context) const override {
        return read_base128_integer_impl(in, shape, m_order, context);
    }
};
class CBase128Index final : public CStreamIndexCodec {
    StreamByteOrder m_order;

public:
    explicit CBase128Index(StreamByteOrder order) : m_order(order) {
        if (!valid_integer_order(order))
            throw CLegacyException("invalid base128 group order");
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
            LO6RS_FAIL(context,
                       CError(ErrorCode::INTEGER_WIDTH_EXCEEDED, "stream index exceeds 32 bits"));
        return write_base128_integer_impl(out, value, {4, StreamSignedness::UNSIGNED_VALUE},
                                          m_order, context);
    }
    CResult<std::size_t> readImpl(std::istream& in,
                                  CCallStackDebugContext& context) const override {
        const auto result =
            read_base128_integer_impl(in, {4, StreamSignedness::UNSIGNED_VALUE}, m_order, context);
        if (result.encounteredError())
            return CResult<std::size_t>::propagateFailure(result);
        return static_cast<std::size_t>(result.value());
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
} // namespace lo6rs::serialization
