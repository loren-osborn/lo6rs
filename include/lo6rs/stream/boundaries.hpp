/** @file
 * @brief Representation capabilities and local stream boundary validation.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
#include <cstddef>
#include <optional>

namespace lo6rs::serialization {
// Capabilities describe the representation exposed at a component's boundary.
// Neutral components (e.g. dictionary identity management) have no such boundary.
/// Capability of the exposed representation, not of the semantic value.
enum class StreamRepresentation { TEXT_COMPATIBLE, BINARY_ONLY };
enum class StreamDocumentKind { TEXT, BINARY };
inline void require_stream_representation(StreamRepresentation r, StreamDocumentKind kind) {
    if (r != StreamRepresentation::TEXT_COMPATIBLE && r != StreamRepresentation::BINARY_ONLY)
        throw CError("invalid stream representation capability");
    if (kind == StreamDocumentKind::TEXT && r != StreamRepresentation::TEXT_COMPATIBLE)
        throw CError("binary-only component at textual stream boundary");
}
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
inline void validate_stream_boundary(CStreamBoundary b) {
    switch (b.m_kind) {
    case StreamBoundaryKind::FIXED_BYTES:
        if (!b.m_fixedBytes || !*b.m_fixedBytes || b.m_fixedBits)
            throw CError("invalid fixed byte extent");
        return;
    case StreamBoundaryKind::FIXED_BITS:
        if (!b.m_fixedBits || !*b.m_fixedBits || b.m_fixedBytes)
            throw CError("invalid fixed bit extent");
        return;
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
            throw CError("unexpected fixed stream extent");
        return;
    }
    throw CError("invalid stream boundary kind");
}
// A grammar separator is an explicit service, not a consequence of text bytes.
// This checks local composition only, not arbitrary consumer grammar ambiguity.
enum class StreamBoundaryContext { CONSECUTIVE_VALUES, GRAMMAR_SEPARATED, PAYLOAD_FRAME };
/// Reject a boundary that cannot be consumed in the given byte-stream context.
/// Fixed-bit boundaries require an explicitly bit-aware execution interface.
/// This validates declared contracts, not arbitrary consumer implementation behavior.
inline void require_stream_boundary(CStreamBoundary b, StreamBoundaryContext scope) {
    validate_stream_boundary(b);
    if (scope != StreamBoundaryContext::CONSECUTIVE_VALUES &&
        scope != StreamBoundaryContext::GRAMMAR_SEPARATED &&
        scope != StreamBoundaryContext::PAYLOAD_FRAME)
        throw CError("invalid stream boundary context");
    if (b.m_kind == StreamBoundaryKind::FIXED_BITS)
        throw CError("fixed bit extent requires bit-aware transport");
    if (b.m_kind == StreamBoundaryKind::DELEGATED && scope != StreamBoundaryContext::PAYLOAD_FRAME)
        throw CError("stream value has no independent boundary");
    if (b.m_kind == StreamBoundaryKind::REMAINING_EXTENT)
        throw CError("stream value requires an explicitly bounded remaining extent");
    if (b.m_kind == StreamBoundaryKind::GRAMMAR_SEPARATOR &&
        scope != StreamBoundaryContext::GRAMMAR_SEPARATED)
        throw CError("stream value requires a grammar separator");
}
inline void require_stream_index_boundary(CStreamBoundary b) {
    require_stream_boundary(b, StreamBoundaryContext::CONSECUTIVE_VALUES);
    if (b.m_kind == StreamBoundaryKind::SCHEMA_EXTENT ||
        b.m_kind == StreamBoundaryKind::ELEMENT_COUNT ||
        b.m_kind == StreamBoundaryKind::CODE_UNIT_COUNT ||
        b.m_kind == StreamBoundaryKind::SCALAR_VALUE_COUNT)
        throw CError("stream index requires an independent scalar extent");
}
} // namespace lo6rs::serialization
