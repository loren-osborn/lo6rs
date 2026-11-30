/** @file
 * @brief Owns a single graph reconstruction: directory, population, bindings and rollback.
 */
#pragma once
#include <lo6rs/graph/recovery.hpp>
#include <lo6rs/graph/records.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <lo6rs/detail/object_construction.hpp>
#include <lo6rs/detail/property_snapshot.hpp>
#include <exception>

namespace lo6rs::serialization::detail {
/// One synchronous reconstruction. Nested Context copies borrow this session;
/// no callback or unpublished population may escape the operation.
class GraphReadSession {
    const Format& format_;
    const GraphOperationPlan plan_;
    ObjectGraph result_;
    memory::Vector<InlineGraphRecord> records_;
    GraphIndices indices_;
    memory::Vector<std::string> names_;
    bool unresolved_classes_ = false;
    memory::Vector<const CClassInfo*> inferred_bases_;
    struct Snapshot {
        CObject* object;
        ::lo6rs::detail::PropertySnapshot field;
    };
    memory::Vector<Snapshot> initial_;
    // Destroy callbacks and borrowed bindings before their owners.
    Context context_;

    std::size_t size() const noexcept {
        return records_.size();
    }
    void index_records() {
        result_.nodes_.resize(size());
        result_.encoding_ = context_.object_identity;
        if (context_.object_identity == ObjectIdentityEncoding::format_defined)
            result_.identity_format_ = format_.id;
        result_.identities_.resize(size());
        names_.resize(size());
        for (std::size_t i = 0; i < size(); ++i) {
            names_[i] = std::move(records_[i].reference.name);
            auto& id = result_.identities_[i];
            id = std::move(records_[i].reference.identity);
            if (plan_.inline_definitions() ||
                context_.object_identity == ObjectIdentityEncoding::address32)
                (void)address_identity(id);
            else if (context_.object_identity == ObjectIdentityEncoding::sequential &&
                     id != graph_id(i))
                throw Error("noncanonical sequential graph identity");
        }
        for (std::size_t i = 0; i < size(); ++i)
            if (result_.identities_[i].empty() ||
                !indices_.emplace(result_.identities_[i], i).second)
                throw Error("duplicate or zero graph identity");
    }
    void install_inline_services() {
        if (!plan_.inline_definitions())
            return;
        context_.read_graph_reference = [this](std::istream& stream, const Context& child) {
            auto ref = format_.inline_graph->read_reference(stream, child);
            if (!ref.identity.empty() && names_[graph_index(ref.identity, indices_)] != ref.name)
                throw Error("conflicting class labels for graph identity");
            return ref.identity;
        };
        context_.read_object_value = [this](std::istream& stream, CObject& value,
                                           const Context& child) {
            if (!format_.tree_class_read ||
                graph_class(format_.tree_class_read(stream, child), format_, child) !=
                    &value.class_info())
                throw Error("incompatible embedded graph class");
            read_object(stream, value, format_, child);
        };
    }
    memory::Vector<const CClassInfo*> authorize_classes() {
        if (context_.load_graph_class) {
            memory::UnorderedSet<std::string> requested;
            for (auto& name : names_)
                if (!graph_class(name, format_, context_) && requested.insert(name).second)
                    context_.load_graph_class(name, format_);
        }
        // Resolve again after registration (including aliases introduced by a loader).
        // Validate every known class before invoking any native factory.
        // Unknown placeholders are authorized after inference.
        memory::Vector<const CClassInfo*> classes(size());
        for (std::size_t i = 0; i < size(); ++i) {
            auto cls = graph_class(names_[i], format_, context_);
            classes[i] = cls;
            if (cls) {
                if (!cls->constructible() ||
                    (context_.allow_graph_class && !context_.allow_graph_class(*cls)))
                    throw Error("nonconstructible or rejected graph class: " + names_[i]);
            } else {
                if (context_.unknown_classes != UnknownClassPolicy::preserve ||
                    !format_.read_generic ||
                    format_.graph_construct_read || format_.graph_body_read)
                    throw Error("unknown graph class: " + names_[i]);
                unresolved_classes_ = true;
            }
        }
        return classes;
    }
    void install(std::size_t i, std::shared_ptr<CObject> object) {
        result_.nodes_[i] = std::move(object);
        auto& node = result_.at(i);
        for (auto p : node.class_info().properties())
            initial_.push_back({&node, ::lo6rs::detail::PropertySnapshot::capture(*p, node)});
        context_.bind(result_.identities_[i], node);
    }
    void construct_known(const memory::Vector<const CClassInfo*>& classes) {
        for (std::size_t i = 0; i < size(); ++i) {
            if (!classes[i])
                continue;
            if (!format_.graph_construct_read) {
                install(i, memory::share(classes[i]->create()));
                continue;
            }
            // Factories run after class/identity authorization, before references
            // are decoded. Retain only the unread suffix for the reflected body.
            std::istringstream parameters(records_[i].body);
            auto object = construct_document_object(parameters, *classes[i],
                                                    format_.graph_construct_read, context_);
            const auto position = parameters.tellg();
            if (position < 0 || static_cast<std::size_t>(position) > records_[i].body.size())
                throw Error("invalid graph construction parameter boundary");
            records_[i].body.erase(0, static_cast<std::size_t>(position));
            install(i, memory::share(std::move(object)));
        }
    }
    CObject* placeholder(std::size_t i, const CClassInfo& expected) {
        if (result_.nodes_[i]) {
            if (!result_.nodes_[i]->class_info().is_a(expected))
                throw Error("incompatible unknown object reference");
            return result_.nodes_[i].get();
        }
        auto base = !inferred_bases_.empty()
                        ? inferred_bases_[i]
                        : (context_.unknown_base_for ? context_.unknown_base_for(names_[i])
                                                     : nullptr);
        if (!base)
            base = &expected;
        if (!base->is_a(expected))
            throw Error("incompatible unknown base hint");
        if (!allow_unknown_class(names_[i], *base, context_))
            throw Error("rejected unknown graph class: " + names_[i]);
        install(i, construct_unknown_object(names_[i], *base, format_));
        return result_.nodes_[i].get();
    }
    void install_relationship_services() {
        if (unresolved_classes_)
            context_.resolve_object = [this](std::string_view id, const CClassInfo& expected) {
                return placeholder(graph_index(id, indices_), expected);
            };
        // Resolve through the owning population, not through the destination
        // pointer kind. The codec supplies the physical identity decoder.
        context_.read_object_edge = [this](std::istream& stream, ObjectReadEdge edge,
                                            const Context& child) -> std::shared_ptr<CObject> {
            auto id = child.read_graph_reference ? child.read_graph_reference(stream, child)
                                                 : edge.read_identity(stream, child);
            if (id.empty())
                return {};
            auto i = graph_index(id, indices_);
            if (!result_.nodes_[i]) {
                if (!unresolved_classes_)
                    throw Error("unconstructed graph reference");
                placeholder(i, edge.declared_class());
            }
            return result_.nodes_[i];
        };
    }
    void finish_streamed_body(std::istream& in) const {
        if (plan_.component_envelope())
            context_.stream_graph_envelope->finish_body(in, format_, context_);
        else
            format_.sequence_item_read(in);
    }
    void read_streamed_bodies(std::istream& in) {
        for (std::size_t i = 0; i < size(); ++i) {
            read_object(in, result_.at(i), format_, context_);
            finish_streamed_body(in);
        }
    }
    memory::Vector<std::string> capture_bodies(std::istream& in) {
        memory::Vector<std::string> bodies;
        auto body_context = context_;
        body_context.max_string = context_.max_graph_bytes;
        for (std::size_t i = 0; i < size(); ++i) {
            if (plan_.staged_bodies())
                bodies.push_back(std::move(records_[i].body));
            else {
                bodies.push_back(format_.read_generic(in, body_context).render());
                finish_streamed_body(in);
            }
        }
        return bodies;
    }
    void infer_bases(const memory::Vector<std::string>& bodies) {
        if (!unresolved_classes_ || !format_.generic_reference_scan)
            return;
        if (!format_.next_field)
            throw Error("generic reference scan requires named field support");
        memory::Vector<bool> known(size());
        for (std::size_t i = 0; i < size(); ++i)
            known[i] = bool(result_.nodes_[i]);
        inferred_bases_ =
            infer_unknown_bases(names_, bodies, result_, known, format_, context_, indices_);
    }
    void parse_body(std::size_t i, const std::string& bytes) {
        std::istringstream body(bytes);
        if (format_.graph_body_read)
            reflected_body(
                [&](const auto& next) {
                    format_.graph_body_read(body, result_.at(i), context_, next);
                },
                [&] { read_object(body, result_.at(i), format_, context_); });
        else
            read_object(body, result_.at(i), format_, context_);
        if (body.bad() || body.fail())
            throw Error("graph object body read failed");
        if (format_.complete_generic_value) {
            if (!format_.complete_generic_value(body))
                throw Error("trailing graph object data");
        } else {
            if (format_.human_readable)
                body >> std::ws;
            if (body.peek() != EOF)
                throw Error("trailing graph object data");
        }
    }
    void read_staged_bodies(std::istream& in) {
        auto bodies = capture_bodies(in);
        infer_bases(bodies);
        if (!result_.nodes_[0])
            placeholder(0, context_.unknown_root_base ? *context_.unknown_root_base
                                                      : CObject::static_class_info());
        memory::Vector<bool> done(size());
        auto parse = [&](std::size_t i) {
            parse_body(i, bodies[i]);
            done[i] = true;
        };
        // Known nodes can discover placeholders. Revisit newly constructed
        // nodes before falling back to an unconstrained native base.
        for (std::size_t i = 0; i < size(); ++i)
            if (result_.nodes_[i] && !result_.nodes_[i]->generic_data())
                parse(i);
        for (;;) {
            bool progress = false;
            for (std::size_t i = 0; i < size(); ++i)
                if (!done[i] && result_.nodes_[i]) {
                    parse(i);
                    progress = true;
                }
            if (!progress)
                break;
        }
        for (std::size_t i = 0; i < size(); ++i)
            if (!done[i]) {
                if (!result_.nodes_[i])
                    placeholder(i, CObject::static_class_info());
                parse(i);
            }
    }
    void finish_document(std::istream& in, std::istream& source) {
        if (!plan_.staged_bodies()) {
            if (plan_.component_envelope())
                context_.stream_graph_envelope->finish(in, format_, context_);
            else
                finish_graph_table(in, format_);
        }
        if (in.bad() || in.fail())
            throw Error("graph read failed or byte budget exceeded");
        // A framed configured document owns exactly this object section.
        // Check inside the graph transaction so rejection rolls back owning cycles.
        if (format_.type == typeid(Binary) && context_.binary_document &&
            context_.binary_document->requires_document_end() && source.rdbuf()->sgetc() != EOF)
            throw Error("trailing configured binary object data");
        result_.finalize_unknown_definitions(format_, context_);
    }
    void rollback() {
        // Continue restoring independent properties even if a native setter
        // fails. In particular, later snapshots may break owning graph cycles.
        bool failed = false;
        for (auto& node : result_.nodes_)
            if (node)
                node->replace_dynamic_data(nullptr);
        for (auto i = initial_.rbegin(); i != initial_.rend(); ++i) {
            try {
                i->field.restore(*i->object);
            } catch (...) {
                failed = true;
            }
        }
        if (failed)
            std::throw_with_nested(Error("graph rollback failed: native assignment threw"));
    }

