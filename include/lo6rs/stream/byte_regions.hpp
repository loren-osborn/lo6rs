/** @file
 * @brief Borrowed, checked byte subregions with explicit offset and extent units.
 */
#pragma once
#include <lo6rs/failure_reporting.hpp>
#include <cstddef>
#include <string_view>

namespace lo6rs::serialization {
/** Nonnegative offset and extent expressed in independently configured units.
 * The byte base and alignment are relative to the containing region's start.
 * A width of one denotes byte units; larger widths denote fixed-size elements.
 */
struct CByteRegionSpec {
    std::size_t m_offset, m_extent;
    std::size_t m_offsetUnitBytes = 1, m_extentUnitBytes = 1;
    std::size_t m_baseBytes = 0, m_alignmentBytes = 1;
};

/** Select an exact borrowed subregion; the caller owns the source lifetime.
 * Repeated, overlapping and nonmonotonic selections are independent and
 * legitimate. Empty regions may start at the end. No inferred lengths,
 * bit offsets, negative offsets or ownership/alias policy is implied.
 * Check bounds before multiplication and addition, including empty regions.
 */
namespace stream_detail {
inline CResult<std::string_view> byte_region_impl(std::string_view containing, CByteRegionSpec spec,
                                                  CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"select byte region"});
    if (!spec.m_offsetUnitBytes || !spec.m_extentUnitBytes || !spec.m_alignmentBytes ||
        spec.m_baseBytes > containing.size())
        LO6RS_FAIL(context,
                   CError(ErrorCode::INVALID_BYTE_REGION, "invalid byte region specification"));
    if (spec.m_offset > (containing.size() - spec.m_baseBytes) / spec.m_offsetUnitBytes)
        LO6RS_FAIL(context, CError(ErrorCode::INVALID_BYTE_REGION,
                                   "byte region offset outside containing extent"));
    const auto offset = spec.m_baseBytes + spec.m_offset * spec.m_offsetUnitBytes;
    if (offset % spec.m_alignmentBytes)
        LO6RS_FAIL(context,
                   CError(ErrorCode::INVALID_BYTE_REGION, "misaligned byte region offset"));
    if (spec.m_extent > (containing.size() - offset) / spec.m_extentUnitBytes)
        LO6RS_FAIL(context,
                   CError(ErrorCode::INVALID_BYTE_REGION, "byte region exceeds containing extent"));
    return containing.substr(offset, spec.m_extent * spec.m_extentUnitBytes);
}
} // namespace stream_detail
[[nodiscard]] inline CResult<std::string_view> trySelectByteRegion(std::string_view containing,
                                                                   CByteRegionSpec spec) {
    CCallStackDebugContext context;
    return stream_detail::byte_region_impl(containing, spec, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
inline std::string_view selectByteRegion(std::string_view containing, CByteRegionSpec spec) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return ::lo6rs::detail::take_fresh_success(
        stream_detail::byte_region_impl(containing, spec, context));
}
#endif
#if LO6RS_HAS_EXCEPTIONS
// Transitional callers retain the legacy diagnostic carrier.
/// @exceptionsonly
inline std::string_view checked_byte_region(std::string_view containing, CByteRegionSpec spec) {
    return detail::legacy_result_value(trySelectByteRegion(containing, spec));
}
#endif
} // namespace lo6rs::serialization
