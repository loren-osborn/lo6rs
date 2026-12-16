/** @file
 * @brief Result-native independent opaque-value parsing through a physical format descriptor.
 */
#pragma once
#include <lo6rs/formats/field_dispatch.hpp>
#include <sstream>

namespace lo6rs::serialization::detail {
/// Capture a value without publishing partial data. The descriptor is supplied
/// by the caller; format-inventory authorization belongs to the higher layer.
/// Synthetic field boundaries use the format's ordinary (default-context)
/// grammar, just as the original independent value parser did.
inline CResult<CGenericValue> parse_generic_value_impl(std::string_view value, const CFormat& f,
                                                       const CContext& c,
                                                       CCallStackDebugContext& ctx) {
    using Result = CResult<CGenericValue>;
    CCallStackDebugContext::CFrame frame(ctx, {"parse independent opaque value"});
    if (!f.m_pResultGeneric || !f.m_pResultFields)
        LO6RS_FAIL(ctx, CError("generic fields unavailable for result-native format"));
    if (value.size() > c.limits().m_maxString)
        LO6RS_FAIL(ctx, CError("opaque value byte limit exceeded"));
    std::ostringstream framed;
    auto bytes = write_bytes_impl(framed, value, ctx);
    if (bytes.encounteredError())
        return Result::propagateFailure(bytes);
    const CContext framing;
    auto suffix = object_field_end_write_impl(framed, f, framing, ctx);
    if (suffix.encounteredError())
        return Result::propagateFailure(suffix);
    std::istringstream in(framed.str());
    auto parsed = f.m_pResultGeneric->m_pRead(in, c, ctx);
    if (parsed.encounteredError())
        return parsed;
    auto end = object_field_end_read_impl(in, f, framing, ctx);
    if (end.encounteredError())
        return Result::propagateFailure(end);
    auto complete = f.m_pResultGeneric->m_pComplete(in, ctx);
    if (complete.encounteredError())
        return Result::propagateFailure(complete);
    if (!complete.value())
        LO6RS_FAIL(ctx, CError("trailing generic value input"));
    return parsed;
}
} // namespace lo6rs::serialization::detail
