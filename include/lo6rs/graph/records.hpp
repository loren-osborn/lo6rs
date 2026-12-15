/** @file
 * @brief Physical graph envelope acquisition and record preflight.
 */
#pragma once
#include <lo6rs/formats/graph_table.hpp>
#include <lo6rs/graph/options.hpp>

namespace lo6rs::serialization::detail {
/// Validate every physical record before class loaders, authorization or native factories.
/// Table envelopes budget decoded headers and bodies together. Inline envelopes
/// budget each separately because child headers are already present in their
/// parent's staged body. Physical input has its own bound in either case.
inline memory::Vector<CInlineGraphRecord> read_graph_records(std::istream& in, const CFormat& f,
                                                             const CContext& c,
                                                             const CGraphOperationPlan& plan) {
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
    const bool staged_records_bool = plan.stagedBodies();
    if (records.empty() || records.size() > c.limits().m_maxCollection)
        throw CLegacyException("invalid graph node count");
    auto remaining = c.limits().m_maxGraphBytes;
    auto inline_headers = c.limits().m_maxGraphBytes;
    auto charge = [](std::size_t& budget, std::size_t size) {
        if (size > budget)
            throw CLegacyException("graph envelope staging limit exceeded");
        budget -= size;
    };
    for (const auto& record : records) {
        if (!staged_records_bool && !record.m_body.empty())
            throw CLegacyException("streamed graph envelope supplied a staged body");
        if (record.m_reference.m_name.empty() ||
            record.m_reference.m_name.size() > c.limits().m_maxString ||
            record.m_reference.m_identity.empty() ||
            (!plan.inlineDefinitions() &&
             (staged_records_bool || c.identityEncoding() != ObjectIdentityEncoding::SEQUENTIAL) &&
             record.m_reference.m_identity.size() > c.limits().m_maxString))
            throw CLegacyException("invalid graph envelope name or identity");
        if (!staged_records_bool)
            continue;
        auto& header_budget = plan.inlineDefinitions() ? inline_headers : remaining;
        charge(header_budget, record.m_reference.m_name.size());
        charge(header_budget, record.m_reference.m_identity.size());
        charge(remaining, record.m_body.size());
    }
    if (!in)
        throw CLegacyException("graph envelope read failed or byte budget exceeded");
    return records;
}
} // namespace lo6rs::serialization::detail
