/** @file
 * @brief Width- and signedness-aware integer representation codecs.
 */
#pragma once
#include <lo6rs/formats/binary.hpp>
#include <lo6rs/formats/text.hpp>
#include <lo6rs/stream/boundaries.hpp>

namespace lo6rs::serialization {
enum class StreamTokenBoundary { SELF_DELIMITING, GRAMMAR_SEPARATOR };
/// Encode integral bit patterns of the supplied native width and signedness.
/// Do not silently truncate values; the physical representation may be variable-width.
class CStreamIntegerCodec {
public:
    virtual ~CStreamIntegerCodec() = default;
    virtual StreamRepresentation representation() const noexcept = 0;
    // Legacy extension hook; new components should describe their full contract.
    virtual StreamTokenBoundary boundary() const noexcept {
        return StreamTokenBoundary::SELF_DELIMITING;
    }
    virtual CStreamBoundary boundaryContract() const noexcept {
        switch (boundary()) {
        case StreamTokenBoundary::SELF_DELIMITING:
            return {};
        case StreamTokenBoundary::GRAMMAR_SEPARATOR:
            return {StreamBoundaryKind::GRAMMAR_SEPARATOR};
        }
        return {static_cast<StreamBoundaryKind>(-1)};
    }
    virtual void write(std::ostream&, std::uint64_t, CStreamIntegerShape) const = 0;
    virtual std::uint64_t read(std::istream&, CStreamIntegerShape) const = 0;
};
namespace stream_detail {
inline std::uint64_t integer_max(CStreamIntegerShape shape) {
    if (shape.m_signedness != StreamSignedness::SIGNED_VALUE &&
        shape.m_signedness != StreamSignedness::UNSIGNED_VALUE)
        throw CError("invalid stream integer signedness");
    switch (shape.m_bytes) {
    case 1:
        return UINT8_MAX;
    case 2:
        return UINT16_MAX;
    case 4:
        return UINT32_MAX;
    case 8:
        return UINT64_MAX;
    default:
        throw CError("invalid stream integer width");
    }
}
template <class F> class CIntegerCodec final : public CStreamIntegerCodec {
    template <class U>
    static void put(std::ostream& out, std::uint64_t bits, StreamSignedness sign) {
        if (sign == StreamSignedness::SIGNED_VALUE)
            F::scalarWrite(out, std::bit_cast<std::make_signed_t<U>>(static_cast<U>(bits)));
        else
            F::scalarWrite(out, static_cast<U>(bits));
    }
    template <class U> static std::uint64_t get(std::istream& in, StreamSignedness sign) {
        if (sign == StreamSignedness::SIGNED_VALUE)
            return std::bit_cast<U>(F::template scalarRead<std::make_signed_t<U>>(in));
        return F::template scalarRead<U>(in);
    }

public:
    StreamRepresentation representation() const noexcept override {
        return std::same_as<F, CText> ? StreamRepresentation::TEXT_COMPATIBLE
                                      : StreamRepresentation::BINARY_ONLY;
    }
    StreamTokenBoundary boundary() const noexcept override {
        return std::same_as<F, CText> ? StreamTokenBoundary::GRAMMAR_SEPARATOR
                                      : StreamTokenBoundary::SELF_DELIMITING;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        if constexpr (std::same_as<F, CText>)
            return {StreamBoundaryKind::GRAMMAR_SEPARATOR};
        else if constexpr (std::same_as<F, CBinary>)
            return {StreamBoundaryKind::SCHEMA_EXTENT};
        else
            return {StreamBoundaryKind::INTRINSIC};
    }
    void write(std::ostream& out, std::uint64_t bits, CStreamIntegerShape shape) const override {
        if (bits > integer_max(shape))
            throw CError("stream integer width exceeded");
        switch (shape.m_bytes) {
        case 1:
            put<std::uint8_t>(out, bits, shape.m_signedness);
            break;
        case 2:
            put<std::uint16_t>(out, bits, shape.m_signedness);
            break;
        case 4:
            put<std::uint32_t>(out, bits, shape.m_signedness);
            break;
        case 8:
            put<std::uint64_t>(out, bits, shape.m_signedness);
            break;
        }
    }
    std::uint64_t read(std::istream& in, CStreamIntegerShape shape) const override {
        (void)integer_max(shape);
        switch (shape.m_bytes) {
        case 1:
            return get<std::uint8_t>(in, shape.m_signedness);
        case 2:
            return get<std::uint16_t>(in, shape.m_signedness);
        case 4:
            return get<std::uint32_t>(in, shape.m_signedness);
        case 8:
            return get<std::uint64_t>(in, shape.m_signedness);
        }
        throw CError("invalid stream integer width");
    }
};
} // namespace stream_detail
inline std::shared_ptr<const CStreamIntegerCodec> decimal_integer() {
    static const auto v_ptr = std::make_shared<stream_detail::CIntegerCodec<CText>>();
    return v_ptr;
}
namespace stream_detail {
class CDelimitedDecimalInteger final : public CStreamIntegerCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::TEXT_COMPATIBLE;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::TERMINATOR};
    }
    void write(std::ostream& out, std::uint64_t bits, CStreamIntegerShape shape) const override {
        decimal_integer()->write(out, bits, shape);
        detail::put(out, ';');
    }
    std::uint64_t read(std::istream& in, CStreamIntegerShape shape) const override {
        auto bits = decimal_integer()->read(in, shape);
        detail::expect(in, ';');
        return bits;
    }
};
} // namespace stream_detail
inline std::shared_ptr<const CStreamIntegerCodec> delimited_decimal_integer() {
    static const auto v_ptr = std::make_shared<stream_detail::CDelimitedDecimalInteger>();
    return v_ptr;
}
inline std::shared_ptr<const CStreamIntegerCodec> little_endian_integer() {
    static const auto v_ptr = std::make_shared<stream_detail::CIntegerCodec<CBinary>>();
    return v_ptr;
}
inline std::shared_ptr<const CStreamIntegerCodec> zigzag_integer() {
    static const auto v_ptr = std::make_shared<stream_detail::CIntegerCodec<CWire>>();
    return v_ptr;
}
} // namespace lo6rs::serialization
