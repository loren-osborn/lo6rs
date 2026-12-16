/** @file
 * @brief Table graph staging, format dispatch and graph export.
 */
#pragma once
#include <lo6rs/graph/inline_write.hpp>
#include <lo6rs/graph/options.hpp>
#include <lo6rs/formats/graph_table.hpp>

namespace lo6rs::serialization {
inline void write_graph_impl(std::ostream& s, const CObject& root, const CFormat& f,
                             const CContext& options, const CObjectGraph* original_ptr) {
    const auto plan = detail::graph_plan(f, options);
    CContext c = options;
    c.identityEncoding() = plan.m_identity;
    detail::context_execution(c).m_bRequireOriginalGraphForOpaque = !original_ptr;
    if (plan.inlineDefinitions()) {
        detail::write_inline_graph(s, root, f, std::move(c), original_ptr);
        return;
    }
    detail::CObjectWriteTraversal traversal(detail::TraversalTopology::GRAPH);
    detail::CAddressIdentity32 address_ids;
    memory::UnorderedSet<std::string> used_ids;
    auto validate_identity = [&](std::string id) {
        if (traversal.nodeCount() >= c.limits().m_maxCollection)
            throw CLegacyException("graph node limit exceeded");
        if (plan.budgetsExplicitTableIds() &&
            (id.empty() || id.size() > c.limits().m_maxString || !used_ids.insert(id).second))
            throw CLegacyException("invalid or duplicate graph identity");
        return id;
    };
    c.bindings().m_discoverObject = [&](const CObject& o) {
        return traversal.discover(o, [&] {
            auto id = f.m_pGraphAllocateIdentity
                          ? f.m_pGraphAllocateIdentity(o, traversal.nodeCount(), c)
                      : c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32
                          ? std::to_string(address_ids.assign(reinterpret_cast<std::uintptr_t>(&o)))
                          : detail::graph_id(traversal.nodeCount());
            return validate_identity(std::move(id));
        });
    };
    if (original_ptr) {
        if (original_ptr->identityEncoding() != c.identityEncoding() ||
            (c.identityEncoding() == ObjectIdentityEncoding::FORMAT_DEFINED &&
             original_ptr->identityFormat() != f.m_id))
            throw CLegacyException("original graph requires its identity encoding");
        for (std::size_t i = 0; i < original_ptr->size(); ++i) {
            auto id = original_ptr->identity(i);
            if (c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32)
                address_ids.reserveSpelling(id);
            traversal.retainIdentity(original_ptr->at(i), validate_identity(std::move(id)));
        }
    }
    detail::context_execution(c).m_writeObjectEdge =
        [&](std::ostream& out, CObjectWriteEdge edge,
            const CContext& child) -> std::optional<std::string> {
        if (edge.m_kind != ObjectEdgeKind::EMBEDDED)
            return edge.m_pObject ? c.bindings().m_discoverObject(*edge.m_pObject) : std::string{};
        const auto& value = *edge.m_pObject;
        traversal.rememberEmbedded(value, detail::EmbeddedEncounter::ALLOW_REPEAT);
        // Table formats have always written embedded bodies without a separate
        // node identity or class header. Keep their physical encoding intact.
        write_object(out, value, f, child);
        return std::nullopt;
    };
    if (detail::context_execution(c).m_pBinaryInlineBodies)
        detail::context_execution(c).m_observeStructuralEmbedded = [&](const CObject& value,
                                                                       const CContext& child) {
            (void)detail::inline_class_name(value, f, child, original_ptr != nullptr);
            traversal.rememberEmbedded(value, detail::EmbeddedEncounter::ALLOW_REPEAT);
        };
    c.bindings().m_discoverObject(root);
    memory::Vector<CInlineGraphRecord> records;
    auto remaining = c.limits().m_maxGraphBytes;
    for (std::size_t i = 0; i < traversal.nodeCount(); ++i) {
        const auto* node_ptr = &traversal.node(i);
        if (!traversal.beginDefinition(*node_ptr, c.limits().m_maxCollection))
            throw CLegacyException("duplicate staged graph definition");
        auto id = traversal.identity(i);
        auto& cls = node_ptr->GetClassInfo();
        const auto* evidence_ptr = node_ptr->genericData();
        if (!(evidence_ptr && evidence_ptr->m_unknownClassName) &&
            (!cls.constructible() ||
             (c.policy().m_allowGraphClass && !c.policy().m_allowGraphClass(cls))))
            throw CLegacyException("nonconstructible or rejected graph class");
        auto& names = detail::graph_class_name(cls, c);
        std::string name(f.m_bHumanReadable ? names.m_human : names.m_programmatic);
        if (auto data_ptr = node_ptr->genericData();
            data_ptr && (!data_ptr->m_properties.empty() || data_ptr->m_unknownClassName)) {
            if (!original_ptr)
                throw CLegacyException(
                    "opaque graph fields require the original ObjectGraph identity order");
            if (data_ptr->m_unknownClassName) {
                if (detail::has_selected_profile(cls, c) ||
                    c.unknownClasses() != UnknownClassPolicy::PRESERVE)
                    throw CLegacyException("unresolved class requires original graph preservation");
                if (f.m_pGraphParametersWrite || f.m_pGraphBodyWrite)
                    throw CLegacyException(
                        "unknown class requires ordinary graph construction and body framing");
                if (data_ptr->m_format != f.m_id)
                    throw CLegacyException("unknown object requires original format");
                name = *data_ptr->m_unknownClassName;
                auto& base = data_ptr->m_unknownBase.get() ? *data_ptr->m_unknownBase.get()
                                                           : (cls.parent() ? *cls.parent() : cls);
                if (!detail::allow_unknown_class(name, base, c))
                    throw CLegacyException("rejected unknown class");
            }
        } else if (detail::graph_class(name, f, c) != &cls)
            throw CLegacyException("ambiguous or unregistered graph class");
        if (name.size() > remaining || name.size() > c.limits().m_maxString)
            throw CLegacyException("graph class name limit exceeded");
        remaining -= name.size();
        if (plan.budgetsExplicitTableIds()) {
            if (id.size() > remaining)
                throw CLegacyException("graph identity byte limit exceeded");
            remaining -= id.size();
        }
        std::stringbuf buffer;
        detail::CLimitedOutput bounded(&buffer, remaining);
        std::ostream payload(&bounded);
        if (f.m_pGraphParametersWrite)
            f.m_pGraphParametersWrite(payload, *node_ptr, c);
        if (f.m_pGraphBodyWrite)
            detail::reflected_body(
                [&](const auto& next) { f.m_pGraphBodyWrite(payload, *node_ptr, c, next); },
                [&] { write_object(payload, *node_ptr, f, c); });
        else
            write_object(payload, *node_ptr, f, c);
        if (!payload)
            throw CLegacyException("graph body write failed or byte budget exceeded");
        records.push_back({{std::move(name), std::move(id)}, buffer.str()});
    }
    if (!s)
        throw CLegacyException("graph output stream is invalid");
    remaining = c.limits().m_maxGraphBytes;
    detail::CLimitedOutput bounded(s.rdbuf(), remaining);
    std::ostream out(&bounded);
    if (plan.componentEnvelope())
        detail::context_execution(c).m_pStreamGraphEnvelope->write(out, records, f, c);
    else if (plan.m_envelope == detail::GraphEnvelope::FORMAT_RECORDS)
        f.m_pGraphEnvelopeWrite(out, records, c);
    else
        detail::write_graph_table(out, records, f, c);
    if (!out)
        throw CLegacyException("graph write failed or byte budget exceeded");
}
/// Serialize reachable objects and assign document-local identities.
inline void write_graph(std::ostream& s, const CObject& root, const CFormat& f,
                        const CContext& options = {}) {
    write_graph_impl(s, root, f, options, nullptr);
}
// Explicit original-document export: keep the source identity context for
// opaque values and nodes reachable only through those values. For normal
// saves, use the root overload to allocate fresh traversal identities.
inline void write_graph(std::ostream& s, const CObjectGraph& graph, const CFormat& f,
                        const CContext& options = {}) {
    write_graph_impl(s, graph.root(), f, options, &graph);
}
} // namespace lo6rs::serialization
