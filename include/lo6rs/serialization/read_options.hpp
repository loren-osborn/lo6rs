/** @file
 * @brief Strict and permissive reconstruction policy entry contracts.
 */
#pragma once
#include <lo6rs/reflection.hpp>

namespace lo6rs::serialization::detail {
inline const CContext& strict_read_options(const CContext& options) {
    if (options.unknown_classes != UnknownClassPolicy::REJECT ||
        options.m_unknownFields != UnknownFieldPolicy::REJECT ||
        options.m_unknownFallback != UnknownFieldPolicy::REJECT ||
        options.m_promoteUnknownProperties)
        throw CError("strict reconstruction does not accept recovery options");
    return options;
}
template <class... Bases> CContext permissive_read_options(const CContext& options) {
    (::lo6rs::detail::require_unknown_factory<Bases>(), ...);
    CContext c = options;
    c.unknown_classes = UnknownClassPolicy::PRESERVE;
    c.m_unknownFields = UnknownFieldPolicy::PRESERVE;
    return c;
}
} // namespace lo6rs::serialization::detail
