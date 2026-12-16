/** @file
 * @brief Read/write policies, limits, identity bindings and traversal context.
 */
#pragma once
#include <lo6rs/formats/options.hpp>

namespace lo6rs::serialization {
struct CBinarySchemaMismatch;
struct CBinaryVersionMismatch;
// A small configurable textual token vocabulary. Both enclosure pairs are
// reserved by the lexer; the grammar assigns their semantic roles. Numeric
// tokens already terminate at either closing delimiter or separator.
struct CTextSyntax {
    char m_objectOpen = '{', m_objectClose = '}';
    char m_collectionOpen = '[', m_collectionClose = ']';
    char m_assignment = '=', m_separator = ';';
    std::string m_indentation = "    ";
    bool nativeGrammar() const noexcept {
        return m_objectOpen == '{' && m_objectClose == '}' && m_collectionOpen == '[' &&
               m_collectionClose == ']' && m_assignment == '=' && m_separator == ';';
    }
    [[nodiscard]] CResult<std::monostate> tryValidate() const {
        CCallStackDebugContext context;
        CCallStackDebugContext::CFrame frame(context, {"validate text syntax"});
        const bool native_pairs_bool = m_objectOpen == '{' && m_objectClose == '}' &&
                                       m_collectionOpen == '[' && m_collectionClose == ']';
        const bool exchanged_pairs_bool = m_objectOpen == '[' && m_objectClose == ']' &&
                                          m_collectionOpen == '{' && m_collectionClose == '}';
        if ((!native_pairs_bool && !exchanged_pairs_bool) ||
            (m_assignment != '=' && m_assignment != ':') ||
            (m_separator != ';' && m_separator != ',') || m_indentation.size() > 32 ||
            m_indentation.find_first_not_of(" \t") != std::string::npos)
            LO6RS_FAIL(context, CError("invalid text syntax"));
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void validate() const {
        (void)detail::legacy_result_value(tryValidate());
    }
#endif
};
/// Native relationship presented by an object codec, independent of topology.
enum class ObjectEdgeKind { BORROWED, SHARED, WEAK, EMBEDDED };
struct CObjectWriteEdge {
    const CObject* m_pObject;
    ObjectEdgeKind m_kind;
    // Lazy so graph and direct-object codecs need not resolve a class merely
    // to write a null reference. Tree framing may require the declared class.
    const CClassInfo& (*m_pDeclaredClass)();
};
/// A native pointer codec supplies its relationship and identity decoder. The
/// document representation chooses whether to decode a definition or a reference.
struct CObjectReadEdge {
    ObjectEdgeKind m_kind;
    const CClassInfo& (*m_pDeclaredClass)();
    const CFormat& (*m_pCodecFormat)();
    std::string (*m_pReadIdentity)(std::istream&, const CContext&);
};
class CTextClassBodyDispatch;
class CBinaryInlineBodyDispatch;
class CReflectedRecordLayout;
namespace stream_detail {
class CRecordTreeWriteScope;
}
namespace detail {
/// Operation-local services. Never an application options value.
struct CContextExecution {
    // Internal graph-writing constraint; nested codecs inherit it.
    bool m_bRequireOriginalGraphForOpaque = false;
    // Internal read transaction: defer population finalization to the outer
    // direct object, tree or graph reader, not temporary embedded values.
    bool m_bDeferUnknownPopulation = false;
    // Internal synchronous write traversal. Nullopt means the representation
    // wrote the entire edge; an engaged value is an identity for the native
    // reference codec to encode (empty string denotes null).
    std::function<std::optional<std::string>(std::ostream&, CObjectWriteEdge, const CContext&)>
        m_writeObjectEdge;
    // Synchronous document-local layout observation/validation, including embedded
    // object bodies. Nested physical documents must install their own observer.
    std::function<void(const CObject&, const CContext&)> m_observeObjectLayout;
    // Internal document reconstruction: return the existing shared ownership
    // block, irrespective of whether the destination observes or retains it.
    std::function<std::shared_ptr<CObject>(std::istream&, CObjectReadEdge, const CContext&)>
        m_readObjectEdge;
    std::function<void(std::istream&, CObject&, const CContext&)> m_readObjectValue;
    // Physical inline identity decoding also serves the opaque reference scanner.
    std::function<std::string(std::istream&, const CContext&)> m_readGraphReference;
    std::function<CResult<std::monostate>(std::ostream&, const CInlineGraphReference&,
                                          std::string_view, bool, const CContext&,
                                          CCallStackDebugContext&)>
        m_writeOpaqueGraphReference;
    /// Explicit prepared class-body selection for native Text documents.
    std::shared_ptr<const CTextClassBodyDispatch> m_pTextClassBodies{};
    /// Explicit prepared selection of bounded Binary/Wire embedded bodies.
    std::shared_ptr<const CBinaryInlineBodyDispatch> m_pBinaryInlineBodies{};
    // Internal scope for a selected structural body; its nested exact values
    // participate in the enclosing traversal through this observer.
    bool m_bStructuralTextDocumentBody = false;
    std::function<void(const CObject&, const CContext&)> m_observeStructuralEmbedded;
    CSerializationFieldContext m_field{};
    // Borrowed for the duration of a configured binary document operation.
    CBinaryDocumentSession* m_pBinaryDocument = nullptr;
    const CStreamValueAccess* m_pStreamValues = nullptr; // synchronous borrowed document session
    const CStreamCollectionAccess* m_pStreamCollections = nullptr; // synchronous property grammar
    const CStreamGraphEnvelopeAccess* m_pStreamGraphEnvelope =
        nullptr;                                      // synchronous document grammar
    const CTextSyntax* m_pStreamTextSyntax = nullptr; // synchronous lexical vocabulary
};
CContextExecution& context_execution(CContext&) noexcept;
const CContextExecution& context_execution(const CContext&) noexcept;
} // namespace detail
/// Per-operation codec context. Construct from reusable application options.
/// Nested copies inherit policies and consume one depth level; graph/tree engines
/// install traversal callbacks only for the duration of their operations.
struct CContext {
private:
    // Transaction state is private; only the read scope and context manage it.
    class CAssetReadState {
        friend struct CContext;
        friend class detail::CAssetReadScope;
        friend class detail::CAssetClassBatch;
        std::shared_ptr<CAssetContext::CState> m_pState;
        std::shared_ptr<bool> m_pActive;
        CAssetReadState(const CAssetReadState&) = default;
        CAssetReadState(CAssetReadState&&) noexcept = default;
        CAssetReadState& operator=(const CAssetReadState&) = default;
        CAssetReadState& operator=(CAssetReadState&&) noexcept = default;

