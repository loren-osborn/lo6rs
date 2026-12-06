/** @file
 * @brief Graph reconstruction entry points and representation preflight.
 */
#pragma once
#include <lo6rs/graph/read_session.hpp>

namespace lo6rs::serialization {
namespace detail {
// A compiled transport passes the validated plan into reconstruction rather
// than resolving the same physical representation again after consuming input.
inline CObjectGraph read_graph_with_plan(std::istream& s, const CFormat& f, const CContext& options,
                                         const CGraphOperationPlan& plan) {
    CAssetReadScope asset_scope(options);
    auto result = CGraphReadSession::reconstruct(s, f, asset_scope.options(), plan);
    asset_scope.commit();
    return result;
}
} // namespace detail
/// Reconstruct an owning graph, validating record identities before native factories.
/// Failed reconstruction attempts to restore captured native properties to release owning cycles.
inline CObjectGraph read_graph(std::istream& s, const CFormat& f, const CContext& options = {}) {
    const auto plan = detail::graph_plan(f, options);
    return detail::read_graph_with_plan(s, f, options, plan);
}
inline CObjectGraph read_graph_strict(std::istream& s, const CFormat& f,
                                      const CContext& options = {}) {
    return read_graph(s, f, detail::strict_read_options(options));
}
template <class... Bases>
CObjectGraph read_graph_permissive(std::istream& s, const CFormat& f,
                                   const CContext& options = {}) {
    return read_graph(s, f, detail::permissive_read_options<Bases...>(options));
}
} // namespace lo6rs::serialization
