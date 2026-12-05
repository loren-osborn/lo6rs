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
class CGraphReadSession {
    const Format& m_format;
    const CGraphOperationPlan m_plan;
    CObjectGraph result_;
    memory::Vector<CInlineGraphRecord> m_records;
    GraphIndices m_indices;
    memory::Vector<std::string> m_names;
    bool m_unresolvedClasses = false;
    memory::Vector<const CClassInfo*> inferred_bases_;
    struct Snapshot {
        CObject* object;
        ::lo6rs::detail::CPropertySnapshot field;
    };
    memory::Vector<Snapshot> initial_;
    // Destroy callbacks and borrowed bindings before their owners.
    Context context_;

    std::size_t size() const noexcept {
        return m_records.size();
    }
    void index_records() {
        result_.m_nodes.resize(size());
        result_.m_encoding = context_.object_identity;
        if (context_.object_identity == ObjectIdentityEncoding::FORMAT_DEFINED)
            result_.m_identityFormat = m_format.id;
        result_.m_identities.resize(size());
        m_names.resize(size());
        for (std::size_t i = 0; i < size(); ++i) {
            m_names[i] = std::move(m_records[i].reference.name);
            auto& id = result_.m_identities[i];
            id = std::move(m_records[i].reference.identity);
            if (m_plan.inline_definitions() ||
                context_.object_identity == ObjectIdentityEncoding::ADDRESS32)
                (void)address_identity(id);
            else if (context_.object_identity == ObjectIdentityEncoding::SEQUENTIAL &&
                     id != graph_id(i))
                throw Error("noncanonical sequential graph identity");
        }
        for (std::size_t i = 0; i < size(); ++i)
            if (result_.m_identities[i].empty() ||
                !m_indices.emplace(result_.m_identities[i], i).second)
                throw Error("duplicate or zero graph identity");
    }
    void install_inline_services() {
        if (!m_plan.inline_definitions())
            return;
        context_.read_graph_reference = [this](std::istream& stream, const Context& child) {
            auto ref = m_format.inline_graph->read_reference(stream, child);
            if (!ref.identity.empty() && m_names[graph_index(ref.identity, m_indices)] != ref.name)
                throw Error("conflicting class labels for graph identity");
            return ref.identity;
        };
        context_.read_object_value = [this](std::istream& stream, CObject& value,
                                            const Context& child) {
            if (!m_format.tree_class_read || graph_class(m_format.tree_class_read(stream, child),
                                                        m_format, child) != &value.class_info())
                throw Error("incompatible embedded graph class");
            read_object(stream, value, m_format, child);
        };
    }
    memory::Vector<const CClassInfo*> authorize_classes() {
        if (context_.load_graph_class) {
            memory::UnorderedSet<std::string> requested;
            for (auto& name : m_names)
                if (!graph_class(name, m_format, context_) && requested.insert(name).second)
                    context_.load_graph_class(name, m_format);
        }
        // Resolve again after registration (including aliases introduced by a loader).
        // Validate every known class before invoking any native factory.
        // Unknown placeholders are authorized after inference.
        memory::Vector<const CClassInfo*> classes(size());
        for (std::size_t i = 0; i < size(); ++i) {
            auto cls = graph_class(m_names[i], m_format, context_);
            classes[i] = cls;
            if (cls) {
                if (!cls->constructible() ||
                    (context_.allow_graph_class && !context_.allow_graph_class(*cls)))
                    throw Error("nonconstructible or rejected graph class: " + m_names[i]);
            } else {
                if (context_.unknown_classes != UnknownClassPolicy::PRESERVE ||
                    !m_format.read_generic || m_format.graph_construct_read ||
                    m_format.graph_body_read)
                    throw Error("unknown graph class: " + m_names[i]);
                m_unresolvedClasses = true;
            }
        }
        return classes;
    }
    void install(std::size_t i, std::shared_ptr<CObject> object) {
        result_.m_nodes[i] = std::move(object);
        auto& node = result_.at(i);
        for (auto p : node.class_info().properties())
            initial_.push_back({&node, ::lo6rs::detail::CPropertySnapshot::capture(*p, node)});
        context_.bind(result_.m_identities[i], node);
    }
    void construct_known(const memory::Vector<const CClassInfo*>& classes) {
        for (std::size_t i = 0; i < size(); ++i) {
            if (!classes[i])
                continue;
            if (!m_format.graph_construct_read) {
                install(i, memory::share(classes[i]->create()));
                continue;
            }
            // Factories run after class/identity authorization, before references
            // are decoded. Retain only the unread suffix for the reflected body.
            std::istringstream parameters(m_records[i].body);
            auto object = construct_document_object(parameters, *classes[i],
                                                    m_format.graph_construct_read, context_);
            const auto position = parameters.tellg();
            if (position < 0 || static_cast<std::size_t>(position) > m_records[i].body.size())
                throw Error("invalid graph construction parameter boundary");
            m_records[i].body.erase(0, static_cast<std::size_t>(position));
            install(i, memory::share(std::move(object)));
        }
    }
    CObject* placeholder(std::size_t i, const CClassInfo& expected) {
        if (result_.m_nodes[i]) {
            if (!result_.m_nodes[i]->class_info().is_a(expected))
                throw Error("incompatible unknown object reference");
            return result_.m_nodes[i].get();
        }
        auto base =
            !inferred_bases_.empty()
                ? inferred_bases_[i]
                : (context_.unknown_base_for ? context_.unknown_base_for(m_names[i]) : nullptr);
        if (!base)
            base = &expected;
        if (!base->is_a(expected))
            throw Error("incompatible unknown base hint");
        if (!allow_unknown_class(m_names[i], *base, context_))
            throw Error("rejected unknown graph class: " + m_names[i]);
        install(i, construct_unknown_object(m_names[i], *base, m_format));
        return result_.m_nodes[i].get();
    }
    void install_relationship_services() {
        if (m_unresolvedClasses)
            context_.resolve_object = [this](std::string_view id, const CClassInfo& expected) {
                return placeholder(graph_index(id, m_indices), expected);
            };
        // Resolve through the owning population, not through the destination
        // pointer kind. The codec supplies the physical identity decoder.
        context_.read_object_edge = [this](std::istream& stream, CObjectReadEdge edge,
                                           const Context& child) -> std::shared_ptr<CObject> {
            auto id = child.read_graph_reference ? child.read_graph_reference(stream, child)
                                                 : edge.read_identity(stream, child);
            if (id.empty())
                return {};
            auto i = graph_index(id, m_indices);
            if (!result_.m_nodes[i]) {
                if (!m_unresolvedClasses)
                    throw Error("unconstructed graph reference");
                placeholder(i, edge.declared_class());
            }
            return result_.m_nodes[i];
        };
    }
    void finish_streamed_body(std::istream& in) const {
        if (m_plan.component_envelope())
            context_.stream_graph_envelope->finish_body(in, m_format, context_);
        else
            m_format.sequence_item_read(in);
    }
    void read_streamed_bodies(std::istream& in) {
        for (std::size_t i = 0; i < size(); ++i) {
            read_object(in, result_.at(i), m_format, context_);
            finish_streamed_body(in);
        }
    }
    memory::Vector<std::string> capture_bodies(std::istream& in) {
        memory::Vector<std::string> bodies;
        auto body_context = context_;
        body_context.max_string = context_.max_graph_bytes;
        for (std::size_t i = 0; i < size(); ++i) {
            if (m_plan.staged_bodies())
                bodies.push_back(std::move(m_records[i].body));
            else {
                bodies.push_back(m_format.read_generic(in, body_context).render());
                finish_streamed_body(in);
            }
        }
        return bodies;
    }
    void infer_bases(const memory::Vector<std::string>& bodies) {
        if (!m_unresolvedClasses || !m_format.generic_reference_scan)
            return;
        if (!m_format.next_field)
            throw Error("generic reference scan requires named field support");
        memory::Vector<bool> known(size());
        for (std::size_t i = 0; i < size(); ++i)
            known[i] = bool(result_.m_nodes[i]);
        inferred_bases_ =
            infer_unknown_bases(m_names, bodies, result_, known, m_format, context_, m_indices);
    }
    void parse_body(std::size_t i, const std::string& bytes) {
        std::istringstream body(bytes);
        if (m_format.graph_body_read)
            reflected_body(
                [&](const auto& next) {
                    m_format.graph_body_read(body, result_.at(i), context_, next);
                },
                [&] { read_object(body, result_.at(i), m_format, context_); });
        else
            read_object(body, result_.at(i), m_format, context_);
        if (body.bad() || body.fail())
            throw Error("graph object body read failed");
        if (m_format.complete_generic_value) {
            if (!m_format.complete_generic_value(body))
                throw Error("trailing graph object data");
        } else {
            if (m_format.human_readable)
                body >> std::ws;
            if (body.peek() != EOF)
                throw Error("trailing graph object data");
        }
    }
    void read_staged_bodies(std::istream& in) {
        auto bodies = capture_bodies(in);
        infer_bases(bodies);
        if (!result_.m_nodes[0])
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
            if (result_.m_nodes[i] && !result_.m_nodes[i]->genericData())
                parse(i);
        for (;;) {
            bool progress = false;
            for (std::size_t i = 0; i < size(); ++i)
                if (!done[i] && result_.m_nodes[i]) {
                    parse(i);
                    progress = true;
                }
            if (!progress)
                break;
        }
        for (std::size_t i = 0; i < size(); ++i)
            if (!done[i]) {
                if (!result_.m_nodes[i])
                    placeholder(i, CObject::static_class_info());
                parse(i);
            }
    }
    void finish_document(std::istream& in, std::istream& source) {
        if (!m_plan.staged_bodies()) {
            if (m_plan.component_envelope())
                context_.stream_graph_envelope->finish(in, m_format, context_);
            else
                finish_graph_table(in, m_format);
        }
        if (in.bad() || in.fail())
            throw Error("graph read failed or byte budget exceeded");
        // A framed configured document owns exactly this object section.
        // Check inside the graph transaction so rejection rolls back owning cycles.
        if (m_format.type == typeid(Binary) && context_.binary_document &&
            context_.binary_document->requires_document_end() && source.rdbuf()->sgetc() != EOF)
            throw Error("trailing configured binary object data");
        result_.finalize_unknown_definitions(m_format, context_);
    }
    void rollback() {
        // Continue restoring independent properties even if a native setter
        // fails. In particular, later snapshots may break owning graph cycles.
        bool failed = false;
        for (auto& node : result_.m_nodes)
            if (node)
                node->replaceDynamicData(nullptr);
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

    CGraphReadSession(const Format& format, const Context& options, CGraphOperationPlan plan)
        : m_format(format), m_plan(plan), context_(document_read_context(options)) {
        context_.object_identity = m_plan.identity;
    }
    CGraphReadSession(const CGraphReadSession&) = delete;
    CGraphReadSession& operator=(const CGraphReadSession&) = delete;

    CObjectGraph read(std::istream& source) {
        if (!source)
            throw Error("graph input stream is invalid");
        CLimitedInput bounded(source.rdbuf(), context_.max_graph_bytes);
        std::istream in(&bounded);
        m_records = read_graph_records(in, m_format, context_, m_plan);
        index_records();
        install_inline_services();
        // No serialized body has mutated a native object at this stage.
        const auto classes = authorize_classes();
        construct_known(classes);
        install_relationship_services();
        try {
            if (!m_unresolvedClasses && !m_plan.staged_bodies())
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
    static CObjectGraph reconstruct(std::istream& source, const Format& format,
                                   const Context& options, CGraphOperationPlan plan) {
        CGraphReadSession session(format, options, plan);
        return session.read(source);
    }
};
} // namespace lo6rs::serialization::detail
