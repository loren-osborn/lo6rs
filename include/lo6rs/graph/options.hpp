/** @file
 * @brief Validate and resolve the physical graph representation before I/O.
 */
#pragma once
#include <lo6rs/detail/reconstruction_context.hpp>
#include <lo6rs/formats/registry.hpp>
#include <lo6rs/serialization/text_body_dispatch.hpp>
#include <lo6rs/serialization/binary_inline_dispatch.hpp>
#include <lo6rs/stream/graph_envelopes.hpp>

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
    GraphEnvelope m_envelope;
    ObjectIdentityEncoding m_identity;

    bool inlineDefinitions() const noexcept {
        return m_envelope == GraphEnvelope::INLINE_DEFINITIONS;
    }
    bool stagedBodies() const noexcept {
        return inlineDefinitions() || m_envelope == GraphEnvelope::FORMAT_RECORDS ||
               m_envelope == GraphEnvelope::COMPONENT_RECORDS;
    }
    bool componentEnvelope() const noexcept {
        return m_envelope == GraphEnvelope::COMPONENT_RECORDS ||
               m_envelope == GraphEnvelope::COMPONENT_STREAMED;
    }
    // Custom staged tables carry explicit string IDs in the record directory.
    // Inline Text and positional tables have their own identity byte budgets.
    bool budgetsExplicitTableIds() const noexcept {
        return m_envelope == GraphEnvelope::FORMAT_RECORDS ||
               m_envelope == GraphEnvelope::COMPONENT_RECORDS;
    }
};

inline CGraphOperationPlan graph_plan(const CFormat& f, const CContext& options) {
    check_format(f);
    graph_context(options);
    require_text_body_format(f, options);
    require_binary_inline_format(f, options);
    if (options.identityEncoding() == ObjectIdentityEncoding::FORMAT_DEFINED &&
        !f.m_pGraphAllocateIdentity)
        throw CLegacyException("format does not allocate custom graph identities");
    CGraphOperationPlan plan{GraphEnvelope::POSITIONAL_TABLE,
                             f.m_pGraphAllocateIdentity ? ObjectIdentityEncoding::FORMAT_DEFINED
                                                        : options.identityEncoding()};
    if (detail::context_execution(options).m_pStreamGraphEnvelope) {
        if (f.m_pInlineGraph || f.m_pGraphEnvelopeWrite || f.m_pGraphEnvelopeRead)
            throw CLegacyException("conflicting graph envelope components");
        switch (detail::context_execution(options).m_pStreamGraphEnvelope->bodyMode()) {
        case StreamGraphBodyMode::STAGED:
            plan.m_envelope = GraphEnvelope::COMPONENT_RECORDS;
            break;
        case StreamGraphBodyMode::STREAMED:
            plan.m_envelope = GraphEnvelope::COMPONENT_STREAMED;
            break;
        default:
            throw CLegacyException("invalid graph envelope body mode");
        }
    } else if (f.m_pInlineGraph)
        plan.m_envelope = GraphEnvelope::INLINE_DEFINITIONS;
    else if (f.m_pGraphEnvelopeRead || f.m_pGraphEnvelopeWrite)
        plan.m_envelope = GraphEnvelope::FORMAT_RECORDS;
    else if (f.m_pSequenceHasItem)
        throw CLegacyException("count-free format needs a compatible graph envelope");
    if (detail::context_execution(options).m_pBinaryInlineBodies &&
        (plan.inlineDefinitions() || plan.m_envelope == GraphEnvelope::FORMAT_RECORDS ||
         (detail::context_execution(options).m_pStreamGraphEnvelope &&
          detail::context_execution(options).m_pStreamGraphEnvelope !=
              table_graph_envelope().get())))
        throw CLegacyException("selected binary bodies require an ordinary table graph envelope");
    return plan;
}
} // namespace lo6rs::serialization::detail
