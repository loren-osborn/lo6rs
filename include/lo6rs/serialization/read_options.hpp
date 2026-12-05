/** @file
 * @brief Strict and permissive reconstruction policy entry contracts.
 */
#pragma once
#include <lo6rs/reflection.hpp>

namespace lo6rs::serialization::detail {
inline const CContext& strict_read_options(const CContext& options) {
    if (options.m_unknownClasses != UnknownClassPolicy::REJECT ||
        options.m_unknownFields != UnknownFieldPolicy::REJECT ||
        options.m_unknownFallback != UnknownFieldPolicy::REJECT ||
        options.m_bPromoteUnknownProperties)
        throw CError("strict reconstruction does not accept recovery options");
    return options;
}
template <class... Bases> CContext permissive_read_options(const CContext& options) {
    (::lo6rs::detail::require_unknown_factory<Bases>(), ...);
    CContext c = options;
    c.m_unknownClasses = UnknownClassPolicy::PRESERVE;
    c.m_unknownFields = UnknownFieldPolicy::PRESERVE;
    return c;
}
} // namespace lo6rs::serialization::detail
