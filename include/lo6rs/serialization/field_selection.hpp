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
inline CResult<std::monostate> CAssetContext::selectProfileImpl(CState& state,
                                                                const CClassInfo& cls,
                                                                CCompatibilityProfile profile,
                                                                CCallStackDebugContext& ctx) {
    if (state.m_mode == CompatibilityMode::STRICT || !visible(state, cls))
        LO6RS_FAIL(
            ctx,
            CError("strict asset context or invisible class cannot select compatibility profiles"));
    const auto valid = cls.validateProfileImpl(profile, ctx);
    if (valid.encounteredError())
        return valid;
    if (state.m_profiles.contains(&cls))
        LO6RS_FAIL(ctx, CError("asset context already has a class profile"));
    state.m_profiles.emplace(CClassReference(&cls),
                             memory::make_shared<CCompatibilityProfile>(std::move(profile)));
    return std::monostate{};
}
inline CResult<std::monostate> CAssetContext::selectProfileImpl(CState& state,
                                                                const CClassInfo& cls,
                                                                std::string name,
                                                                CCallStackDebugContext& ctx) {
    if (auto it = state.m_profiles.find(&cls); it != state.m_profiles.end()) {
        if (it->second->m_name.m_programmatic == std::string_view(name))
            return std::monostate{};
        LO6RS_FAIL(ctx, CError("asset context already has a different class profile"));
    }
    const auto profile = cls.profileImpl(name, ctx);
    if (profile.encounteredError())
        return CResult<std::monostate>::propagateFailure(profile);
    return selectProfileImpl(state, cls, *profile.value(), ctx);
}
inline CResult<std::monostate> CAssetContext::selectImpl(const CClassInfo& cls, std::string name,
                                                         CCallStackDebugContext& ctx) {
    const auto idle = checkIdle(ctx);
    if (idle.encounteredError())
        return idle;
    const auto writable = checkMutable(ctx);
    if (writable.encounteredError())
        return writable;
    return selectProfileImpl(*m_pState, cls, std::move(name), ctx);
}
inline CResult<std::monostate> CAssetContext::selectImpl(const CClassInfo& cls,
                                                         CCompatibilityProfile profile,
                                                         CCallStackDebugContext& ctx) {
    const auto idle = checkIdle(ctx);
    if (idle.encounteredError())
        return idle;
    const auto writable = checkMutable(ctx);
    if (writable.encounteredError())
        return writable;
    return selectProfileImpl(*m_pState, cls, std::move(profile), ctx);
}
inline CResult<std::monostate> CAssetContext::trySelect(const CClassInfo& cls, std::string name) {
    CCallStackDebugContext ctx;
    return selectImpl(cls, std::move(name), ctx);
}
inline CResult<std::monostate> CAssetContext::trySelect(const CClassInfo& cls,
                                                        CCompatibilityProfile profile) {
    CCallStackDebugContext ctx;
    return selectImpl(cls, std::move(profile), ctx);
}
#if LO6RS_HAS_EXCEPTIONS
namespace detail {
/// @exceptionsonly
inline void legacy_profile_status(CResult<std::monostate> result) {
    if (const auto* err = result.getError()) {
        if (err->code() == ErrorCode::UNKNOWN_COMPATIBILITY_PROFILE)
            throw std::out_of_range(err->what());
        if (err->code() == ErrorCode::INVALID_COMPATIBILITY_PROFILE ||
            err->code() == ErrorCode::INVALID_REFLECTION_NAME)
            throw std::invalid_argument(err->what());
    }
    (void)legacy_result_value(std::move(result));
}
} // namespace detail
inline void CAssetContext::select(const CClassInfo& cls, std::string name) {
    detail::legacy_profile_status(trySelect(cls, std::move(name)));
}
inline void CAssetContext::select(const CClassInfo& cls, CCompatibilityProfile profile) {
    detail::legacy_profile_status(trySelect(cls, std::move(profile)));
}
#endif
inline CResult<const CClassInfo*>
CAssetContext::addClassImpl(CState& state, std::unique_ptr<CClassInfo> info_ptr,
                            std::function<std::unique_ptr<CObject>(const CClassInfo&)> factory,
                            CCallStackDebugContext& ctx, bool allow_legacy_bool) {
    using Result = CResult<const CClassInfo*>;
    CCallStackDebugContext::CFrame frame(
        ctx, {"publish contextual class",
              {},
              {},
              info_ptr ? std::string(info_ptr->name().m_programmatic) : std::string{}});
    auto check_definition = [&]() -> CResult<std::monostate> {
        if (state.m_mode == CompatibilityMode::STRICT || !info_ptr || !factory ||
            info_ptr->isPublished() || info_ptr->nativeDefinition() || info_ptr->recoveryOnly() ||
            info_ptr->inspectionOnly() || !info_ptr->parent() ||
            info_ptr->parent()->recoveryOnly() || info_ptr->parent()->inspectionOnly() ||
            !visible(state, *info_ptr->parent()))
            LO6RS_FAIL(ctx, CError("invalid contextual runtime definition or parent"));
        for (const auto& other_ptr : state.m_classes)
            if (other_ptr->name().m_programmatic == info_ptr->name().m_programmatic ||
                other_ptr->name().m_human == info_ptr->name().m_human)
                LO6RS_FAIL(ctx, CError(ErrorCode::DUPLICATE_CLASS_NAME,
                                       "duplicate contextual class name"));
        return std::monostate{};
    };
    auto valid = check_definition();
    if (valid.encounteredError())
        return Result::propagateFailure(valid);
    auto staged = info_ptr->preparePublicationImpl(metadata_schema(), true, ctx, allow_legacy_bool);
    if (staged.encounteredError())
        return Result::propagateFailure(staged);
    const auto rechecked = check_definition();
    if (rechecked.encounteredError())
        return Result::propagateFailure(rechecked);
    auto owner_ptr = memory::share(std::move(info_ptr));
    owner_ptr->m_pLocalOwner = owner_ptr;
    for (const auto& parent_ptr : state.m_classes)
        if (parent_ptr.get() == owner_ptr->parent())
            owner_ptr->m_pLocalParent = parent_ptr;
    auto* descriptor_ptr = owner_ptr.get();
    owner_ptr->m_factory = [descriptor_ptr, factory = std::move(factory)] {
        return factory(*descriptor_ptr);
    };
    owner_ptr->publishMetadata(lo6rs::detail::take_fresh_success(std::move(staged)));
    state.m_classes.push_back(owner_ptr);
    owner_ptr->m_bPublished = true;
    return descriptor_ptr;
}
inline CResult<const CClassInfo*>
CAssetContext::tryAddClass(std::unique_ptr<CClassInfo> info_ptr,
                           std::function<std::unique_ptr<CObject>(const CClassInfo&)> factory) {
    CCallStackDebugContext ctx;
    const auto idle = checkIdle(ctx);
    if (idle.encounteredError())
        return CResult<const CClassInfo*>::propagateFailure(idle);
    const auto writable = checkMutable(ctx);
    if (writable.encounteredError())
        return CResult<const CClassInfo*>::propagateFailure(writable);
    return addClassImpl(*m_pState, std::move(info_ptr), std::move(factory), ctx, false);
}
#if LO6RS_HAS_EXCEPTIONS
namespace detail {
/// @exceptionsonly
inline const CClassInfo& legacy_contextual_class(CResult<const CClassInfo*> result) {
    if (const auto* error_ptr = result.getError()) {
        // Legacy metadata and runtime-definition validation had distinct
        // invalid_argument catches. Context/visibility failures remain legacy I/O errors.
        if (error_ptr->code() != ErrorCode::DUPLICATE_CLASS_NAME &&
            error_ptr->code() != ErrorCode::UNSPECIFIED)
            throw std::invalid_argument(result.describeError());
    }
    return *legacy_result_value(std::move(result));
}
} // namespace detail
inline const CClassInfo&
CAssetContext::addClass(CState& state, std::unique_ptr<CClassInfo> info_ptr,
                        std::function<std::unique_ptr<CObject>(const CClassInfo&)> factory) {
    CCallStackDebugContext ctx;
    return detail::legacy_contextual_class(
        addClassImpl(state, std::move(info_ptr), std::move(factory), ctx, true));
}
inline const CClassInfo&
CAssetContext::addClass(std::unique_ptr<CClassInfo> info_ptr,
                        std::function<std::unique_ptr<CObject>(const CClassInfo&)> factory) {
    requireIdle();
    requireMutable();
    return addClass(*m_pState, std::move(info_ptr), std::move(factory));
}
#endif
inline CResult<std::monostate>
CContext::selectCompatibilityImpl(const CClassInfo& cls, std::string name,
                                  CCallStackDebugContext& ctx) const {
    if (!hasActiveAssetRead())
        LO6RS_FAIL(ctx, CError("compatibility changes require an active asset read"));
    const auto writable = knowledge().m_pAssetContext->checkMutable(ctx);
    if (writable.encounteredError())
        return writable;
    return CAssetContext::selectProfileImpl(*m_assetReadState.m_pState, cls, std::move(name), ctx);
}
inline CResult<std::monostate>
CContext::selectCompatibilityImpl(const CClassInfo& cls, CCompatibilityProfile profile,
                                  CCallStackDebugContext& ctx) const {
    if (!hasActiveAssetRead())
        LO6RS_FAIL(ctx, CError("compatibility changes require an active asset read"));
    const auto writable = knowledge().m_pAssetContext->checkMutable(ctx);
    if (writable.encounteredError())
        return writable;
    return CAssetContext::selectProfileImpl(*m_assetReadState.m_pState, cls, std::move(profile),
                                            ctx);
}
inline CResult<std::monostate> CContext::trySelectCompatibility(const CClassInfo& cls,
                                                                std::string name) const {
    CCallStackDebugContext ctx;
    return selectCompatibilityImpl(cls, std::move(name), ctx);
}
inline CResult<std::monostate>
CContext::trySelectCompatibility(const CClassInfo& cls, CCompatibilityProfile profile) const {
    CCallStackDebugContext ctx;
    return selectCompatibilityImpl(cls, std::move(profile), ctx);
}
#if LO6RS_HAS_EXCEPTIONS
inline void CContext::selectCompatibility(const CClassInfo& cls, std::string name) const {
    detail::legacy_profile_status(trySelectCompatibility(cls, std::move(name)));
}
inline void CContext::selectCompatibility(const CClassInfo& cls,
                                          CCompatibilityProfile profile) const {
    detail::legacy_profile_status(trySelectCompatibility(cls, std::move(profile)));
}
#endif
inline CResult<const CClassInfo*> CContext::addCompatibilityClassImpl(
    std::unique_ptr<CClassInfo> info_ptr,
    std::function<std::unique_ptr<CObject>(const CClassInfo&)> factory, CCallStackDebugContext& ctx,
    bool allow_legacy_bool) const {
    if (!hasActiveAssetRead())
        LO6RS_FAIL(ctx, CError("compatibility changes require an active asset read"));
    const auto writable = knowledge().m_pAssetContext->checkMutable(ctx);
    if (writable.encounteredError())
        return CResult<const CClassInfo*>::propagateFailure(writable);
    return CAssetContext::addClassImpl(*m_assetReadState.m_pState, std::move(info_ptr),
                                       std::move(factory), ctx, allow_legacy_bool);
}
inline CResult<const CClassInfo*> CContext::tryAddCompatibilityClass(
    std::unique_ptr<CClassInfo> info_ptr,
    std::function<std::unique_ptr<CObject>(const CClassInfo&)> factory) const {
    CCallStackDebugContext ctx;
    return addCompatibilityClassImpl(std::move(info_ptr), std::move(factory), ctx);
}
#if LO6RS_HAS_EXCEPTIONS
inline const CClassInfo& CContext::addCompatibilityClass(
    std::unique_ptr<CClassInfo> info_ptr,
    std::function<std::unique_ptr<CObject>(const CClassInfo&)> factory) const {
    CCallStackDebugContext ctx;
    return detail::legacy_contextual_class(
        addCompatibilityClassImpl(std::move(info_ptr), std::move(factory), ctx, true));
}
#endif
inline CResult<const CClassInfo*> detail::CAssetClassBatch::addClassImpl(
    std::unique_ptr<CClassInfo> info_ptr,
    std::function<std::unique_ptr<CObject>(const CClassInfo&)> factory, CCallStackDebugContext& ctx,
    bool allow_legacy) {
    if (m_bCommitted)
        LO6RS_FAIL(ctx, CError("asset class batch already committed"));
    return CAssetContext::addClassImpl(m_staged, std::move(info_ptr), std::move(factory), ctx,
                                       allow_legacy);
}
inline bool CContext::classVisible(const CClassInfo& cls) const {
    if (!knowledge().m_pAssetContext)
        return true;
    return CAssetContext::visible(m_assetReadState.m_pState
                                      ? *m_assetReadState.m_pState
                                      : *knowledge().m_pAssetContext->m_pState,
                                  cls);
}
inline CResult<const CCompatibilityProfile*>
CContext::selectedProfileImpl(const CClassInfo& cls, CCallStackDebugContext& ctx) const {
    if (knowledge().m_pAssetContext) {
        if (compatibilityMode() == CompatibilityMode::STRICT)
            return static_cast<const CCompatibilityProfile*>(nullptr);
        const auto& profiles = m_assetReadState.m_pState
                                   ? m_assetReadState.m_pState->m_profiles
                                   : knowledge().m_pAssetContext->m_pState->m_profiles;
        if (auto i = profiles.find(&cls); i != profiles.end())
            return i->second.get();
        return static_cast<const CCompatibilityProfile*>(nullptr);
    }
    if (auto i = knowledge().m_profiles.find(CClassReference(&cls));
        i != knowledge().m_profiles.end())
        return cls.profileImpl(i->second, ctx);
    return static_cast<const CCompatibilityProfile*>(nullptr);
}
inline CResult<std::monostate> CSerializationOptions::selectImpl(const CClassInfo& cls,
                                                                 std::string name,
                                                                 CCallStackDebugContext& ctx) {
    if (knowledge().m_pAssetContext)
        return knowledge().m_pAssetContext->selectImpl(cls, std::move(name), ctx);
    const auto profile = cls.profileImpl(name, ctx);
    if (profile.encounteredError())
        return CResult<std::monostate>::propagateFailure(profile);
    knowledge().m_profiles[CClassReference(&cls)] = std::move(name);
    return std::monostate{};
}
inline CResult<std::monostate> CSerializationOptions::trySelect(const CClassInfo& cls,
                                                                std::string name) {
    CCallStackDebugContext ctx;
    return selectImpl(cls, std::move(name), ctx);
}
inline CResult<std::monostate> CContext::selectImpl(const CClassInfo& cls, std::string name,
                                                    CCallStackDebugContext& ctx) {
    if (knowledge().m_pAssetContext && m_assetReadState.m_pState)
        return selectCompatibilityImpl(cls, std::move(name), ctx);
    return m_options.selectImpl(cls, std::move(name), ctx);
}
inline CResult<std::monostate> CContext::trySelect(const CClassInfo& cls, std::string name) {
    CCallStackDebugContext ctx;
    return selectImpl(cls, std::move(name), ctx);
}
#if LO6RS_HAS_EXCEPTIONS
inline const CCompatibilityProfile* CContext::selectedProfile(const CClassInfo& cls) const {
    CCallStackDebugContext ctx;
    const auto result = selectedProfileImpl(cls, ctx);
    if (result.encounteredError())
        throw std::out_of_range(result.getError()->what());
    return result.value();
}
inline void CSerializationOptions::select(const CClassInfo& cls, std::string name) {
    detail::legacy_profile_status(trySelect(cls, std::move(name)));
}
inline void CContext::select(const CClassInfo& cls, std::string name) {
    detail::legacy_profile_status(trySelect(cls, std::move(name)));
}
#endif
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
inline CResult<memory::Vector<CBoundField>> fieldsImpl(const CClassInfo& cls, const CContext& c,
                                                       CCallStackDebugContext& ctx) {
    using Result = CResult<memory::Vector<CBoundField>>;
    memory::Vector<CBoundField> result;
    if (cls.parent()) {
        auto inherited = fieldsImpl(*cls.parent(), c, ctx);
        if (inherited.encounteredError())
            return inherited;
        result = lo6rs::detail::take_fresh_success(std::move(inherited));
    }
    const auto profile = c.selectedProfileImpl(cls, ctx);
    if (profile.encounteredError())
        return Result::propagateFailure(profile);
    if (const auto* profile_ptr = profile.value()) {
        for (auto& f : profile_ptr->m_fields) {
            if (f.m_customWrite)
                result.push_back({nullptr, &f, f.m_human,
                                  profile_ptr->m_pTranslation ? profile_ptr : nullptr,
                                  profile_ptr});
            else {
                const auto property = cls.propertyImpl(f.m_property, ctx);
                if (property.encounteredError())
                    return Result::propagateFailure(property);
                result.push_back({property.value(), nullptr, f.m_human, nullptr, profile_ptr});
            }
        }
    } else
        for (auto& p : cls.ownProperties())
            result.push_back({&p, nullptr, p.name().m_human});
    for (std::size_t i = 0; i < result.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (result[i].m_name == result[j].m_name)
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_COMPATIBILITY_PROFILE,
                                       "conflicting serialized field names"));
    return result;
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline memory::Vector<CBoundField> fields(const CClassInfo& cls, const CContext& c) {
    CCallStackDebugContext ctx;
    return legacy_result_value(fieldsImpl(cls, c, ctx));
}
#endif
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
