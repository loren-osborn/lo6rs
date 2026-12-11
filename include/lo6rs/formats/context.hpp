/** @file
 * @brief Read/write policies, limits, identity bindings and traversal context.
 */
#pragma once
#include <lo6rs/formats/sessions.hpp>
#include <lo6rs/formats/asset_context.hpp>
#include <lo6rs/memory/any.hpp>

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
    void validate() const {
        const bool native_pairs_bool = m_objectOpen == '{' && m_objectClose == '}' &&
                                       m_collectionOpen == '[' && m_collectionClose == ']';
        const bool exchanged_pairs_bool = m_objectOpen == '[' && m_objectClose == ']' &&
                                          m_collectionOpen == '{' && m_collectionClose == '}';
        if ((!native_pairs_bool && !exchanged_pairs_bool) ||
            (m_assignment != '=' && m_assignment != ':') ||
            (m_separator != ';' && m_separator != ',') || m_indentation.size() > 32 ||
            m_indentation.find_first_not_of(" \t") != std::string::npos)
            throw CError("invalid text syntax");
    }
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
namespace stream_detail { class CRecordTreeWriteScope; }
/// Per-operation limits, borrowed services, schema selections and identity mappings.
/// Nested copies inherit policies and consume one depth level; graph/tree engines
/// install traversal callbacks only for the duration of their operations.
struct CContext {
private:
    // Preserve aggregate initialization without exposing transaction internals.
    // CContext copies the opaque subobject; only the read scope and CContext
    // itself may inspect or mutate its contents.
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
        // Aggregate initialization may check access from the caller (MSVC).
        // Empty state is harmless; copying or mutating a live state is private.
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

public:
    std::size_t m_maxString = 1u << 20;
    std::size_t m_maxCollection = 1u << 20;
    std::size_t m_maxDepth = 128;
    memory::UnorderedMap<const CClassInfo*, std::string> m_profiles;
    memory::UnorderedMap<const CObject*, std::string> m_objectIds;
    memory::UnorderedMap<std::string, CObject*> m_objects;
    memory::UnorderedMap<std::string, const CObject*> m_constObjects;
    std::function<std::string(const CObject&)> m_discoverObject;
    std::function<bool(const CClassInfo&)> m_allowGraphClass;
    std::function<bool(std::string_view, const CClassInfo&)> m_allowUnknownGraphClass;
    const CClassInfo* m_pUnknownRootBase = nullptr;
    std::function<const CClassInfo*(std::string_view)> m_unknownBaseFor;
    std::function<CObject*(std::string_view, const CClassInfo&)> m_resolveObject;
    std::size_t m_maxGraphBytes = 64u << 20;
    UnknownFieldPolicy m_unknownFields = UnknownFieldPolicy::REJECT;
    UnknownFieldPolicy m_unknownFallback = UnknownFieldPolicy::REJECT;
    UnknownClassPolicy m_unknownClasses = UnknownClassPolicy::REJECT;
    ObjectIdentityEncoding m_objectIdentity = ObjectIdentityEncoding::SEQUENTIAL;
    // Internal graph-writing constraint; nested codecs inherit it.
    bool m_bRequireOriginalGraphForOpaque = false;
    // Trusted application hook for a missing serialized class name on graph or tree read.
    // Register definitions explicitly; the reader repeats ordinary lookup afterward.
    std::function<void(std::string_view, const CFormat&)> m_loadGraphClass;
    // Optional trusted policy, highest-priority candidate first. Only formats
    // with complete-value and equivalence capabilities participate; no default guesses.
    std::function<memory::Vector<std::shared_ptr<const CType>>(
        const CUnknownPropertySet&, const CUnknownProperty&, const CFormat&)>
        m_unknownPropertyCandidates;
    bool m_bPromoteUnknownProperties = false;
    // A trusted, read-scoped consumer supplies original metadata values from
    // its own physical schema/metadata placement, once per inferred definition.
    // Null property denotes the unresolved class itself.
    std::function<memory::Vector<CSerializedMetadata>(const CUnknownPropertySet&,
                                                      const CUnknownProperty*, const CFormat&)>
        m_captureUnknownMetadata;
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
    std::function<void(std::ostream&, const CInlineGraphReference&, std::string_view, bool,
                       const CContext&)>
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
    // Per bulk value budget, independent of ordinary sequence limits.
    std::size_t m_maxBlobBytes = 16u << 20;
    // Optional consumer-owned document state. Use a shared handle for state
    // that must survive nested Context copies; the core never interprets it.
    memory::any m_formatState;
    // Explicit migration of pre-canonical-name asset references. Class and
    // enum naming domains are unaffected. Never guess the old domain.
    bool m_bLegacyResourceNameDomain = false;
    // Borrowed for the duration of a configured binary document operation.
    CBinaryDocumentSession* m_pBinaryDocument = nullptr;
    const CStreamValueAccess* m_pStreamValues = nullptr; // synchronous borrowed document session
    const CStreamCollectionAccess* m_pStreamCollections = nullptr; // synchronous property grammar
    const CStreamGraphEnvelopeAccess* m_pStreamGraphEnvelope =
        nullptr;                                      // synchronous document grammar
    const CTextSyntax* m_pStreamTextSyntax = nullptr; // synchronous lexical vocabulary

