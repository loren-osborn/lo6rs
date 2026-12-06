/** @file
 * @brief Nonnegative index and count codecs.
 */
#pragma once
#include <lo6rs/formats/numbers.hpp>
#include <lo6rs/stream/boundaries.hpp>
#include <cstdint>

namespace lo6rs::serialization {
/// Immutable encoding of nonnegative indices and counts.
/// A codec must supply an independent scalar boundary and reject out-of-range values.
class CStreamIndexCodec {
public:
    virtual ~CStreamIndexCodec() = default;
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual void write(std::ostream&, std::size_t) const = 0;
    virtual std::size_t read(std::istream&) const = 0;
    virtual CStreamBoundary boundaryContract() const noexcept {
        return {};
    }
};
namespace stream_detail {
enum class IndexMode { FIXED32, VARIABLE, NETWORK32, DECIMAL };
class CIndexCodec final : public CStreamIndexCodec {
    IndexMode m_mode;

public:
    explicit CIndexCodec(IndexMode mode) : m_mode(mode) {}
    StreamRepresentation representation() const noexcept override {
        return m_mode == IndexMode::DECIMAL ? StreamRepresentation::TEXT_COMPATIBLE
                                            : StreamRepresentation::BINARY_ONLY;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        switch (m_mode) {
        case IndexMode::FIXED32:
        case IndexMode::NETWORK32:
            return {StreamBoundaryKind::FIXED_BYTES, 4};
        case IndexMode::VARIABLE:
            return {StreamBoundaryKind::INTRINSIC};
        case IndexMode::DECIMAL:
            return {StreamBoundaryKind::TERMINATOR};
        }
        return {};
    }
    void write(std::ostream& out, std::size_t n) const override {
        if (n > UINT32_MAX)
            throw CError("stream index exceeds 32 bits");
        auto v = static_cast<std::uint32_t>(n);
        switch (m_mode) {
        case IndexMode::FIXED32:
            detail::fixed_write(out, v);
            break;
        case IndexMode::VARIABLE:
            detail::var_write(out, v);
            break;
        case IndexMode::NETWORK32:
            for (unsigned i = 4; i; --i)
                detail::put(out, static_cast<char>(v >> ((i - 1) * 8)));
            break;
        case IndexMode::DECIMAL:
            detail::number_write(out, v);
            detail::put(out, ';');
            break;
        }
    }
    std::size_t read(std::istream& in) const override {
        switch (m_mode) {
        case IndexMode::FIXED32:
            return detail::fixed_read<std::uint32_t>(in);
        case IndexMode::VARIABLE:
            return detail::var_read<std::uint32_t>(in);
        case IndexMode::NETWORK32: {
            std::uint32_t v = 0;
            for (unsigned i = 0; i < 4; ++i)
                v = (v << 8) | static_cast<unsigned char>(detail::get(in));
            return v;
        }
        case IndexMode::DECIMAL: {
            auto v = detail::number_read<std::uint32_t>(in);
            detail::expect(in, ';');
            return v;
        }
        }
        throw CError("invalid stream index codec");
    }
};
} // namespace stream_detail
inline auto little_endian_index32() {
    static const std::shared_ptr<const CStreamIndexCodec> v_ptr =
        std::make_shared<stream_detail::CIndexCodec>(stream_detail::IndexMode::FIXED32);
    return v_ptr;
}
inline auto varuint_index() {
    static const std::shared_ptr<const CStreamIndexCodec> v_ptr =
        std::make_shared<stream_detail::CIndexCodec>(stream_detail::IndexMode::VARIABLE);
    return v_ptr;
}
inline auto network_index32() {
    static const std::shared_ptr<const CStreamIndexCodec> v_ptr =
        std::make_shared<stream_detail::CIndexCodec>(stream_detail::IndexMode::NETWORK32);
    return v_ptr;
}
inline auto decimal_index() {
    static const std::shared_ptr<const CStreamIndexCodec> v_ptr =
        std::make_shared<stream_detail::CIndexCodec>(stream_detail::IndexMode::DECIMAL);
    return v_ptr;
}
} // namespace lo6rs::serialization
