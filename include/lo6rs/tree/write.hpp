/** @file
 * @brief Staged tree and forest export with shared traversal limits.
 */
#pragma once
#include <lo6rs/tree/framing.hpp>
#include <lo6rs/detail/class_names.hpp>
#include <lo6rs/detail/reconstruction_context.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <lo6rs/detail/object_traversal.hpp>
#include <span>

namespace lo6rs::serialization {
/// Tree documents own their children through shared_ptr or embedded values.
// They do not represent aliases, cycles or non-null borrowed references.
// A section is an ordered forest: one traversal budget and identity set
// across its roots. The enclosing format owns the length prefix, if any.
inline std::string encode_tree_section(std::span<const CObject* const> roots, const Format& f,
                                       const Context& options = {}) {
    detail::check_format(f);
    detail::graph_context(options);
    if (!detail::tree_headers(f))
        throw Error("format does not support self-describing trees");
    Context c = options;
    detail::ObjectWriteTraversal traversal(detail::TraversalTopology::tree);
    detail::TreeUnknownBases unknown_bases;
    auto write_node = [&](std::ostream& out, const CObject* object, const Context& child,
                              const CClassInfo* declared) {
        if (!object) {
            detail::tree_header_write(out, f, {}, declared, child);
            return;
        }
        if (!child.max_depth)
            throw Error("tree object limit exceeded");
        traversal.begin_definition(*object, child.max_collection);
        const auto& cls = object->class_info();
        if (auto data = object->generic_data(); data && data->graph_identity_context)
            throw Error("graph opaque data requires original graph identity context");
        if (auto data = object->generic_data(); data && data->unknown_class_name) {
            auto& name = *data->unknown_class_name;
            auto base = data->unknown_base;
            if (child.unknown_classes != UnknownClassPolicy::preserve ||
                !detail::recoverable_tree_class(f) || data->format != f.id || !base ||
                !cls.is_a(*base) || (declared && !base->is_a(*declared)) ||
                !detail::allow_unknown_class(name, *base, child))
                throw Error("unresolved tree class cannot be written: " + std::string(name));
            detail::remember_tree_unknown_base(unknown_bases, name, *base);
            detail::tree_header_write(out, f, name, declared, child);
            detail::write_tree_body(out, *object, f, child);
            return;
        }
        const auto& names = detail::graph_class_name(cls, child);
        auto name = f.human_readable ? names.human : names.programmatic;
        if (cls.recovery_only() || name.empty() || detail::graph_class(name, f, child) != &cls ||
            (child.allow_graph_class && !child.allow_graph_class(cls)))
            throw Error("unregistered or rejected tree class");
        detail::tree_header_write(out, f, name, declared, child);
        if (f.tree_parameters_write)
            f.tree_parameters_write(out, *object, child);
        detail::write_tree_body(out, *object, f, child);
    };
    c.write_object_edge = [&](std::ostream& out, ObjectWriteEdge edge,
                              const Context& child) -> std::optional<std::string> {
        if (edge.object && (edge.kind == ObjectEdgeKind::borrowed ||
                            edge.kind == ObjectEdgeKind::weak))
            throw Error("tree cannot represent a non-owning object reference");
        if (edge.kind == ObjectEdgeKind::shared)
            write_node(out, edge.object, child.nested(), &edge.declared_class());
        else
            write_node(out, edge.object, child, &edge.declared_class());
        return std::nullopt;
    };
    // Stage the complete document so an alias or invalid property does not
    // leave a partially serialized tree in the destination stream.
    std::stringbuf buffer;
    auto remaining = c.max_graph_bytes;
    detail::LimitedOutput bounded(&buffer, remaining);
    std::ostream out(&bounded);
    for (auto root : roots) {
        if (!root)
            throw Error("null tree root");
        auto before = remaining;
        write_node(out, root, c, nullptr);
        if (f.tree_finish_write)
            f.tree_finish_write(out);
        if (remaining >= before)
            throw Error("tree section writer made no progress");
    }
    if (!out)
        throw Error("tree write failed or byte budget exceeded");
    return std::move(buffer).str();
}
inline void write_tree(std::ostream& s, const CObject& root, const Format& f,
                       const Context& options = {}) {
    const CObject* roots[] = {&root};
    detail::literal(s, encode_tree_section(roots, f, options));
}
} // namespace lo6rs::serialization