    /// Optional long-lived asset environment. Null preserves the legacy policy API.
    std::shared_ptr<CAssetContext> m_pAssetContext;
    /// Trusted read-start callback, after the transaction begins. A format can
    /// also call transitionCompatibility/selectCompatibility in its header hooks.
    std::function<void(const CContext&)> m_prepareAssetRead;
    /// Authorize missing or reordered known Binary fields independently of
    /// unknown-field recovery. Permissive mode already grants this permission.
    /// This never relaxes an exact physical schema contract.
    bool m_bAllowBinaryKnownFieldMismatch = false;
    /// Request a decision only for mechanically reconcilable known-field
    /// discrepancies not already authorized by the active input policy.
    /// Borrowed evidence is valid only during the synchronous callback.
    std::function<bool(const CBinarySchemaMismatch&)> m_authorizeBinarySchemaMismatch{};
    /// Authorize an external class version alias using the already selected
    /// physical layout. This is not a decoder selection or migration callback.
    std::function<bool(const CBinaryVersionMismatch&)> m_authorizeBinaryVersionMismatch{};
    // Internal opaque state. Public solely to preserve CContext's aggregate API.
    CAssetReadState m_assetReadState{};
    CRecordSupplementaryState m_recordSupplementaryState{};
    std::shared_ptr<CRecordTreeWriteState> m_pRecordTreeWrite{};

    /// Internal structural tree identity claim. This is not a graph reference.
    void claimRecordObject(const CObject& object, bool required = false) const {
        if (!m_pRecordTreeWrite) {
            if (required)
                throw CError("owning record body requires a structural tree write scope");
            return;
        }
        if (!m_pRecordTreeWrite->m_bActive)
            throw CError("expired structural tree write scope");
        if (!m_pRecordTreeWrite->m_seen.insert(&object).second)
            throw CError("repeated object identity in structural tree");
    }

