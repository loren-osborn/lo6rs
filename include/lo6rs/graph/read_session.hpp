/** @file
 * @brief Owns a single graph reconstruction: directory, population, bindings and rollback.
 */
#pragma once
#include <lo6rs/graph/recovery.hpp>
#include <lo6rs/graph/records.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <lo6rs/detail/object_construction.hpp>
#include <lo6rs/detail/property_snapshot.hpp>
#include <lo6rs/detail/transaction_rollback.hpp>

namespace lo6rs::serialization::detail {
inline CResult<memory::Vector<const CClassInfo*>>
authorize_graph_classes_impl(const memory::Vector<std::string>& names, const CFormat& f,
                             const CContext& c, CCallStackDebugContext& ctx) {
    using Result = CResult<memory::Vector<const CClassInfo*>>;
    CCallStackDebugContext::CFrame frame(ctx, {"authorize graph classes"});
    if (c.policy().m_loadGraphClass) {
        memory::UnorderedSet<std::string> requested;
        for (auto& name : names) {
            auto cls = graph_class_impl(name, f, c, ctx);
            if (cls.encounteredError())
                return Result::propagateFailure(cls);
            if (!cls.value() && requested.insert(name).second)
                c.policy().m_loadGraphClass(name, f);
        }
    }
    // Resolve again after registration (including aliases introduced by a loader).
    // Validate every known class before invoking any native factory.
    // Unknown placeholders are authorized after inference.
    memory::Vector<const CClassInfo*> classes(names.size());
    for (std::size_t i = 0; i < names.size(); ++i) {
        CCallStackDebugContext::CFrame class_frame(ctx,
                                                   {"authorize graph class", {}, {}, names[i]});
        const auto resolved = graph_class_impl(names[i], f, c, ctx);
        if (resolved.encounteredError())
            return Result::propagateFailure(resolved);
        auto cls_ptr = resolved.value();
        classes[i] = cls_ptr;
        if (cls_ptr) {
            if (!cls_ptr->constructible() ||
                (c.policy().m_allowGraphClass && !c.policy().m_allowGraphClass(*cls_ptr)))
                LO6RS_FAIL(ctx, CError(ErrorCode::REJECTED_GRAPH_CLASS,
                                       "nonconstructible or rejected graph class: " + names[i]));
        } else {
            if (c.unknownClasses() != UnknownClassPolicy::PRESERVE || !f.m_pReadGeneric ||
                f.m_pGraphConstructRead || f.m_pGraphBodyRead)
                LO6RS_FAIL(ctx, CError(ErrorCode::UNKNOWN_GRAPH_CLASS,
                                       "unknown graph class: " + names[i]));
        }
    }
    return classes;
}
/// One synchronous reconstruction. Nested Context copies borrow this session;
/// no callback or unpublished population may escape the operation.
class CGraphReadSession {
    const CFormat& m_format;
    const CGraphOperationPlan m_plan;
    CObjectGraph m_result;
    memory::Vector<CInlineGraphRecord> m_records;
    GraphIndices m_indices;
    memory::Vector<std::string> m_names;
    bool m_bUnresolvedClasses = false;
    memory::Vector<const CClassInfo*> m_inferredBases;
    struct CSnapshot {
        CObject* m_pObject;
        ::lo6rs::detail::CPropertySnapshot m_field;
    };
    memory::Vector<CSnapshot> m_initial;
    // Destroy callbacks and borrowed bindings before their owners.
    CContext m_context;

