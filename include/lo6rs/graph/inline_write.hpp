/** @file
 * @brief First-encounter inline graph definitions and preserved opaque references.
 */
#pragma once
#include <lo6rs/graph/object_graph.hpp>
#include <lo6rs/graph/identity.hpp>
#include <lo6rs/detail/class_names.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <lo6rs/detail/object_traversal.hpp>
#include <lo6rs/detail/unknown_class_policy.hpp>

namespace lo6rs::serialization::detail {
inline std::string inline_class_name(const CObject& object, const CFormat& f, const CContext& c,
                                     bool original_bool) {
    const auto& cls = object.GetClassInfo();
    if (auto data_ptr = object.genericData(); data_ptr && data_ptr->m_unknownClassName) {
        if (has_selected_profile(cls, c) || !original_bool ||
            c.unknownClasses() != UnknownClassPolicy::PRESERVE)
            throw CLegacyException("unresolved class requires original graph preservation");
        auto& base = data_ptr->m_unknownBase.get() ? *data_ptr->m_unknownBase.get() : cls;
        if (!allow_unknown_class(*data_ptr->m_unknownClassName, base, c))
            throw CLegacyException("rejected unknown graph class");
        return std::string(*data_ptr->m_unknownClassName);
    }
    if (cls.recoveryOnly() || (c.policy().m_allowGraphClass && !c.policy().m_allowGraphClass(cls)))
        throw CLegacyException("rejected graph class");
    const auto& names = graph_class_name(cls, c);
    auto name = f.m_bHumanReadable ? names.m_human : names.m_programmatic;
    if (graph_class(name, f, c) != &cls)
        throw CLegacyException("ambiguous or unregistered graph class");
    return std::string(name);
}
inline void write_inline_graph(std::ostream& s, const CObject& root, const CFormat& f, CContext c,
                               const CObjectGraph* original_ptr) {
    if (!f.m_pTreeClassWrite || !f.m_pTreeClassRead)
        throw CLegacyException("inline graph requires embedded class framing");
    CAddressIdentity32 allocator;
    CObjectWriteTraversal traversal(TraversalTopology::GRAPH);
    memory::UnorderedMap<std::string, const CObject*> by_id;
    if (original_ptr) {
        if (original_ptr->identityEncoding() != c.identityEncoding())
            throw CLegacyException("original graph requires its identity encoding");
        for (std::size_t i = 0; i < original_ptr->size(); ++i) {
            const auto& node = original_ptr->at(i);
            const auto& id = original_ptr->identity(i);
            allocator.reserveSpelling(id);
            traversal.retainIdentity(node, id);
            by_id.emplace(id, &node);
        }
    }
    std::uint32_t next_sequence = 1;
    auto identity = [&](const CObject& object) -> std::string {
        return traversal.discover(object, [&] {
            auto value = c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32
                             ? allocator.assign(reinterpret_cast<std::uintptr_t>(&object))
                             : allocator.assign(next_sequence);
            if (c.identityEncoding() == ObjectIdentityEncoding::SEQUENTIAL)
                next_sequence = value == UINT32_MAX ? 1 : value + 1;
            auto id = std::to_string(value);
            by_id.emplace(id, &object);
            return id;
        });
    };
    c.bindings().m_discoverObject = identity;
    auto write_node = [&](std::ostream& out, const CObject* object_ptr, const CContext& child,
                          bool root_node_bool, std::string_view opaque_spelling = {},
                          bool has_separator_bool = false) {
        if (!object_ptr) {
            f.m_pInlineGraph->m_pWriteReference(out, {}, child);
            return;
        }
        traversal.requireAddressable(*object_ptr);
        auto name = inline_class_name(*object_ptr, f, child, original_ptr != nullptr);
        auto id = identity(*object_ptr);
        if (opaque_spelling.empty())
            f.m_pInlineGraph->m_pWriteReference(out, {name, id}, child);
        else
            literal(out, opaque_spelling);
        if (!traversal.beginDefinition(*object_ptr, child.limits().m_maxCollection))
            return;
        if (!object_ptr->GetClassInfo().constructible() &&
            !(object_ptr->genericData() && object_ptr->genericData()->m_unknownClassName))
            throw CLegacyException("nonconstructible graph class");
        auto body_context = root_node_bool ? child : child.nested();
        if (!has_separator_bool)
            f.m_pInlineGraph->m_pDefinitionSeparator(out);
        write_object(out, *object_ptr, f, body_context);
    };
    detail::context_execution(c).m_writeObjectEdge =
        [&](std::ostream& out, CObjectWriteEdge edge,
            const CContext& child) -> std::optional<std::string> {
        if (edge.m_kind == ObjectEdgeKind::EMBEDDED) {
            const auto& value = *edge.m_pObject;
            traversal.rememberEmbedded(value, EmbeddedEncounter::REJECT_REPEAT);
            auto name = inline_class_name(value, f, child, original_ptr != nullptr);
            if (!detail::context_execution(child).m_pTextClassBodies)
                f.m_pTreeClassWrite(out, name, child);
            write_object(out, value, f, child);
        } else
            write_node(out, edge.m_pObject, child, false);
        return std::nullopt;
    };
    if (detail::context_execution(c).m_pTextClassBodies)
        detail::context_execution(c).m_observeStructuralEmbedded = [&](const CObject& value,
                                                                       const CContext& child) {
            (void)inline_class_name(value, f, child, original_ptr != nullptr);
            traversal.rememberEmbedded(value, EmbeddedEncounter::REJECT_REPEAT);
        };
    detail::context_execution(c).m_writeOpaqueGraphReference =
        [&](std::ostream& out, const CInlineGraphReference& ref, std::string_view spelling,
            bool has_separator_bool, const CContext& child, CCallStackDebugContext& ctx) -> CResult<std::monostate> {
            auto it = by_id.find(ref.m_identity);
            if (!original_ptr || it == by_id.end() ||
                inline_class_name(*it->second, f, child, true) != ref.m_name)
                LO6RS_FAIL(ctx, CError("unresolved opaque graph reference"));
            // The reflected graph writer is still legacy. Preserve its published error.
            try {
                write_node(out, it->second, child, false, spelling, has_separator_bool);
            } catch (const CLegacyException& e) {
                LO6RS_FAIL(ctx, CError(e.code(), "opaque graph reference replay failed", e.shareError()));
            }
            return std::monostate{};
        };
    if (!s)
        throw CLegacyException("graph output stream is invalid");
    auto remaining = c.limits().m_maxGraphBytes;
    std::stringbuf buffer;
    CLimitedOutput bounded(&buffer, remaining);
    std::ostream out(&bounded);
    write_node(out, &root, c, true);
    if (f.m_pTreeFinishWrite)
        f.m_pTreeFinishWrite(out);
    if (!out)
        throw CLegacyException("graph write failed or byte budget exceeded");
    literal(s, buffer.str());
}
} // namespace lo6rs::serialization::detail
