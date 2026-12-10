/** @file
 * @brief Opt-in bounded structural bodies for definite native embedded objects.
 */
#pragma once
#include <lo6rs/formats/registry.hpp>
#include <lo6rs/binary/layouts.hpp>

namespace lo6rs::serialization {
/// False means ordinary native reflection was selected, not a failed decode.
class CBinaryInlineBodyDispatch {
public:
    virtual ~CBinaryInlineBodyDispatch() = default;
    virtual const CFormat& grammar() const noexcept = 0;
    /// Dictionary contexts require stable physical schema evidence.
    virtual bool usesSchemaDescriptions() const noexcept = 0;
    virtual std::optional<CBinaryTypeLayout> describeClass(const CClassInfo&) const = 0;
    virtual bool write(std::ostream&, const CObject&, const CContext&) const = 0;
    virtual bool read(std::istream&, CObject&, const CContext&) const = 0;
};
namespace detail {
inline void require_binary_inline_options(const CContext& c) {
    if (!c.m_pBinaryInlineBodies)
        return;
    if (c.m_pTextClassBodies || c.m_bStructuralTextDocumentBody ||
        c.m_unknownClasses != UnknownClassPolicy::REJECT ||
        c.m_unknownFields != UnknownFieldPolicy::REJECT ||
        c.m_unknownFallback != UnknownFieldPolicy::REJECT || c.m_bPromoteUnknownProperties ||
        c.m_bAllowBinaryKnownFieldMismatch || c.m_pAssetContext || !c.m_profiles.empty() ||
        c.m_observeObjectLayout ||
        ((c.hasIdentityBindings() || c.hasTraversalServices()) && !c.m_observeStructuralEmbedded))
        throw CError("bounded binary inline selection requires strict object options and a "
                     "qualified traversal observer");
}
// Only document-local traversal sessions may add observers or identity services.
inline void require_binary_inline_fresh(const CContext& c) {
    if (c.m_pBinaryInlineBodies &&
        (c.hasIdentityBindings() || c.hasTraversalServices() || c.m_observeStructuralEmbedded))
        throw CError("bounded binary inline selection requires independent document options");
}
inline void require_binary_inline_format(const CFormat& f, const CContext& c) {
    if (!c.m_pBinaryInlineBodies)
        return;
    require_binary_inline_options(c);
    if (&f != &c.m_pBinaryInlineBodies->grammar())
        throw CError("bounded binary inline selection requires its selected grammar");
}
} // namespace detail
} // namespace lo6rs::serialization
