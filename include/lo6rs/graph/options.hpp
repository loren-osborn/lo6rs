/** @file
 * @brief Validate and resolve the physical graph representation before I/O.
 */
#pragma once
#include <lo6rs/detail/reconstruction_context.hpp>
#include <lo6rs/formats/registry.hpp>

namespace lo6rs::serialization::detail {
/// Definition placement and body scheduling, independent of pointer ownership.
enum class GraphEnvelope {
    INLINE_DEFINITIONS,
    POSITIONAL_TABLE,
    FORMAT_RECORDS,
    COMPONENT_RECORDS,
    COMPONENT_STREAMED
};

/// The small normalized plan used by both graph readers and writers. Existing
/// Format hooks and compiled stream components supply the physical codecs.
struct CGraphOperationPlan {
    GraphEnvelope envelope;
    ObjectIdentityEncoding identity;

    bool inline_definitions() const noexcept {
        return envelope == GraphEnvelope::INLINE_DEFINITIONS;
    }
    bool staged_bodies() const noexcept {
        return inline_definitions() || envelope == GraphEnvelope::FORMAT_RECORDS ||
               envelope == GraphEnvelope::COMPONENT_RECORDS;
    }
    bool component_envelope() const noexcept {
        return envelope == GraphEnvelope::COMPONENT_RECORDS ||
               envelope == GraphEnvelope::COMPONENT_STREAMED;
    }
    // Custom staged tables carry explicit string IDs in the record directory.
    // Inline Text and positional tables have their own identity byte budgets.
    bool budgets_explicit_table_ids() const noexcept {
        return envelope == GraphEnvelope::FORMAT_RECORDS ||
               envelope == GraphEnvelope::COMPONENT_RECORDS;
    }
};

inline CGraphOperationPlan graph_plan(const CFormat& f, const CContext& options) {
    check_format(f);
    graph_context(options);
    if (options.object_identity == ObjectIdentityEncoding::FORMAT_DEFINED &&
        !f.graph_allocate_identity)
        throw CError("format does not allocate custom graph identities");
    CGraphOperationPlan plan{GraphEnvelope::POSITIONAL_TABLE,
                            f.graph_allocate_identity ? ObjectIdentityEncoding::FORMAT_DEFINED
                                                      : options.object_identity};
    if (options.stream_graph_envelope) {
        if (f.inline_graph || f.graph_envelope_write || f.graph_envelope_read)
            throw CError("conflicting graph envelope components");
        switch (options.stream_graph_envelope->body_mode()) {
        case StreamGraphBodyMode::STAGED:
            plan.envelope = GraphEnvelope::COMPONENT_RECORDS;
            break;
        case StreamGraphBodyMode::STREAMED:
            plan.envelope = GraphEnvelope::COMPONENT_STREAMED;
            break;
        default:
            throw CError("invalid graph envelope body mode");
        }
    } else if (f.inline_graph)
        plan.envelope = GraphEnvelope::INLINE_DEFINITIONS;
    else if (f.graph_envelope_read || f.graph_envelope_write)
        plan.envelope = GraphEnvelope::FORMAT_RECORDS;
    else if (f.sequence_has_item)
        throw CError("count-free format needs a compatible graph envelope");
    return plan;
}
} // namespace lo6rs::serialization::detail
