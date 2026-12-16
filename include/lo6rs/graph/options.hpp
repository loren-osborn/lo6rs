/** @file
 * @brief Legacy graph operation entry points; the plan is result-native.
 */
#pragma once
#include <lo6rs/graph/plan.hpp>
#if LO6RS_HAS_EXCEPTIONS
#include <lo6rs/stream/graph_envelopes.hpp>
namespace lo6rs::serialization::detail {
/// @exceptionsonly
inline CGraphOperationPlan graph_plan(const CFormat& f, const CContext& options) {
    CCallStackDebugContext ctx;
    return legacy_result_value(
        graph_plan_impl(f, options, table_graph_envelope().get(), ctx, true));
}
} // namespace lo6rs::serialization::detail
#endif
