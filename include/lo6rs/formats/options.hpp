/** @file
 * @brief Reusable application inputs for serialization operations.
 */
#pragma once
#include <lo6rs/formats/sessions.hpp>
#include <lo6rs/formats/read_resolution.hpp>
#include <lo6rs/formats/asset_context.hpp>
#include <lo6rs/memory/any.hpp>

namespace lo6rs::serialization {
struct CBinarySchemaMismatch;
struct CBinaryVersionMismatch;
/// Bounds on a single operation; nested values consume remaining depth.
struct CSerializationLimits {
    std::size_t m_maxString = 1u << 20;
    std::size_t m_maxCollection = 1u << 20;
    std::size_t m_maxDepth = 128;
    std::size_t m_maxGraphBytes = 64u << 20;
    // Per bulk value budget, independent of ordinary sequence limits.
    std::size_t m_maxBlobBytes = 16u << 20;
};

/// Application authority and trusted synchronous reconstruction callbacks.
struct CSerializationPolicy {
    std::function<bool(const CClassInfo&)> m_allowGraphClass;
    std::function<bool(std::string_view, const CClassInfo&)> m_allowUnknownGraphClass;
    const CClassInfo* m_pUnknownRootBase = nullptr;
    std::function<const CClassInfo*(std::string_view)> m_unknownBaseFor;
    UnknownFieldPolicy m_unknownFields = UnknownFieldPolicy::REJECT;
    UnknownFieldPolicy m_unknownFallback = UnknownFieldPolicy::REJECT;
    UnknownClassPolicy m_unknownClasses = UnknownClassPolicy::REJECT;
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
    // Explicit migration of pre-canonical-name asset references. Class and
    // enum naming domains are unaffected. Never guess the old domain.
    bool m_bLegacyResourceNameDomain = false;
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
    /// Explicitly repair a complete invalid Boolean application value in the
    /// native Binary/Wire codec. No recovery for raw framing, truncation,
    /// custom physical Boolean codecs or value-only inference probes.
    BooleanResolver m_resolveInvalidBinaryBoolean{};
};

/// Explicit semantic descriptions; the optional asset environment owns its own knowledge.
struct CSerializationKnowledge {
    memory::UnorderedMap<const CClassInfo*, std::string> m_profiles;

    /// Optional long-lived asset environment. Null uses standalone policies.
    std::shared_ptr<CAssetContext> m_pAssetContext;
};

/// Borrowed identities for a direct object operation. Bindings do not retain objects.
/// Tree and graph documents establish their own identity namespace.
class CSerializationBindings {
public:
    memory::UnorderedMap<const CObject*, std::string> m_objectIds;
    memory::UnorderedMap<std::string, CObject*> m_objects;
    memory::UnorderedMap<std::string, const CObject*> m_constObjects;
    std::function<std::string(const CObject&)> m_discoverObject;
    std::function<CObject*(std::string_view, const CClassInfo&)> m_resolveObject;
    void bind(std::string id, CObject& obj) {
        bindIdentity(std::move(id), obj, m_objects);
    }
    void bind(std::string id, const CObject& obj) {
        bindIdentity(std::move(id), obj, m_constObjects);
    }
    bool empty() const noexcept {
        return m_objectIds.empty() && m_objects.empty() && m_constObjects.empty() &&
               !m_discoverObject && !m_resolveObject;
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

/// Reusable caller inputs. Copying these never copies an active transaction,
/// stream session or graph traversal callback installed by the library.
class CSerializationOptions {
    CSerializationLimits m_limits;
    CSerializationPolicy m_policy;
    CSerializationKnowledge m_knowledge;
    CSerializationBindings m_bindings;
    // Optional consumer-owned document state. Use a shared handle for state
    // that must survive nested Context copies; the core never interprets it.
    memory::any m_formatState;
    ObjectIdentityEncoding m_objectIdentity = ObjectIdentityEncoding::SEQUENTIAL;

public:
    CSerializationOptions() = default;
    CSerializationLimits& limits() noexcept {
        return m_limits;
    }
    const CSerializationLimits& limits() const noexcept {
        return m_limits;
    }
    CSerializationPolicy& policy() noexcept {
        return m_policy;
    }
    const CSerializationPolicy& policy() const noexcept {
        return m_policy;
    }
    CSerializationKnowledge& knowledge() noexcept {
        return m_knowledge;
    }
    const CSerializationKnowledge& knowledge() const noexcept {
        return m_knowledge;
    }
    CSerializationBindings& bindings() noexcept {
        return m_bindings;
    }
    const CSerializationBindings& bindings() const noexcept {
        return m_bindings;
    }
    memory::any& formatState() noexcept {
        return m_formatState;
    }
    const memory::any& formatState() const noexcept {
        return m_formatState;
    }
    ObjectIdentityEncoding& identityEncoding() noexcept {
        return m_objectIdentity;
    }
    ObjectIdentityEncoding identityEncoding() const noexcept {
        return m_objectIdentity;
    }
    void setAssetContext(std::shared_ptr<CAssetContext> asset_ptr) {
        m_knowledge.m_pAssetContext = std::move(asset_ptr);
    }
    /// Select a published semantic profile (definition requires reflection headers).
    void select(const CClassInfo&, std::string);
    void bind(std::string id, CObject& object) {
        m_bindings.bind(std::move(id), object);
    }
    void bind(std::string id, const CObject& object) {
        m_bindings.bind(std::move(id), object);
    }
};
} // namespace lo6rs::serialization
