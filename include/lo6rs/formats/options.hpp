/** @file
 * @brief Reusable application inputs for serialization operations.
 */
#pragma once
#include <lo6rs/formats/sessions.hpp>
#include <lo6rs/reflection/class_reference.hpp>
#include <lo6rs/formats/identity_bindings.hpp>
#include <lo6rs/formats/limits.hpp>
#include <lo6rs/formats/read_resolution.hpp>
#include <lo6rs/formats/asset_context.hpp>
#include <lo6rs/memory/any.hpp>

namespace lo6rs::serialization {
struct CBinarySchemaMismatch;
struct CBinaryVersionMismatch;
/// Application authority and trusted synchronous reconstruction callbacks.
struct CSerializationPolicy {
    std::function<bool(const CClassInfo&)> m_allowGraphClass;
    std::function<bool(std::string_view, const CClassInfo&)> m_allowUnknownGraphClass;
    CClassReference m_unknownRootBase;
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
    /// Result-first read-start callback. Runs inside the staged transaction and
    /// may report failure using the supplied active diagnostic context.
    /// Do not install both this and the transitional void callback.
    std::function<CResult<std::monostate>(const CContext&, CCallStackDebugContext&)>
        m_tryPrepareAssetRead;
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
    memory::UnorderedMap<CClassReference, std::string, CClassReferenceHash> m_profiles;

    /// Optional long-lived asset environment. Null uses standalone policies.
    std::shared_ptr<CAssetContext> m_pAssetContext;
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
    CResult<std::monostate> selectImpl(const CClassInfo&, std::string, CCallStackDebugContext&);
    [[nodiscard]] CResult<std::monostate> trySelect(const CClassInfo&, std::string);
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void select(const CClassInfo&, std::string);
#endif
    [[nodiscard]] CResult<std::monostate> tryBind(std::string id, CObject& object) {
        return m_bindings.tryBind(std::move(id), object);
    }
    [[nodiscard]] CResult<std::monostate> tryBind(std::string id, const CObject& object) {
        return m_bindings.tryBind(std::move(id), object);
    }
#if LO6RS_HAS_EXCEPTIONS
    // Legacy context callers still catch CLegacyException. Remove after their migration.
    /// @exceptionsonly
    void bind(std::string id, CObject& object) {
        (void)detail::legacy_result_value(tryBind(std::move(id), object));
    }
    /// @exceptionsonly
    void bind(std::string id, const CObject& object) {
        (void)detail::legacy_result_value(tryBind(std::move(id), object));
    }
#endif
};
} // namespace lo6rs::serialization
