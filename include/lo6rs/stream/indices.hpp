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
    virtual CStreamBoundary boundary_contract() const noexcept {
        return {};
    }
};
namespace stream_detail {
enum class IndexMode { fixed32, variable, network32, decimal };
class IndexCodec final : public CStreamIndexCodec {
    IndexMode mode_;

public:
    explicit IndexCodec(IndexMode mode) : mode_(mode) {}
    StreamRepresentation representation() const noexcept override {
        return mode_ == IndexMode::decimal ? StreamRepresentation::text_compatible
                                           : StreamRepresentation::binary_only;
    }
    CStreamBoundary boundary_contract() const noexcept override {
        switch (mode_) {
        case IndexMode::fixed32:
        case IndexMode::network32:
            return {StreamBoundaryKind::fixed_bytes, 4};
        case IndexMode::variable:
            return {StreamBoundaryKind::intrinsic};
        case IndexMode::decimal:
            return {StreamBoundaryKind::terminator};
        }
        return {};
    }
    void write(std::ostream& out, std::size_t n) const override {
        if (n > UINT32_MAX)
            throw Error("stream index exceeds 32 bits");
        auto v = static_cast<std::uint32_t>(n);
        switch (mode_) {
        case IndexMode::fixed32:
            detail::fixed_write(out, v);
            break;
        case IndexMode::variable:
            detail::var_write(out, v);
            break;
        case IndexMode::network32:
            for (unsigned i = 4; i; --i)
                detail::put(out, static_cast<char>(v >> ((i - 1) * 8)));
            break;
        case IndexMode::decimal:
            detail::number_write(out, v);
            detail::put(out, ';');
            break;
        }
    }
    std::size_t read(std::istream& in) const override {
        switch (mode_) {
        case IndexMode::fixed32:
            return detail::fixed_read<std::uint32_t>(in);
        case IndexMode::variable:
            return detail::var_read<std::uint32_t>(in);
        case IndexMode::network32: {
            std::uint32_t v = 0;
            for (unsigned i = 0; i < 4; ++i)
                v = (v << 8) | static_cast<unsigned char>(detail::get(in));
            return v;
        }
        case IndexMode::decimal: {
            auto v = detail::number_read<std::uint32_t>(in);
            detail::expect(in, ';');
            return v;
        }
        }
        throw Error("invalid stream index codec");
    }
};
} // namespace stream_detail
inline auto little_endian_index32() {
    static const std::shared_ptr<const CStreamIndexCodec> v =
        std::make_shared<stream_detail::IndexCodec>(stream_detail::IndexMode::fixed32);
    return v;
}
inline auto varuint_index() {
    static const std::shared_ptr<const CStreamIndexCodec> v =
        std::make_shared<stream_detail::IndexCodec>(stream_detail::IndexMode::variable);
    return v;
}
inline auto network_index32() {
    static const std::shared_ptr<const CStreamIndexCodec> v =
        std::make_shared<stream_detail::IndexCodec>(stream_detail::IndexMode::network32);
    return v;
}
inline auto decimal_index() {
    static const std::shared_ptr<const CStreamIndexCodec> v =
        std::make_shared<stream_detail::IndexCodec>(stream_detail::IndexMode::decimal);
    return v;
}
} // namespace lo6rs::serialization
