/** @file
 * @brief Representation capabilities and local stream boundary validation.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
#include <cstddef>
#include <optional>

namespace lo6rs::serialization {
// Capabilities describe the bytes exposed at a component's boundary. Neutral
// components (e.g. dictionary identity management) have no byte boundary.
/// Capability of the exposed representation, not of the semantic value.
enum class StreamRepresentation { text_compatible, binary_only };
enum class StreamDocumentKind { text, binary };
inline void require_stream_representation(StreamRepresentation r, StreamDocumentKind kind) {
    if (r != StreamRepresentation::text_compatible && r != StreamRepresentation::binary_only)
        throw Error("invalid stream representation capability");
    if (kind == StreamDocumentKind::text && r != StreamRepresentation::text_compatible)
        throw Error("binary-only component at textual stream boundary");
}
// A boundary describes the exposed encoding, not its semantic type. A known
// element count is not a byte extent; schema_extent requires type/context.
enum class StreamBoundaryKind {
    fixed_bytes,
    schema_extent,
    byte_length_prefix,
    terminator,
    enclosure,
    intrinsic,
    grammar_separator,
    remaining_extent,
    element_count,
    delegated
};
/// Encoding extent contract; fixed_bytes is present only for a nonzero fixed extent.
struct CStreamBoundary {
    StreamBoundaryKind kind = StreamBoundaryKind::intrinsic;
    std::optional<std::size_t> fixed_bytes = std::nullopt;
};
inline void validate_stream_boundary(CStreamBoundary b) {
    switch (b.kind) {
    case StreamBoundaryKind::fixed_bytes:
        if (!b.fixed_bytes || !*b.fixed_bytes)
            throw Error("missing or zero fixed stream extent");
        return;
    case StreamBoundaryKind::schema_extent:
    case StreamBoundaryKind::byte_length_prefix:
    case StreamBoundaryKind::terminator:
    case StreamBoundaryKind::enclosure:
    case StreamBoundaryKind::intrinsic:
    case StreamBoundaryKind::grammar_separator:
    case StreamBoundaryKind::remaining_extent:
    case StreamBoundaryKind::element_count:
    case StreamBoundaryKind::delegated:
        if (b.fixed_bytes)
            throw Error("unexpected fixed stream extent");
        return;
    }
    throw Error("invalid stream boundary kind");
}
// A grammar separator is an explicit service, not a consequence of text bytes.
// This checks local composition only, not arbitrary consumer grammar ambiguity.
enum class StreamBoundaryContext { consecutive_values, grammar_separated, payload_frame };
/// Reject a boundary that cannot be consumed in the given enclosing context.
/// This validates declared contracts, not arbitrary consumer implementation behavior.
inline void require_stream_boundary(CStreamBoundary b, StreamBoundaryContext scope) {
    validate_stream_boundary(b);
    if (scope != StreamBoundaryContext::consecutive_values &&
        scope != StreamBoundaryContext::grammar_separated &&
        scope != StreamBoundaryContext::payload_frame)
        throw Error("invalid stream boundary context");
    if (b.kind == StreamBoundaryKind::delegated && scope != StreamBoundaryContext::payload_frame)
        throw Error("stream value has no independent boundary");
    if (b.kind == StreamBoundaryKind::remaining_extent)
        throw Error("stream value requires an explicitly bounded remaining extent");
    if (b.kind == StreamBoundaryKind::grammar_separator &&
        scope != StreamBoundaryContext::grammar_separated)
        throw Error("stream value requires a grammar separator");
}
inline void require_stream_index_boundary(CStreamBoundary b) {
    require_stream_boundary(b, StreamBoundaryContext::consecutive_values);
    if (b.kind == StreamBoundaryKind::schema_extent || b.kind == StreamBoundaryKind::element_count)
        throw Error("stream index requires an independent scalar extent");
}
} // namespace lo6rs::serialization
