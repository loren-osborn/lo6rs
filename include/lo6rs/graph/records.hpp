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
inline memory::Vector<CInlineGraphRecord> read_graph_records(std::istream& in, const Format& f,
                                                            const Context& c,
                                                            const CGraphOperationPlan& plan) {
    auto records = [&]() -> memory::Vector<CInlineGraphRecord> {
        switch (plan.envelope) {
        case GraphEnvelope::inline_definitions:
            return f.inline_graph->read_document(in, c);
        case GraphEnvelope::component_records:
        case GraphEnvelope::component_streamed:
            return c.stream_graph_envelope->read(in, f, c);
        case GraphEnvelope::format_records:
            return f.graph_envelope_read(in, c);
        case GraphEnvelope::positional_table:
            return read_graph_table(in, f, c);
        }
        throw Error("invalid graph envelope plan");
    }();
    const bool staged_records = plan.staged_bodies();
    if (records.empty() || records.size() > c.max_collection)
        throw Error("invalid graph node count");
    auto remaining = c.max_graph_bytes;
    auto inline_headers = c.max_graph_bytes;
    auto charge = [](std::size_t& budget, std::size_t size) {
        if (size > budget)
            throw Error("graph envelope staging limit exceeded");
        budget -= size;
    };
    for (const auto& record : records) {
        if (!staged_records && !record.body.empty())
            throw Error("streamed graph envelope supplied a staged body");
        if (record.reference.name.empty() || record.reference.name.size() > c.max_string ||
            record.reference.identity.empty() ||
            (!plan.inline_definitions() &&
             (staged_records || c.object_identity != ObjectIdentityEncoding::sequential) &&
             record.reference.identity.size() > c.max_string))
            throw Error("invalid graph envelope name or identity");
        if (!staged_records)
            continue;
        auto& header_budget = plan.inline_definitions() ? inline_headers : remaining;
        charge(header_budget, record.reference.name.size());
        charge(header_budget, record.reference.identity.size());
        charge(remaining, record.body.size());
    }
    if (!in)
        throw Error("graph envelope read failed or byte budget exceeded");
    return records;
}
} // namespace lo6rs::serialization::detail
