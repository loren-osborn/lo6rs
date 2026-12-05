/** @file
 * @brief Strict and permissive reconstruction policy entry contracts.
 */
#pragma once
#include <lo6rs/reflection.hpp>

namespace lo6rs::serialization::detail {
inline const Context& strict_read_options(const Context& options) {
    if (options.unknown_classes != UnknownClassPolicy::REJECT ||
        options.unknown_fields != UnknownFieldPolicy::REJECT ||
        options.unknown_fallback != UnknownFieldPolicy::REJECT ||
        options.promote_unknown_properties)
        throw Error("strict reconstruction does not accept recovery options");
    return options;
}
template <class... Bases> Context permissive_read_options(const Context& options) {
    (::lo6rs::detail::require_unknown_factory<Bases>(), ...);
    Context c = options;
    c.unknown_classes = UnknownClassPolicy::PRESERVE;
    c.unknown_fields = UnknownFieldPolicy::PRESERVE;
    return c;
}
} // namespace lo6rs::serialization::detail