    /// True only while this context participates in a live asset read.
    bool hasActiveAssetRead() const noexcept {
        return m_pAssetContext && m_assetReadState.m_pState && m_assetReadState.m_pActive &&
               *m_assetReadState.m_pActive;
    }
    CompatibilityMode compatibilityMode() const noexcept {
        return m_assetReadState.m_pState ? m_assetReadState.m_pState->m_mode
               : m_pAssetContext         ? m_pAssetContext->mode()
                                         : CompatibilityMode::STRICT;
    }
    bool allowsBinaryKnownFieldMismatch() const noexcept {
        return m_bAllowBinaryKnownFieldMismatch ||
               compatibilityMode() == CompatibilityMode::PERMISSIVE;
    }
    bool acceptsDiscoveredFields() const noexcept {
        return m_pAssetContext &&
               (m_pAssetContext->frozen() || compatibilityMode() == CompatibilityMode::PERMISSIVE);
    }
    UnknownFieldPolicy unknownFields() const noexcept {
        return m_pAssetContext ? (acceptsDiscoveredFields() ? UnknownFieldPolicy::PRESERVE
                                                            : UnknownFieldPolicy::REJECT)
                               : m_unknownFields;
    }
    UnknownClassPolicy unknownClasses() const noexcept {
        return m_pAssetContext ? (acceptsDiscoveredFields() ? UnknownClassPolicy::PRESERVE
                                                            : UnknownClassPolicy::REJECT)
                               : m_unknownClasses;
    }
    void transitionCompatibility(CompatibilityMode mode) const {
        requireAssetRead();
        m_pAssetContext->requireMutable();
        if (mode == CompatibilityMode::PERMISSIVE && m_pStreamValues && !m_pBinaryDocument &&
            !m_pStreamValues->preservesOpaqueValues())
            throw CError("configured representation cannot preserve unknown values");
        CAssetContext::transition(*m_assetReadState.m_pState, m_pAssetContext->ceiling(), mode);
    }
    void selectCompatibility(const CClassInfo& cls, std::string profile) const {
        requireAssetRead();
        m_pAssetContext->requireMutable();
        CAssetContext::selectProfile(*m_assetReadState.m_pState, cls, std::move(profile));
    }
    void selectCompatibility(const CClassInfo&, CCompatibilityProfile) const;
    const CClassInfo&
        addCompatibilityClass(std::unique_ptr<CClassInfo>,
                              std::function<std::unique_ptr<CObject>(const CClassInfo&)>) const;
    const CCompatibilityProfile* selectedProfile(const CClassInfo&) const;
    bool classVisible(const CClassInfo&) const;
    std::span<const std::shared_ptr<const CClassInfo>> contextualClasses() const noexcept {
        if (!m_pAssetContext)
            return {};
        return m_assetReadState.m_pState ? std::span<const std::shared_ptr<const CClassInfo>>(
                                               m_assetReadState.m_pState->m_classes)
                                         : std::span<const std::shared_ptr<const CClassInfo>>(
                                               m_pAssetContext->m_pState->m_classes);
    }
    /// Resolve the catalog explicitly selected for this read/write operation.
    template <class List> std::shared_ptr<List> catalog() const {
        if (m_assetReadState.m_pState)
            return m_assetReadState.m_pState->m_catalogs.find<List>();
        return m_pAssetContext ? m_pAssetContext->catalog<List>() : nullptr;
    }
    /// Stage catalog selection with version/profile discovery.
    template <class List> void bindCatalog(std::shared_ptr<List> list_ptr) const {
        requireAssetRead();
        m_pAssetContext->requireMutable();
        m_assetReadState.m_pState->m_catalogs.bind(std::move(list_ptr));
    }
    /// Stage a contextual alternate descriptor with the active read transaction.
    void allowPropertyOverride(const CClassInfo&, std::string_view,
                               std::shared_ptr<const CType>) const;
    /// Borrowed until context mutation. The exact class and property form the key.
    std::span<const std::shared_ptr<const CType>>
    propertyOverrideTypes(const CClassInfo& cls, const CProperty& property) const noexcept {
        if (!acceptsDiscoveredFields())
            return {};
        const auto& types = m_assetReadState.m_pState ? m_assetReadState.m_pState->m_overrideTypes
                                                      : m_pAssetContext->m_pState->m_overrideTypes;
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
        return !m_objectIds.empty() || !m_objects.empty() || !m_constObjects.empty();
    }
    /// A borrowed traversal service must not be used to start another graph/tree.
    bool hasTraversalServices() const noexcept {
        return m_discoverObject || m_resolveObject || m_writeObjectEdge || m_readObjectEdge ||
               m_readObjectValue || m_readGraphReference || m_writeOpaqueGraphReference;
    }
    /// Opaque read evidence can depend on these reference-resolution services.
    bool hasReadIdentityContext() const noexcept {
        return m_readGraphReference || !m_objects.empty() || !m_constObjects.empty() ||
               m_resolveObject;
    }
    /// Compiled format services are borrowed for a single synchronous document.
    bool hasRepresentationServices() const noexcept {
        return m_pBinaryDocument || m_pStreamValues || m_pStreamCollections ||
               m_pStreamGraphEnvelope || m_pStreamTextSyntax;
    }
    /// Enter a reflected field without consuming a structural depth level.
    CContext atField(CSerializationFieldContext location) const {
        auto child = *this;
        child.m_field = location;
        return child;
    }
    /// Copy the policies for a nested value; throw Error when depth is exhausted.
    CContext nested() const {
        if (m_maxDepth < 2)
            throw CError("serialization depth limit exceeded");
        auto child = *this;
        --child.m_maxDepth;
        return child;
    }
    /// Start an independent physical document using the parent's semantic policies
    /// and asset transaction, if any. Dictionaries, object identities, traversal,
    /// lexical state and format-private data are not inherited. An enclosing read
    /// must propagate failures to roll back shared asset knowledge.
    CContext nestedDocumentInheritingKnowledge() const {
        if (m_assetReadState.m_pState)
            requireAssetRead();
        auto child = nested();
        child.m_objectIds.clear();
        child.m_objects.clear();
        child.m_constObjects.clear();
        child.m_discoverObject = {};
        child.m_resolveObject = {};
        child.m_writeObjectEdge = {};
        child.m_observeObjectLayout = {};
        child.m_readObjectEdge = {};
        child.m_readObjectValue = {};
        child.m_readGraphReference = {};
        child.m_writeOpaqueGraphReference = {};
        child.m_pTextClassBodies.reset();
        child.m_pBinaryInlineBodies.reset();
        child.m_recordSupplementaryState = {};
        child.m_pRecordTreeWrite.reset();
        child.m_bStructuralTextDocumentBody = false;
        child.m_observeStructuralEmbedded = {};
        child.m_field = {};
        child.m_formatState.reset();
        child.m_objectIdentity = ObjectIdentityEncoding::SEQUENTIAL;
        child.m_bRequireOriginalGraphForOpaque = false;
        child.m_bDeferUnknownPopulation = false;
        child.m_pBinaryDocument = nullptr;
        child.m_pStreamValues = nullptr;
        child.m_pStreamCollections = nullptr;
        child.m_pStreamGraphEnvelope = nullptr;
        child.m_pStreamTextSyntax = nullptr;
        return child;
    }
    /// Start a child with independently selected knowledge and policies, bounded
    /// by the parent's remaining depth and per-operation resource limits. The
    /// caller must supply framing and account for the outer aggregate byte budget.
    CContext nestedDocumentIsolated(const CContext& options) const {
        if (m_maxDepth < 2 || !options.m_maxDepth)
            throw CError("serialization depth limit exceeded");
        if (options.hasIdentityBindings() || options.hasTraversalServices() ||
            options.hasRepresentationServices() || options.m_pTextClassBodies ||
            options.m_pBinaryInlineBodies || options.m_bStructuralTextDocumentBody ||
            options.m_observeStructuralEmbedded || options.m_assetReadState.m_pState ||
            options.m_recordSupplementaryState.m_pActive || options.m_pRecordTreeWrite ||
            (m_pAssetContext && m_pAssetContext == options.m_pAssetContext))
            throw CError("isolated nested document requires independent options");
        auto child = options;
        child.m_maxDepth = std::min(m_maxDepth - 1, options.m_maxDepth);
        child.m_maxString = std::min(m_maxString, options.m_maxString);
        child.m_maxCollection = std::min(m_maxCollection, options.m_maxCollection);
        child.m_maxGraphBytes = std::min(m_maxGraphBytes, options.m_maxGraphBytes);
        child.m_maxBlobBytes = std::min(m_maxBlobBytes, options.m_maxBlobBytes);
        return child;
    }
    /// Start an isolated child with default semantic policies.
    CContext nestedDocumentIsolated() const {
        return nestedDocumentIsolated(CContext{});
    }
    /// Enter a nested sequence element, retaining the field identity and incrementing depth.
    CContext sequenceElement() const {
        auto child = nested();
        ++child.m_field.m_sequenceDepth;
        return child;
    }
    void select(const CClassInfo&, std::string);
    /// Bind a borrowed mutable object under a unique, nonempty identity.
    /// Both maps are updated atomically with respect to exceptions.
    void bind(std::string id, CObject& obj) {
        bindIdentity(std::move(id), obj, m_objects);
    }
    /// Bind a borrowed read-only object; mutable references cannot resolve to it.
    void bind(std::string id, const CObject& obj) {
        bindIdentity(std::move(id), obj, m_constObjects);
    }

private:
    friend class detail::CAssetReadScope;
    friend class detail::CAssetClassBatch;
    void requireAssetRead() const {
        if (!hasActiveAssetRead())
            throw CError("compatibility changes require an active asset read");
    }
    template <class Object, class Map>
    void bindIdentity(std::string id, Object& obj, Map& identities) {
        if (id.empty() || m_objects.contains(id) || m_constObjects.contains(id) ||
            m_objectIds.contains(&obj))
            throw CError("duplicate or empty object identity");
        auto position = identities.emplace(id, &obj).first;
        try {
            m_objectIds.emplace(&obj, std::move(id));
        } catch (...) {
            identities.erase(position);
            throw;
        }
    }
};
namespace detail {
/// A class-only savepoint. Build a batch against a private class inventory,
/// retaining existing definitions so parent/duplicate checks work normally.
/// Commit only that inventory, preserving the enclosing transaction object,
/// mode, profiles, observations and catalog bindings. The working inventory
/// is never exposed through a CContext while it is incomplete.
class CAssetClassBatch {
    const CContext& m_active;
    std::shared_ptr<CAssetContext::CState> m_pTarget;
    CAssetContext::CState m_staged;
    std::size_t m_originalCount;
    bool m_bCommitted = false;