    std::size_t size() const noexcept {
        return m_records.size();
    }
    CResult<std::monostate> indexRecords(CCallStackDebugContext& ctx) {
        CCallStackDebugContext::CFrame frame(ctx, {"index graph records"});
        m_result.m_nodes.resize(size());
        m_result.m_encoding = m_context.identityEncoding();
        if (m_context.identityEncoding() == ObjectIdentityEncoding::FORMAT_DEFINED)
            m_result.m_identityFormat = m_format.m_id;
        m_result.m_identities.resize(size());
        m_names.resize(size());
        for (std::size_t i = 0; i < size(); ++i) {
            m_names[i] = std::move(m_records[i].m_reference.m_name);
            auto& id = m_result.m_identities[i];
            id = std::move(m_records[i].m_reference.m_identity);
            if (m_plan.inlineDefinitions() ||
                m_context.identityEncoding() == ObjectIdentityEncoding::ADDRESS32) {
                auto parsed = parse_address_identity_impl(id, ctx);
                if (parsed.encounteredError())
                    return CResult<std::monostate>::propagateFailure(parsed);
            } else if (m_context.identityEncoding() == ObjectIdentityEncoding::SEQUENTIAL &&
                       id != graph_id(i))
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_IDENTITY,
                                       "noncanonical sequential graph identity"));
        }
        for (std::size_t i = 0; i < size(); ++i)
            if (m_result.m_identities[i].empty() ||
                !m_indices.emplace(m_result.m_identities[i], i).second)
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_IDENTITY,
                                       "duplicate or zero graph identity"));
        return std::monostate{};
    }
    void authorizeEmbedded(const CObject& value, const CContext& child) const {
        const auto& cls = value.GetClassInfo();
        if (!child.classVisible(cls) || cls.recoveryOnly() ||
            graph_class(m_format.m_bHumanReadable ? cls.name().m_human : cls.name().m_programmatic,
                        m_format, child) != &cls ||
            (child.policy().m_allowGraphClass && !child.policy().m_allowGraphClass(cls)))
            throw CLegacyException("unregistered or rejected embedded graph class");
    }
    void installInlineServices() {
        if (detail::context_execution(m_context).m_pTextClassBodies ||
            detail::context_execution(m_context).m_pBinaryInlineBodies)
            detail::context_execution(m_context).m_observeStructuralEmbedded =
                [this](const CObject& value, const CContext& child) {
                    authorizeEmbedded(value, child);
                };
        if (!m_plan.inlineDefinitions())
            return;
        detail::context_execution(m_context).m_readGraphReference = [this](std::istream& stream,
                                                                           const CContext& child) {
            auto ref = m_format.m_pInlineGraph->m_pReadReference(stream, child);
            if (!ref.m_identity.empty() &&
                m_names[graph_index(ref.m_identity, m_indices)] != ref.m_name)
                throw CLegacyException("conflicting class labels for graph identity");
            return ref.m_identity;
        };
        detail::context_execution(m_context).m_readObjectValue =
            [this](std::istream& stream, CObject& value, const CContext& child) {
                if (detail::context_execution(child).m_pTextClassBodies) {
                    read_known_text_class_name(stream, value.GetClassInfo().name().m_programmatic,
                                               value.GetClassInfo().name().m_human, child);
                    authorizeEmbedded(value, child);
                } else if (!m_format.m_pTreeClassRead ||
                           graph_class(m_format.m_pTreeClassRead(stream, child), m_format, child) !=
                               &value.GetClassInfo())
                    throw CLegacyException("incompatible embedded graph class");
                read_object(stream, value, m_format, child);
            };
    }
    // Capture and bind a candidate before publishing it into the session's
    // population. Legacy custom descriptors still use their snapshot contract.
    CResult<std::monostate> installImpl(std::size_t i, std::shared_ptr<CObject> object_ptr,
                                        CCallStackDebugContext& ctx) {
        using Status = CResult<std::monostate>;
        auto& node = *object_ptr;
        CCallStackDebugContext::CFrame frame(
            ctx, {"capture initial graph state",
                  {},
                  m_result.m_identities[i],
                  std::string(node.GetClassInfo().name().m_programmatic)});
        memory::Vector<CSnapshot> snapshots;
        for (auto property_ptr : node.GetClassInfo().properties()) {
            if (property_ptr->supportsResultOperations()) {
                auto captured =
                    ::lo6rs::detail::CPropertySnapshot::captureImpl(*property_ptr, node, ctx);
                if (captured.encounteredError())
                    return Status::propagateFailure(captured);
                snapshots.push_back(
                    {&node, ::lo6rs::detail::take_fresh_success(std::move(captured))});
            } else
                snapshots.push_back(
                    {&node, ::lo6rs::detail::CPropertySnapshot::capture(*property_ptr, node)});
        }
        // Reserve before binding so moving the staged snapshots does not allocate.
        if (snapshots.size() > m_initial.max_size() - m_initial.size())
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "graph snapshot count overflow"));
        const auto required = m_initial.size() + snapshots.size();
        if (required > m_initial.capacity()) {
            const auto capacity = m_initial.capacity();
            const auto growth =
                std::min(m_initial.max_size() - capacity, std::max(capacity, std::size_t{1}));
            m_initial.reserve(std::max(required, capacity + growth));
        }
        const auto bound = m_context.bindings().bindImpl(m_result.m_identities[i], node, ctx);
        if (bound.encounteredError())
            return bound;
        m_result.m_nodes[i] = std::move(object_ptr);
        for (auto& snapshot : snapshots)
            m_initial.push_back(std::move(snapshot));
        return std::monostate{};
    }
    CResult<std::monostate> constructKnownImpl(const memory::Vector<const CClassInfo*>& classes,
                                               CCallStackDebugContext& ctx) {
        using Status = CResult<std::monostate>;
        for (std::size_t i = 0; i < size(); ++i) {
            if (!classes[i])
                continue;
            CCallStackDebugContext::CFrame frame(
                ctx, {"construct graph node", {}, m_result.m_identities[i], m_names[i]});
            // Factories run after all class/identity authorization, before references
            // are decoded. Retain only the unread suffix for the reflected body.
            auto created = [&]() -> CResult<std::unique_ptr<CObject>> {
                if (!m_format.m_pGraphConstructRead)
                    return classes[i]->createImpl(ctx);
                std::istringstream parameters(m_records[i].m_body);
                auto object = construct_document_object_impl(
                    parameters, *classes[i], m_format.m_pGraphConstructRead, m_context, ctx);
                if (object.encounteredError())
                    return object;
                const auto position = parameters.tellg();
                if (position < 0 || static_cast<std::size_t>(position) > m_records[i].m_body.size())
                    LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                                           "invalid graph construction parameter boundary"));
                m_records[i].m_body.erase(0, static_cast<std::size_t>(position));
                return object;
            }();
            if (created.encounteredError())
                return Status::propagateFailure(created);
            const auto installed = installImpl(
                i, memory::share(::lo6rs::detail::take_fresh_success(std::move(created))), ctx);
            if (installed.encounteredError())
                return installed;
        }
        return std::monostate{};
    }
    CResult<CObject*> placeholderImpl(std::size_t i, const CClassInfo& expected,
                                      CCallStackDebugContext& ctx) {
        using Result = CResult<CObject*>;
        CCallStackDebugContext::CFrame frame(
            ctx, {"recover graph node", {}, m_result.m_identities[i], m_names[i]});
        if (m_result.m_nodes[i]) {
            if (!m_result.m_nodes[i]->GetClassInfo().isA(expected))
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_IDENTITY,
                                       "incompatible unknown object reference"));
            return m_result.m_nodes[i].get();
        }
        auto base_ptr = !m_inferredBases.empty()
                            ? m_inferredBases[i]
                            : (m_context.policy().m_unknownBaseFor
                                   ? m_context.policy().m_unknownBaseFor(m_names[i])
                                   : nullptr);
        if (!base_ptr)
            base_ptr = &expected;
        if (!base_ptr->isA(expected))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_UNKNOWN_CLASS_DEFINITION,
                                   "incompatible unknown base hint"));
        if (!allow_unknown_class(m_names[i], *base_ptr, m_context))
            LO6RS_FAIL(ctx, CError(ErrorCode::REJECTED_GRAPH_CLASS,
                                   "rejected unknown graph class: " + m_names[i]));
        auto created =
            construct_unknown_object_impl(m_names[i], *base_ptr, m_format, m_context, ctx);
        if (created.encounteredError())
            return Result::propagateFailure(created);
        const auto installed =
            installImpl(i, ::lo6rs::detail::take_fresh_success(std::move(created)), ctx);
        if (installed.encounteredError())
            return Result::propagateFailure(installed);
        return m_result.m_nodes[i].get();
    }
    // These legacy traversal callbacks borrow the active operation context
    // synchronously. They still adapt results until the edge contract migrates.
    void installRelationshipServices(CCallStackDebugContext& ctx) {
        if (m_bUnresolvedClasses)
            m_context.bindings().m_resolveObject = [this, &ctx](std::string_view id,
                                                                const CClassInfo& expected) {
                const auto i = legacy_result_value(graph_index_impl(id, m_indices, ctx));
                return ::lo6rs::detail::legacy_property_result(placeholderImpl(i, expected, ctx));
            };
        // Resolve through the owning population, not through the destination
        // pointer kind. The codec supplies the physical identity decoder.
        detail::context_execution(m_context).m_readObjectEdge =
            [this, &ctx](std::istream& stream, CObjectReadEdge edge,
                         const CContext& child) -> std::shared_ptr<CObject> {
            auto id = detail::context_execution(child).m_readGraphReference
                          ? detail::context_execution(child).m_readGraphReference(stream, child)
                          : edge.m_pReadIdentity(stream, child);
            if (id.empty())
                return {};
            auto i = legacy_result_value(graph_index_impl(id, m_indices, ctx));
            if (!m_result.m_nodes[i]) {
                if (!m_bUnresolvedClasses)
                    throw CLegacyException("unconstructed graph reference");
                (void)::lo6rs::detail::legacy_property_result(
                    placeholderImpl(i, edge.m_pDeclaredClass(), ctx));
            }
            return m_result.m_nodes[i];
        };
    }
    CResult<std::monostate> finishStreamedBodyImpl(std::istream& in,
                                                   CCallStackDebugContext& ctx) const {
        if (m_plan.componentEnvelope()) {
            const auto& envelope = *detail::context_execution(m_context).m_pStreamGraphEnvelope;
            if (envelope.supportsResultRead(m_format, m_context))
                return envelope.finishBodyImpl(in, m_format, m_context, ctx);
            envelope.finishBody(in, m_format, m_context);
        } else if (supports_result_graph_table(m_format, m_context))
            return finish_graph_table_body_impl(in, m_format, m_context, ctx);
        else
            finish_graph_table_body(in, m_format, m_context);
        return std::monostate{};
    }
    CResult<std::monostate> readStreamedBodiesImpl(std::istream& in, CCallStackDebugContext& ctx) {
        for (std::size_t i = 0; i < size(); ++i) {
            CCallStackDebugContext::CFrame frame(
                ctx, {"read graph body", {}, m_result.m_identities[i], m_names[i]});
            const auto body =
                read_object_checked_impl(in, m_result.at(i), m_format, m_context, ctx);
            if (body.encounteredError())
                return body;
            const auto finish = finishStreamedBodyImpl(in, ctx);
            if (finish.encounteredError())
                return finish;
        }
        return std::monostate{};
    }
    CResult<memory::Vector<std::string>> captureBodiesImpl(std::istream& in,
                                                           CCallStackDebugContext& ctx) {
        using Result = CResult<memory::Vector<std::string>>;
        memory::Vector<std::string> bodies;
        auto body_context = m_context;
        body_context.limits().m_maxString = m_context.limits().m_maxGraphBytes;
        for (std::size_t i = 0; i < size(); ++i) {
            CCallStackDebugContext::CFrame frame(
                ctx, {"capture graph body", {}, m_result.m_identities[i], m_names[i]});
            if (m_plan.stagedBodies())
                bodies.push_back(std::move(m_records[i].m_body));
            else {
                bodies.push_back(m_format.m_pReadGeneric(in, body_context).render());
                const auto finish = finishStreamedBodyImpl(in, ctx);
                if (finish.encounteredError())
                    return Result::propagateFailure(finish);
            }
        }
        return bodies;
    }
    void inferBases(const memory::Vector<std::string>& bodies) {
        if (!m_bUnresolvedClasses || !m_format.m_bGenericReferenceScan)
            return;
        if (!m_format.m_pNextField)
            throw CLegacyException("generic reference scan requires named field support");
        memory::Vector<bool> known(size());
        for (std::size_t i = 0; i < size(); ++i)
            known[i] = bool(m_result.m_nodes[i]);
        m_inferredBases =
            infer_unknown_bases(m_names, bodies, m_result, known, m_format, m_context, m_indices);
    }
    CResult<std::monostate> parseBodyImpl(std::size_t i, const std::string& bytes,
                                          CCallStackDebugContext& ctx) {
        CCallStackDebugContext::CFrame frame(
            ctx, {"read graph body", {}, m_result.m_identities[i], m_names[i]});
        std::istringstream body(bytes);
        auto read = [&] {
            return read_object_checked_impl(body, m_result.at(i), m_format, m_context, ctx);
        };
        if (m_format.m_pGraphBodyRead)
            reflected_body(
                [&](const auto& next) {
                    m_format.m_pGraphBodyRead(body, m_result.at(i), m_context, next);
                },
                [&] { (void)::lo6rs::detail::legacy_property_result(read()); });
        else {
            const auto status = read();
            if (status.encounteredError())
                return status;
        }
        if (body.bad() || body.fail())
            LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE, "graph object body read failed"));
        if (m_format.m_pCompleteGenericValue) {
            if (!m_format.m_pCompleteGenericValue(body))
                LO6RS_FAIL(ctx,
                           CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "trailing graph object data"));
        } else {
            if (m_format.m_bHumanReadable)
                body >> std::ws;
            if (body.peek() != EOF)
                LO6RS_FAIL(ctx,
                           CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "trailing graph object data"));
        }
        return std::monostate{};
    }
    CResult<std::monostate> readStagedBodiesImpl(std::istream& in, CCallStackDebugContext& ctx) {
        using Status = CResult<std::monostate>;
        auto captured = captureBodiesImpl(in, ctx);
        if (captured.encounteredError())
            return Status::propagateFailure(captured);
        auto bodies = ::lo6rs::detail::take_fresh_success(std::move(captured));
        inferBases(bodies);
        if (!m_result.m_nodes[0]) {
            const auto root = placeholderImpl(0,
                                              m_context.policy().m_unknownRootBase.get()
                                                  ? *m_context.policy().m_unknownRootBase.get()
                                                  : CObject::GetStaticClassInfo(),
                                              ctx);
            if (root.encounteredError())
                return Status::propagateFailure(root);
        }
        memory::Vector<bool> done(size());
        auto parse = [&](std::size_t i) -> Status {
            const auto body = parseBodyImpl(i, bodies[i], ctx);
            if (body.encounteredError())
                return body;
            done[i] = true;
            return std::monostate{};
        };
        // Known nodes can discover placeholders. Revisit newly constructed
        // nodes before falling back to an unconstrained native base.
        for (std::size_t i = 0; i < size(); ++i)
            if (m_result.m_nodes[i] && !m_result.m_nodes[i]->genericData()) {
                const auto status = parse(i);
                if (status.encounteredError())
                    return status;
            }
        for (;;) {
            bool progress_bool = false;
            for (std::size_t i = 0; i < size(); ++i)
                if (!done[i] && m_result.m_nodes[i]) {
                    const auto status = parse(i);
                    if (status.encounteredError())
                        return status;
                    progress_bool = true;
                }
            if (!progress_bool)
                break;
        }
        for (std::size_t i = 0; i < size(); ++i)
            if (!done[i]) {
                if (!m_result.m_nodes[i]) {
                    const auto node = placeholderImpl(i, CObject::GetStaticClassInfo(), ctx);
                    if (node.encounteredError())
                        return Status::propagateFailure(node);
                }
                const auto status = parse(i);
                if (status.encounteredError())
                    return status;
            }
        return std::monostate{};
    }
    CResult<std::monostate> finishDocumentImpl(std::istream& in, std::istream& source,
                                               CCallStackDebugContext& ctx) {
        CCallStackDebugContext::CFrame frame(ctx, {"finish graph document"});
        if (!m_plan.stagedBodies()) {
            if (m_plan.componentEnvelope()) {
                const auto& envelope = *detail::context_execution(m_context).m_pStreamGraphEnvelope;
                if (envelope.supportsResultRead(m_format, m_context)) {
                    const auto status = envelope.finishImpl(in, m_format, m_context, ctx);
                    if (status.encounteredError())
                        return status;
                } else
                    envelope.finish(in, m_format, m_context);
            } else if (supports_result_graph_table(m_format, m_context)) {
                const auto status = finish_graph_table_impl(in, m_format, m_context, ctx);
                if (status.encounteredError())
                    return status;
            } else
                finish_graph_table(in, m_format, m_context);
        }
        if (in.bad() || in.fail())
            LO6RS_FAIL(
                ctx, CError(ErrorCode::INPUT_FAILURE, "graph read failed or byte budget exceeded"));
        // A framed configured document owns exactly this object section.
        // Check inside the graph transaction so rejection rolls back owning cycles.
        if (m_format.m_type == ilcpl::type_id<CBinary>() &&
            detail::context_execution(m_context).m_pBinaryDocument &&
            detail::context_execution(m_context).m_pBinaryDocument->requiresDocumentEnd() &&
            source.rdbuf()->sgetc() != EOF)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE,
                                   "trailing configured binary object data"));
        m_result.finalizeUnknownDefinitions(m_format, m_context);
        return std::monostate{};
    }
    // Restore every independent snapshot even after a failure, including
    // the owning edges that may otherwise retain an unpublished cycle.
    CResult<std::monostate> rollbackImpl(CCallStackDebugContext& ctx) {
        using Status = CResult<std::monostate>;
        LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(ctx);
        CCallStackDebugContext::CFrame frame(ctx, {"rollback graph population"});
        std::optional<Status> first_failure;
        for (auto& node : m_result.m_nodes)
            if (node)
                node->replaceDynamicData(nullptr);
        for (auto i = m_initial.rbegin(); i != m_initial.rend(); ++i) {
            const auto restored = i->m_field.restoreForRollbackImpl(*i->m_pObject, ctx);
            if (restored.encounteredError() && !first_failure)
                first_failure.emplace(restored);
        }
        if (first_failure)
            return *first_failure;
        return std::monostate{};
    }

    CGraphReadSession(const CFormat& format, const CContext& options, CGraphOperationPlan plan)
        : m_format(format), m_plan(plan), m_context(document_read_context(options)) {
        m_context.identityEncoding() = m_plan.m_identity;
    }
    CGraphReadSession(const CGraphReadSession&) = delete;
    CGraphReadSession& operator=(const CGraphReadSession&) = delete;

    CResult<std::monostate> preparePopulationImpl(std::istream& in, std::istream& source,
                                                  const CLimitedInput& bounded,
                                                  CCallStackDebugContext& ctx) {
        using Status = CResult<std::monostate>;
        CCallStackDebugContext::CFrame frame(ctx, {"prepare graph population"});
        auto records = read_graph_records_impl(in, m_format, m_context, m_plan, ctx);
        if (records.encounteredError())
            return Status::propagateFailure(records);
        m_records = ::lo6rs::detail::take_fresh_success(std::move(records));
        if (detail::context_execution(m_context).m_pTextClassBodies) {
            const auto boundary =
                require_text_extension_boundary_impl(source, bounded.remaining(), ctx);
            if (boundary.encounteredError())
                return boundary;
        }
        const auto indexed = indexRecords(ctx);
        if (indexed.encounteredError())
            return indexed;
        installInlineServices();
        // No serialized body has mutated a native object at this stage.
        const auto classes = authorize_graph_classes_impl(m_names, m_format, m_context, ctx);
        if (classes.encounteredError())
            return Status::propagateFailure(classes);
        m_bUnresolvedClasses = std::find(classes.value().begin(), classes.value().end(), nullptr) !=
                               classes.value().end();
        return constructKnownImpl(classes.value(), ctx);
    }
    template <class CompoundFailure>
    CResult<CObjectGraph> readImpl(std::istream& source, CCallStackDebugContext& ctx,
                                   CompoundFailure compound_failure,
                                   bool* preparation_failure_ptr = nullptr) {
        using Result = CResult<CObjectGraph>;
        using Status = CResult<std::monostate>;
        if (!source)
            LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE, "graph input stream is invalid"));
        CLimitedInput bounded(source.rdbuf(), m_context.limits().m_maxGraphBytes);
        std::istream in(&bounded);
        const auto prepared = preparePopulationImpl(in, source, bounded, ctx);
        if (prepared.encounteredError()) {
            if (preparation_failure_ptr)
                *preparation_failure_ptr = true;
            return Result::propagateFailure(prepared);
        }
        installRelationshipServices(ctx);
        const auto populated = ::lo6rs::detail::publish_with_rollback_impl(
            [&]() -> Status {
                const auto body = !m_bUnresolvedClasses && !m_plan.stagedBodies()
                                      ? readStreamedBodiesImpl(in, ctx)
                                      : readStagedBodiesImpl(in, ctx);
                if (body.encounteredError())
                    return body;
                return finishDocumentImpl(in, source, ctx);
            },
            [&] { return rollbackImpl(ctx); }, ctx, "graph rollback failed", compound_failure);
        if (populated.encounteredError())
            return Result::propagateFailure(populated);
        return std::move(m_result);
    }

