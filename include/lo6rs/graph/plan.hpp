/** @file
 * @brief Validate and resolve the physical graph representation before I/O.
 */
#pragma once
#include <lo6rs/detail/reconstruction_context.hpp>
#include <lo6rs/formats/registry.hpp>
#include <lo6rs/serialization/text_body_dispatch.hpp>
#include <lo6rs/serialization/binary_inline_dispatch.hpp>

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

/// Normalize the plan without touching a stream or calling a native factory.
/// The ordinary-table component identity is supplied by the component owner.
inline CResult<CGraphOperationPlan>
graph_plan_impl(const CFormat& f, const CContext& options,
                const CStreamGraphEnvelopeAccess* ordinary_table_ptr, CCallStackDebugContext& ctx,
                bool legacy_bool = false) {
    using Result = CResult<CGraphOperationPlan>;
    CCallStackDebugContext::CFrame frame(ctx, {"prepare graph operation"});
    const auto configured = check_format_impl(f, ctx);
    if (configured.encounteredError())
        return Result::propagateFailure(configured);
    const auto independent = graph_context_impl(options, ctx);
    if (independent.encounteredError())
        return Result::propagateFailure(independent);
    const auto text = require_text_body_format_impl(f, options, ctx);
    if (text.encounteredError())
        return Result::propagateFailure(text);
    const auto binary = require_binary_inline_format_impl(f, options, ctx);
    if (binary.encounteredError())
        return Result::propagateFailure(binary);
    // Legacy callers still need legacy writer hooks. Native callers also
    // recognize result-only inline descriptors, independent of compiler mode.
    const bool inline_bool = f.m_pInlineGraph || (!legacy_bool && f.m_pResultInlineGraph);
    if (options.identityEncoding() == ObjectIdentityEncoding::FORMAT_DEFINED &&
        !f.m_pGraphAllocateIdentity)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE,
                               "format does not allocate custom graph identities"));
    CGraphOperationPlan plan{GraphEnvelope::POSITIONAL_TABLE,
                             f.m_pGraphAllocateIdentity ? ObjectIdentityEncoding::FORMAT_DEFINED
                                                        : options.identityEncoding()};
    if (detail::context_execution(options).m_pStreamGraphEnvelope) {
        if (inline_bool || f.m_pGraphEnvelopeWrite || f.m_pGraphEnvelopeRead)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE,
                                   "conflicting graph envelope components"));
        switch (detail::context_execution(options).m_pStreamGraphEnvelope->bodyMode()) {
        case StreamGraphBodyMode::STAGED:
            plan.m_envelope = GraphEnvelope::COMPONENT_RECORDS;
            break;
        case StreamGraphBodyMode::STREAMED:
            plan.m_envelope = GraphEnvelope::COMPONENT_STREAMED;
            break;
        default:
            LO6RS_FAIL(
                ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "invalid graph envelope body mode"));
        }
    } else if (inline_bool)
        plan.m_envelope = GraphEnvelope::INLINE_DEFINITIONS;
    else if (f.m_pGraphEnvelopeRead || f.m_pGraphEnvelopeWrite)
        plan.m_envelope = GraphEnvelope::FORMAT_RECORDS;
    else if (f.m_pSequenceHasItem ||
             (!legacy_bool && !f.m_pResultTableCount && !f.m_pSequenceBeginRead))
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE,
                               "count-free format needs a compatible graph envelope"));
    if (detail::context_execution(options).m_pBinaryInlineBodies &&
        (plan.inlineDefinitions() || plan.m_envelope == GraphEnvelope::FORMAT_RECORDS ||
         (detail::context_execution(options).m_pStreamGraphEnvelope &&
          detail::context_execution(options).m_pStreamGraphEnvelope != ordinary_table_ptr)))
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE,
                               "selected binary bodies require an ordinary table graph envelope"));
    return plan;
}
} // namespace lo6rs::serialization::detail
