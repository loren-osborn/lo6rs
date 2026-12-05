/** @file
 * @brief Validate and resolve the physical graph representation before I/O.
 */
#pragma once
#include <lo6rs/detail/reconstruction_context.hpp>
#include <lo6rs/formats/registry.hpp>

namespace lo6rs::serialization::detail {
/// Definition placement and body scheduling, independent of pointer ownership.
enum class GraphEnvelope {
    inline_definitions,
    positional_table,
    format_records,
    component_records,
    component_streamed
};

/// The small normalized plan used by both graph readers and writers. Existing
/// Format hooks and compiled stream components supply the physical codecs.
struct CGraphOperationPlan {
    GraphEnvelope envelope;
    ObjectIdentityEncoding identity;

    bool inline_definitions() const noexcept {
        return envelope == GraphEnvelope::inline_definitions;
    }
    bool staged_bodies() const noexcept {
        return inline_definitions() || envelope == GraphEnvelope::format_records ||
               envelope == GraphEnvelope::component_records;
    }
    bool component_envelope() const noexcept {
        return envelope == GraphEnvelope::component_records ||
               envelope == GraphEnvelope::component_streamed;
    }
    // Custom staged tables carry explicit string IDs in the record directory.
    // Inline Text and positional tables have their own identity byte budgets.
    bool budgets_explicit_table_ids() const noexcept {
        return envelope == GraphEnvelope::format_records ||
               envelope == GraphEnvelope::component_records;
    }
};

inline CGraphOperationPlan graph_plan(const Format& f, const Context& options) {
    check_format(f);
    graph_context(options);
    if (options.object_identity == ObjectIdentityEncoding::format_defined &&
        !f.graph_allocate_identity)
        throw Error("format does not allocate custom graph identities");
    CGraphOperationPlan plan{GraphEnvelope::positional_table,
                            f.graph_allocate_identity ? ObjectIdentityEncoding::format_defined
                                                      : options.object_identity};
    if (options.stream_graph_envelope) {
        if (f.inline_graph || f.graph_envelope_write || f.graph_envelope_read)
            throw Error("conflicting graph envelope components");
        switch (options.stream_graph_envelope->body_mode()) {
        case StreamGraphBodyMode::staged:
            plan.envelope = GraphEnvelope::component_records;
            break;
        case StreamGraphBodyMode::streamed:
            plan.envelope = GraphEnvelope::component_streamed;
            break;
        default:
            throw Error("invalid graph envelope body mode");
        }
    } else if (f.inline_graph)
        plan.envelope = GraphEnvelope::inline_definitions;
    else if (f.graph_envelope_read || f.graph_envelope_write)
        plan.envelope = GraphEnvelope::format_records;
    else if (f.sequence_has_item)
        throw Error("count-free format needs a compatible graph envelope");
    return plan;
}
} // namespace lo6rs::serialization::detail
