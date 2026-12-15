/** @file
 * @brief Strict and permissive reconstruction policy entry contracts.
 */
#pragma once
#include <lo6rs/reflection.hpp>

namespace lo6rs::serialization::detail {
inline const CContext& strict_read_options(const CContext& options) {
    if (options.knowledge().m_pAssetContext &&
        options.knowledge().m_pAssetContext->ceiling() != CompatibilityMode::STRICT)
        throw CLegacyException(
            "strict read requires a strict-only asset context; use the context-aware read");
    if (options.policy().m_unknownClasses != UnknownClassPolicy::REJECT ||
        options.policy().m_unknownFields != UnknownFieldPolicy::REJECT ||
        options.policy().m_unknownFallback != UnknownFieldPolicy::REJECT ||
        options.policy().m_bPromoteUnknownProperties ||
        options.policy().m_bAllowBinaryKnownFieldMismatch ||
        options.policy().m_resolveInvalidBinaryBoolean)
        throw CLegacyException("strict reconstruction does not accept recovery options");
    return options;
}
template <class... Bases> CContext permissive_read_options(const CContext& options) {
    (::lo6rs::detail::require_unknown_factory<Bases>(), ...);
    if (options.knowledge().m_pAssetContext) {
        if (options.compatibilityMode() != CompatibilityMode::PERMISSIVE)
            throw CLegacyException("permissive read requires a permissive asset context");
        return options;
    }
    CContext c = options;
    c.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
    c.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
    c.policy().m_bAllowBinaryKnownFieldMismatch = true;
    return c;
}
} // namespace lo6rs::serialization::detail
