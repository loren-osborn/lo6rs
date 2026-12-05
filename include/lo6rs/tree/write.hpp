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
inline std::string encode_tree_section(std::span<const CObject* const> roots, const CFormat& f,
                                       const CContext& options = {}) {
    detail::check_format(f);
    detail::graph_context(options);
    if (!detail::tree_headers(f))
        throw CError("format does not support self-describing trees");
    CContext c = options;
    detail::CObjectWriteTraversal traversal(detail::TraversalTopology::TREE);
    detail::TreeUnknownBases unknown_bases;
    auto write_node = [&](std::ostream& out, const CObject* object, const CContext& child,
                          const CClassInfo* pDeclared) {
        if (!object) {
            detail::tree_header_write(out, f, {}, pDeclared, child);
            return;
        }
        if (!child.max_depth)
            throw CError("tree object limit exceeded");
        traversal.begin_definition(*object, child.max_collection);
        const auto& cls = object->classInfo();
        if (auto data = object->genericData(); data && data->graph_identity_context)
            throw CError("graph opaque data requires original graph identity context");
        if (auto data = object->genericData(); data && data->unknown_class_name) {
            auto& name = *data->unknown_class_name;
            auto pBase = data->unknown_base;
            if (child.unknown_classes != UnknownClassPolicy::PRESERVE ||
                !detail::recoverable_tree_class(f) || data->format != f.id || !pBase ||
                !cls.isA(*pBase) || (pDeclared && !pBase->isA(*pDeclared)) ||
                !detail::allow_unknown_class(name, *pBase, child))
                throw CError("unresolved tree class cannot be written: " + std::string(name));
            detail::remember_tree_unknown_base(unknown_bases, name, *pBase);
            detail::tree_header_write(out, f, name, pDeclared, child);
            detail::write_tree_body(out, *object, f, child);
            return;
        }
        const auto& names = detail::graph_class_name(cls, child);
        auto name = f.human_readable ? names.m_human : names.m_programmatic;
        if (cls.recoveryOnly() || name.empty() || detail::graph_class(name, f, child) != &cls ||
            (child.allow_graph_class && !child.allow_graph_class(cls)))
            throw CError("unregistered or rejected tree class");
        detail::tree_header_write(out, f, name, pDeclared, child);
        if (f.tree_parameters_write)
            f.tree_parameters_write(out, *object, child);
        detail::write_tree_body(out, *object, f, child);
    };
    c.write_object_edge = [&](std::ostream& out, CObjectWriteEdge edge,
                              const CContext& child) -> std::optional<std::string> {
        if (edge.object &&
            (edge.kind == ObjectEdgeKind::BORROWED || edge.kind == ObjectEdgeKind::WEAK))
            throw CError("tree cannot represent a non-owning object reference");
        if (edge.kind == ObjectEdgeKind::SHARED)
            write_node(out, edge.object, child.nested(), &edge.declared_class());
        else
            write_node(out, edge.object, child, &edge.declared_class());
        return std::nullopt;
    };
    // Stage the complete document so an alias or invalid property does not
    // leave a partially serialized tree in the destination stream.
    std::stringbuf buffer;
    auto remaining = c.max_graph_bytes;
    detail::CLimitedOutput bounded(&buffer, remaining);
    std::ostream out(&bounded);
    for (auto root : roots) {
        if (!root)
            throw CError("null tree root");
        auto before = remaining;
        write_node(out, root, c, nullptr);
        if (f.tree_finish_write)
            f.tree_finish_write(out);
        if (remaining >= before)
            throw CError("tree section writer made no progress");
    }
    if (!out)
        throw CError("tree write failed or byte budget exceeded");
    return std::move(buffer).str();
}
inline void write_tree(std::ostream& s, const CObject& root, const CFormat& f,
                       const CContext& options = {}) {
    const CObject* roots[] = {&root};
    detail::literal(s, encode_tree_section(roots, f, options));
}
} // namespace lo6rs::serialization
