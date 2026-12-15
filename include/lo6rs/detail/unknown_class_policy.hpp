/** @file
 * @brief Native base constraints and authorization shared by unknown graph and tree classes.
 */
#pragma once
#include <lo6rs/serialization/field_selection.hpp>

namespace lo6rs::serialization::detail {
/// A population may narrow to a more specific compatible native base. An explicit
/// hint is authoritative: an incompatible constraint is an error, not a new guess.
inline bool narrow_unknown_base(const CClassInfo*& base, bool hinted_bool,
                                const CClassInfo& expected, std::string_view error,
                                std::string_view name) {
    if (base && base->isA(expected))
        return false;
    if (hinted_bool || (base && !expected.isA(*base)))
        throw CLegacyException(std::string(error) + std::string(name));
    base = &expected;
    return true;
}
/// A selected profile is an authoritative class description, not a base for
/// unresolved classes. A known-class allowlist must explicitly authorize
/// unknown classes as well.
inline bool allow_unknown_class(std::string_view name, const CClassInfo& base, const CContext& c) {
    return !has_selected_profile(base, c) &&
           (!c.policy().m_allowGraphClass || c.policy().m_allowUnknownGraphClass) &&
           (!c.policy().m_allowUnknownGraphClass ||
            c.policy().m_allowUnknownGraphClass(name, base));
}
} // namespace lo6rs::serialization::detail
