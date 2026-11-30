/** @file
 * @brief First-encounter inline graph definitions and preserved opaque references.
 */
#pragma once
#include <lo6rs/graph/object_graph.hpp>
#include <lo6rs/graph/identity.hpp>
#include <lo6rs/detail/class_names.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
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
    memory::UnorderedMap<const CObject*, std::string> ids;
    memory::UnorderedMap<std::string, const CObject*> by_id;
    memory::UnorderedSet<const CObject*> emitted, embedded;
    auto retain = [&](const CObject* node, const std::string& id) {
        allocator.reserve(address_identity(id));
        if (node) {
            if (!ids.emplace(node, id).second || !by_id.emplace(id, node).second)
                throw Error("duplicate retained graph identity");
        }
    };
    if (original) {
        if (original->identity_encoding() != c.object_identity)
            throw Error("original graph requires its identity encoding");
        for (std::size_t i = 0; i < original->size(); ++i)
            retain(&original->at(i), original->identity(i));
    }
    std::uint32_t next_sequence = 1;
    auto identity = [&](const CObject& object) -> std::string {
        if (auto it = ids.find(&object); it != ids.end())
            return it->second;
        auto value = c.object_identity == ObjectIdentityEncoding::address32
                         ? allocator.assign(reinterpret_cast<std::uintptr_t>(&object))
                         : allocator.assign(next_sequence);
        if (c.object_identity == ObjectIdentityEncoding::sequential)
            next_sequence = value == UINT32_MAX ? 1 : value + 1;
        auto id = std::to_string(value);
        ids.emplace(&object, id);
        by_id.emplace(id, &object);
        return id;
    };
    c.discover_object = identity;
    auto write_node = [&](std::ostream& out, const CObject* object, const Context& child,
                          bool root_node, std::string_view opaque_spelling = {},
                          bool has_separator = false) {
        if (!object) {
            f.inline_graph->write_reference(out, {}, child);
            return;
        }
        if (embedded.contains(object))
            throw Error("graph cannot reference an embedded value object");
        auto name = inline_class_name(*object, f, child, original != nullptr);
        auto id = identity(*object);
        if (opaque_spelling.empty())
            f.inline_graph->write_reference(out, {name, id}, child);
        else
            literal(out, opaque_spelling);
        if (!emitted.insert(object).second)
            return;
        if (emitted.size() > child.max_collection ||
            (!object->class_info().constructible() &&
             !(object->generic_data() && object->generic_data()->unknown_class_name)))
            throw Error("graph node limit exceeded or nonconstructible class");
        auto body_context = root_node ? child : child.nested();
        if (!has_separator)
            f.inline_graph->definition_separator(out);
        write_object(out, *object, f, body_context);
    };
    c.write_graph_reference = [&](std::ostream& out, const CObject* object, const Context& child) {
        write_node(out, object, child, false);
    };
    c.write_graph_value = [&](std::ostream& out, const CObject& value, const Context& child) {
        if (ids.contains(&value) || !embedded.insert(&value).second)
            throw Error("graph cannot alias an embedded value object");
        auto name = inline_class_name(value, f, child, original != nullptr);
        f.tree_class_write(out, name, child);
        write_object(out, value, f, child);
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
