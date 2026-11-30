/** @file
 * @brief Table graph staging, format dispatch and graph export.
 */
#pragma once
#include <lo6rs/graph/inline_write.hpp>
#include <lo6rs/graph/options.hpp>
#include <lo6rs/formats/graph_table.hpp>

namespace lo6rs::serialization {
inline void write_graph_impl(std::ostream& s, const CObject& root, const Format& f,
                             const Context& options, const ObjectGraph* original) {
    detail::check_graph_options(f, options);
    if (f.inline_graph) {
        detail::write_inline_graph(s, root, f, options, original);
        return;
    }
    if (f.sequence_has_item && !f.graph_envelope_write && !options.stream_graph_envelope)
        throw Error("count-free format needs a compatible graph envelope");
    Context c = options;
    if (f.graph_allocate_identity)
        c.object_identity = ObjectIdentityEncoding::format_defined;
    c.require_original_graph_for_opaque = !original;
    detail::ObjectWriteTraversal traversal(detail::TraversalTopology::graph);
    detail::AddressIdentity32 address_ids;
    memory::UnorderedSet<std::string> used_ids;
    auto validate_identity = [&](std::string id) {
        if (traversal.node_count() >= c.max_collection)
            throw Error("graph node limit exceeded");
        if ((f.graph_envelope_write ||
             (c.stream_graph_envelope &&
              c.stream_graph_envelope->body_mode() == StreamGraphBodyMode::staged)) &&
            (id.empty() || id.size() > c.max_string || !used_ids.insert(id).second))
            throw Error("invalid or duplicate graph identity");
        return id;
    };
    c.discover_object = [&](const CObject& o) {
        return traversal.discover(o, [&] {
            auto id = f.graph_allocate_identity ? f.graph_allocate_identity(o, traversal.node_count(), c)
                      : c.object_identity == ObjectIdentityEncoding::address32
                          ? std::to_string(address_ids.assign(reinterpret_cast<std::uintptr_t>(&o)))
                          : detail::graph_id(traversal.node_count());
            return validate_identity(std::move(id));
        });
    };
    if (original) {
        if (original->identity_encoding() != c.object_identity ||
            (c.object_identity == ObjectIdentityEncoding::format_defined &&
             original->identity_format() != f.id))
            throw Error("original graph requires its identity encoding");
        for (std::size_t i = 0; i < original->size(); ++i) {
            auto id = original->identity(i);
            if (c.object_identity == ObjectIdentityEncoding::address32)
                address_ids.reserve(detail::address_identity(id));
            traversal.retain_identity(original->at(i), validate_identity(std::move(id)));
        }
    }
    c.write_object_edge = [&](std::ostream& out, ObjectWriteEdge edge,
                              const Context& child) -> std::optional<std::string> {
        if (edge.kind != ObjectEdgeKind::embedded)
            return edge.object ? c.discover_object(*edge.object) : std::string{};
        const auto& value = *edge.object;
        traversal.remember_embedded(value, detail::EmbeddedEncounter::allow_repeat);
        // Table formats have always written embedded bodies without a separate
        // node identity or class header. Keep their physical encoding intact.
        write_object(out, value, f, child);
        return std::nullopt;
    };
    c.discover_object(root);
    memory::Vector<InlineGraphRecord> records;
    auto remaining = c.max_graph_bytes;
    for (std::size_t i = 0; i < traversal.node_count(); ++i) {
        const auto* node = &traversal.node(i);
        if (!traversal.begin_definition(*node, c.max_collection))
            throw Error("duplicate staged graph definition");
        auto id = traversal.identity(i);
        auto& cls = node->class_info();
        const auto* evidence = node->generic_data();
        if (!(evidence && evidence->unknown_class_name) &&
            (!cls.constructible() || (c.allow_graph_class && !c.allow_graph_class(cls))))
            throw Error("nonconstructible or rejected graph class");
        auto& names = detail::graph_class_name(cls, c);
        std::string name(f.human_readable ? names.human : names.programmatic);
        if (auto data = node->generic_data();
            data && (!data->properties.empty() || data->unknown_class_name)) {
            if (!original)
                throw Error("opaque graph fields require the original ObjectGraph identity order");
            if (data->unknown_class_name) {
                if (c.unknown_classes != UnknownClassPolicy::preserve)
                    throw Error("unresolved class requires original graph preservation");
                if (f.graph_parameters_write || f.graph_body_write)
                    throw Error(
                        "unknown class requires ordinary graph construction and body framing");
                if (data->format != f.id)
                    throw Error("unknown object requires original format");
                name = *data->unknown_class_name;
                auto& base =
                    data->unknown_base ? *data->unknown_base : (cls.parent() ? *cls.parent() : cls);
                if (!detail::allow_unknown_class(name, base, c))
                    throw Error("rejected unknown class");
            }
        } else if (detail::graph_class(name, f, c) != &cls)
            throw Error("ambiguous or unregistered graph class");
        if (name.size() > remaining || name.size() > c.max_string)
            throw Error("graph class name limit exceeded");
        remaining -= name.size();
        if (f.graph_envelope_write ||
            (c.stream_graph_envelope &&
             c.stream_graph_envelope->body_mode() == StreamGraphBodyMode::staged)) {
            if (id.size() > remaining)
                throw Error("graph identity byte limit exceeded");
            remaining -= id.size();
        }
        std::stringbuf buffer;
        detail::LimitedOutput bounded(&buffer, remaining);
        std::ostream payload(&bounded);
        if (f.graph_parameters_write)
            f.graph_parameters_write(payload, *node, c);
        if (f.graph_body_write)
            detail::reflected_body(
                [&](const auto& next) { f.graph_body_write(payload, *node, c, next); },
                [&] { write_object(payload, *node, f, c); });
        else
            write_object(payload, *node, f, c);
        if (!payload)
            throw Error("graph body write failed or byte budget exceeded");
        records.push_back({{std::move(name), std::move(id)}, buffer.str()});
    }
    if (!s)
        throw Error("graph output stream is invalid");
    remaining = c.max_graph_bytes;
    detail::LimitedOutput bounded(s.rdbuf(), remaining);
    std::ostream out(&bounded);
    if (c.stream_graph_envelope)
        c.stream_graph_envelope->write(out, records, f, c);
    else if (f.graph_envelope_write)
        f.graph_envelope_write(out, records, c);
    else
        detail::write_graph_table(out, records, f, c);
    if (!out)
        throw Error("graph write failed or byte budget exceeded");
}
/// Serialize reachable objects and assign document-local identities.
inline void write_graph(std::ostream& s, const CObject& root, const Format& f,
                        const Context& options = {}) {
    write_graph_impl(s, root, f, options, nullptr);
}
// Explicit original-document export: keep the source identity context for
// opaque values and nodes reachable only through those values. For normal
// saves, use the root overload to allocate fresh traversal identities.
inline void write_graph(std::ostream& s, const ObjectGraph& graph, const Format& f,
                        const Context& options = {}) {
    write_graph_impl(s, graph.root(), f, options, &graph);
}
} // namespace lo6rs::serialization
