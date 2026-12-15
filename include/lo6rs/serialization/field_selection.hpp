/** @file
 * @brief Selected class profiles and resolved reflected field descriptors.
 */
#pragma once
#include <lo6rs/reflection.hpp>
#include <lo6rs/detail/checked_continuation.hpp>

namespace lo6rs::serialization {
inline bool CAssetContext::visible(const CState& state, const CClassInfo& cls) {
    if (cls.nativeDefinition() && cls.isPublished())
        return true;
    return std::any_of(state.m_classes.begin(), state.m_classes.end(),
                       [&](const auto& candidate_ptr) { return candidate_ptr.get() == &cls; });
}
inline void CAssetContext::selectProfile(CState& state, const CClassInfo& cls,
                                         CCompatibilityProfile profile) {
    if (state.m_mode == CompatibilityMode::STRICT || !visible(state, cls))
        throw CLegacyException(
            "strict asset context or invisible class cannot select compatibility profiles");
    cls.validateProfile(profile);
    if (state.m_profiles.contains(&cls))
        throw CLegacyException("asset context already has a class profile");
    state.m_profiles.emplace(&cls, memory::make_shared<CCompatibilityProfile>(std::move(profile)));
}
inline void CAssetContext::selectProfile(CState& state, const CClassInfo& cls, std::string name) {
    if (auto it = state.m_profiles.find(&cls); it != state.m_profiles.end()) {
        if (it->second->m_name.m_programmatic == std::string_view(name))
            return;
        throw CLegacyException("asset context already has a different class profile");
    }
    selectProfile(state, cls, cls.profile(name));
}
inline void CAssetContext::select(const CClassInfo& cls, CCompatibilityProfile profile) {
    requireIdle();
    requireMutable();
    selectProfile(*m_pState, cls, std::move(profile));
}
inline const CClassInfo&
CAssetContext::addClass(CState& state, std::unique_ptr<CClassInfo> info_ptr,
                        std::function<std::unique_ptr<CObject>(const CClassInfo&)> factory) {
    if (state.m_mode == CompatibilityMode::STRICT || !info_ptr || !factory ||
        info_ptr->isPublished() || info_ptr->nativeDefinition() || info_ptr->recoveryOnly() ||
        info_ptr->inspectionOnly() || !info_ptr->parent() || info_ptr->parent()->recoveryOnly() ||
        info_ptr->parent()->inspectionOnly() || !visible(state, *info_ptr->parent()))
        throw CLegacyException("invalid contextual runtime definition or parent");
    for (const auto& other_ptr : state.m_classes)
        if (other_ptr->name().m_programmatic == info_ptr->name().m_programmatic ||
            other_ptr->name().m_human == info_ptr->name().m_human)
            throw CLegacyException("duplicate contextual class name");
    validate_metadata(info_ptr->m_metadata, MetadataTarget::CLASS_DEFINITION,
                      info_ptr->name().m_programmatic, true);
    info_ptr->validatePropertyMetadata(true);
    info_ptr->validateRuntimeDefinition();
    auto owner_ptr = memory::share(std::move(info_ptr));
    owner_ptr->m_pLocalOwner = owner_ptr;
    for (const auto& parent_ptr : state.m_classes)
        if (parent_ptr.get() == owner_ptr->parent())
            owner_ptr->m_pLocalParent = parent_ptr;
    auto* descriptor_ptr = owner_ptr.get();
    owner_ptr->m_factory = [descriptor_ptr, factory = std::move(factory)] {
        return factory(*descriptor_ptr);
    };
    state.m_classes.push_back(owner_ptr);
    owner_ptr->m_bPublished = true;
    return *owner_ptr;
}
inline const CClassInfo&
CAssetContext::addClass(std::unique_ptr<CClassInfo> info_ptr,
                        std::function<std::unique_ptr<CObject>(const CClassInfo&)> factory) {
    requireIdle();
    requireMutable();
    return addClass(*m_pState, std::move(info_ptr), std::move(factory));
}
inline void CContext::selectCompatibility(const CClassInfo& cls,
                                          CCompatibilityProfile profile) const {
    requireAssetRead();
    knowledge().m_pAssetContext->requireMutable();
    CAssetContext::selectProfile(*m_assetReadState.m_pState, cls, std::move(profile));
}
inline const CClassInfo& CContext::addCompatibilityClass(
    std::unique_ptr<CClassInfo> info_ptr,
    std::function<std::unique_ptr<CObject>(const CClassInfo&)> factory) const {
    requireAssetRead();
    knowledge().m_pAssetContext->requireMutable();
    return CAssetContext::addClass(*m_assetReadState.m_pState, std::move(info_ptr),
                                   std::move(factory));
}
inline const CClassInfo& detail::CAssetClassBatch::addClass(
    std::unique_ptr<CClassInfo> info_ptr,
    std::function<std::unique_ptr<CObject>(const CClassInfo&)> factory) {
    if (m_bCommitted)
        throw CLegacyException("asset class batch already committed");
    return CAssetContext::addClass(m_staged, std::move(info_ptr), std::move(factory));
}
inline bool CContext::classVisible(const CClassInfo& cls) const {
    if (!knowledge().m_pAssetContext)
        return true;
    return CAssetContext::visible(m_assetReadState.m_pState
                                      ? *m_assetReadState.m_pState
                                      : *knowledge().m_pAssetContext->m_pState,
                                  cls);
}
inline const CCompatibilityProfile* CContext::selectedProfile(const CClassInfo& cls) const {
    if (knowledge().m_pAssetContext) {
        if (compatibilityMode() == CompatibilityMode::STRICT)
            return nullptr;
        const auto& profiles = m_assetReadState.m_pState
                                   ? m_assetReadState.m_pState->m_profiles
                                   : knowledge().m_pAssetContext->m_pState->m_profiles;
        if (auto i = profiles.find(&cls); i != profiles.end())
            return i->second.get();
        return nullptr;
    }
    if (auto i = knowledge().m_profiles.find(&cls); i != knowledge().m_profiles.end())
        return &cls.profile(i->second);
    return nullptr;
}
inline void CSerializationOptions::select(const CClassInfo& cls, std::string name) {
    if (knowledge().m_pAssetContext) {
        knowledge().m_pAssetContext->select(cls, std::move(name));
        return;
    }
    (void)cls.profile(name);
    knowledge().m_profiles[&cls] = std::move(name);
}
inline void CContext::select(const CClassInfo& cls, std::string name) {
    if (knowledge().m_pAssetContext && m_assetReadState.m_pState)
        selectCompatibility(cls, std::move(name));
    else
        m_options.select(cls, std::move(name));
}
namespace detail {
// Object-body hooks use the same exactly-once contract as framed values.
template <class Hook, class Reflected> void reflected_body(Hook&& hook, Reflected&& reflected) {
    checked_continuation(std::forward<Hook>(hook), std::forward<Reflected>(reflected));
}

/// The effective description is composed base-to-derived. A selected shim
/// is authoritative; permissive recovery must not substitute a native body.
inline bool has_selected_profile(const CClassInfo& cls, const CContext& c) {
    for (auto cls_ptr = &cls; cls_ptr; cls_ptr = cls_ptr->parent())
        if (c.selectedProfile(*cls_ptr))
            return true;
    return false;
}

/// A selected native property or custom migration field; descriptors outlive the operation.
struct CBoundField {
    const CProperty* m_pProperty;
    const CSerializedField* m_pAdapter;
    std::string_view m_name;
    const CCompatibilityProfile* m_pTranslationProfile = nullptr;
    const CCompatibilityProfile* m_pProfile = nullptr;

