/** @file
 * @brief Independent identity context shared by graph, tree and forest operations.
 */
#pragma once
#include <lo6rs/formats/context.hpp>

namespace lo6rs::serialization::detail {
/// Reject nested or externally bound traversal state before starting a new document.
inline void graph_context(const CContext& c) {
    if (c.has_identity_bindings() || c.has_traversal_services())
        throw CError("graph requires an independent identity context");
}
/// The outer read owns population finalization. Copy caller state, never install
/// callbacks on the supplied options. Traversal services borrow local owners.
inline CContext document_read_context(const CContext& options) {
    CContext c = options;
    c.defer_unknown_population = true;
    return c;
}
} // namespace lo6rs::serialization::detail