public:
    /// Reconstruct under an already validated physical plan. Native population
    /// failures are returned unchanged after rollback; legacy callbacks can
    /// still throw until their own contracts migrate.
    static CResult<CObjectGraph> reconstructImpl(std::istream& source, const CFormat& format,
                                                 const CContext& options, CGraphOperationPlan plan,
                                                 CCallStackDebugContext& ctx) {
        CGraphReadSession session(format, options, plan);
        return session.readImpl(source, ctx, ::lo6rs::detail::CCompoundPublicationFailure{});
    }
#if LO6RS_HAS_EXCEPTIONS
    /// Transitional adapter: preserve historical factory and nested rollback exceptions.
    /// @exceptionsonly
    static CObjectGraph reconstruct(std::istream& source, const CFormat& format,
                                    const CContext& options, CGraphOperationPlan plan) {
        CGraphReadSession session(format, options, plan);
        CCallStackDebugContext ctx;
        bool preparation_failure = false;
        auto result = session.readImpl(
            source, ctx, ::lo6rs::detail::CLegacyNestedPublicationFailure{}, &preparation_failure);
        if (result.encounteredError()) {
            if (result.getError()->code() == ErrorCode::INVALID_PROPERTY_STORAGE)
                throw std::invalid_argument(result.describeError());
            if (preparation_failure &&
                result.getError()->code() == ErrorCode::INVALID_OBJECT_FACTORY_RESULT)
                throw std::logic_error(result.describeError());
            (void)::lo6rs::detail::legacy_property_result(
                CResult<std::monostate>::propagateFailure(result));
        }
        return ::lo6rs::detail::take_fresh_success(std::move(result));
    }
#endif
};
} // namespace lo6rs::serialization::detail
