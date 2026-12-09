/** @file
 * @brief Opt-in native Text object-body dispatch, separate from document identity.
 */
#pragma once
#include <lo6rs/formats/registry.hpp>

namespace lo6rs::serialization {
/// Immutable synchronous body-selection service installed by a registry snapshot.
/// False means an explicitly selected ordinary body, not a failed specialized read.
class CTextClassBodyDispatch {
public:
    virtual ~CTextClassBodyDispatch() = default;
    virtual bool write(std::ostream&, const CObject&, const CContext&) const = 0;
    virtual bool read(std::istream&, CObject&, const CContext&,
                      const std::function<void()>&, const std::function<void()>&) const = 0;
};
namespace detail {
// Initial integration is deliberately restricted to strict native Text.
// Unknown-layout recovery and profile translations require their own body contract.
inline void require_text_body_options(const CContext& c) {
    if (!c.m_pTextClassBodies)
        return;
    if (c.m_unknownClasses != UnknownClassPolicy::REJECT ||
        c.m_unknownFields != UnknownFieldPolicy::REJECT ||
        c.m_unknownFallback != UnknownFieldPolicy::REJECT || c.m_bPromoteUnknownProperties ||
        c.m_pAssetContext || !c.m_profiles.empty() || c.hasIdentityBindings() ||
        c.m_observeObjectLayout || c.hasRepresentationServices() || c.m_bStructuralTextDocumentBody ||
        c.m_discoverObject || c.m_resolveObject || c.m_readGraphReference || c.m_writeOpaqueGraphReference)
        throw CError("class body selection requires strict native Text without recovery or identity services");
}
inline void require_text_body_format(const CFormat& f, const CContext& c) {
    if (!c.m_pTextClassBodies)
        return;
    require_text_body_options(c);
    if (&f != &format<CText>())
        throw CError("class body selection requires native Text");
}
} // namespace detail
} // namespace lo6rs::serialization
