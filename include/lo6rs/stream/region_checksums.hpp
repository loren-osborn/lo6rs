/** @file
 * @brief Legacy session adapters for bounded ordered region digest evidence.
 */
#pragma once
#include <lo6rs/stream/region_digest_values.hpp>
#if LO6RS_HAS_EXCEPTIONS
#include <lo6rs/formats/context.hpp>
namespace lo6rs::serialization {
/// Transitional callers use the same result-first implementation and limits.
/// @exceptionsonly
inline CDigestEvidence make_region_digest_evidence(const CStreamDigest& algorithm,
                                                   std::span<const CByteDigestRegion> regions,
                                                   const CContext& c = {}) {
    return detail::legacy_result_value(tryMakeRegionDigestEvidence(algorithm, regions, c.limits()));
}
/// @exceptionsonly
inline DigestVerification verify_region_digest(const CStreamDigest& algorithm,
                                               const CDigestEvidence& evidence,
                                               std::span<const CByteDigestRegion> regions,
                                               const CContext& c = {}) {
    return detail::legacy_result_value(
        tryVerifyRegionDigest(algorithm, evidence, regions, c.limits()));
}
} // namespace lo6rs::serialization
#endif