    GraphReadSession(const Format& format, const Context& options, GraphOperationPlan plan)
        : format_(format), plan_(plan), context_(document_read_context(options)) {
        context_.object_identity = plan_.identity;
    }
    GraphReadSession(const GraphReadSession&) = delete;
    GraphReadSession& operator=(const GraphReadSession&) = delete;

    ObjectGraph read(std::istream& source) {
        if (!source)
            throw Error("graph input stream is invalid");
        LimitedInput bounded(source.rdbuf(), context_.max_graph_bytes);
        std::istream in(&bounded);
        records_ = read_graph_records(in, format_, context_, plan_);
        index_records();
        install_inline_services();
        // No serialized body has mutated a native object at this stage.
        const auto classes = authorize_classes();
        construct_known(classes);
        install_relationship_services();
        try {
            if (!unresolved_classes_ && !plan_.staged_bodies())
                read_streamed_bodies(in);
            else
                read_staged_bodies(in);
            finish_document(in, source);
        } catch (...) {
            rollback();
            throw;
        }
        return std::move(result_);
    }

public:
    /// A session is single-use and cannot be retained by the caller.
    static ObjectGraph reconstruct(std::istream& source, const Format& format,
                                   const Context& options, GraphOperationPlan plan) {
        GraphReadSession session(format, options, plan);
        return session.read(source);
    }
};
} // namespace lo6rs::serialization::detail
