/** @file
 * @brief Nonnegative index and count codecs.
 */
#pragma once
#include <lo6rs/formats/numbers.hpp>
#include <lo6rs/stream/integer_values.hpp>
#include <lo6rs/stream/boundaries.hpp>
#include <cstdint>

namespace lo6rs::serialization {
/// Immutable encoding of nonnegative indices and counts.
/// A codec must supply an independent scalar boundary and reject out-of-range values.
class CStreamIndexCodec {
public:
    virtual ~CStreamIndexCodec() = default;
    virtual StreamRepresentation representation() const noexcept = 0;
    /// Shared virtual result contract. Implementations propagate the active
    /// diagnostics all the way to the source of a failure.
    virtual CResult<std::monostate> writeImpl(std::ostream&, std::size_t,
                                              CCallStackDebugContext&) const = 0;
    virtual CResult<std::size_t> readImpl(std::istream&, CCallStackDebugContext&) const = 0;
#if LO6RS_HAS_EXCEPTIONS
    // Temporary legacy adapters for consumers of the old CError convention.
    /// @exceptionsonly
    virtual void write(std::ostream& out, std::size_t value) const {
        (void)detail::legacy_result_value(tryWrite(out, value));
    }
    /// @exceptionsonly
    virtual std::size_t read(std::istream& in) const {
        return detail::legacy_result_value(tryRead(in));
    }
#endif
    [[nodiscard]] CResult<std::monostate> tryWrite(std::ostream& out, std::size_t value) const {
        CCallStackDebugContext context;
        return writeImpl(out, value, context);
    }
    [[nodiscard]] CResult<std::size_t> tryRead(std::istream& in) const {
        CCallStackDebugContext context;
        return readImpl(in, context);
    }
    virtual CStreamBoundary boundaryContract() const noexcept {
        return {};
    }
};
#if LO6RS_HAS_EXCEPTIONS
namespace stream_detail {
// Explicit transitional base for the few unmigrated index implementations.
// Their existing CError failure convention is preserved, but the live failure
// stack cannot be recovered. Delete this base after those codecs migrate.
/// @exceptionsonly
class CLegacyIndexCodec : public CStreamIndexCodec {
public:
    /// @exceptionsonly
    void write(std::ostream&, std::size_t) const override = 0;
    /// @exceptionsonly
    std::size_t read(std::istream&) const override = 0;
    /// @exceptionsonly
    CResult<std::monostate> writeImpl(std::ostream& out, std::size_t value,
                                      CCallStackDebugContext& context) const final {
        try {
            write(out, value);
            return std::monostate{};
        } catch (const CLegacyException& error) {
            LO6RS_FAIL(context, error.diagnostic());
        }
    }
    /// @exceptionsonly
    CResult<std::size_t> readImpl(std::istream& in, CCallStackDebugContext& context) const final {
        try {
            return read(in);
        } catch (const CLegacyException& error) {
            LO6RS_FAIL(context, error.diagnostic());
        }
    }
};
} // namespace stream_detail
#endif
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
    CResult<std::monostate> writeImpl(std::ostream& out, std::size_t n,
                                      CCallStackDebugContext& context) const override {
        CCallStackDebugContext::CFrame frame(context, {"stream index output"});
        if (n > UINT32_MAX)
            LO6RS_FAIL(context,
                       CError(ErrorCode::INTEGER_WIDTH_EXCEEDED, "stream index exceeds 32 bits"));
        const auto v = static_cast<std::uint32_t>(n);
        switch (m_mode) {
        case IndexMode::FIXED32:
            return detail::write_fixed_impl(out, v, context);
        case IndexMode::VARIABLE:
            return detail::write_varint_impl(out, v, context);
        case IndexMode::NETWORK32:
            return write_fixed_width_integer_impl(out, v, {4, StreamSignedness::UNSIGNED_VALUE}, 4,
                                                  StreamByteOrder::BIG_ENDIAN_ORDER, context);
        case IndexMode::DECIMAL: {
            auto status = detail::write_text_number_impl(out, v, context);
            if (status.encounteredError())
                return status;
            return detail::write_byte_impl(out, ';', context);
        }
        }
        LO6RS_FAIL(context, CError("invalid stream index codec"));
    }
    CResult<std::size_t> readImpl(std::istream& in,
                                  CCallStackDebugContext& context) const override {
        CCallStackDebugContext::CFrame frame(context, {"stream index"});
        switch (m_mode) {
        case IndexMode::FIXED32: {
            const auto result = detail::read_fixed_impl<std::uint32_t>(in, context);
            if (result.encounteredError())
                return CResult<std::size_t>::propagateFailure(result);
            return result.value();
        }
        case IndexMode::VARIABLE: {
            const auto result = detail::read_varint_impl<std::uint32_t>(in, context);
            if (result.encounteredError())
                return CResult<std::size_t>::propagateFailure(result);
            return result.value();
        }
        case IndexMode::NETWORK32: {
            const auto result =
                read_fixed_width_integer_impl(in, {4, StreamSignedness::UNSIGNED_VALUE}, 4,
                                              StreamByteOrder::BIG_ENDIAN_ORDER, context);
            if (result.encounteredError())
                return CResult<std::size_t>::propagateFailure(result);
            return static_cast<std::size_t>(result.value());
        }
        case IndexMode::DECIMAL: {
            const auto result = detail::read_text_number_impl<std::uint32_t>(in, context);
            if (result.encounteredError())
                return CResult<std::size_t>::propagateFailure(result);
            const auto status = detail::expect_delimiter_impl(in, ';', context);
            if (status.encounteredError())
                return CResult<std::size_t>::propagateFailure(status);
            return result.value();
        }
        }
        LO6RS_FAIL(context, CError("invalid stream index codec"));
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
