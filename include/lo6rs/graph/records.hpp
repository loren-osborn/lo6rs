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
        switch (plan.envelope) {
        case GraphEnvelope::INLINE_DEFINITIONS:
            return f.inline_graph->read_document(in, c);
        case GraphEnvelope::COMPONENT_RECORDS:
        case GraphEnvelope::COMPONENT_STREAMED:
            return c.stream_graph_envelope->read(in, f, c);
        case GraphEnvelope::FORMAT_RECORDS:
            return f.graph_envelope_read(in, c);
        case GraphEnvelope::POSITIONAL_TABLE:
            return read_graph_table(in, f, c);
        }
        throw CError("invalid graph envelope plan");
    }();
    const bool staged_records = plan.staged_bodies();
    if (records.empty() || records.size() > c.max_collection)
        throw CError("invalid graph node count");
    auto remaining = c.max_graph_bytes;
    auto inline_headers = c.max_graph_bytes;
    auto charge = [](std::size_t& budget, std::size_t size) {
        if (size > budget)
            throw CError("graph envelope staging limit exceeded");
        budget -= size;
    };
    for (const auto& record : records) {
        if (!staged_records && !record.body.empty())
            throw CError("streamed graph envelope supplied a staged body");
        if (record.reference.name.empty() || record.reference.name.size() > c.max_string ||
            record.reference.identity.empty() ||
            (!plan.inline_definitions() &&
             (staged_records || c.object_identity != ObjectIdentityEncoding::SEQUENTIAL) &&
             record.reference.identity.size() > c.max_string))
            throw CError("invalid graph envelope name or identity");
        if (!staged_records)
            continue;
        auto& header_budget = plan.inline_definitions() ? inline_headers : remaining;
        charge(header_budget, record.reference.name.size());
        charge(header_budget, record.reference.identity.size());
        charge(remaining, record.body.size());
    }
    if (!in)
        throw CError("graph envelope read failed or byte budget exceeded");
    return records;
}
} // namespace lo6rs::serialization::detail
