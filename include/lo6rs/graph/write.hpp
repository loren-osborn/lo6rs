/** @file
 * @brief Table graph staging, format dispatch and graph export.
 */
#pragma once
#include <lo6rs/graph/inline_write.hpp>
#include <lo6rs/graph/options.hpp>
#include <lo6rs/formats/graph_table.hpp>

namespace lo6rs::serialization {
inline void write_graph_impl(std::ostream& s, const CObject& root, const CFormat& f,
                             const CContext& options, const CObjectGraph* pOriginal) {
    const auto plan = detail::graph_plan(f, options);
    CContext c = options;
    c.m_objectIdentity = plan.m_identity;
    c.m_requireOriginalGraphForOpaque = !pOriginal;
    if (plan.inlineDefinitions()) {
        detail::write_inline_graph(s, root, f, std::move(c), pOriginal);
        return;
    }
    detail::CObjectWriteTraversal traversal(detail::TraversalTopology::GRAPH);
    detail::CAddressIdentity32 address_ids;
    memory::UnorderedSet<std::string> used_ids;
    auto validate_identity = [&](std::string id) {
        if (traversal.nodeCount() >= c.m_maxCollection)
            throw CError("graph node limit exceeded");
        if (plan.budgetsExplicitTableIds() &&
            (id.empty() || id.size() > c.m_maxString || !used_ids.insert(id).second))
            throw CError("invalid or duplicate graph identity");
        return id;
    };
    c.m_discoverObject = [&](const CObject& o) {
        return traversal.discover(o, [&] {
            auto id = f.m_pGraphAllocateIdentity
                          ? f.m_pGraphAllocateIdentity(o, traversal.nodeCount(), c)
                      : c.m_objectIdentity == ObjectIdentityEncoding::ADDRESS32
                          ? std::to_string(address_ids.assign(reinterpret_cast<std::uintptr_t>(&o)))
                          : detail::graph_id(traversal.nodeCount());
            return validate_identity(std::move(id));
        });
    };
    if (pOriginal) {
        if (pOriginal->identityEncoding() != c.m_objectIdentity ||
            (c.m_objectIdentity == ObjectIdentityEncoding::FORMAT_DEFINED &&
             pOriginal->identityFormat() != f.m_id))
            throw CError("original graph requires its identity encoding");
        for (std::size_t i = 0; i < pOriginal->size(); ++i) {
            auto id = pOriginal->identity(i);
            if (c.m_objectIdentity == ObjectIdentityEncoding::ADDRESS32)
                address_ids.reserve(detail::address_identity(id));
            traversal.retainIdentity(pOriginal->at(i), validate_identity(std::move(id)));
        }
    }
    c.m_writeObjectEdge = [&](std::ostream& out, CObjectWriteEdge edge,
                              const CContext& child) -> std::optional<std::string> {
        if (edge.m_kind != ObjectEdgeKind::EMBEDDED)
            return edge.m_pObject ? c.m_discoverObject(*edge.m_pObject) : std::string{};
        const auto& value = *edge.m_pObject;
        traversal.rememberEmbedded(value, detail::EmbeddedEncounter::ALLOW_REPEAT);
        // Table formats have always written embedded bodies without a separate
        // node identity or class header. Keep their physical encoding intact.
        write_object(out, value, f, child);
        return std::nullopt;
    };
    c.m_discoverObject(root);
    memory::Vector<CInlineGraphRecord> records;
    auto remaining = c.m_maxGraphBytes;
    for (std::size_t i = 0; i < traversal.nodeCount(); ++i) {
        const auto* pNode = &traversal.node(i);
        if (!traversal.beginDefinition(*pNode, c.m_maxCollection))
            throw CError("duplicate staged graph definition");
        auto id = traversal.identity(i);
        auto& cls = pNode->classInfo();
        const auto* pEvidence = pNode->genericData();
        if (!(pEvidence && pEvidence->m_unknownClassName) &&
            (!cls.constructible() || (c.m_allowGraphClass && !c.m_allowGraphClass(cls))))
            throw CError("nonconstructible or rejected graph class");
        auto& names = detail::graph_class_name(cls, c);
        std::string name(f.m_humanReadable ? names.m_human : names.m_programmatic);
        if (auto pData = pNode->genericData();
            pData && (!pData->m_properties.empty() || pData->m_unknownClassName)) {
            if (!pOriginal)
                throw CError("opaque graph fields require the original ObjectGraph identity order");
            if (pData->m_unknownClassName) {
                if (c.m_unknownClasses != UnknownClassPolicy::PRESERVE)
                    throw CError("unresolved class requires original graph preservation");
                if (f.m_pGraphParametersWrite || f.m_pGraphBodyWrite)
                    throw CError(
                        "unknown class requires ordinary graph construction and body framing");
                if (pData->m_format != f.m_id)
                    throw CError("unknown object requires original format");
                name = *pData->m_unknownClassName;
                auto& base =
                    pData->m_pUnknownBase ? *pData->m_pUnknownBase : (cls.parent() ? *cls.parent() : cls);
                if (!detail::allow_unknown_class(name, base, c))
                    throw CError("rejected unknown class");
            }
        } else if (detail::graph_class(name, f, c) != &cls)
            throw CError("ambiguous or unregistered graph class");
        if (name.size() > remaining || name.size() > c.m_maxString)
            throw CError("graph class name limit exceeded");
        remaining -= name.size();
        if (plan.budgetsExplicitTableIds()) {
            if (id.size() > remaining)
                throw CError("graph identity byte limit exceeded");
            remaining -= id.size();
        }
        std::stringbuf buffer;
        detail::CLimitedOutput bounded(&buffer, remaining);
        std::ostream payload(&bounded);
        if (f.m_pGraphParametersWrite)
            f.m_pGraphParametersWrite(payload, *pNode, c);
        if (f.m_pGraphBodyWrite)
            detail::reflected_body(
                [&](const auto& next) { f.m_pGraphBodyWrite(payload, *pNode, c, next); },
                [&] { write_object(payload, *pNode, f, c); });
        else
            write_object(payload, *pNode, f, c);
        if (!payload)
            throw CError("graph body write failed or byte budget exceeded");
        records.push_back({{std::move(name), std::move(id)}, buffer.str()});
    }
    if (!s)
        throw CError("graph output stream is invalid");
    remaining = c.m_maxGraphBytes;
    detail::CLimitedOutput bounded(s.rdbuf(), remaining);
    std::ostream out(&bounded);
    if (plan.componentEnvelope())
        c.m_pStreamGraphEnvelope->write(out, records, f, c);
    else if (plan.m_envelope == detail::GraphEnvelope::FORMAT_RECORDS)
        f.m_pGraphEnvelopeWrite(out, records, c);
    else
        detail::write_graph_table(out, records, f, c);
    if (!out)
        throw CError("graph write failed or byte budget exceeded");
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
