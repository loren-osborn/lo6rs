/** @file
 * @brief Result-native strict and permissive policy validation before reconstruction.
 */
#pragma once
#include <lo6rs/formats/context.hpp>

namespace lo6rs::serialization::detail {
inline CResult<const CContext*> strict_read_options_impl(const CContext& options,
                                                         CCallStackDebugContext& ctx) {
    CCallStackDebugContext::CFrame frame(ctx, {"strict reconstruction options"});
    if (options.knowledge().m_pAssetContext &&
        options.knowledge().m_pAssetContext->ceiling() != CompatibilityMode::STRICT)
        LO6RS_FAIL(
            ctx,
            CError(ErrorCode::INVALID_COMPATIBILITY_PROFILE,
                   "strict read requires a strict-only asset context; use the context-aware read"));
    if (options.policy().m_unknownClasses != UnknownClassPolicy::REJECT ||
        options.policy().m_unknownFields != UnknownFieldPolicy::REJECT ||
        options.policy().m_unknownFallback != UnknownFieldPolicy::REJECT ||
        options.policy().m_bPromoteUnknownProperties ||
        options.policy().m_bAllowBinaryKnownFieldMismatch ||
        options.policy().m_resolveInvalidBinaryBoolean)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_COMPATIBILITY_PROFILE,
                               "strict reconstruction does not accept recovery options"));
    return &options;
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline const CContext& strict_read_options(const CContext& options) {
    CCallStackDebugContext ctx;
    return *legacy_result_value(strict_read_options_impl(options, ctx));
}
#endif
inline CResult<CContext> permissive_policy_impl(const CContext& options,
                                                CCallStackDebugContext& ctx) {
    CCallStackDebugContext::CFrame frame(ctx, {"permissive reconstruction options"});
    if (options.knowledge().m_pAssetContext) {
        if (options.compatibilityMode() != CompatibilityMode::PERMISSIVE)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_COMPATIBILITY_PROFILE,
                                   "permissive read requires a permissive asset context"));
        return options;
    }
    CContext c = options;
    c.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
    c.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
    c.policy().m_bAllowBinaryKnownFieldMismatch = true;
    return c;
}
} // namespace lo6rs::serialization::detail
