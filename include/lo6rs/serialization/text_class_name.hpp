/** @file
 * @brief Optional, exact class identification for definite-type Text values.
 */
#pragma once
#include <lo6rs/formats/text_names.hpp>
#include <lo6rs/serialization/field_selection.hpp>

namespace lo6rs::serialization {
/// Enclosing-context policy, not part of the class body layout. An explicit
/// alias denotes only the expected class in this definite-type context; it
/// is not automatically a globally registered factory name. Readers accept
/// the canonical programmatic name, the configured alias, or omission.
struct CTextKnownClassName {
    std::string m_alias;
    bool m_bEmit = false;

    void read(std::istream& in, const CClassInfo& expected, const CContext& c) const {
        if (c.hasRepresentationServices())
            throw CLegacyException("class name envelope requires native Text grammar");
        const auto name = detail::optional_text_name(in, c.limits().m_maxString);
        if (name && std::string_view(*name) != expected.name().m_programmatic &&
            (m_alias.empty() || *name != m_alias))
            throw CLegacyException("embedded Text class name mismatch");
    }
    void write(std::ostream& out, const CClassInfo& expected, const CContext& c) const {
        if (c.hasRepresentationServices())
            throw CLegacyException("class name envelope requires native Text grammar");
        if (m_bEmit)
            detail::text_name_write(out,
                                    m_alias.empty()
                                        ? std::string_view(expected.name().m_programmatic)
                                        : std::string_view(m_alias),
                                    c.limits().m_maxString);
    }
};
} // namespace lo6rs::serialization
