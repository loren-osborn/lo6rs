/** @file
 * @brief Borrowed, checked byte subregions with explicit offset and extent units.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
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
inline std::string_view checked_byte_region(std::string_view containing, CByteRegionSpec spec) {
    if (!spec.m_offsetUnitBytes || !spec.m_extentUnitBytes || !spec.m_alignmentBytes ||
        spec.m_baseBytes > containing.size())
        throw CError("invalid byte region specification");
    if (spec.m_offset > (containing.size() - spec.m_baseBytes) / spec.m_offsetUnitBytes)
        throw CError("byte region offset outside containing extent");
    const auto offset = spec.m_baseBytes + spec.m_offset * spec.m_offsetUnitBytes;
    if (offset % spec.m_alignmentBytes)
        throw CError("misaligned byte region offset");
    if (spec.m_extent > (containing.size() - offset) / spec.m_extentUnitBytes)
        throw CError("byte region exceeds containing extent");
    return containing.substr(offset, spec.m_extent * spec.m_extentUnitBytes);
}
} // namespace lo6rs::serialization
