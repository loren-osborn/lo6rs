/** @file
 * @brief Direct Unicode scalar index codec using the native result contract.
 */
#pragma once
#include <lo6rs/stream/indices.hpp>
#include <lo6rs/stream/unicode_scalar.hpp>

namespace lo6rs::serialization {
namespace stream_detail {
class CUnicodeScalarIndex final : public CStreamIndexCodec {
    StreamCharacterEncoding m_encoding;
    explicit CUnicodeScalarIndex(StreamCharacterEncoding encoding) : m_encoding(encoding) {}

public:
    static CResult<std::shared_ptr<const CStreamIndexCodec>>
    createImpl(StreamCharacterEncoding encoding, CCallStackDebugContext& context) {
        if (!unicode_unit_bytes(encoding))
            LO6RS_FAIL(context, CError("invalid character encoding"));
        return std::shared_ptr<const CStreamIndexCodec>(new CUnicodeScalarIndex(encoding));
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return {StreamBoundaryKind::INTRINSIC};
    }
    CResult<std::monostate> writeImpl(std::ostream& out, std::size_t value,
                                      CCallStackDebugContext& context) const override {
        CCallStackDebugContext::CFrame frame(context, {"Unicode index output"});
        if (value > 0x10ffff || !valid_unicode_scalar(static_cast<std::uint32_t>(value)))
            LO6RS_FAIL(context, CError("index is not a Unicode scalar"));
        return write_unicode_scalar_impl(out, m_encoding, static_cast<char32_t>(value), context);
    }
    CResult<std::size_t> readImpl(std::istream& in,
                                  CCallStackDebugContext& context) const override {
        CCallStackDebugContext::CFrame frame(context, {"Unicode index"});
        std::size_t remaining = 4;
        const auto result = read_unicode_scalar_impl(in, m_encoding, remaining, context);
        if (result.encounteredError())
            return CResult<std::size_t>::propagateFailure(result);
        return static_cast<std::size_t>(result.value());
    }
};
} // namespace stream_detail
/// Direct numerical interpretation of one strict Unicode scalar. Only 0..0x10ffff
/// excluding surrogates are representable; this is not a dense count range.
[[nodiscard]] inline CResult<std::shared_ptr<const CStreamIndexCodec>>
tryCreateUnicodeScalarIndex(StreamCharacterEncoding encoding) {
    CCallStackDebugContext context;
    return stream_detail::CUnicodeScalarIndex::createImpl(encoding, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
inline std::shared_ptr<const CStreamIndexCodec>
createUnicodeScalarIndex(StreamCharacterEncoding encoding) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return lo6rs::detail::take_fresh_success(
        stream_detail::CUnicodeScalarIndex::createImpl(encoding, context));
}
#endif
#if LO6RS_HAS_EXCEPTIONS
// Temporary compatibility for legacy callers of the configurable stream API.
/// @exceptionsonly
inline std::shared_ptr<const CStreamIndexCodec>
unicode_scalar_index(StreamCharacterEncoding encoding) {
    return detail::legacy_result_value(tryCreateUnicodeScalarIndex(encoding));
}
#endif
} // namespace lo6rs::serialization
