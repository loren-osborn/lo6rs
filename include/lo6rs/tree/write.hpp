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
    detail::require_text_body_format(f, options);
    detail::require_binary_inline_format(f, options);
    if (!detail::tree_headers(f))
        throw CLegacyException("format does not support self-describing trees");
    CContext c = options;
    detail::CObjectWriteTraversal traversal(detail::TraversalTopology::TREE);
    detail::TreeUnknownBases unknown_bases;
    auto write_node = [&](std::ostream& out, const CObject* object_ptr, const CContext& child,
                          const CClassInfo* declared_ptr, bool embedded_bool = false) {
        if (!object_ptr) {
            detail::tree_header_write(out, f, {}, declared_ptr, child);
            return;
        }
        if (!child.limits().m_maxDepth)
            throw CLegacyException("tree object limit exceeded");
        traversal.beginDefinition(*object_ptr, child.limits().m_maxCollection);
        const auto& cls = object_ptr->GetClassInfo();
        if (embedded_bool && declared_ptr != &cls)
            throw CLegacyException("embedded tree class mismatch");
        if (auto data_ptr = object_ptr->genericData();
            data_ptr && data_ptr->m_bGraphIdentityContext)
            throw CLegacyException("graph opaque data requires original graph identity context");
        if (auto data_ptr = object_ptr->genericData(); data_ptr && data_ptr->m_unknownClassName) {
            auto& name = *data_ptr->m_unknownClassName;
            auto base_ptr = data_ptr->m_unknownBase.get();
            if (detail::has_selected_profile(cls, child) ||
                child.unknownClasses() != UnknownClassPolicy::PRESERVE ||
                !detail::recoverable_tree_class(f) || data_ptr->m_format != f.m_id || !base_ptr ||
                !cls.isA(*base_ptr) || (declared_ptr && !base_ptr->isA(*declared_ptr)) ||
                !detail::allow_unknown_class(name, *base_ptr, child))
                throw CLegacyException("unresolved tree class cannot be written: " +
                                       std::string(name));
            detail::remember_tree_unknown_base(unknown_bases, name, *base_ptr);
            detail::tree_header_write(out, f, name, declared_ptr, child);
            detail::write_tree_body(out, *object_ptr, f, child);
            return;
        }
        const auto& names = detail::graph_class_name(cls, child);
        auto name = f.m_bHumanReadable ? names.m_human : names.m_programmatic;
        if (cls.recoveryOnly() || name.empty() || detail::graph_class(name, f, child) != &cls ||
            (child.policy().m_allowGraphClass && !child.policy().m_allowGraphClass(cls)))
            throw CLegacyException("unregistered or rejected tree class");
        if (!embedded_bool || !detail::context_execution(child).m_pTextClassBodies)
            detail::tree_header_write(out, f, name, declared_ptr, child);
        if (f.m_pTreeParametersWrite)
            f.m_pTreeParametersWrite(out, *object_ptr, child);
        detail::write_tree_body(out, *object_ptr, f, child);
    };
    detail::context_execution(c).m_writeObjectEdge =
        [&](std::ostream& out, CObjectWriteEdge edge,
            const CContext& child) -> std::optional<std::string> {
        if (edge.m_pObject &&
            (edge.m_kind == ObjectEdgeKind::BORROWED || edge.m_kind == ObjectEdgeKind::WEAK))
            throw CLegacyException("tree cannot represent a non-owning object reference");
        if (edge.m_kind == ObjectEdgeKind::SHARED)
            write_node(out, edge.m_pObject, child.nested(), &edge.m_pDeclaredClass());
        else
            write_node(out, edge.m_pObject, child, &edge.m_pDeclaredClass(),
                       edge.m_kind == ObjectEdgeKind::EMBEDDED);
        return std::nullopt;
    };
    if (detail::context_execution(c).m_pTextClassBodies ||
        detail::context_execution(c).m_pBinaryInlineBodies) {
        detail::context_execution(c).m_observeStructuralEmbedded = [&](const CObject& value,
                                                                       const CContext& child) {
            const auto& cls = value.GetClassInfo();
            if (!child.classVisible(cls) || cls.recoveryOnly() ||
                detail::graph_class(f.m_bHumanReadable ? cls.name().m_human
                                                       : cls.name().m_programmatic,
                                    f, child) != &cls ||
                (child.policy().m_allowGraphClass && !child.policy().m_allowGraphClass(cls)))
                throw CLegacyException("unregistered or rejected structural embedded tree class");
            traversal.beginDefinition(value, child.limits().m_maxCollection);
        };
    }
    // Stage the complete document so an alias or invalid property does not
    // leave a partially serialized tree in the destination stream.
    std::stringbuf buffer;
    auto remaining = c.limits().m_maxGraphBytes;
    detail::CLimitedOutput bounded(&buffer, remaining);
    std::ostream out(&bounded);
    for (auto root_ptr : roots) {
        if (!root_ptr)
            throw CLegacyException("null tree root");
        auto before = remaining;
        write_node(out, root_ptr, c, nullptr);
        if (f.m_pTreeFinishWrite)
            f.m_pTreeFinishWrite(out);
        if (remaining >= before)
            throw CLegacyException("tree section writer made no progress");
    }
    if (!out)
        throw CLegacyException("tree write failed or byte budget exceeded");
    return std::move(buffer).str();
}
inline void write_tree(std::ostream& s, const CObject& root, const CFormat& f,
                       const CContext& options = {}) {
    const CObject* roots[] = {&root};
    detail::literal(s, encode_tree_section(roots, f, options));
}
} // namespace lo6rs::serialization
