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
inline std::string inline_class_name(const CObject& object, const Format& f, const Context& c,
                                     bool original) {
    const auto& cls = object.class_info();
    if (auto data = object.generic_data(); data && data->unknown_class_name) {
        if (!original || c.unknown_classes != UnknownClassPolicy::preserve)
            throw Error("unresolved class requires original graph preservation");
        auto& base = data->unknown_base ? *data->unknown_base : cls;
        if (!allow_unknown_class(*data->unknown_class_name, base, c))
            throw Error("rejected unknown graph class");
        return std::string(*data->unknown_class_name);
    }
    if (cls.recovery_only() || (c.allow_graph_class && !c.allow_graph_class(cls)))
        throw Error("rejected graph class");
    const auto& names = graph_class_name(cls, c);
    auto name = f.human_readable ? names.human : names.programmatic;
    if (graph_class(name, f, c) != &cls)
        throw Error("ambiguous or unregistered graph class");
    return std::string(name);
}
inline void write_inline_graph(std::ostream& s, const CObject& root, const Format& f,
                               const Context& options, const ObjectGraph* original) {
    Context c = options;
    c.require_original_graph_for_opaque = !original;
    if (!f.tree_class_write || !f.tree_class_read)
        throw Error("inline graph requires embedded class framing");
    AddressIdentity32 allocator;
    ObjectWriteTraversal traversal(TraversalTopology::graph);
    memory::UnorderedMap<std::string, const CObject*> by_id;
    if (original) {
        if (original->identity_encoding() != c.object_identity)
            throw Error("original graph requires its identity encoding");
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
            auto value = c.object_identity == ObjectIdentityEncoding::address32
                             ? allocator.assign(reinterpret_cast<std::uintptr_t>(&object))
                             : allocator.assign(next_sequence);
            if (c.object_identity == ObjectIdentityEncoding::sequential)
                next_sequence = value == UINT32_MAX ? 1 : value + 1;
            auto id = std::to_string(value);
            by_id.emplace(id, &object);
            return id;
        });
    };
    c.discover_object = identity;
    auto write_node = [&](std::ostream& out, const CObject* object, const Context& child,
                          bool root_node, std::string_view opaque_spelling = {},
                          bool has_separator = false) {
        if (!object) {
            f.inline_graph->write_reference(out, {}, child);
            return;
        }
        traversal.require_addressable(*object);
        auto name = inline_class_name(*object, f, child, original != nullptr);
        auto id = identity(*object);
        if (opaque_spelling.empty())
            f.inline_graph->write_reference(out, {name, id}, child);
        else
            literal(out, opaque_spelling);
        if (!traversal.begin_definition(*object, child.max_collection))
            return;
        if (!object->class_info().constructible() &&
            !(object->generic_data() && object->generic_data()->unknown_class_name))
            throw Error("nonconstructible graph class");
        auto body_context = root_node ? child : child.nested();
        if (!has_separator)
            f.inline_graph->definition_separator(out);
        write_object(out, *object, f, body_context);
    };
    c.write_object_edge = [&](std::ostream& out, ObjectWriteEdge edge,
                              const Context& child) -> std::optional<std::string> {
        if (edge.kind == ObjectEdgeKind::embedded) {
            const auto& value = *edge.object;
            traversal.remember_embedded(value, EmbeddedEncounter::reject_repeat);
            auto name = inline_class_name(value, f, child, original != nullptr);
            f.tree_class_write(out, name, child);
            write_object(out, value, f, child);
        } else
            write_node(out, edge.object, child, false);
        return std::nullopt;
    };
    c.write_opaque_graph_reference = [&](std::ostream& out, const InlineGraphReference& ref,
                                         std::string_view spelling, bool has_separator,
                                         const Context& child) {
        auto it = by_id.find(ref.identity);
        if (!original || it == by_id.end() ||
            inline_class_name(*it->second, f, child, true) != ref.name)
            throw Error("unresolved opaque graph reference");
        write_node(out, it->second, child, false, spelling, has_separator);
    };
    if (!s)
        throw Error("graph output stream is invalid");
    auto remaining = c.max_graph_bytes;
    std::stringbuf buffer;
    LimitedOutput bounded(&buffer, remaining);
    std::ostream out(&bounded);
    write_node(out, &root, c, true);
    if (f.tree_finish_write)
        f.tree_finish_write(out);
    if (!out)
        throw Error("graph write failed or byte budget exceeded");
    literal(s, buffer.str());
}
} // namespace lo6rs::serialization::detail
