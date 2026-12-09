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
    if (options.m_pTextClassBodies)
        throw CError("selected Text bodies require qualified tree traversal");
    if (!detail::tree_headers(f))
        throw CError("format does not support self-describing trees");
    CContext c = options;
    detail::CObjectWriteTraversal traversal(detail::TraversalTopology::TREE);
    detail::TreeUnknownBases unknown_bases;
    auto write_node = [&](std::ostream& out, const CObject* object_ptr, const CContext& child,
                          const CClassInfo* declared_ptr) {
        if (!object_ptr) {
            detail::tree_header_write(out, f, {}, declared_ptr, child);
            return;
        }
        if (!child.m_maxDepth)
            throw CError("tree object limit exceeded");
        traversal.beginDefinition(*object_ptr, child.m_maxCollection);
        const auto& cls = object_ptr->classInfo();
        if (auto data_ptr = object_ptr->genericData();
            data_ptr && data_ptr->m_bGraphIdentityContext)
            throw CError("graph opaque data requires original graph identity context");
        if (auto data_ptr = object_ptr->genericData(); data_ptr && data_ptr->m_unknownClassName) {
            auto& name = *data_ptr->m_unknownClassName;
            auto base_ptr = data_ptr->m_pUnknownBase;
            if (child.unknownClasses() != UnknownClassPolicy::PRESERVE ||
                !detail::recoverable_tree_class(f) || data_ptr->m_format != f.m_id || !base_ptr ||
                !cls.isA(*base_ptr) || (declared_ptr && !base_ptr->isA(*declared_ptr)) ||
                !detail::allow_unknown_class(name, *base_ptr, child))
                throw CError("unresolved tree class cannot be written: " + std::string(name));
            detail::remember_tree_unknown_base(unknown_bases, name, *base_ptr);
            detail::tree_header_write(out, f, name, declared_ptr, child);
            detail::write_tree_body(out, *object_ptr, f, child);
            return;
        }
        const auto& names = detail::graph_class_name(cls, child);
        auto name = f.m_bHumanReadable ? names.m_human : names.m_programmatic;
        if (cls.recoveryOnly() || name.empty() || detail::graph_class(name, f, child) != &cls ||
            (child.m_allowGraphClass && !child.m_allowGraphClass(cls)))
            throw CError("unregistered or rejected tree class");
        detail::tree_header_write(out, f, name, declared_ptr, child);
        if (f.m_pTreeParametersWrite)
            f.m_pTreeParametersWrite(out, *object_ptr, child);
        detail::write_tree_body(out, *object_ptr, f, child);
    };
    c.m_writeObjectEdge = [&](std::ostream& out, CObjectWriteEdge edge,
                              const CContext& child) -> std::optional<std::string> {
        if (edge.m_pObject &&
            (edge.m_kind == ObjectEdgeKind::BORROWED || edge.m_kind == ObjectEdgeKind::WEAK))
            throw CError("tree cannot represent a non-owning object reference");
        if (edge.m_kind == ObjectEdgeKind::SHARED)
            write_node(out, edge.m_pObject, child.nested(), &edge.m_pDeclaredClass());
        else
            write_node(out, edge.m_pObject, child, &edge.m_pDeclaredClass());
        return std::nullopt;
    };
    // Stage the complete document so an alias or invalid property does not
    // leave a partially serialized tree in the destination stream.
    std::stringbuf buffer;
    auto remaining = c.m_maxGraphBytes;
    detail::CLimitedOutput bounded(&buffer, remaining);
    std::ostream out(&bounded);
    for (auto root_ptr : roots) {
        if (!root_ptr)
            throw CError("null tree root");
        auto before = remaining;
        write_node(out, root_ptr, c, nullptr);
        if (f.m_pTreeFinishWrite)
            f.m_pTreeFinishWrite(out);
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
