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
        const auto mask = integer_max(shape);
        if (bits > mask)
            throw CError("stream integer width exceeded");
        if (shape.m_signedness == StreamSignedness::SIGNED_VALUE) {
            const bool b_negative = (bits & (UINT64_C(1) << (shape.m_bytes * 8 - 1))) != 0;
            bits = ((bits << 1) ^ (b_negative ? mask : 0)) & mask;
        }
        if (m_order == StreamByteOrder::LITTLE_ENDIAN_ORDER) {
            detail::var_write(out, bits);
        } else {
            unsigned shift = 0;
            for (auto remaining = bits; remaining >= 128; remaining >>= 7)
                shift += 7;
            for (; shift != 0; shift -= 7)
                detail::put(out, static_cast<char>(((bits >> shift) & 127) | 128));
            detail::put(out, static_cast<char>(bits & 127));
        }
    }
    std::uint64_t read(std::istream& in, CStreamIntegerShape shape) const override {
        const auto mask = integer_max(shape);
        const auto groups = (shape.m_bytes * 8 + 6) / 7;
        std::uint64_t bits = 0;
        for (unsigned i = 0; i < groups; ++i) {
            const auto byte = static_cast<unsigned char>(detail::get(in));
            const auto chunk = static_cast<std::uint64_t>(byte & 127);
            const bool b_more = (byte & 128) != 0;
            if (m_order == StreamByteOrder::LITTLE_ENDIAN_ORDER) {
                const unsigned shift = i * 7;
                if (chunk > (mask >> shift))
                    throw CError("base128 overflow");
                bits |= chunk << shift;
                if (i != 0 && !b_more && chunk == 0)
                    throw CError("noncanonical base128 integer");
            } else {
                if (i == 0 && b_more && chunk == 0)
                    throw CError("noncanonical base128 integer");
                if (bits > ((mask - chunk) >> 7))
                    throw CError("base128 overflow");
                bits = (bits << 7) | chunk;
            }
            if (!b_more) {
                if (shape.m_signedness == StreamSignedness::SIGNED_VALUE)
                    bits = (bits >> 1) ^ ((bits & 1) != 0 ? mask : 0);
                return bits;
            }
        }
        throw CError("base128 overflow");
    }
};
class CBase128Index final : public CStreamIndexCodec {
    CBase128Integer m_integer;

public:
    explicit CBase128Index(StreamByteOrder order) : m_integer(order) {}
    StreamRepresentation representation() const noexcept override {
        return m_integer.representation();
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return m_integer.boundaryContract();
    }
    void write(std::ostream& out, std::size_t value) const override {
        if (value > UINT32_MAX)
            throw CError("stream index exceeds 32 bits");
        m_integer.write(out, value, {4, StreamSignedness::UNSIGNED_VALUE});
    }
    std::size_t read(std::istream& in) const override {
        return static_cast<std::size_t>(m_integer.read(in, {4, StreamSignedness::UNSIGNED_VALUE}));
    }
};
class CUnicodeScalarIndex final : public CStreamIndexCodec {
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
