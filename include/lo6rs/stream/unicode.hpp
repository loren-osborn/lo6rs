/** @file
 * @brief Strict Unicode scalar encodings and counted Unicode string representations.
 */
#pragma once
#include <lo6rs/stream/strings.hpp>
#include <lo6rs/stream/unicode_scalar.hpp>

namespace lo6rs::serialization {
namespace stream_detail {
class CUnicodeLengthString final : public CStreamStringCodec {
    std::shared_ptr<const CStreamIndexCodec> m_pLength;
    StreamCharacterEncoding m_encoding;
    StreamCharacterLengthUnit m_unit;
    std::size_t m_unitBytes;

    CUnicodeLengthString(std::shared_ptr<const CStreamIndexCodec> length_ptr,
                         StreamCharacterEncoding encoding, StreamCharacterLengthUnit unit,
                         std::size_t unit_bytes)
        : m_pLength(std::move(length_ptr)), m_encoding(encoding), m_unit(unit),
          m_unitBytes(unit_bytes) {}

public:
    static CResult<std::shared_ptr<const CStreamStringCodec>>
    createImpl(std::shared_ptr<const CStreamIndexCodec> length_ptr,
               StreamCharacterEncoding encoding, StreamCharacterLengthUnit unit,
               CCallStackDebugContext& ctx) {
        using Result = CResult<std::shared_ptr<const CStreamStringCodec>>;
        const auto unit_bytes = unicode_unit_bytes(encoding);
        if (!unit_bytes)
            LO6RS_FAIL(
                ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION, "invalid character encoding"));
        if (!length_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                   "missing Unicode length codec"));
        auto valid = tryRequireStreamIndexBoundary(length_ptr->boundaryContract());
        if (valid.encounteredError())
            return Result::propagateFailure(valid);
        if (unit != StreamCharacterLengthUnit::BYTES &&
            unit != StreamCharacterLengthUnit::CODE_UNITS &&
            unit != StreamCharacterLengthUnit::SCALAR_VALUES)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                   "invalid Unicode length unit"));
        return std::shared_ptr<const CStreamStringCodec>(
            new CUnicodeLengthString(std::move(length_ptr), encoding, unit, unit_bytes));
    }
    StreamRepresentation representation() const noexcept override {
        // Valid Unicode alone does not guarantee compatibility with a text grammar.
        return StreamRepresentation::BINARY_ONLY;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        switch (m_unit) {
        case StreamCharacterLengthUnit::BYTES:
            return {StreamBoundaryKind::BYTE_LENGTH_PREFIX};
        case StreamCharacterLengthUnit::CODE_UNITS:
            return {StreamBoundaryKind::CODE_UNIT_COUNT};
        case StreamCharacterLengthUnit::SCALAR_VALUES:
            return {StreamBoundaryKind::SCALAR_VALUE_COUNT};
        }
        return {};
    }
    CResult<std::monostate> writeImpl(std::ostream& out, std::string_view value, const CContext& c,
                                      const CStreamStringServices&,
                                      CCallStackDebugContext& context) const override {
        CCallStackDebugContext::CFrame frame(context, {"Unicode string output"});
        if (value.size() > c.limits().m_maxString)
            LO6RS_FAIL(context,
                       CError(ErrorCode::STRING_LIMIT_EXCEEDED, "Unicode string limit exceeded"));
        std::istringstream source{std::string(value)};
        std::stringbuf buffer;
        auto budget = c.limits().m_maxGraphBytes;
        detail::CLimitedOutput bounded(&buffer, budget);
        std::ostream payload(&bounded);
        auto remaining = value.size();
        std::size_t scalars = 0;
        while (remaining) {
            const auto scalar =
                read_unicode_scalar_impl(source, StreamCharacterEncoding::UTF8, remaining, context);
            if (scalar.encounteredError())
                return CResult<std::monostate>::propagateFailure(scalar);
            const auto status =
                write_unicode_scalar_impl(payload, m_encoding, scalar.value(), context);
            if (status.encounteredError())
                return status;
            ++scalars;
        }
        const auto bytes = buffer.view().size();
        const auto count = m_unit == StreamCharacterLengthUnit::BYTES        ? bytes
                           : m_unit == StreamCharacterLengthUnit::CODE_UNITS ? bytes / m_unitBytes
                                                                             : scalars;
        const auto status = m_pLength->writeImpl(out, count, context);
        if (status.encounteredError())
            return status;
        return detail::write_bytes_impl(out, buffer.view(), context);
    }
    CResult<std::string> readImpl(std::istream& in, const CContext& c, const CStreamStringServices&,
                                  CCallStackDebugContext& context) const override {
        CCallStackDebugContext::CFrame frame(context, {"Unicode string"});
        const auto length = m_pLength->readImpl(in, context);
        if (length.encounteredError())
            return CResult<std::string>::propagateFailure(length);
        const auto count = length.value();
        auto remaining = c.limits().m_maxGraphBytes;
        const bool scalar_count = m_unit == StreamCharacterLengthUnit::SCALAR_VALUES;
        if (scalar_count) {
            if (count > c.limits().m_maxString || count > remaining / m_unitBytes)
                LO6RS_FAIL(context, CError("Unicode scalar count exceeds limits"));
        } else if (m_unit == StreamCharacterLengthUnit::CODE_UNITS) {
            if (count > remaining / m_unitBytes)
                LO6RS_FAIL(context, CError("Unicode code unit count exceeds byte budget"));
            remaining = count * m_unitBytes;
        } else {
            if (count > remaining || count % m_unitBytes)
                LO6RS_FAIL(context, CError("invalid Unicode byte extent"));
            remaining = count;
        }
        std::stringbuf buffer;
        auto budget = c.limits().m_maxString;
        detail::CLimitedOutput bounded(&buffer, budget);
        std::ostream result(&bounded);
        std::size_t scalars = 0;
        while (scalar_count ? scalars < count : remaining != 0) {
            const auto scalar = read_unicode_scalar_impl(in, m_encoding, remaining, context);
            if (scalar.encounteredError())
                return CResult<std::string>::propagateFailure(scalar);
            const auto status = write_unicode_scalar_impl(result, StreamCharacterEncoding::UTF8,
                                                          scalar.value(), context);
            if (status.encounteredError())
                return CResult<std::string>::propagateFailure(status);
            ++scalars;
        }
        return buffer.str();
    }
};
} // namespace stream_detail
/// A strict UTF-8 semantic string, transcoded to the selected wire encoding and
/// prefixed with the selected length unit. The semantic byte limit is m_maxString;
/// the encoded payload byte budget is m_maxGraphBytes (prefix separately framed).
/// No normalization or BOM handling. Legacy byte-preserving codecs are unchanged.
[[nodiscard]] inline CResult<std::shared_ptr<const CStreamStringCodec>>
tryUnicodeLengthString(std::shared_ptr<const CStreamIndexCodec> length_ptr,
                       StreamCharacterEncoding encoding, StreamCharacterLengthUnit unit) {
    CCallStackDebugContext ctx;
    return stream_detail::CUnicodeLengthString::createImpl(std::move(length_ptr), encoding, unit,
                                                           ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::shared_ptr<const CStreamStringCodec>
unicode_length_string(std::shared_ptr<const CStreamIndexCodec> length_ptr,
                      StreamCharacterEncoding encoding, StreamCharacterLengthUnit unit) {
    return detail::legacy_result_value(
        tryUnicodeLengthString(std::move(length_ptr), encoding, unit));
}
#endif

} // namespace lo6rs::serialization
