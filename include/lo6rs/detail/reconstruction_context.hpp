/** @file
 * @brief Independent identity context shared by graph, tree and forest operations.
 */
#pragma once
#include <lo6rs/formats/context.hpp>

namespace lo6rs::serialization::detail {
/// Reject nested or externally bound traversal state before starting a new document.
inline void graph_context(const CContext& c) {
    if (c.hasIdentityBindings() || c.hasTraversalServices() ||
        detail::context_execution(c).m_observeStructuralEmbedded ||
        detail::context_execution(c).m_bStructuralTextDocumentBody)
        throw CLegacyException("graph requires an independent identity context");
}
/// The outer read owns population finalization. Copy caller state, never install
/// callbacks on the supplied options. Traversal services borrow local owners.
inline CContext document_read_context(const CContext& options) {
    CContext c = options;
    detail::context_execution(c).m_bDeferUnknownPopulation = true;
    return c;
}
} // namespace lo6rs::serialization::detail
