/** @file
 * @brief Result-native graph record staging and validation, independent of reflection.
 */
#pragma once
#include <lo6rs/graph/plan.hpp>
#include <lo6rs/formats/graph_table.hpp>
namespace lo6rs::serialization::detail {
/// Validate decoded record metadata before any class loader or native factory runs.
inline CResult<std::monostate>
validate_graph_records_impl(const memory::Vector<CInlineGraphRecord>& records, const CContext& c,
                            const CGraphOperationPlan& plan, CCallStackDebugContext& ctx) {
    CCallStackDebugContext::CFrame frame(ctx, {"validate graph envelope"});
    const bool staged_records_bool = plan.stagedBodies();
    if (records.empty() || records.size() > c.limits().m_maxCollection)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "invalid graph node count"));
    auto remaining = c.limits().m_maxGraphBytes;
    auto inline_headers = c.limits().m_maxGraphBytes;
    auto charge = [&](std::size_t& budget, std::size_t size) -> CResult<std::monostate> {
        if (size > budget)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE,
                                   "graph envelope staging limit exceeded"));
        budget -= size;
        return std::monostate{};
    };
    for (const auto& record : records) {
        if (!staged_records_bool && !record.m_body.empty())
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE,
                                   "streamed graph envelope supplied a staged body"));
        if (record.m_reference.m_name.empty() ||
            record.m_reference.m_name.size() > c.limits().m_maxString ||
            record.m_reference.m_identity.empty() ||
            (!plan.inlineDefinitions() &&
             (staged_records_bool || c.identityEncoding() != ObjectIdentityEncoding::SEQUENTIAL) &&
             record.m_reference.m_identity.size() > c.limits().m_maxString))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE,
                                   "invalid graph envelope name or identity"));
        if (!staged_records_bool)
            continue;
        auto& header_budget = plan.inlineDefinitions() ? inline_headers : remaining;
        for (const auto amount :
             {record.m_reference.m_name.size(), record.m_reference.m_identity.size()}) {
            auto charged = charge(header_budget, amount);
            if (charged.encounteredError())
                return charged;
        }
        auto charged = charge(remaining, record.m_body.size());
        if (charged.encounteredError())
            return charged;
    }
    return std::monostate{};
}
/// Acquire and validate an inline graph envelope before any class loader,
/// authorization callback or native factory runs. Stream consumption is not
/// transactional; no partial record vector is published on failure.
inline CResult<memory::Vector<CInlineGraphRecord>>
read_inline_graph_records_impl(std::istream& in, const CFormat& f, const CContext& c,
                               const CGraphOperationPlan& plan, CCallStackDebugContext& ctx) {
    using Result = CResult<memory::Vector<CInlineGraphRecord>>;
    CCallStackDebugContext::CFrame frame(ctx, {"read inline graph envelope"});
    if (!plan.inlineDefinitions() || !f.m_pResultInlineGraph ||
        !f.m_pResultInlineGraph->m_pReadDocument)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE,
                               "missing result-native inline graph envelope"));
    const auto configured = check_format_impl(f, ctx);
    if (configured.encounteredError())
        return Result::propagateFailure(configured);
    auto records = f.m_pResultInlineGraph->m_pReadDocument(in, c, ctx);
    if (records.encounteredError())
        return records;
    const auto validated = validate_graph_records_impl(records.value(), c, plan, ctx);
    if (validated.encounteredError())
        return Result::propagateFailure(validated);
    if (!in)
        LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE,
                               "graph envelope read failed or byte budget exceeded"));
    return records;
}
/// Result-native acquisition of a positional table, before native allocation.
inline CResult<memory::Vector<CInlineGraphRecord>>
read_positional_graph_records_impl(std::istream& in, const CFormat& f, const CContext& c,
                                   const CGraphOperationPlan& plan, CCallStackDebugContext& ctx) {
    using Result = CResult<memory::Vector<CInlineGraphRecord>>;
    if (plan.m_envelope != GraphEnvelope::POSITIONAL_TABLE ||
        plan.m_identity != c.identityEncoding())
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "incompatible positional graph plan"));
    auto records = read_graph_table_impl(in, f, c, ctx);
    if (records.encounteredError())
        return records;
    const auto validated = validate_graph_records_impl(records.value(), c, plan, ctx);
    if (validated.encounteredError())
        return Result::propagateFailure(validated);
    return records;
}
/// Native component acquisition shares the same preflight as positional and inline records.
inline CResult<memory::Vector<CInlineGraphRecord>>
read_component_graph_records_impl(std::istream& in, const CFormat& f, const CContext& c,
                                  const CGraphOperationPlan& plan, CCallStackDebugContext& ctx) {
    using Result = CResult<memory::Vector<CInlineGraphRecord>>;
    CCallStackDebugContext::CFrame frame(ctx, {"read component graph envelope"});
    const auto* component_ptr = context_execution(c).m_pStreamGraphEnvelope;
    if (!plan.componentEnvelope() || plan.m_identity != c.identityEncoding() || !component_ptr ||
        !component_ptr->supportsResultRead(f, c))
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE,
                               "missing native graph envelope component"));
    const auto configured = check_format_impl(f, ctx);
    if (configured.encounteredError())
        return Result::propagateFailure(configured);
    auto records = component_ptr->readImpl(in, f, c, ctx);
    if (records.encounteredError())
        return records;
    const auto validated = validate_graph_records_impl(records.value(), c, plan, ctx);
    if (validated.encounteredError())
        return Result::propagateFailure(validated);
    if (!in)
        LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE,
                               "graph envelope read failed or byte budget exceeded"));
    return records;
}
} // namespace lo6rs::serialization::detail
