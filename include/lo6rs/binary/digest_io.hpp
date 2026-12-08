/** @file
 * @brief Independent bootstrap encoding of Binary schema verification evidence.
 */
#pragma once
#include <lo6rs/binary/io.hpp>
#include <lo6rs/stream/checksums.hpp>
#include <algorithm>

namespace lo6rs::serialization::binary_detail {
/// Evidence is two fixed little-endian uint32-length byte strings, independent
/// of the document's dictionaries. Scope is fixed by the enclosing field.
inline void write_digest_evidence(std::ostream& out, const CStreamDigest& algorithm,
                                  std::string_view candidate, const CContext& c) {
    const auto evidence = make_digest_evidence(algorithm, candidate);
    const auto limit = std::min(c.m_maxString, c.m_maxGraphBytes);
    for (const auto* part : {&evidence.m_algorithm, &evidence.m_digest}) {
        if (part->empty() || part->size() > limit || part->size() > UINT32_MAX)
            throw CError("invalid binary digest evidence extent");
        detail::fixed_write(out, static_cast<std::uint32_t>(part->size()));
        detail::literal(out, *part);
    }
    if (!out)
        throw CError("binary digest evidence write failed");
}
/// Verify the explicitly selected algorithm against the candidate; never
/// resolve a digest implementation from a document-supplied identifier.
inline CDigestEvidence read_verified_digest(std::istream& in, const CStreamDigest& algorithm,
                                            std::string_view candidate, const CContext& c) {
    const auto limit = std::min(c.m_maxString, c.m_maxGraphBytes);
    auto part = [&] { return bytes_read(in, detail::fixed_read<std::uint32_t>(in), limit); };
    CDigestEvidence evidence{part(), part()};
    if (evidence.m_digest.empty() || verify_digest(algorithm, evidence, candidate) != DigestVerification::MATCH)
        throw CError("binary schema digest mismatch or wrong algorithm");
    return evidence;
}
} // namespace lo6rs::serialization::binary_detail
