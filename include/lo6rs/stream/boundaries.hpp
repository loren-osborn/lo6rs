/** @file
 * @brief Representation capabilities and local stream boundary validation.
 */
#pragma once
#include <lo6rs/failure_reporting.hpp>
#include <lo6rs/formats/contracts.hpp>
#include <cstddef>
#include <optional>

namespace lo6rs::serialization {
// Capabilities describe the representation exposed at a component's boundary.
// Neutral components (e.g. dictionary identity management) have no such boundary.
/// Capability of the exposed representation, not of the semantic value.
enum class StreamRepresentation { TEXT_COMPATIBLE, BINARY_ONLY };
enum class StreamDocumentKind { TEXT, BINARY };
namespace stream_detail {
inline CResult<std::monostate> require_representation_impl(StreamRepresentation r,
                                                           StreamDocumentKind kind,
                                                           CCallStackDebugContext& context) {
    if (r != StreamRepresentation::TEXT_COMPATIBLE && r != StreamRepresentation::BINARY_ONLY)
        LO6RS_FAIL(context, CError("invalid stream representation capability"));
    if (kind != StreamDocumentKind::TEXT && kind != StreamDocumentKind::BINARY)
        LO6RS_FAIL(context, CError("invalid stream document kind"));
    if (kind == StreamDocumentKind::TEXT && r != StreamRepresentation::TEXT_COMPATIBLE)
        LO6RS_FAIL(context, CError("binary-only component at textual stream boundary"));
    return std::monostate{};
}
} // namespace stream_detail
// A boundary describes the exposed encoding, not its semantic type. A known
// element count is not a byte extent; schema_extent requires type/context.
enum class StreamBoundaryKind {
    FIXED_BYTES,
    SCHEMA_EXTENT,
    BYTE_LENGTH_PREFIX,
    TERMINATOR,
    ENCLOSURE,
    INTRINSIC,
    GRAMMAR_SEPARATOR,
    REMAINING_EXTENT,
    ELEMENT_COUNT,
    DELEGATED,
    FIXED_BITS,
    // Byte-aligned envelope: meaningful bit count followed by rounded octets.
    BIT_LENGTH_PREFIX,
    CODE_UNIT_COUNT,
    SCALAR_VALUE_COUNT
};
/// Encoding extent contract; exactly one size is present for a nonzero fixed extent.
struct CStreamBoundary {
    StreamBoundaryKind m_kind = StreamBoundaryKind::INTRINSIC;
    std::optional<std::size_t> m_fixedBytes = std::nullopt;
    std::optional<std::size_t> m_fixedBits = std::nullopt;
};
namespace stream_detail {
inline CResult<std::monostate> validate_boundary_impl(CStreamBoundary b,
                                                      CCallStackDebugContext& context) {
    switch (b.m_kind) {
    case StreamBoundaryKind::FIXED_BYTES:
        if (!b.m_fixedBytes || !*b.m_fixedBytes || b.m_fixedBits)
            LO6RS_FAIL(context, CError("invalid fixed byte extent"));
        return std::monostate{};
    case StreamBoundaryKind::FIXED_BITS:
        if (!b.m_fixedBits || !*b.m_fixedBits || b.m_fixedBytes)
            LO6RS_FAIL(context, CError("invalid fixed bit extent"));
        return std::monostate{};
    case StreamBoundaryKind::SCHEMA_EXTENT:
    case StreamBoundaryKind::BYTE_LENGTH_PREFIX:
    case StreamBoundaryKind::BIT_LENGTH_PREFIX:
    case StreamBoundaryKind::TERMINATOR:
    case StreamBoundaryKind::ENCLOSURE:
    case StreamBoundaryKind::INTRINSIC:
    case StreamBoundaryKind::GRAMMAR_SEPARATOR:
    case StreamBoundaryKind::REMAINING_EXTENT:
    case StreamBoundaryKind::ELEMENT_COUNT:
    case StreamBoundaryKind::CODE_UNIT_COUNT:
    case StreamBoundaryKind::SCALAR_VALUE_COUNT:
    case StreamBoundaryKind::DELEGATED:
        if (b.m_fixedBytes || b.m_fixedBits)
            LO6RS_FAIL(context, CError("unexpected fixed stream extent"));
        return std::monostate{};
    }
    LO6RS_FAIL(context, CError("invalid stream boundary kind"));
}
} // namespace stream_detail
// A grammar separator is an explicit service, not a consequence of text bytes.
// This checks local composition only, not arbitrary consumer grammar ambiguity.
enum class StreamBoundaryContext { CONSECUTIVE_VALUES, GRAMMAR_SEPARATED, PAYLOAD_FRAME };
namespace stream_detail {
// Reject boundaries which cannot be consumed in the given byte-stream context.
// This validates declared contracts, not arbitrary consumer implementations.
inline CResult<std::monostate> require_boundary_impl(CStreamBoundary b, StreamBoundaryContext scope,
                                                     CCallStackDebugContext& context) {
    auto status = validate_boundary_impl(b, context);
    if (status.encounteredError())
        return status;
    if (scope != StreamBoundaryContext::CONSECUTIVE_VALUES &&
        scope != StreamBoundaryContext::GRAMMAR_SEPARATED &&
        scope != StreamBoundaryContext::PAYLOAD_FRAME)
        LO6RS_FAIL(context, CError("invalid stream boundary context"));
    if (b.m_kind == StreamBoundaryKind::FIXED_BITS)
        LO6RS_FAIL(context, CError("fixed bit extent requires bit-aware transport"));
    if (b.m_kind == StreamBoundaryKind::DELEGATED && scope != StreamBoundaryContext::PAYLOAD_FRAME)
        LO6RS_FAIL(context, CError("stream value has no independent boundary"));
    if (b.m_kind == StreamBoundaryKind::REMAINING_EXTENT)
        LO6RS_FAIL(context, CError("stream value requires an explicitly bounded remaining extent"));
    if (b.m_kind == StreamBoundaryKind::GRAMMAR_SEPARATOR &&
        scope != StreamBoundaryContext::GRAMMAR_SEPARATED)
        LO6RS_FAIL(context, CError("stream value requires a grammar separator"));
    return std::monostate{};
}
inline CResult<std::monostate> require_index_boundary_impl(CStreamBoundary b,
                                                           CCallStackDebugContext& context) {
    auto status = require_boundary_impl(b, StreamBoundaryContext::CONSECUTIVE_VALUES, context);
    if (status.encounteredError())
        return status;
    if (b.m_kind == StreamBoundaryKind::SCHEMA_EXTENT ||
        b.m_kind == StreamBoundaryKind::ELEMENT_COUNT ||
        b.m_kind == StreamBoundaryKind::CODE_UNIT_COUNT ||
        b.m_kind == StreamBoundaryKind::SCALAR_VALUE_COUNT)
        LO6RS_FAIL(context, CError("stream index requires an independent scalar extent"));
    return std::monostate{};
}
} // namespace stream_detail

/// Checked representation and framing declarations, before any stream I/O.
[[nodiscard]] inline CResult<std::monostate>
tryRequireStreamRepresentation(StreamRepresentation representation, StreamDocumentKind kind) {
    CCallStackDebugContext context;
    return stream_detail::require_representation_impl(representation, kind, context);
}
[[nodiscard]] inline CResult<std::monostate> tryValidateStreamBoundary(CStreamBoundary boundary) {
    CCallStackDebugContext context;
    return stream_detail::validate_boundary_impl(boundary, context);
}
[[nodiscard]] inline CResult<std::monostate> tryRequireStreamBoundary(CStreamBoundary boundary,
                                                                      StreamBoundaryContext scope) {
    CCallStackDebugContext context;
    return stream_detail::require_boundary_impl(boundary, scope, context);
}
[[nodiscard]] inline CResult<std::monostate>
tryRequireStreamIndexBoundary(CStreamBoundary boundary) {
    CCallStackDebugContext context;
    return stream_detail::require_index_boundary_impl(boundary, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
inline void requireStreamRepresentation(StreamRepresentation representation,
                                        StreamDocumentKind kind) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    (void)::lo6rs::detail::take_fresh_success(
        stream_detail::require_representation_impl(representation, kind, context));
}
/// @throwingoptin
inline void validateStreamBoundary(CStreamBoundary boundary) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    (void)::lo6rs::detail::take_fresh_success(
        stream_detail::validate_boundary_impl(boundary, context));
}
/// @throwingoptin
inline void requireStreamBoundary(CStreamBoundary boundary, StreamBoundaryContext scope) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    (void)::lo6rs::detail::take_fresh_success(
        stream_detail::require_boundary_impl(boundary, scope, context));
}
/// @throwingoptin
inline void requireStreamIndexBoundary(CStreamBoundary boundary) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    (void)::lo6rs::detail::take_fresh_success(
        stream_detail::require_index_boundary_impl(boundary, context));
}
#endif
#if LO6RS_HAS_EXCEPTIONS
// Temporary adapters for existing physical component constructors.
/// @exceptionsonly
inline void require_stream_representation(StreamRepresentation r, StreamDocumentKind kind) {
    (void)detail::legacy_result_value(tryRequireStreamRepresentation(r, kind));
}
/// @exceptionsonly
inline void validate_stream_boundary(CStreamBoundary b) {
    (void)detail::legacy_result_value(tryValidateStreamBoundary(b));
}
/// @exceptionsonly
inline void require_stream_boundary(CStreamBoundary b, StreamBoundaryContext scope) {
    (void)detail::legacy_result_value(tryRequireStreamBoundary(b, scope));
}
/// @exceptionsonly
inline void require_stream_index_boundary(CStreamBoundary b) {
    (void)detail::legacy_result_value(tryRequireStreamIndexBoundary(b));
}
#endif
} // namespace lo6rs::serialization
