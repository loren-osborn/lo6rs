/** @file
 * @brief Read/write policies, limits, identity bindings and traversal context.
 */
#pragma once
#include <lo6rs/formats/sessions.hpp>
#include <lo6rs/memory/any.hpp>

namespace lo6rs::serialization {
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
/// Per-operation limits, borrowed services, schema selections and identity mappings.
/// Nested copies inherit policies and consume one depth level; graph/tree engines
/// install traversal callbacks only for the duration of their operations.
struct CContext {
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

    /// Does the caller request class/field recovery (as opposed to ignoring fields)?
    bool requestsUnknownRecovery() const noexcept {
        return m_unknownClasses == UnknownClassPolicy::PRESERVE ||
               m_unknownFields == UnknownFieldPolicy::PRESERVE ||
               m_unknownFields == UnknownFieldPolicy::DELEGATE;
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
} // namespace lo6rs::serialization
