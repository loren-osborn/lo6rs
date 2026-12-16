/** @file
 * @brief Physical graph envelope acquisition and record preflight.
 */
#pragma once
#include <lo6rs/formats/graph_table.hpp>
#include <lo6rs/graph/options.hpp>
#include <lo6rs/graph/record_preflight.hpp>

namespace lo6rs::serialization::detail {
/// Validate every physical record before class loaders, authorization or native factories.
/// Table envelopes budget decoded headers and bodies together. Inline envelopes
/// budget each separately because child headers are already present in their
/// parent's staged body. Physical input has its own bound in either case.
// Transitional dispatch: legacy-only custom hooks can still throw. Native
// paths do not adapt their failures until the outer reconstruction boundary.
inline CResult<memory::Vector<CInlineGraphRecord>>
read_graph_records_impl(std::istream& in, const CFormat& f, const CContext& c,
                        const CGraphOperationPlan& plan, CCallStackDebugContext& ctx) {
    using Result = CResult<memory::Vector<CInlineGraphRecord>>;
    if (plan.inlineDefinitions() && f.m_pResultInlineGraph)
        return read_inline_graph_records_impl(in, f, c, plan, ctx);
    if (plan.m_envelope == GraphEnvelope::POSITIONAL_TABLE && supports_result_graph_table(f, c))
        return read_positional_graph_records_impl(in, f, c, plan, ctx);
    if (plan.componentEnvelope() &&
        context_execution(c).m_pStreamGraphEnvelope->supportsResultRead(f, c))
        return read_component_graph_records_impl(in, f, c, plan, ctx);
    auto records = [&]() -> memory::Vector<CInlineGraphRecord> {
        switch (plan.m_envelope) {
        case GraphEnvelope::INLINE_DEFINITIONS:
            return f.m_pInlineGraph->m_pReadDocument(in, c);
        case GraphEnvelope::COMPONENT_RECORDS:
        case GraphEnvelope::COMPONENT_STREAMED:
            return detail::context_execution(c).m_pStreamGraphEnvelope->read(in, f, c);
        case GraphEnvelope::FORMAT_RECORDS:
            return f.m_pGraphEnvelopeRead(in, c);
        case GraphEnvelope::POSITIONAL_TABLE:
            return read_graph_table(in, f, c);
        }
        throw CLegacyException("invalid graph envelope plan");
    }();
    const auto valid = validate_graph_records_impl(records, c, plan, ctx);
    if (valid.encounteredError())
        return Result::propagateFailure(valid);
    if (!in)
        LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE,
                               "graph envelope read failed or byte budget exceeded"));
    return records;
}
} // namespace lo6rs::serialization::detail
