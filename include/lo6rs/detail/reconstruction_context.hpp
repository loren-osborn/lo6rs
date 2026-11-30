/** @file
 * @brief Independent identity context shared by graph, tree and forest operations.
 */
#pragma once
#include <lo6rs/formats/context.hpp>

namespace lo6rs::serialization::detail {
/// Reject nested or externally bound traversal state before starting a new document.
inline void graph_context(const Context& c) {
    if (!c.objects.empty() || !c.const_objects.empty() || !c.object_ids.empty() ||
        c.discover_object || c.resolve_object || c.write_tree_object || c.read_tree_object ||
        c.read_tree_value || c.write_graph_reference || c.read_graph_reference ||
        c.write_graph_value || c.read_graph_value || c.write_opaque_graph_reference)
        throw Error("graph requires an independent identity context");
}
} // namespace lo6rs::serialization::detail