    const CType& type() const {
        return m_pAdapter ? *m_pAdapter->m_pType : m_pProperty->fieldType();
    }
};
inline memory::Vector<CBoundField> fields(const CClassInfo& cls, const CContext& c) {
    auto result = cls.parent() ? fields(*cls.parent(), c) : memory::Vector<CBoundField>{};
    if (auto profile_ptr = c.selectedProfile(cls)) {
        for (auto& f : profile_ptr->m_fields) {
            if (f.m_customWrite)
                result.push_back({nullptr, &f, f.m_human,
                                  profile_ptr->m_pTranslation ? profile_ptr : nullptr,
                                  profile_ptr});
            else
                result.push_back(
                    {&cls.property(f.m_property), nullptr, f.m_human, nullptr, profile_ptr});
        }
    } else
        for (auto& p : cls.ownProperties())
            result.push_back({&p, nullptr, p.name().m_human});
    for (std::size_t i = 0; i < result.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (result[i].m_name == result[j].m_name)
                throw CLegacyException("conflicting serialized field names");
    return result;
}
/// One private source object per participating class translation, in base-to-
/// derived profile order. Native publication occurs only after body parsing.
class CTranslationSources {
    struct CEntry {
        const CCompatibilityProfile* m_pProfile;
        std::unique_ptr<CObject> m_pSource;
    };
    memory::Vector<CEntry> m_sources;

    template <class Factory> void prepare(const CCompatibilityProfile& profile, Factory factory) {
        for (auto& entry : m_sources)
            if (entry.m_pProfile == &profile)
                return;
        auto source_ptr = factory(*profile.m_pTranslation);
        if (!source_ptr)
            throw CLegacyException("class translation returned no source object");
        m_sources.push_back({&profile, std::move(source_ptr)});
    }

public:
    void prepareRead(const CCompatibilityProfile& profile) {
        prepare(profile,
                [](const CClassTranslation& translation) { return translation.m_createSource(); });
    }
    void prepareWrite(const CCompatibilityProfile& profile, const CObject& native) {
        prepare(profile, [&](const CClassTranslation& translation) {
            return translation.m_projectSource(native);
        });
    }
    CObject& source(const CCompatibilityProfile& profile) const {
        for (auto& entry : m_sources)
            if (entry.m_pProfile == &profile)
                return *entry.m_pSource;
        throw CLegacyException("missing class translation source object");
    }
    void apply(CObject& native) const {
        for (auto& entry : m_sources)
            entry.m_pProfile->m_pTranslation->m_applySource(native, *entry.m_pSource);
    }
};
/// Field names in profile order, including inherited fields.
inline memory::Vector<memory::String> field_schema(const memory::Vector<CBoundField>& fields) {
    memory::Vector<memory::String> result;
    for (const auto& field : fields)
        result.emplace_back(field.m_name);
    return result;
}
/// Native names are reserved even when a migration profile omits a property.
inline bool declared_property_name(const CClassInfo& cls, std::string_view name) {
    for (auto property_ptr : cls.properties())
        if (property_ptr->name().m_programmatic == name || property_ptr->name().m_human == name)
            return true;
    return false;
}
// Avoid copying potentially large graph identity maps for ordinary formats.
inline std::optional<CContext> field_context(const CFormat& f, const CContext& c,
                                             const CClassInfo& owner, const CBoundField& field) {
    if (!f.m_pSequenceItemPrefixWrite && !f.m_pSequenceItemPrefixRead &&
        !f.m_pSequenceBeginContextWrite && !f.m_pSequenceBeginContextRead &&
        !f.m_pTreeClassContextWrite && !f.m_pTreeClassContextRead && !f.m_pTreeParametersWrite &&
        !f.m_pTreeConstructRead && !f.m_pTreeEmbeddedParametersRead && !f.m_pTreeBodyWrite &&
        !f.m_pTreeBodyRead && !f.m_pFieldPayloadWrite && !f.m_pFieldPayloadRead &&
        !c.policy().m_resolveInvalidBinaryBoolean)
        return std::nullopt;
    return c.atField({&owner, field.m_pProperty, &field.type(), field.m_name, 0});
}
} // namespace detail
} // namespace lo6rs::serialization
