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
    const CFormat& m_format;
    const CGraphOperationPlan m_plan;
    CObjectGraph m_result;
    memory::Vector<CInlineGraphRecord> m_records;
    GraphIndices m_indices;
    memory::Vector<std::string> m_names;
    bool m_unresolvedClasses = false;
    memory::Vector<const CClassInfo*> m_inferredBases;
    struct CSnapshot {
        CObject* object;
        ::lo6rs::detail::CPropertySnapshot field;
    };
    memory::Vector<CSnapshot> m_initial;
    // Destroy callbacks and borrowed bindings before their owners.
    CContext m_context;

    std::size_t size() const noexcept {
        return m_records.size();
    }
    void index_records() {
        m_result.m_nodes.resize(size());
        m_result.m_encoding = m_context.object_identity;
        if (m_context.object_identity == ObjectIdentityEncoding::FORMAT_DEFINED)
            m_result.m_identityFormat = m_format.id;
        m_result.m_identities.resize(size());
        m_names.resize(size());
        for (std::size_t i = 0; i < size(); ++i) {
            m_names[i] = std::move(m_records[i].reference.name);
            auto& id = m_result.m_identities[i];
            id = std::move(m_records[i].reference.identity);
            if (m_plan.inline_definitions() ||
                m_context.object_identity == ObjectIdentityEncoding::ADDRESS32)
                (void)address_identity(id);
            else if (m_context.object_identity == ObjectIdentityEncoding::SEQUENTIAL &&
                     id != graph_id(i))
                throw CError("noncanonical sequential graph identity");
        }
        for (std::size_t i = 0; i < size(); ++i)
            if (m_result.m_identities[i].empty() ||
                !m_indices.emplace(m_result.m_identities[i], i).second)
                throw CError("duplicate or zero graph identity");
    }
    void install_inline_services() {
        if (!m_plan.inline_definitions())
            return;
        m_context.read_graph_reference = [this](std::istream& stream, const CContext& child) {
            auto ref = m_format.inline_graph->read_reference(stream, child);
            if (!ref.identity.empty() && m_names[graph_index(ref.identity, m_indices)] != ref.name)
                throw CError("conflicting class labels for graph identity");
            return ref.identity;
        };
        m_context.read_object_value = [this](std::istream& stream, CObject& value,
                                            const CContext& child) {
            if (!m_format.tree_class_read || graph_class(m_format.tree_class_read(stream, child),
                                                        m_format, child) != &value.classInfo())
                throw CError("incompatible embedded graph class");
            read_object(stream, value, m_format, child);
        };
    }
    memory::Vector<const CClassInfo*> authorize_classes() {
        if (m_context.load_graph_class) {
            memory::UnorderedSet<std::string> requested;
            for (auto& name : m_names)
                if (!graph_class(name, m_format, m_context) && requested.insert(name).second)
                    m_context.load_graph_class(name, m_format);
        }
        // Resolve again after registration (including aliases introduced by a loader).
        // Validate every known class before invoking any native factory.
        // Unknown placeholders are authorized after inference.
        memory::Vector<const CClassInfo*> classes(size());
        for (std::size_t i = 0; i < size(); ++i) {
            auto pCls = graph_class(m_names[i], m_format, m_context);
            classes[i] = pCls;
            if (pCls) {
                if (!pCls->constructible() ||
                    (m_context.allow_graph_class && !m_context.allow_graph_class(*pCls)))
                    throw CError("nonconstructible or rejected graph class: " + m_names[i]);
            } else {
                if (m_context.unknown_classes != UnknownClassPolicy::PRESERVE ||
                    !m_format.read_generic || m_format.graph_construct_read ||
                    m_format.graph_body_read)
                    throw CError("unknown graph class: " + m_names[i]);
                m_unresolvedClasses = true;
            }
        }
        return classes;
    }
    void install(std::size_t i, std::shared_ptr<CObject> pObject) {
        m_result.m_nodes[i] = std::move(pObject);
        auto& node = m_result.at(i);
        for (auto pP : node.classInfo().properties())
            m_initial.push_back({&node, ::lo6rs::detail::CPropertySnapshot::capture(*pP, node)});
        m_context.bind(m_result.m_identities[i], node);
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
            auto pObject = construct_document_object(parameters, *classes[i],
                                                    m_format.graph_construct_read, m_context);
            const auto position = parameters.tellg();
            if (position < 0 || static_cast<std::size_t>(position) > m_records[i].body.size())
                throw CError("invalid graph construction parameter boundary");
            m_records[i].body.erase(0, static_cast<std::size_t>(position));
            install(i, memory::share(std::move(pObject)));
        }
    }
    CObject* placeholder(std::size_t i, const CClassInfo& expected) {
        if (m_result.m_nodes[i]) {
            if (!m_result.m_nodes[i]->classInfo().isA(expected))
                throw CError("incompatible unknown object reference");
            return m_result.m_nodes[i].get();
        }
        auto base =
            !m_inferredBases.empty()
                ? m_inferredBases[i]
                : (m_context.unknown_base_for ? m_context.unknown_base_for(m_names[i]) : nullptr);
        if (!base)
            base = &expected;
        if (!base->isA(expected))
            throw CError("incompatible unknown base hint");
        if (!allow_unknown_class(m_names[i], *base, m_context))
            throw CError("rejected unknown graph class: " + m_names[i]);
        install(i, construct_unknown_object(m_names[i], *base, m_format));
        return m_result.m_nodes[i].get();
    }
    void install_relationship_services() {
        if (m_unresolvedClasses)
            m_context.resolve_object = [this](std::string_view id, const CClassInfo& expected) {
                return placeholder(graph_index(id, m_indices), expected);
            };
        // Resolve through the owning population, not through the destination
        // pointer kind. The codec supplies the physical identity decoder.
        m_context.read_object_edge = [this](std::istream& stream, CObjectReadEdge edge,
                                           const CContext& child) -> std::shared_ptr<CObject> {
            auto id = child.read_graph_reference ? child.read_graph_reference(stream, child)
                                                 : edge.read_identity(stream, child);
            if (id.empty())
                return {};
            auto i = graph_index(id, m_indices);
            if (!m_result.m_nodes[i]) {
                if (!m_unresolvedClasses)
                    throw CError("unconstructed graph reference");
                placeholder(i, edge.declared_class());
            }
            return m_result.m_nodes[i];
        };
    }
    void finish_streamed_body(std::istream& in) const {
        if (m_plan.component_envelope())
            m_context.stream_graph_envelope->finish_body(in, m_format, m_context);
        else
            m_format.sequence_item_read(in);
    }
    void read_streamed_bodies(std::istream& in) {
        for (std::size_t i = 0; i < size(); ++i) {
            read_object(in, m_result.at(i), m_format, m_context);
            finish_streamed_body(in);
        }
    }
    memory::Vector<std::string> capture_bodies(std::istream& in) {
        memory::Vector<std::string> bodies;
        auto body_context = m_context;
        body_context.max_string = m_context.max_graph_bytes;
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
            throw CError("generic reference scan requires named field support");
        memory::Vector<bool> known(size());
        for (std::size_t i = 0; i < size(); ++i)
            known[i] = bool(m_result.m_nodes[i]);
        m_inferredBases =
            infer_unknown_bases(m_names, bodies, m_result, known, m_format, m_context, m_indices);
    }
    void parse_body(std::size_t i, const std::string& bytes) {
        std::istringstream body(bytes);
        if (m_format.graph_body_read)
            reflected_body(
                [&](const auto& next) {
                    m_format.graph_body_read(body, m_result.at(i), m_context, next);
                },
                [&] { read_object(body, m_result.at(i), m_format, m_context); });
        else
            read_object(body, m_result.at(i), m_format, m_context);
        if (body.bad() || body.fail())
            throw CError("graph object body read failed");
        if (m_format.complete_generic_value) {
            if (!m_format.complete_generic_value(body))
                throw CError("trailing graph object data");
        } else {
            if (m_format.human_readable)
                body >> std::ws;
            if (body.peek() != EOF)
                throw CError("trailing graph object data");
        }
    }
    void read_staged_bodies(std::istream& in) {
        auto bodies = capture_bodies(in);
        infer_bases(bodies);
        if (!m_result.m_nodes[0])
            placeholder(0, m_context.unknown_root_base ? *m_context.unknown_root_base
                                                      : CObject::staticClassInfo());
        memory::Vector<bool> done(size());
        auto parse = [&](std::size_t i) {
            parse_body(i, bodies[i]);
            done[i] = true;
        };
        // Known nodes can discover placeholders. Revisit newly constructed
        // nodes before falling back to an unconstrained native base.
        for (std::size_t i = 0; i < size(); ++i)
            if (m_result.m_nodes[i] && !m_result.m_nodes[i]->genericData())
                parse(i);
        for (;;) {
            bool progress = false;
            for (std::size_t i = 0; i < size(); ++i)
                if (!done[i] && m_result.m_nodes[i]) {
                    parse(i);
                    progress = true;
                }
            if (!progress)
                break;
        }
        for (std::size_t i = 0; i < size(); ++i)
            if (!done[i]) {
                if (!m_result.m_nodes[i])
                    placeholder(i, CObject::staticClassInfo());
                parse(i);
            }
    }
    void finish_document(std::istream& in, std::istream& source) {
        if (!m_plan.staged_bodies()) {
            if (m_plan.component_envelope())
                m_context.stream_graph_envelope->finish(in, m_format, m_context);
            else
                finish_graph_table(in, m_format);
        }
        if (in.bad() || in.fail())
            throw CError("graph read failed or byte budget exceeded");
        // A framed configured document owns exactly this object section.
        // Check inside the graph transaction so rejection rolls back owning cycles.
        if (m_format.type == typeid(CBinary) && m_context.binary_document &&
            m_context.binary_document->requires_document_end() && source.rdbuf()->sgetc() != EOF)
            throw CError("trailing configured binary object data");
        m_result.finalize_unknown_definitions(m_format, m_context);
    }
    void rollback() {
        // Continue restoring independent properties even if a native setter
        // fails. In particular, later snapshots may break owning graph cycles.
        bool failed = false;
        for (auto& node : m_result.m_nodes)
            if (node)
                node->replaceDynamicData(nullptr);
        for (auto i = m_initial.rbegin(); i != m_initial.rend(); ++i) {
            try {
                i->field.restore(*i->object);
            } catch (...) {
                failed = true;
            }
        }
        if (failed)
            std::throw_with_nested(CError("graph rollback failed: native assignment threw"));
    }

    CGraphReadSession(const CFormat& format, const CContext& options, CGraphOperationPlan plan)
        : m_format(format), m_plan(plan), m_context(document_read_context(options)) {
        m_context.object_identity = m_plan.identity;
    }
    CGraphReadSession(const CGraphReadSession&) = delete;
    CGraphReadSession& operator=(const CGraphReadSession&) = delete;

    CObjectGraph read(std::istream& source) {
        if (!source)
            throw CError("graph input stream is invalid");
        CLimitedInput bounded(source.rdbuf(), m_context.max_graph_bytes);
        std::istream in(&bounded);
        m_records = read_graph_records(in, m_format, m_context, m_plan);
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
        return std::move(m_result);
    }

public:
    /// A session is single-use and cannot be retained by the caller.
    static CObjectGraph reconstruct(std::istream& source, const CFormat& format,
                                   const CContext& options, CGraphOperationPlan plan) {
        CGraphReadSession session(format, options, plan);
        return session.read(source);
    }
};
} // namespace lo6rs::serialization::detail
