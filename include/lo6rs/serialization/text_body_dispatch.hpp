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
inline CResult<std::monostate> require_text_body_options_impl(const CContext& c,
                                                              CCallStackDebugContext& ctx) {
    if (!detail::context_execution(c).m_pTextClassBodies)
        return std::monostate{};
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
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                               "class body selection requires strict native Text without recovery "
                               "or external identity services"));
    return std::monostate{};
}
inline CResult<std::monostate> require_text_body_format_impl(const CFormat& f, const CContext& c,
                                                             CCallStackDebugContext& ctx) {
    if (!detail::context_execution(c).m_pTextClassBodies)
        return std::monostate{};
    auto checked = require_text_body_options_impl(c, ctx);
    if (checked.encounteredError())
        return checked;
    if (&f != &format<CText>())
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                               "class body selection requires native Text"));
    return std::monostate{};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline void require_text_body_options(const CContext& c) {
    CCallStackDebugContext ctx;
    (void)legacy_result_value(require_text_body_options_impl(c, ctx));
}
/// @exceptionsonly
inline void require_text_body_format(const CFormat& f, const CContext& c) {
    CCallStackDebugContext ctx;
    (void)legacy_result_value(require_text_body_format_impl(f, c, ctx));
}
#endif // LO6RS_HAS_EXCEPTIONS
// Definite values accept an omitted name, a canonical name or the existing
// exact native Text label. This does not introduce global factory aliases.
inline CResult<std::monostate> read_known_text_class_name_impl(std::istream& in,
                                                               std::string_view programmatic,
                                                               std::string_view human,
                                                               const CContext& c,
                                                               CCallStackDebugContext& ctx) {
    CCallStackDebugContext::CFrame frame(ctx, {"read embedded Text class name"});
    const auto name = read_text_name<false>(in, c.limits().m_maxString, ctx);
    if (name.encounteredError())
        return CResult<std::monostate>::propagateFailure(name);
    if (name.value() && std::string_view(*name.value()) != programmatic &&
        std::string_view(*name.value()) != human)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                               "incompatible embedded Text class"));
    return std::monostate{};
}
// At an exhausted open-ended byte budget, an optional suffix must not be
// mistaken for absence. Inspect only the next byte; do not consume it.
inline CResult<std::monostate> require_text_extension_boundary_impl(std::istream& in,
                                                                    std::size_t remaining,
                                                                    CCallStackDebugContext& ctx) {
    if (remaining)
        return std::monostate{};
    if (!in.rdbuf())
        LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE, "missing Text extension source"));
    int ch{};
    if (!text_name_buffer_read(*in.rdbuf(), ch, false))
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::INPUT_FAILURE, "Text extension boundary lookahead failed"));
    if (ch != std::char_traits<char>::eof() &&
        (ch == '+' || std::use_facet<std::ctype<char>>(in.getloc())
                          .is(std::ctype_base::space, static_cast<char>(ch))))
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                               "Text byte budget exhausted before optional extension boundary"));
    return std::monostate{};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline void read_known_text_class_name(std::istream& in, std::string_view programmatic,
                                       std::string_view human, const CContext& c) {
    CCallStackDebugContext ctx;
    (void)legacy_result_value(read_known_text_class_name_impl(in, programmatic, human, c, ctx));
}
/// @exceptionsonly
inline void require_text_extension_boundary(std::istream& in, std::size_t remaining) {
    CCallStackDebugContext ctx;
    (void)legacy_result_value(require_text_extension_boundary_impl(in, remaining, ctx));
}
#endif // LO6RS_HAS_EXCEPTIONS
} // namespace detail
} // namespace lo6rs::serialization