    static std::shared_ptr<CAssetContext::CState> target(const CContext& active) {
        active.requireAssetRead();
        active.m_pAssetContext->requireMutable();
        return active.m_assetReadState.m_pState;
    }

public:
    explicit CAssetClassBatch(const CContext& active)
        : m_active(active), m_pTarget(target(active)),
          m_staged{m_pTarget->m_mode, {}, m_pTarget->m_classes, {}, 0, {}, {}},
          m_originalCount(m_staged.m_classes.size()) {
        if (m_staged.m_mode == CompatibilityMode::STRICT)
            throw CError("class batch requires translated or permissive context");
    }
    CAssetClassBatch(const CAssetClassBatch&) = delete;
    CAssetClassBatch& operator=(const CAssetClassBatch&) = delete;
    const CClassInfo& addClass(std::unique_ptr<CClassInfo>,
                               std::function<std::unique_ptr<CObject>(const CClassInfo&)>);
    void commit() {
        if (m_bCommitted || target(m_active) != m_pTarget ||
            m_pTarget->m_classes.size() != m_originalCount || m_pTarget->m_mode != m_staged.m_mode)
            throw CError("asset class batch target changed during staging");
        // memory::CAllocator is always equal; swapping vectors is noexcept.
        m_pTarget->m_classes.swap(m_staged.m_classes);
        m_bCommitted = true;
    }
};
/// The outermost operation owns one working state; nested reads borrow it.
class CAssetReadScope {
    const CContext& m_original;
    std::optional<CContext> m_context;
    bool m_bOwner = false;
    std::optional<CCatalogScope> m_catalogScope;

public:
    explicit CAssetReadScope(const CContext& options) : m_original(options) {
        if (!options.m_pAssetContext) {
            m_catalogScope.emplace(nullptr);
            return;
        }
        if (options.m_assetReadState.m_pState) {
            options.requireAssetRead();
            m_catalogScope.emplace(&options.m_assetReadState.m_pState->m_catalogs);
            return;
        }
        auto& bubble = *options.m_pAssetContext;
        bubble.requireIdle();
        if (!options.m_profiles.empty() || options.m_unknownFields != UnknownFieldPolicy::REJECT ||
            options.m_unknownClasses != UnknownClassPolicy::REJECT ||
            options.m_unknownFallback != UnknownFieldPolicy::REJECT || options.m_loadGraphClass)
            throw CError("legacy global recovery/profile policy conflicts with asset context");
        m_context = options;
        m_context->m_assetReadState.m_pState =
            memory::make_shared<CAssetContext::CState>(*bubble.m_pState);
        m_context->m_assetReadState.m_pActive = memory::make_shared<bool>(true);
        m_catalogScope.emplace(&m_context->m_assetReadState.m_pState->m_catalogs);
        bubble.m_bReading = true;
        m_bOwner = true;
        try {
            if (options.m_prepareAssetRead)
                options.m_prepareAssetRead(*m_context);
        } catch (...) {
            close();
            throw;
        }
    }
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
            m_context->m_pAssetContext->m_pState = m_context->m_assetReadState.m_pState;
    }

private:
    void close() noexcept {
        if (m_bOwner) {
            *m_context->m_assetReadState.m_pActive = false;
            m_context->m_pAssetContext->m_bReading = false;
            m_bOwner = false;
        }
    }
};
} // namespace detail
} // namespace lo6rs::serialization