    public:
        // Empty state is harmless; live state is copied only by CContext.
        CAssetReadState() = default;
    };

    // Only a prepared structural record may activate supplementary coverage.
    // Copies retained by application callbacks expire at the operation boundary.
    class CRecordSupplementaryState {
        friend struct CContext;
        friend class CReflectedRecordLayout;
        std::shared_ptr<bool> m_pActive;
        CRecordSupplementaryState(const CRecordSupplementaryState&) = default;
        CRecordSupplementaryState(CRecordSupplementaryState&&) noexcept = default;
        CRecordSupplementaryState& operator=(const CRecordSupplementaryState&) = default;
        CRecordSupplementaryState& operator=(CRecordSupplementaryState&&) noexcept = default;

    public:
        CRecordSupplementaryState() = default;
    };

    // A record tree is independent of the ordinary document graph services.
    friend class stream_detail::CRecordTreeWriteScope;
    class CRecordTreeWriteState {
        friend struct CContext;
        friend class stream_detail::CRecordTreeWriteScope;
        memory::UnorderedSet<const CObject*> m_seen;
        bool m_bActive = true;
    };

    CSerializationOptions m_options;
    detail::CContextExecution m_execution;
    CAssetReadState m_assetReadState{};
    CRecordSupplementaryState m_recordSupplementaryState{};
    std::shared_ptr<CRecordTreeWriteState> m_pRecordTreeWrite{};
    friend class CReflectedRecordLayout;
    friend detail::CContextExecution& detail::context_execution(CContext&) noexcept;
    friend const detail::CContextExecution& detail::context_execution(const CContext&) noexcept;

public:
    CContext() = default;
    /// Starting a context from options creates fresh execution state. Intentionally
    /// implicit so both root callers and nested codecs use the same entry points.
    CContext(CSerializationOptions options) : m_options(std::move(options)) {}
    CSerializationLimits& limits() noexcept {
        return m_options.limits();
    }
    const CSerializationLimits& limits() const noexcept {
        return m_options.limits();
    }
    CSerializationPolicy& policy() noexcept {
        return m_options.policy();
    }
    const CSerializationPolicy& policy() const noexcept {
        return m_options.policy();
    }
    CSerializationKnowledge& knowledge() noexcept {
        return m_options.knowledge();
    }
    const CSerializationKnowledge& knowledge() const noexcept {
        return m_options.knowledge();
    }
    CSerializationBindings& bindings() noexcept {
        return m_options.bindings();
    }
    const CSerializationBindings& bindings() const noexcept {
        return m_options.bindings();
    }
    memory::any& formatState() noexcept {
        return m_options.formatState();
    }
    const memory::any& formatState() const noexcept {
        return m_options.formatState();
    }
    ObjectIdentityEncoding& identityEncoding() noexcept {
        return m_options.identityEncoding();
    }
    ObjectIdentityEncoding identityEncoding() const noexcept {
        return m_options.identityEncoding();
    }
    const CSerializationFieldContext& field() const noexcept {
        return m_execution.m_field;
    }

