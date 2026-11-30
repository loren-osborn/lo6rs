/** @file
 * @brief Graph reconstruction, factory validation, reference binding and rollback.
 */
#pragma once
#include <lo6rs/graph/recovery.hpp>
#include <lo6rs/graph/options.hpp>
#include <lo6rs/graph/records.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <lo6rs/detail/object_construction.hpp>
#include <exception>

namespace lo6rs::serialization {
/// Reconstruct an owning graph, validating record identities before native factories.
/// Failed reconstruction attempts to restore captured native properties to release owning cycles.
inline ObjectGraph read_graph(std::istream& s, const Format& f, const Context& options = {}) {
    detail::check_graph_options(f, options);
    if (f.sequence_has_item && !f.inline_graph && !f.graph_envelope_read &&
        !options.stream_graph_envelope)
        throw Error("count-free format needs a compatible graph envelope");
    Context c = options;
    if (f.graph_allocate_identity)
        c.object_identity = ObjectIdentityEncoding::format_defined;
    c.defer_unknown_population = true;
    if (!s)
        throw Error("graph input stream is invalid");
    detail::LimitedInput bounded(s.rdbuf(), c.max_graph_bytes);
    std::istream in(&bounded);
    const bool staged_records = f.inline_graph || f.graph_envelope_read ||
                                (c.stream_graph_envelope && c.stream_graph_envelope->body_mode() ==
                                                                StreamGraphBodyMode::staged);
    auto inline_records = detail::read_graph_records(in, f, c, staged_records);
    const auto n = inline_records.size();
    ObjectGraph result;
    result.nodes_.resize(n);
    result.encoding_ = c.object_identity;
    if (c.object_identity == ObjectIdentityEncoding::format_defined)
        result.identity_format_ = f.id;
    result.identities_.resize(n);
    detail::GraphIndices indices;
    memory::Vector<std::string> names(n);
    bool opaque = false;
    struct Snapshot {
        CObject* object;
        const CProperty* property;
        std::any value;
    };
    memory::Vector<Snapshot> initial;
    auto install = [&](std::size_t i, std::shared_ptr<CObject> obj) {
        result.nodes_[i] = std::move(obj);
        for (auto p : result.nodes_[i]->class_info().properties())
            initial.push_back(
                {result.nodes_[i].get(), p, p->type().copy_value(p->address(*result.nodes_[i]))});
        c.bind(result.identities_[i], *result.nodes_[i]);
    };
    for (std::size_t i = 0; i < n; ++i) {
        names[i] = std::move(inline_records[i].reference.name);
        result.identities_[i] = std::move(inline_records[i].reference.identity);
        if (f.inline_graph || c.object_identity == ObjectIdentityEncoding::address32)
            (void)detail::address_identity(result.identities_[i]);
        else if (c.object_identity == ObjectIdentityEncoding::sequential &&
                 result.identities_[i] != detail::graph_id(i))
            throw Error("noncanonical sequential graph identity");
    }
    for (std::size_t i = 0; i < n; ++i)
        if (result.identities_[i].empty() || !indices.emplace(result.identities_[i], i).second)
            throw Error("duplicate or zero graph identity");
    // Check the body count before invoking application code, including the
    // optional definition loader. Definitions are not inferred from instance bytes.
    if (f.inline_graph) {
        c.read_graph_reference = [&](std::istream& stream, const Context& child) {
            auto ref = f.inline_graph->read_reference(stream, child);
            if (!ref.identity.empty() &&
                names[detail::graph_index(ref.identity, indices)] != ref.name)
                throw Error("conflicting class labels for graph identity");
            return ref.identity;
        };
        c.read_object_value = [&](std::istream& stream, CObject& value, const Context& child) {
            if (!f.tree_class_read || detail::graph_class(f.tree_class_read(stream, child), f,
                                                          child) != &value.class_info())
                throw Error("incompatible embedded graph class");
            read_object(stream, value, f, child);
        };
    }
    if (c.load_graph_class) {
        memory::UnorderedSet<std::string> requested;
        for (auto& name : names)
            if (!detail::graph_class(name, f, c) && requested.insert(name).second)
                c.load_graph_class(name, f);
    }
    // Resolve again after registration (including aliases introduced by a loader).
    // Validate every known class before invoking any native factory.
    // Unknown placeholders are authorized after inference.
    memory::Vector<const CClassInfo*> classes(n);
    for (std::size_t i = 0; i < n; ++i) {
        auto cls = detail::graph_class(names[i], f, c);
        classes[i] = cls;
        if (cls) {
            if (!cls->constructible() || (c.allow_graph_class && !c.allow_graph_class(*cls)))
                throw Error("nonconstructible or rejected graph class: " + names[i]);
        } else {
            if (c.unknown_classes != UnknownClassPolicy::preserve || !f.read_generic ||
                f.graph_construct_read || f.graph_body_read)
                throw Error("unknown graph class: " + names[i]);
            opaque = true;
        }
    }
    for (std::size_t i = 0; i < n; ++i) {
        if (!classes[i])
            continue;
        if (!f.graph_construct_read) {
            install(i, memory::share(classes[i]->create()));
            continue;
        }
        // Factories run after class/identity authorization, before references
        // are decoded. Retain only the unread suffix for the reflected body.
        std::istringstream parameters(inline_records[i].body);
        auto object = detail::construct_document_object(parameters, *classes[i],
                                                        f.graph_construct_read, c);
        const auto position = parameters.tellg();
        if (position < 0 || static_cast<std::size_t>(position) > inline_records[i].body.size())
            throw Error("invalid graph construction parameter boundary");
        inline_records[i].body.erase(0, static_cast<std::size_t>(position));
        install(i, memory::share(std::move(object)));
    }
    memory::Vector<const CClassInfo*> inferred;
    auto placeholder = [&](std::size_t i, const CClassInfo& expected) -> CObject* {
        if (result.nodes_[i]) {
            if (!result.nodes_[i]->class_info().is_a(expected))
                throw Error("incompatible unknown object reference");
            return result.nodes_[i].get();
        }
        auto base = !inferred.empty()
                        ? inferred[i]
                        : (c.unknown_base_for ? c.unknown_base_for(names[i]) : nullptr);
        if (!base)
            base = &expected;
        if (!base->is_a(expected))
            throw Error("incompatible unknown base hint");
        if (!detail::allow_unknown_class(names[i], *base, c))
            throw Error("rejected unknown graph class: " + names[i]);
        install(i, detail::construct_unknown_object(names[i], *base, f));
        return result.nodes_[i].get();
    };
    if (opaque)
        c.resolve_object = [&](std::string_view id, const CClassInfo& expected) {
            return placeholder(detail::graph_index(id, indices), expected);
        };
    // Resolve through the owning population, not through the destination
    // pointer kind. The codec supplies the physical identity decoder.
    c.read_object_edge = [&](std::istream& stream, ObjectReadEdge edge, const Context& child)
        -> std::shared_ptr<CObject> {
        auto id = child.read_graph_reference ? child.read_graph_reference(stream, child)
                                             : edge.read_identity(stream, child);
        if (id.empty())
            return {};
        auto i = detail::graph_index(id, indices);
        if (!result.nodes_[i]) {
            if (!opaque)
                throw Error("unconstructed graph reference");
            placeholder(i, edge.declared_class());
        }
        return result.nodes_[i];
    };
    auto finish_body = [&] {
        if (c.stream_graph_envelope)
            c.stream_graph_envelope->finish_body(in, f, c);
        else
            f.sequence_item_read(in);
    };
    try {
        if (!opaque && !staged_records) {
            for (std::size_t i = 0; i < n; ++i) {
                read_object(in, result.at(i), f, c);
                finish_body();
            }
        } else {
            memory::Vector<std::string> bodies;
            auto body_context = c;
            body_context.max_string = c.max_graph_bytes;
            for (std::size_t i = 0; i < n; ++i) {
                if (staged_records)
                    bodies.push_back(std::move(inline_records[i].body));
                else {
                    bodies.push_back(f.read_generic(in, body_context).render());
                    finish_body();
                }
            }
            if (opaque && f.generic_reference_scan) {
                if (!f.next_field)
                    throw Error("generic reference scan requires named field support");
                memory::Vector<bool> known(n);
                for (std::size_t i = 0; i < n; ++i)
                    known[i] = bool(result.nodes_[i]);
                inferred = detail::infer_unknown_bases(names, bodies, result, known, f, c, indices);
            }
            if (!result.nodes_[0])
                placeholder(0, c.unknown_root_base ? *c.unknown_root_base
                                                   : CObject::static_class_info());
            memory::Vector<bool> done(n);
            auto parse = [&](std::size_t i) {
                std::istringstream body(bodies[i]);
                if (f.graph_body_read)
                    detail::reflected_body(
                        [&](const auto& next) { f.graph_body_read(body, result.at(i), c, next); },
                        [&] { read_object(body, result.at(i), f, c); });
                else
                    read_object(body, result.at(i), f, c);
                if (body.bad() || body.fail())
                    throw Error("graph object body read failed");
                if (f.complete_generic_value) {
                    if (!f.complete_generic_value(body))
                        throw Error("trailing graph object data");
                } else {
                    if (f.human_readable)
                        body >> std::ws;
                    if (body.peek() != EOF)
                        throw Error("trailing graph object data");
                }
                done[i] = true;
            };
            for (std::size_t i = 0; i < n; ++i)
                if (result.nodes_[i] && !result.nodes_[i]->generic_data())
                    parse(i);
            for (;;) {
                bool progress = false;
                for (std::size_t i = 0; i < n; ++i)
                    if (!done[i] && result.nodes_[i]) {
                        parse(i);
                        progress = true;
                    }
                if (!progress)
                    break;
            }
            for (std::size_t i = 0; i < n; ++i)
                if (!done[i]) {
                    if (!result.nodes_[i])
                        placeholder(i, CObject::static_class_info());
                    parse(i);
                }
        }
        if (!staged_records) {
            if (c.stream_graph_envelope)
                c.stream_graph_envelope->finish(in, f, c);
            else
                detail::finish_graph_table(in, f);
        }
        if (in.bad() || in.fail())
            throw Error("graph read failed or byte budget exceeded");
        // A framed configured document owns exactly this object section.
        // Check inside the graph transaction so rejection rolls back owning cycles.
        if (f.type == typeid(Binary) && c.binary_document &&
            c.binary_document->requires_document_end() && s.rdbuf()->sgetc() != EOF)
            throw Error("trailing configured binary object data");
        result.finalize_unknown_definitions(f, c);
    } catch (...) {
        // Continue restoring independent properties even if a native setter
        // fails. In particular, later snapshots may break owning graph cycles.
        bool rollback_failed = false;
        for (auto& node : result.nodes_)
            if (node)
                node->replace_dynamic_data(nullptr);
        for (auto i = initial.rbegin(); i != initial.rend(); ++i) {
            try {
                i->property->restore(*i->object, i->value);
            } catch (...) {
                rollback_failed = true;
            }
        }
        if (rollback_failed)
            std::throw_with_nested(Error("graph rollback failed: native assignment threw"));
        throw;
    }
    return result;
}
inline ObjectGraph read_graph_strict(std::istream& s, const Format& f,
                                     const Context& options = {}) {
    return read_graph(s, f, detail::strict_read_options(options));
}
template <class... Bases>
ObjectGraph read_graph_permissive(std::istream& s, const Format& f, const Context& options = {}) {
    return read_graph(s, f, detail::permissive_read_options<Bases...>(options));
}
} // namespace lo6rs::serialization
