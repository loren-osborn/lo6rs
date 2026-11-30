/** @file
 * @brief Native base constraints and authorization shared by unknown graph and tree classes.
 */
#pragma once
#include <lo6rs/reflection/class_info.hpp>

namespace lo6rs::serialization::detail {
/// A population may narrow to a more specific compatible native base. An explicit
/// hint is authoritative: an incompatible constraint is an error, not a new guess.
inline bool narrow_unknown_base(const CClassInfo*& base, bool hinted,
                                const CClassInfo& expected, std::string_view error,
                                std::string_view name) {
    if (base && base->is_a(expected))
        return false;
    if (hinted || (base && !expected.is_a(*base)))
        throw Error(std::string(error) + std::string(name));
    base = &expected;
    return true;
}
/// A known-class allowlist must explicitly authorize unknown classes as well.
inline bool allow_unknown_class(std::string_view name, const CClassInfo& base,
                                const Context& c) {
    return (!c.allow_graph_class || c.allow_unknown_graph_class) &&
           (!c.allow_unknown_graph_class || c.allow_unknown_graph_class(name, base));
}
} // namespace lo6rs::serialization::detail