    /// Internal structural tree identity claim. This is not a graph reference.
    [[nodiscard]] CResult<std::monostate> tryClaimRecordObject(const CObject& object,
                                                               bool required = false) const {
        CCallStackDebugContext context;
        CCallStackDebugContext::CFrame frame(context, {"claim structural tree identity"});
        if (!m_pRecordTreeWrite) {
            if (required)
                LO6RS_FAIL(context,
                           CError("owning record body requires a structural tree write scope"));
            return std::monostate{};
        }
        if (!m_pRecordTreeWrite->m_bActive)
            LO6RS_FAIL(context, CError("expired structural tree write scope"));
        if (!m_pRecordTreeWrite->m_seen.insert(&object).second)
            LO6RS_FAIL(context, CError("repeated object identity in structural tree"));
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void claimRecordObject(const CObject& object, bool required = false) const {
        (void)detail::legacy_result_value(tryClaimRecordObject(object, required));
    }
#endif

    /// True only while this context participates in a live asset read.
    bool hasActiveAssetRead() const noexcept {
        return knowledge().m_pAssetContext && m_assetReadState.m_pState &&
               m_assetReadState.m_pActive && *m_assetReadState.m_pActive;
    }
    CompatibilityMode compatibilityMode() const noexcept {
        return m_assetReadState.m_pState     ? m_assetReadState.m_pState->m_mode
               : knowledge().m_pAssetContext ? knowledge().m_pAssetContext->mode()
                                             : CompatibilityMode::STRICT;
    }
    bool allowsBinaryKnownFieldMismatch() const noexcept {
        return policy().m_bAllowBinaryKnownFieldMismatch ||
               compatibilityMode() == CompatibilityMode::PERMISSIVE;
    }
    bool acceptsDiscoveredFields() const noexcept {
        return knowledge().m_pAssetContext &&
               (knowledge().m_pAssetContext->frozen() ||
                compatibilityMode() == CompatibilityMode::PERMISSIVE);
    }
    UnknownFieldPolicy unknownFields() const noexcept {
        return knowledge().m_pAssetContext
                   ? (acceptsDiscoveredFields() ? UnknownFieldPolicy::PRESERVE
                                                : UnknownFieldPolicy::REJECT)
                   : policy().m_unknownFields;
    }
    UnknownClassPolicy unknownClasses() const noexcept {
        return knowledge().m_pAssetContext
                   ? (acceptsDiscoveredFields() ? UnknownClassPolicy::PRESERVE
                                                : UnknownClassPolicy::REJECT)
                   : policy().m_unknownClasses;
    }
    [[nodiscard]] CResult<std::monostate> tryTransitionCompatibility(CompatibilityMode mode) const {
        CCallStackDebugContext context;
        CCallStackDebugContext::CFrame frame(context, {"transition active compatibility mode"});
        if (!hasActiveAssetRead())
            LO6RS_FAIL(context, CError("compatibility changes require an active asset read"));
        auto writable = knowledge().m_pAssetContext->checkMutable(context);
        if (writable.encounteredError())
            return writable;
        if (mode == CompatibilityMode::PERMISSIVE && m_execution.m_pStreamValues &&
            !m_execution.m_pBinaryDocument && !m_execution.m_pStreamValues->preservesOpaqueValues())
            LO6RS_FAIL(context, CError("configured representation cannot preserve unknown values"));
        return CAssetContext::transitionImpl(*m_assetReadState.m_pState,
                                             knowledge().m_pAssetContext->ceiling(), mode, context);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void transitionCompatibility(CompatibilityMode mode) const {
        (void)detail::legacy_result_value(tryTransitionCompatibility(mode));
    }
#endif
    CResult<std::monostate> selectCompatibilityImpl(const CClassInfo&, std::string,
                                                    CCallStackDebugContext&) const;
    CResult<std::monostate> selectCompatibilityImpl(const CClassInfo&, CCompatibilityProfile,
                                                    CCallStackDebugContext&) const;
    [[nodiscard]] CResult<std::monostate> trySelectCompatibility(const CClassInfo&,
                                                                 std::string) const;
    [[nodiscard]] CResult<std::monostate> trySelectCompatibility(const CClassInfo&,
                                                                 CCompatibilityProfile) const;
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void selectCompatibility(const CClassInfo&, std::string) const;
    /// @exceptionsonly
    void selectCompatibility(const CClassInfo&, CCompatibilityProfile) const;
#endif
    CResult<const CClassInfo*>
    addCompatibilityClassImpl(std::unique_ptr<CClassInfo>,
                              std::function<std::unique_ptr<CObject>(const CClassInfo&)>,
                              CCallStackDebugContext&, bool allow_legacy_bool = false) const;
    [[nodiscard]] CResult<const CClassInfo*>
        tryAddCompatibilityClass(std::unique_ptr<CClassInfo>,
                                 std::function<std::unique_ptr<CObject>(const CClassInfo&)>) const;
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    const CClassInfo&
        addCompatibilityClass(std::unique_ptr<CClassInfo>,
                              std::function<std::unique_ptr<CObject>(const CClassInfo&)>) const;
#endif
    CResult<const CCompatibilityProfile*> selectedProfileImpl(const CClassInfo&,
                                                              CCallStackDebugContext&) const;
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    const CCompatibilityProfile* selectedProfile(const CClassInfo&) const;
#endif
    bool classVisible(const CClassInfo&) const;
    std::span<const std::shared_ptr<const CClassInfo>> contextualClasses() const noexcept {
        if (!knowledge().m_pAssetContext)
            return {};
        return m_assetReadState.m_pState ? std::span<const std::shared_ptr<const CClassInfo>>(
                                               m_assetReadState.m_pState->m_classes)
                                         : std::span<const std::shared_ptr<const CClassInfo>>(
                                               knowledge().m_pAssetContext->m_pState->m_classes);
    }
    /// Resolve the catalog explicitly selected for this read/write operation.
    template <class List> std::shared_ptr<List> catalog() const {
        if (m_assetReadState.m_pState)
            return m_assetReadState.m_pState->m_catalogs.find<List>();
        return knowledge().m_pAssetContext ? knowledge().m_pAssetContext->catalog<List>() : nullptr;
    }
    /// Stage catalog selection with version/profile discovery.
    template <class List>
    [[nodiscard]] CResult<std::monostate> tryBindCatalog(std::shared_ptr<List> list_ptr) const {
        CCallStackDebugContext context;
        CCallStackDebugContext::CFrame frame(context, {"bind active asset catalog"});
        if (!hasActiveAssetRead())
            LO6RS_FAIL(context, CError("compatibility changes require an active asset read"));
        auto writable = knowledge().m_pAssetContext->checkMutable(context);
        if (writable.encounteredError())
            return writable;
        return CAssetContext::bindCatalogTo(*m_assetReadState.m_pState, std::move(list_ptr),
                                            context);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    template <class List> void bindCatalog(std::shared_ptr<List> list_ptr) const {
        (void)detail::legacy_result_value(tryBindCatalog(std::move(list_ptr)));
    }
#endif
    /// Stage a contextual alternate descriptor with the active read transaction.
    void allowPropertyOverride(const CClassInfo&, std::string_view,
                               std::shared_ptr<const CType>) const;
    /// Borrowed until context mutation. The exact class and property form the key.
    std::span<const std::shared_ptr<const CType>>
    propertyOverrideTypes(const CClassInfo& cls, const CProperty& property) const noexcept {
        if (!acceptsDiscoveredFields())
            return {};
        const auto& types = m_assetReadState.m_pState
                                ? m_assetReadState.m_pState->m_overrideTypes
                                : knowledge().m_pAssetContext->m_pState->m_overrideTypes;
        if (auto i = types.find(&cls); i != types.end())
            if (auto j = i->second.find(&property); j != i->second.end())
                return j->second;
        return {};
    }
    void retainObservation(std::shared_ptr<const CUnknownPropertySet>) const;
    void validateObservation(const CUnknownPropertySet&) const;
    /// Does the caller request class/field recovery (as opposed to ignoring fields)?
    bool requestsUnknownRecovery() const noexcept {
        return unknownClasses() == UnknownClassPolicy::PRESERVE ||
               unknownFields() == UnknownFieldPolicy::PRESERVE ||
               unknownFields() == UnknownFieldPolicy::DELEGATE;
    }
    /// External bindings are values, not shared mutable document state.
    bool hasIdentityBindings() const noexcept {
        return !bindings().m_objectIds.empty() || !bindings().m_objects.empty() ||
               !bindings().m_constObjects.empty();
    }
    /// A borrowed traversal service must not be used to start another graph/tree.
    bool hasTraversalServices() const noexcept {
        return bindings().m_discoverObject || bindings().m_resolveObject ||
               m_execution.m_writeObjectEdge || m_execution.m_readObjectEdge ||
               m_execution.m_readObjectValue || m_execution.m_readGraphReference ||
               m_execution.m_writeOpaqueGraphReference;
    }
    /// Opaque read evidence can depend on these reference-resolution services.
    bool hasReadIdentityContext() const noexcept {
        return m_execution.m_readGraphReference || !bindings().m_objects.empty() ||
               !bindings().m_constObjects.empty() || bindings().m_resolveObject;
    }
    /// Compiled format services are borrowed for a single synchronous document.
    bool hasRepresentationServices() const noexcept {
        return m_execution.m_pBinaryDocument || m_execution.m_pStreamValues ||
               m_execution.m_pStreamCollections || m_execution.m_pStreamGraphEnvelope ||
               m_execution.m_pStreamTextSyntax;
    }
    /// Enter a reflected field without consuming a structural depth level.
    CContext atField(CSerializationFieldContext location) const {
        auto child = *this;
        child.m_execution.m_field = location;
        return child;
    }
    /// Enter a nested value using the active diagnostic context.
    CResult<CContext> nestedImpl(CCallStackDebugContext& context) const {
        CCallStackDebugContext::CFrame frame(context, {"enter nested value"});
        if (limits().m_maxDepth < 2)
            LO6RS_FAIL(context, CError("serialization depth limit exceeded"));
        auto child = *this;
        --child.limits().m_maxDepth;
        return child;
    }
    /// Copy the policies for a nested value; report exhaustion before copying.
    [[nodiscard]] CResult<CContext> tryNested() const {
        CCallStackDebugContext context;
        return nestedImpl(context);
    }
    /// Start an independent physical document with inherited semantic knowledge.
    [[nodiscard]] CResult<CContext> tryNestedDocumentInheritingKnowledge() const {
        CCallStackDebugContext context;
        CCallStackDebugContext::CFrame frame(context,
                                             {"enter nested document with inherited knowledge"});
        if (m_assetReadState.m_pState && !hasActiveAssetRead())
            LO6RS_FAIL(context, CError("compatibility changes require an active asset read"));
        if (limits().m_maxDepth < 2)
            LO6RS_FAIL(context, CError("serialization depth limit exceeded"));
        // Every execution member starts empty, without a manual reset list.
        CSerializationOptions options;
        options.limits() = limits();
        --options.limits().m_maxDepth;
        options.policy() = policy();
        options.knowledge() = knowledge();
        CContext child(std::move(options));
        child.m_assetReadState = m_assetReadState;
        return child;
    }
    /// Start a child using independent reusable options; parent limits remain binding.
    [[nodiscard]] CResult<CContext>
    tryNestedDocumentIsolated(const CSerializationOptions& options = {}) const {
        CCallStackDebugContext context;
        CCallStackDebugContext::CFrame frame(context, {"enter isolated nested document"});
        if (limits().m_maxDepth < 2 || !options.limits().m_maxDepth)
            LO6RS_FAIL(context, CError("serialization depth limit exceeded"));
        if (!options.bindings().empty() ||
            (knowledge().m_pAssetContext &&
             knowledge().m_pAssetContext == options.knowledge().m_pAssetContext))
            LO6RS_FAIL(context, CError("isolated nested document requires independent options"));
        CContext child(options);
        child.limits().m_maxDepth = std::min(limits().m_maxDepth - 1, options.limits().m_maxDepth);
        child.limits().m_maxString = std::min(limits().m_maxString, options.limits().m_maxString);
        child.limits().m_maxCollection =
            std::min(limits().m_maxCollection, options.limits().m_maxCollection);
        child.limits().m_maxGraphBytes =
            std::min(limits().m_maxGraphBytes, options.limits().m_maxGraphBytes);
        child.limits().m_maxBlobBytes =
            std::min(limits().m_maxBlobBytes, options.limits().m_maxBlobBytes);
        return child;
    }
    /// Enter a nested sequence element, retaining its field identity.
    CResult<CContext> sequenceElementImpl(CCallStackDebugContext& context) const {
        CCallStackDebugContext::CFrame frame(context, {"enter sequence element"});
        auto result = nestedImpl(context);
        if (result.encounteredError())
            return CResult<CContext>::propagateFailure(result);
        auto child = lo6rs::detail::take_fresh_success(std::move(result));
        ++child.m_execution.m_field.m_sequenceDepth;
        return child;
    }
    [[nodiscard]] CResult<CContext> trySequenceElement() const {
        CCallStackDebugContext context;
        return sequenceElementImpl(context);
    }
#if LO6RS_HAS_EXCEPTIONS
    // Unmigrated codecs still use these legacy value-returning helpers.
    /// @exceptionsonly
    CContext nested() const {
        return detail::legacy_result_value(tryNested());
    }
    /// @exceptionsonly
    CContext nestedDocumentInheritingKnowledge() const {
        return detail::legacy_result_value(tryNestedDocumentInheritingKnowledge());
    }
    /// @exceptionsonly
    CContext nestedDocumentIsolated(const CSerializationOptions& options = {}) const {
        return detail::legacy_result_value(tryNestedDocumentIsolated(options));
    }
    /// @exceptionsonly
    CContext sequenceElement() const {
        return detail::legacy_result_value(trySequenceElement());
    }
#endif
    CResult<std::monostate> selectImpl(const CClassInfo&, std::string, CCallStackDebugContext&);
    [[nodiscard]] CResult<std::monostate> trySelect(const CClassInfo&, std::string);
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void select(const CClassInfo&, std::string);
#endif
    /// Bind a borrowed mutable object under a unique, nonempty identity.
    /// Both maps are updated atomically with respect to exceptions.
    [[nodiscard]] CResult<std::monostate> tryBind(std::string id, CObject& obj) {
        return m_options.tryBind(std::move(id), obj);
    }
    [[nodiscard]] CResult<std::monostate> tryBind(std::string id, const CObject& obj) {
        return m_options.tryBind(std::move(id), obj);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void bind(std::string id, CObject& obj) {
        m_options.bind(std::move(id), obj);
    }
    /// Bind a borrowed read-only object; mutable references cannot resolve to it.
    /// @exceptionsonly
    void bind(std::string id, const CObject& obj) {
        m_options.bind(std::move(id), obj);
    }
#endif

private:
    friend class detail::CAssetReadScope;
    friend class detail::CAssetClassBatch;
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void requireAssetRead() const {
        if (!hasActiveAssetRead())
            throw CLegacyException("compatibility changes require an active asset read");
    }
#endif
};
namespace detail {
inline CContextExecution& context_execution(CContext& context) noexcept {
    return context.m_execution;
}
inline const CContextExecution& context_execution(const CContext& context) noexcept {
    return context.m_execution;
}
/// A class-only savepoint. Build against a private class inventory.
class CAssetClassBatch {
    const CContext& m_active;
    std::shared_ptr<CAssetContext::CState> m_pTarget;
    CAssetContext::CState m_staged;
    std::size_t m_originalCount;
    bool m_bCommitted = false;

    struct CChecked {};
    CAssetClassBatch(CChecked, const CContext& active)
        : m_active(active), m_pTarget(active.m_assetReadState.m_pState),
          m_staged{m_pTarget->m_mode, {}, m_pTarget->m_classes, {}, 0, {}, {}},
          m_originalCount(m_staged.m_classes.size()) {}
    static CResult<std::monostate> validateTarget(const CContext& active,
                                                   CCallStackDebugContext& ctx) {
        if (!active.hasActiveAssetRead())
            LO6RS_FAIL(ctx, CError("compatibility changes require an active asset read"));
        if (auto valid = active.knowledge().m_pAssetContext->checkMutable(ctx); valid.encounteredError())
            return valid;
        if (active.compatibilityMode() == CompatibilityMode::STRICT)
            LO6RS_FAIL(ctx, CError("class batch requires translated or permissive context"));
        return std::monostate{};
    }

public:
    static CResult<std::unique_ptr<CAssetClassBatch>> beginImpl(const CContext& active,
                                                                CCallStackDebugContext& ctx) {
        auto valid = validateTarget(active, ctx);
        if (valid.encounteredError())
            return CResult<std::unique_ptr<CAssetClassBatch>>::propagateFailure(valid);
        return std::unique_ptr<CAssetClassBatch>(new CAssetClassBatch(CChecked{}, active));
    }
    CAssetClassBatch(const CAssetClassBatch&) = delete;
    CAssetClassBatch& operator=(const CAssetClassBatch&) = delete;
    CResult<const CClassInfo*> addClassImpl(std::unique_ptr<CClassInfo>,
                               std::function<std::unique_ptr<CObject>(const CClassInfo&)>,
                               CCallStackDebugContext&, bool allow_legacy = false);
    CResult<std::monostate> commitImpl(CCallStackDebugContext& ctx) {
        if (auto valid = validateTarget(m_active, ctx); valid.encounteredError())
            return valid;
        if (m_bCommitted || m_active.m_assetReadState.m_pState != m_pTarget ||
            m_pTarget->m_classes.size() != m_originalCount || m_pTarget->m_mode != m_staged.m_mode)
            LO6RS_FAIL(ctx, CError("asset class batch target changed during staging"));
        m_pTarget->m_classes.swap(m_staged.m_classes);
        m_bCommitted = true;
        return std::monostate{};
    }
};
/// The outermost operation owns one working state; nested reads borrow it.
/// Borrowed options and thread-local construction catalog selection require
/// synchronous, properly nested lifetimes, including for result-owned scopes.
class CAssetReadScope {
    const CContext& m_original;
    std::optional<CContext> m_context;
    bool m_bOwner = false;
    std::optional<CCatalogScope> m_catalogScope;
    struct CUninitialized {};

    CAssetReadScope(const CContext& options, CUninitialized) : m_original(options) {}

    CResult<std::monostate> initialize(CCallStackDebugContext& context, bool allow_legacy) {
        CCallStackDebugContext::CFrame frame(context, {"begin asset read transaction"});
        const auto& options = m_original;
        if (!options.knowledge().m_pAssetContext) {
            m_catalogScope.emplace(nullptr);
            return std::monostate{};
        }
        if (options.m_assetReadState.m_pState) {
            if (!options.hasActiveAssetRead())
                LO6RS_FAIL(context, CError("compatibility changes require an active asset read"));
            m_catalogScope.emplace(&options.m_assetReadState.m_pState->m_catalogs);
            return std::monostate{};
        }
        auto& bubble = *options.knowledge().m_pAssetContext;
        auto idle = bubble.checkIdle(context);
        if (idle.encounteredError())
            return idle;
        if (!options.knowledge().m_profiles.empty() ||
            options.policy().m_unknownFields != UnknownFieldPolicy::REJECT ||
            options.policy().m_unknownClasses != UnknownClassPolicy::REJECT ||
            options.policy().m_unknownFallback != UnknownFieldPolicy::REJECT ||
            options.policy().m_loadGraphClass)
            LO6RS_FAIL(
                context,
                CError("legacy global recovery/profile policy conflicts with asset context"));
        if (options.policy().m_prepareAssetRead &&
            (!allow_legacy || options.policy().m_tryPrepareAssetRead))
            LO6RS_FAIL(context,
                       CError("asset read requires a single compatible preparation callback"));
        m_context = options;
        m_context->m_assetReadState.m_pState =
            memory::make_shared<CAssetContext::CState>(*bubble.m_pState);
        m_context->m_assetReadState.m_pActive = memory::make_shared<bool>(true);
        m_catalogScope.emplace(&m_context->m_assetReadState.m_pState->m_catalogs);
        bubble.m_bReading = true;
        m_bOwner = true;
        // This also covers exceptions from application code during legacy
        // construction, when the scope object's destructor cannot run.
        struct CInitRollback {
            CAssetReadScope& m_scope;
            bool m_bInitialized = false;
            ~CInitRollback() {
                if (!m_bInitialized)
                    m_scope.close();
            }
        } rollback{*this};
        if (options.policy().m_tryPrepareAssetRead) {
            auto result = options.policy().m_tryPrepareAssetRead(*m_context, context);
            if (result.encounteredError())
                return result;
        } else if (options.policy().m_prepareAssetRead) {
            options.policy().m_prepareAssetRead(*m_context);
        }
        rollback.m_bInitialized = true;
        return std::monostate{};
    }

public:
    /// Prepare a scoped transaction without requiring compiler exceptions.
    /// The returned owner must remain on the originating thread and outlive
    /// all nested scopes. A failed preparation never publishes staged state.
    [[nodiscard]] static CResult<std::unique_ptr<CAssetReadScope>>
    tryBegin(const CContext& options, bool allow_legacy = false) {
        CCallStackDebugContext context;
        auto scope_ptr =
            std::unique_ptr<CAssetReadScope>(new CAssetReadScope(options, CUninitialized{}));
        auto result = scope_ptr->initialize(context, allow_legacy);
        if (result.encounteredError())
            return CResult<std::unique_ptr<CAssetReadScope>>::propagateFailure(result);
        return scope_ptr;
    }
    static CResult<std::unique_ptr<CAssetReadScope>> tryBegin(CContext&&) = delete;
#if LO6RS_HAS_EXCEPTIONS
    // Transitional stack-owned entry point for the existing document readers.
    /// @exceptionsonly
    explicit CAssetReadScope(const CContext& options) : m_original(options) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(initialize(context, true));
    }
#endif
    // This scope borrows its argument, never an options-to-context temporary.
    CAssetReadScope(CContext&&) = delete;
    CAssetReadScope(const CAssetReadScope&) = delete;
    CAssetReadScope& operator=(const CAssetReadScope&) = delete;
    ~CAssetReadScope() {
        close();
    }
    const CContext& options() const noexcept {
        return m_context ? *m_context : m_original;
    }
    bool ownsTransaction() const noexcept {
        return m_bOwner;
    }
    void commit() noexcept {
        if (m_bOwner)
            m_context->knowledge().m_pAssetContext->m_pState = m_context->m_assetReadState.m_pState;
    }

private:
    void close() noexcept {
        if (m_bOwner) {
            *m_context->m_assetReadState.m_pActive = false;
            m_context->knowledge().m_pAssetContext->m_bReading = false;
            m_bOwner = false;
        }
    }
};
} // namespace detail
} // namespace lo6rs::serialization
