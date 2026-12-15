/** @file
 * @brief Width- and signedness-aware integer representation codecs.
 */
#pragma once
#include <lo6rs/formats/binary_scalar.hpp>
#include <lo6rs/formats/text_scalar_read.hpp>
#include <lo6rs/formats/text_write.hpp>
#include <lo6rs/stream/boundaries.hpp>
#include <lo6rs/stream/integer_values.hpp>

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
    virtual CResult<std::monostate> writeImpl(std::ostream&, std::uint64_t, CStreamIntegerShape,
                                             CCallStackDebugContext&) const = 0;
    virtual CResult<std::uint64_t> readImpl(std::istream&, CStreamIntegerShape,
                                           CCallStackDebugContext&) const = 0;
    [[nodiscard]] CResult<std::monostate> tryWrite(std::ostream& out, std::uint64_t bits,
                                                   CStreamIntegerShape shape) const {
        CCallStackDebugContext context;
        return writeImpl(out, bits, shape, context);
    }
    [[nodiscard]] CResult<std::uint64_t> tryRead(std::istream& in, CStreamIntegerShape shape) const {
        CCallStackDebugContext context;
        return readImpl(in, shape, context);
    }
#if LO6RS_HAS_EXCEPTIONS
    // Temporary legacy entry points for unmigrated consumers. They preserve the
    // old CError convention until the surrounding dispatch migrates.
    virtual void write(std::ostream& out, std::uint64_t bits, CStreamIntegerShape shape) const {
        (void)detail::legacy_result_value(tryWrite(out, bits, shape));
    }
    virtual std::uint64_t read(std::istream& in, CStreamIntegerShape shape) const {
        return detail::legacy_result_value(tryRead(in, shape));
    }
