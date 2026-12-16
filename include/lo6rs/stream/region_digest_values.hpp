/** @file
 * @brief Result-first bounded digest coverage independent of reflection/session state.
 */
#pragma once
#include <lo6rs/formats/limits.hpp>
#include <lo6rs/stream/byte_regions.hpp>
#include <lo6rs/stream/checksums.hpp>
#include <algorithm>
#include <span>

namespace lo6rs::serialization {
/// Borrowed source and selection, valid for the synchronous digest operation.
struct CByteDigestRegion {
    std::string_view m_source;
    CByteRegionSpec m_region;
};
namespace stream_detail {
inline CResult<std::string> gather_digest_regions_impl(std::span<const CByteDigestRegion> regions,
                                                       const CSerializationLimits& limits,
                                                       CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"gather digest regions"});
    if (regions.size() > limits.m_maxCollection)
        LO6RS_FAIL(context,
                   CError(ErrorCode::DIGEST_REGION_LIMIT, "digest region count exceeds limit"));
    std::string bytes;
    const auto limit = std::min({limits.m_maxGraphBytes, limits.m_maxBlobBytes, bytes.max_size()});
    std::size_t total = 0;
    // Validate all ranges and aggregate size before allocating a staging buffer.
    for (const auto& entry : regions) {
        auto region = byte_region_impl(entry.m_source, entry.m_region, context);
        if (region.encounteredError())
            return CResult<std::string>::propagateFailure(region);
        if (region.value().size() > limit - total)
            LO6RS_FAIL(context, CError(ErrorCode::DIGEST_REGION_LIMIT,
                                       "digest region coverage exceeds byte limit"));
        total += region.value().size();
    }
    bytes.reserve(total);
    for (const auto& entry : regions) {
        // Already checked; sources and specifications remain borrowed and unchanged.
        const auto offset =
            entry.m_region.m_baseBytes + entry.m_region.m_offset * entry.m_region.m_offsetUnitBytes;
        bytes.append(entry.m_source.substr(offset, entry.m_region.m_extent *
                                                       entry.m_region.m_extentUnitBytes));
    }
    return bytes;
}
inline CResult<CDigestEvidence> make_region_digest_impl(const CStreamDigest& algorithm,
                                                        std::span<const CByteDigestRegion> regions,
                                                        const CSerializationLimits& limits,
                                                        CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"make region digest evidence"});
    auto bytes = gather_digest_regions_impl(regions, limits, context);
    if (bytes.encounteredError())
        return CResult<CDigestEvidence>::propagateFailure(bytes);
    return make_digest_evidence_impl(algorithm, bytes.value(), context);
}
inline CResult<DigestVerification>
verify_region_digest_impl(const CStreamDigest& algorithm, const CDigestEvidence& evidence,
                          std::span<const CByteDigestRegion> regions,
                          const CSerializationLimits& limits, CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"verify region digest evidence"});
    if (algorithm.identity().empty() || algorithm.identity() != evidence.m_algorithm)
        return DigestVerification::WRONG_ALGORITHM;
    auto bytes = gather_digest_regions_impl(regions, limits, context);
    if (bytes.encounteredError())
        return CResult<DigestVerification>::propagateFailure(bytes);
    return verify_digest(algorithm, evidence, bytes.value());
}
} // namespace stream_detail
/// Concatenate selected regions in order, including repeated/overlapping selections.
/// No separators or inferred extents; the caller retains source ownership.
[[nodiscard]] inline CResult<CDigestEvidence>
tryMakeRegionDigestEvidence(const CStreamDigest& algorithm,
                            std::span<const CByteDigestRegion> regions,
                            const CSerializationLimits& limits = {}) {
    CCallStackDebugContext context;
    return stream_detail::make_region_digest_impl(algorithm, regions, limits, context);
}
/// Mismatch and wrong algorithm are successful query outcomes, not failures.
[[nodiscard]] inline CResult<DigestVerification>
tryVerifyRegionDigest(const CStreamDigest& algorithm, const CDigestEvidence& evidence,
                      std::span<const CByteDigestRegion> regions,
                      const CSerializationLimits& limits = {}) {
    CCallStackDebugContext context;
    return stream_detail::verify_region_digest_impl(algorithm, evidence, regions, limits, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
inline CDigestEvidence makeRegionDigestEvidence(const CStreamDigest& algorithm,
                                                std::span<const CByteDigestRegion> regions,
                                                const CSerializationLimits& limits = {}) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return ::lo6rs::detail::take_fresh_success(
        stream_detail::make_region_digest_impl(algorithm, regions, limits, context));
}
/// @throwingoptin
inline DigestVerification verifyRegionDigest(const CStreamDigest& algorithm,
                                             const CDigestEvidence& evidence,
                                             std::span<const CByteDigestRegion> regions,
                                             const CSerializationLimits& limits = {}) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return ::lo6rs::detail::take_fresh_success(
        stream_detail::verify_region_digest_impl(algorithm, evidence, regions, limits, context));
}
#endif
} // namespace lo6rs::serialization
