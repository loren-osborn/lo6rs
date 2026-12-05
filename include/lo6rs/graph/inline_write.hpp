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
                                     bool original) {
    const auto& cls = object.classInfo();
    if (auto pData = object.genericData(); pData && pData->unknown_class_name) {
        if (!original || c.unknown_classes != UnknownClassPolicy::PRESERVE)
            throw CError("unresolved class requires original graph preservation");
        auto& base = pData->unknown_base ? *pData->unknown_base : cls;
        if (!allow_unknown_class(*pData->unknown_class_name, base, c))
            throw CError("rejected unknown graph class");
        return std::string(*pData->unknown_class_name);
    }
    if (cls.recoveryOnly() || (c.allow_graph_class && !c.allow_graph_class(cls)))
        throw CError("rejected graph class");
    const auto& names = graph_class_name(cls, c);
    auto name = f.human_readable ? names.m_human : names.m_programmatic;
    if (graph_class(name, f, c) != &cls)
        throw CError("ambiguous or unregistered graph class");
    return std::string(name);
}
inline void write_inline_graph(std::ostream& s, const CObject& root, const CFormat& f, CContext c,
                               const CObjectGraph* original) {
    if (!f.tree_class_write || !f.tree_class_read)
        throw CError("inline graph requires embedded class framing");
    CAddressIdentity32 allocator;
    CObjectWriteTraversal traversal(TraversalTopology::GRAPH);
    memory::UnorderedMap<std::string, const CObject*> by_id;
    if (original) {
        if (original->identity_encoding() != c.object_identity)
            throw CError("original graph requires its identity encoding");
        for (std::size_t i = 0; i < original->size(); ++i) {
            const auto& node = original->at(i);
            const auto& id = original->identity(i);
            allocator.reserve(address_identity(id));
            traversal.retain_identity(node, id);
            by_id.emplace(id, &node);
        }
    }
    std::uint32_t next_sequence = 1;
    auto identity = [&](const CObject& object) -> std::string {
        return traversal.discover(object, [&] {
            auto value = c.object_identity == ObjectIdentityEncoding::ADDRESS32
                             ? allocator.assign(reinterpret_cast<std::uintptr_t>(&object))
                             : allocator.assign(next_sequence);
            if (c.object_identity == ObjectIdentityEncoding::SEQUENTIAL)
                next_sequence = value == UINT32_MAX ? 1 : value + 1;
            auto id = std::to_string(value);
            by_id.emplace(id, &object);
            return id;
        });
    };
    c.discover_object = identity;
    auto write_node = [&](std::ostream& out, const CObject* pObject, const CContext& child,
                          bool root_node, std::string_view opaque_spelling = {},
                          bool has_separator = false) {
        if (!pObject) {
            f.inline_graph->write_reference(out, {}, child);
            return;
        }
        traversal.requireAddressable(*pObject);
        auto name = inline_class_name(*pObject, f, child, original != nullptr);
        auto id = identity(*pObject);
        if (opaque_spelling.empty())
            f.inline_graph->write_reference(out, {name, id}, child);
        else
            literal(out, opaque_spelling);
        if (!traversal.begin_definition(*pObject, child.max_collection))
            return;
        if (!pObject->classInfo().constructible() &&
            !(pObject->genericData() && pObject->genericData()->unknown_class_name))
            throw CError("nonconstructible graph class");
        auto body_context = root_node ? child : child.nested();
        if (!has_separator)
            f.inline_graph->definition_separator(out);
        write_object(out, *pObject, f, body_context);
    };
    c.write_object_edge = [&](std::ostream& out, CObjectWriteEdge edge,
                              const CContext& child) -> std::optional<std::string> {
        if (edge.kind == ObjectEdgeKind::EMBEDDED) {
            const auto& value = *edge.object;
            traversal.remember_embedded(value, EmbeddedEncounter::REJECT_REPEAT);
            auto name = inline_class_name(value, f, child, original != nullptr);
            f.tree_class_write(out, name, child);
            write_object(out, value, f, child);
        } else
            write_node(out, edge.object, child, false);
        return std::nullopt;
    };
    c.write_opaque_graph_reference = [&](std::ostream& out, const CInlineGraphReference& ref,
                                         std::string_view spelling, bool has_separator,
                                         const CContext& child) {
        auto it = by_id.find(ref.identity);
        if (!original || it == by_id.end() ||
            inline_class_name(*it->second, f, child, true) != ref.name)
            throw CError("unresolved opaque graph reference");
        write_node(out, it->second, child, false, spelling, has_separator);
    };
    if (!s)
        throw CError("graph output stream is invalid");
    auto remaining = c.max_graph_bytes;
    std::stringbuf buffer;
    CLimitedOutput bounded(&buffer, remaining);
    std::ostream out(&bounded);
    write_node(out, &root, c, true);
    if (f.tree_finish_write)
        f.tree_finish_write(out);
    if (!out)
        throw CError("graph write failed or byte budget exceeded");
    literal(s, buffer.str());
}
} // namespace lo6rs::serialization::detail