#endif
};
namespace stream_detail {
#if LO6RS_HAS_EXCEPTIONS
inline std::uint64_t integer_max(CStreamIntegerShape shape) {
    CCallStackDebugContext context;
    return detail::legacy_result_value(integer_max_impl(shape, context));
}
// Framed integer codecs still depend on legacy field/transform interfaces.
// Remove this adapter after the frame contracts have migrated.
class CLegacyIntegerCodec : public CStreamIntegerCodec {
public:
    void write(std::ostream&, std::uint64_t, CStreamIntegerShape) const override = 0;
    std::uint64_t read(std::istream&, CStreamIntegerShape) const override = 0;
    CResult<std::monostate> writeImpl(std::ostream& out, std::uint64_t bits,
            CStreamIntegerShape shape, CCallStackDebugContext& context) const final {
        try {
            write(out, bits, shape);
            return std::monostate{};
        } catch (const CLegacyException& error) {
            LO6RS_FAIL(context, error.diagnostic());
        }
    }
    CResult<std::uint64_t> readImpl(std::istream& in, CStreamIntegerShape shape,
                                   CCallStackDebugContext& context) const final {
        try {
            return read(in, shape);
        } catch (const CLegacyException& error) {
            LO6RS_FAIL(context, error.diagnostic());
        }
    }
};
#endif
// Physical representation, not a dependency on the entire format grammar.
enum class IntegerMode { DECIMAL, FIXED, ZIGZAG };
template <IntegerMode Mode> class CIntegerCodec final : public CStreamIntegerCodec {
    template <class T>
    static CResult<std::monostate> writeScalar(std::ostream& out, T value,
                                               CCallStackDebugContext& context) {
        if constexpr (Mode == IntegerMode::DECIMAL)
            return detail::write_text_number_impl(out, value, context);
        else if constexpr (Mode == IntegerMode::FIXED)
            return detail::write_binary_scalar_impl(out, value, context);
        else
            return detail::write_wire_scalar_impl(out, value, context);
    }
    template <class T>
    static CResult<T> readScalar(std::istream& in, CCallStackDebugContext& context) {
        if constexpr (Mode == IntegerMode::DECIMAL)
            return detail::read_text_number_impl<T>(in, context);
        else if constexpr (Mode == IntegerMode::FIXED)
            return detail::read_binary_scalar_impl<T>(in, context);
        else
            return detail::read_wire_scalar_impl<T>(in, context);
    }
    template <class U>
    static CResult<std::monostate> put(std::ostream& out, std::uint64_t bits,
                                      StreamSignedness sign, CCallStackDebugContext& context) {
        if (sign == StreamSignedness::SIGNED_VALUE)
            return writeScalar(out, std::bit_cast<std::make_signed_t<U>>(static_cast<U>(bits)), context);
        return writeScalar(out, static_cast<U>(bits), context);
    }
    template <class U>
    static CResult<std::uint64_t> get(std::istream& in, StreamSignedness sign,
                                      CCallStackDebugContext& context) {
        if (sign == StreamSignedness::SIGNED_VALUE) {
            const auto result = readScalar<std::make_signed_t<U>>(in, context);
            if (result.encounteredError())
                return CResult<std::uint64_t>::propagateFailure(result);
            return std::bit_cast<U>(result.value());
        }
        const auto result = readScalar<U>(in, context);
        if (result.encounteredError())
            return CResult<std::uint64_t>::propagateFailure(result);
        return result.value();
    }

public:
    StreamRepresentation representation() const noexcept override {
        return Mode == IntegerMode::DECIMAL ? StreamRepresentation::TEXT_COMPATIBLE
                                      : StreamRepresentation::BINARY_ONLY;
    }
    StreamTokenBoundary boundary() const noexcept override {
        return Mode == IntegerMode::DECIMAL ? StreamTokenBoundary::GRAMMAR_SEPARATOR
                                      : StreamTokenBoundary::SELF_DELIMITING;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        if constexpr (Mode == IntegerMode::DECIMAL)
            return {StreamBoundaryKind::GRAMMAR_SEPARATOR};
        else if constexpr (Mode == IntegerMode::FIXED)
            return {StreamBoundaryKind::SCHEMA_EXTENT};
        else
            return {StreamBoundaryKind::INTRINSIC};
    }
    CResult<std::monostate> writeImpl(std::ostream& out, std::uint64_t bits,
            CStreamIntegerShape shape, CCallStackDebugContext& context) const override {
        CCallStackDebugContext::CFrame frame(context, {"stream integer output"});
        const auto maximum = integer_max_impl(shape, context);
        if (maximum.encounteredError())
            return CResult<std::monostate>::propagateFailure(maximum);
        if (bits > maximum.value())
            LO6RS_FAIL(context, CError(ErrorCode::INTEGER_WIDTH_EXCEEDED, "stream integer width exceeded"));
        switch (shape.m_bytes) {
        case 1: return put<std::uint8_t>(out, bits, shape.m_signedness, context);
        case 2: return put<std::uint16_t>(out, bits, shape.m_signedness, context);
        case 4: return put<std::uint32_t>(out, bits, shape.m_signedness, context);
        case 8: return put<std::uint64_t>(out, bits, shape.m_signedness, context);
        }
        std::terminate(); // integer_max_impl already checked the shape.
    }
    CResult<std::uint64_t> readImpl(std::istream& in, CStreamIntegerShape shape,
                                   CCallStackDebugContext& context) const override {
        CCallStackDebugContext::CFrame frame(context, {"stream integer"});
        const auto maximum = integer_max_impl(shape, context);
        if (maximum.encounteredError())
            return maximum;
        switch (shape.m_bytes) {
        case 1: return get<std::uint8_t>(in, shape.m_signedness, context);
        case 2: return get<std::uint16_t>(in, shape.m_signedness, context);
        case 4: return get<std::uint32_t>(in, shape.m_signedness, context);
        case 8: return get<std::uint64_t>(in, shape.m_signedness, context);
        }
        std::terminate();
    }
};
} // namespace stream_detail
inline std::shared_ptr<const CStreamIntegerCodec> decimal_integer() {
    static const auto v_ptr = std::make_shared<stream_detail::CIntegerCodec<stream_detail::IntegerMode::DECIMAL>>();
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
    CResult<std::monostate> writeImpl(std::ostream& out, std::uint64_t bits,
            CStreamIntegerShape shape, CCallStackDebugContext& context) const override {
        CCallStackDebugContext::CFrame frame(context, {"delimited decimal integer output"});
        const auto status = decimal_integer()->writeImpl(out, bits, shape, context);
        if (status.encounteredError())
            return status;
        return detail::write_byte_impl(out, ';', context);
    }
    CResult<std::uint64_t> readImpl(std::istream& in, CStreamIntegerShape shape,
                                   CCallStackDebugContext& context) const override {
        CCallStackDebugContext::CFrame frame(context, {"delimited decimal integer"});
        const auto bits = decimal_integer()->readImpl(in, shape, context);
        if (bits.encounteredError())
            return bits;
        const auto status = detail::expect_delimiter_impl(in, ';', context);
        if (status.encounteredError())
            return CResult<std::uint64_t>::propagateFailure(status);
        return bits.value();
    }
};
} // namespace stream_detail
inline std::shared_ptr<const CStreamIntegerCodec> delimited_decimal_integer() {
    static const auto v_ptr = std::make_shared<stream_detail::CDelimitedDecimalInteger>();
    return v_ptr;
}
inline std::shared_ptr<const CStreamIntegerCodec> little_endian_integer() {
    static const auto v_ptr = std::make_shared<stream_detail::CIntegerCodec<stream_detail::IntegerMode::FIXED>>();
    return v_ptr;
}
inline std::shared_ptr<const CStreamIntegerCodec> zigzag_integer() {
    static const auto v_ptr = std::make_shared<stream_detail::CIntegerCodec<stream_detail::IntegerMode::ZIGZAG>>();
    return v_ptr;
}
} // namespace lo6rs::serialization
