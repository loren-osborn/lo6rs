/** @file
 * @brief Explicit context-local alternate property representation registration.
 */
#pragma once
#include <lo6rs/serialization/recovery_candidates.hpp>
#include <lo6rs/serialization/field_selection.hpp>

namespace lo6rs::serialization {
inline void CAssetContext::allowOverride(CState& state, const CClassInfo& cls,
                                         std::string_view name, TypePtr type_ptr) {
    if (state.m_mode != CompatibilityMode::PERMISSIVE || !visible(state, cls))
        throw CLegacyException("property overrides require a visible class in permissive mode");
    const auto& property = cls.property(name);
    // Registration is trusted, but references/resources and unsupported
    // storage layouts are never probed as independent values.
    const auto depth = CContext{}.limits().m_maxDepth;
    if (!::lo6rs::detail::valid_owned_value_layout(type_ptr) ||
        !detail::value_candidate(*type_ptr, depth) ||
        !detail::value_candidate(property.type(), depth))
        throw std::invalid_argument("property override requires value-only descriptors");
    auto& alternatives = state.m_overrideTypes[CClassReference(&cls)][&property];
    if (property.type().equals(*type_ptr) ||
        std::any_of(alternatives.begin(), alternatives.end(),
                    [&](const auto& prior_ptr) { return prior_ptr->equals(*type_ptr); }))
        throw std::invalid_argument("duplicate property override descriptor");
    alternatives.push_back(std::move(type_ptr));
}
inline void CAssetContext::allowPropertyOverride(const CClassInfo& cls, std::string_view name,
                                                 TypePtr type_ptr) {
    requireIdle();
    requireMutable();
    allowOverride(*m_pState, cls, name, std::move(type_ptr));
}
inline void CContext::allowPropertyOverride(const CClassInfo& cls, std::string_view name,
                                            TypePtr type_ptr) const {
    requireAssetRead();
    knowledge().m_pAssetContext->requireMutable();
    CAssetContext::allowOverride(*m_assetReadState.m_pState, cls, name, std::move(type_ptr));
}
} // namespace lo6rs::serialization
