/** @file
 * @brief Opt-in native Text object-body dispatch, separate from document identity.
 */
#pragma once
#include <lo6rs/formats/registry.hpp>
#include <lo6rs/formats/text_names.hpp>

namespace lo6rs::serialization {
/// Immutable synchronous body-selection service installed by a registry snapshot.
/// False means an explicitly selected ordinary body, not a failed specialized read.
class CTextClassBodyDispatch {
public:
    virtual ~CTextClassBodyDispatch() = default;
    virtual bool write(std::ostream&, const CObject&, const CContext&) const = 0;
    virtual bool read(std::istream&, CObject&, const CContext&, const std::function<void()>&,
                      const std::function<void()>&) const = 0;
};
namespace detail {
// Initial integration is deliberately restricted to strict native Text.
// Unknown-layout recovery and profile translations require their own body contract.
inline void require_text_body_options(const CContext& c) {
    if (!detail::context_execution(c).m_pTextClassBodies)
        return;
    if (detail::context_execution(c).m_pBinaryInlineBodies ||
        c.policy().m_unknownClasses != UnknownClassPolicy::REJECT ||
        c.policy().m_unknownFields != UnknownFieldPolicy::REJECT ||
        c.policy().m_unknownFallback != UnknownFieldPolicy::REJECT ||
        c.policy().m_bPromoteUnknownProperties || c.knowledge().m_pAssetContext ||
        !c.knowledge().m_profiles.empty() || detail::context_execution(c).m_observeObjectLayout ||
        c.hasRepresentationServices() ||
        detail::context_execution(c).m_bStructuralTextDocumentBody ||
        ((c.hasIdentityBindings() || c.hasTraversalServices()) &&
         !detail::context_execution(c).m_observeStructuralEmbedded))
        throw CLegacyException("class body selection requires strict native Text without recovery or "
                     "external identity services");
}
inline void require_text_body_format(const CFormat& f, const CContext& c) {
    if (!detail::context_execution(c).m_pTextClassBodies)
        return;
    require_text_body_options(c);
    if (&f != &format<CText>())
        throw CLegacyException("class body selection requires native Text");
}
// Definite values accept an omitted name, a canonical name or the existing
// exact native Text label. This does not introduce global factory aliases.
inline void read_known_text_class_name(std::istream& in, std::string_view programmatic,
                                       std::string_view human, const CContext& c) {
    const auto name = optional_text_name(in, c.limits().m_maxString);
    if (name && std::string_view(*name) != programmatic && std::string_view(*name) != human)
        throw CLegacyException("incompatible embedded Text class");
}
// At an exhausted open-ended byte budget, an optional suffix must not be
// mistaken for absence. Inspect only the next byte; do not consume it. An
// explicit extent supplied by the enclosing operation remains authoritative.
inline void require_text_extension_boundary(std::istream& in, std::size_t remaining) {
    if (remaining)
        return;
    const auto ch = in.rdbuf()->sgetc();
    if (ch != std::char_traits<char>::eof() &&
        (ch == '+' || std::use_facet<std::ctype<char>>(in.getloc())
                          .is(std::ctype_base::space, static_cast<char>(ch))))
        throw CLegacyException("Text byte budget exhausted before optional extension boundary");
}
} // namespace detail
} // namespace lo6rs::serialization
