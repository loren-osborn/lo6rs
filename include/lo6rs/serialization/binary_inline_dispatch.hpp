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
inline CResult<std::monostate> require_binary_inline_options_impl(const CContext& c,
                                                                  CCallStackDebugContext& ctx) {
    if (!detail::context_execution(c).m_pBinaryInlineBodies)
        return std::monostate{};
    if (detail::context_execution(c).m_pTextClassBodies ||
        detail::context_execution(c).m_bStructuralTextDocumentBody ||
        c.policy().m_unknownClasses != UnknownClassPolicy::REJECT ||
        c.policy().m_unknownFields != UnknownFieldPolicy::REJECT ||
        c.policy().m_unknownFallback != UnknownFieldPolicy::REJECT ||
        c.policy().m_bPromoteUnknownProperties || c.policy().m_bAllowBinaryKnownFieldMismatch ||
        c.knowledge().m_pAssetContext || !c.knowledge().m_profiles.empty() ||
        detail::context_execution(c).m_observeObjectLayout ||
        ((c.hasIdentityBindings() || c.hasTraversalServices()) &&
         !detail::context_execution(c).m_observeStructuralEmbedded))
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                               "bounded binary inline selection requires strict object options and "
                               "a qualified traversal observer"));
    return std::monostate{};
}
// Only document-local traversal sessions may add observers or identity services.
inline CResult<std::monostate> require_binary_inline_fresh_impl(const CContext& c,
                                                                CCallStackDebugContext& ctx) {
    if (detail::context_execution(c).m_pBinaryInlineBodies &&
        (c.hasIdentityBindings() || c.hasTraversalServices() ||
         detail::context_execution(c).m_observeStructuralEmbedded))
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                          "bounded binary inline selection requires independent document options"));
    return std::monostate{};
}
inline CResult<std::monostate> require_binary_inline_format_impl(const CFormat& f,
                                                                 const CContext& c,
                                                                 CCallStackDebugContext& ctx) {
    if (!detail::context_execution(c).m_pBinaryInlineBodies)
        return std::monostate{};
    auto checked = require_binary_inline_options_impl(c, ctx);
    if (checked.encounteredError())
        return checked;
    if (&f != &detail::context_execution(c).m_pBinaryInlineBodies->grammar())
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                               "bounded binary inline selection requires its selected grammar"));
    return std::monostate{};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline void require_binary_inline_options(const CContext& c) {
    CCallStackDebugContext ctx;
    (void)legacy_result_value(require_binary_inline_options_impl(c, ctx));
}
/// @exceptionsonly
inline void require_binary_inline_fresh(const CContext& c) {
    CCallStackDebugContext ctx;
    (void)legacy_result_value(require_binary_inline_fresh_impl(c, ctx));
}
/// @exceptionsonly
inline void require_binary_inline_format(const CFormat& f, const CContext& c) {
    CCallStackDebugContext ctx;
    (void)legacy_result_value(require_binary_inline_format_impl(f, c, ctx));
}
#endif
} // namespace detail
} // namespace lo6rs::serialization
