/** @file
 * @brief Bounded digest coverage over explicitly ordered borrowed byte regions.
 */
#pragma once
#include <lo6rs/formats/context.hpp>
#include <lo6rs/stream/byte_regions.hpp>
#include <lo6rs/stream/checksums.hpp>
#include <algorithm>
#include <span>

namespace lo6rs::serialization {
/// A borrowed source buffer and checked selection within it. The application
/// must keep the source alive and unchanged throughout the digest operation.
struct CByteDigestRegion {
    std::string_view m_source;
    CByteRegionSpec m_region;
};
namespace stream_detail {
inline std::string gather_digest_regions(std::span<const CByteDigestRegion> regions,
                                         const CContext& c) {
    if (regions.size() > c.limits().m_maxCollection)
        throw CError("digest region count exceeds limit");
    std::string bytes;
    const auto limit =
        std::min({c.limits().m_maxGraphBytes, c.limits().m_maxBlobBytes, bytes.max_size()});
    std::size_t total = 0;
    // Validate every selection and the aggregate size before allocating staging storage.
    for (const auto& entry : regions) {
        const auto region = checked_byte_region(entry.m_source, entry.m_region);
        if (region.size() > limit - total)
            throw CError("digest region coverage exceeds byte limit");
        total += region.size();
    }
    bytes.reserve(total);
    for (const auto& entry : regions)
        bytes.append(checked_byte_region(entry.m_source, entry.m_region));
    return bytes;
}
} // namespace stream_detail
/// Digest the selected bytes in the supplied order, without adding separators,
/// region lengths or source identities. Repeated and overlapping ranges are
/// included each time. Coverage staging honors collection, graph and blob limits.
inline CDigestEvidence make_region_digest_evidence(const CStreamDigest& algorithm,
                                                   std::span<const CByteDigestRegion> regions,
                                                   const CContext& c = {}) {
    return make_digest_evidence(algorithm, stream_detail::gather_digest_regions(regions, c));
}
/// Verify explicit selected coverage using the existing digest evidence contract.
/// A wrong algorithm is reported without accessing the candidate regions.
inline DigestVerification verify_region_digest(const CStreamDigest& algorithm,
                                               const CDigestEvidence& evidence,
                                               std::span<const CByteDigestRegion> regions,
                                               const CContext& c = {}) {
    if (algorithm.identity().empty() || algorithm.identity() != evidence.m_algorithm)
        return DigestVerification::WRONG_ALGORITHM;
    return verify_digest(algorithm, evidence, stream_detail::gather_digest_regions(regions, c));
}
} // namespace lo6rs::serialization
