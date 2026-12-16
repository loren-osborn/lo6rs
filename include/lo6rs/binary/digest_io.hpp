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
[[nodiscard]] inline CResult<std::monostate>
write_digest_record_impl(std::ostream& out, const CDigestEvidence& evidence, const CContext& c,
                         CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"write Binary digest evidence"});
    const auto limit = std::min(c.limits().m_maxString, c.limits().m_maxGraphBytes);
    // Validate both parts before emitting any bytes.
    for (const auto* part : {&evidence.m_algorithm, &evidence.m_digest})
        if (part->empty() || part->size() > limit || part->size() > UINT32_MAX)
            LO6RS_FAIL(context, CError("invalid binary digest evidence extent"));
    for (const auto* part : {&evidence.m_algorithm, &evidence.m_digest}) {
        const auto length =
            detail::write_fixed_impl(out, static_cast<std::uint32_t>(part->size()), context);
        if (length.encounteredError())
            return length;
        const auto payload = detail::write_bytes_impl(out, *part, context);
        if (payload.encounteredError())
            return payload;
    }
    return std::monostate{};
}
[[nodiscard]] inline CResult<std::monostate>
write_digest_evidence_impl(std::ostream& out, const CStreamDigest& algorithm,
                           std::string_view candidate, const CContext& c,
                           CCallStackDebugContext& context) {
    const auto evidence = stream_detail::make_digest_evidence_impl(algorithm, candidate, context);
    if (evidence.encounteredError())
        return CResult<std::monostate>::propagateFailure(evidence);
    return write_digest_record_impl(out, evidence.value(), c, context);
}
/// Read structurally valid evidence, without claiming a candidate was verified.
[[nodiscard]] inline CResult<CDigestEvidence>
read_digest_record_impl(std::istream& in, const CStreamDigest& algorithm, const CContext& c,
                        CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"read Binary digest evidence"});
    const auto limit = std::min(c.limits().m_maxString, c.limits().m_maxGraphBytes);
    auto part = [&]() -> CResult<std::string> {
        const auto length = detail::read_fixed_impl<std::uint32_t>(in, context);
        if (length.encounteredError())
            return CResult<std::string>::propagateFailure(length);
        return bytes_read_impl(in, length.value(), limit, context);
    };
    auto name = part();
    if (name.encounteredError())
        return CResult<CDigestEvidence>::propagateFailure(name);
    auto digest = part();
    if (digest.encounteredError())
        return CResult<CDigestEvidence>::propagateFailure(digest);
    if (digest.value().empty() || algorithm.identity().empty() ||
        name.value() != algorithm.identity())
        LO6RS_FAIL(context, CError("invalid binary digest evidence or wrong algorithm"));
    return CDigestEvidence{::lo6rs::detail::take_fresh_success(std::move(name)),
                           ::lo6rs::detail::take_fresh_success(std::move(digest))};
}
/// Verify the explicitly selected algorithm against the candidate; never
/// resolve a digest implementation from a document-supplied identifier.
[[nodiscard]] inline CResult<CDigestEvidence>
read_verified_digest_impl(std::istream& in, const CStreamDigest& algorithm,
                          std::string_view candidate, const CContext& c,
                          CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"verify Binary schema digest"});
    const auto evidence = read_digest_record_impl(in, algorithm, c, context);
    if (evidence.encounteredError())
        return evidence;
    if (verify_digest(algorithm, evidence.value(), candidate) != DigestVerification::MATCH)
        LO6RS_FAIL(context, CError("binary schema digest mismatch"));
    return evidence;
}
#if LO6RS_HAS_EXCEPTIONS
// Transitional configured Binary callers still consume legacy errors.
/// @exceptionsonly
inline void write_digest_record(std::ostream& out, const CDigestEvidence& evidence,
                                const CContext& c) {
    CCallStackDebugContext context;
    (void)detail::legacy_result_value(write_digest_record_impl(out, evidence, c, context));
}
/// @exceptionsonly
inline void write_digest_evidence(std::ostream& out, const CStreamDigest& algorithm,
                                  std::string_view candidate, const CContext& c) {
    CCallStackDebugContext context;
    (void)detail::legacy_result_value(
        write_digest_evidence_impl(out, algorithm, candidate, c, context));
}
/// @exceptionsonly
inline CDigestEvidence read_digest_record(std::istream& in, const CStreamDigest& algorithm,
                                          const CContext& c) {
    CCallStackDebugContext context;
    return detail::legacy_result_value(read_digest_record_impl(in, algorithm, c, context));
}
/// @exceptionsonly
inline CDigestEvidence read_verified_digest(std::istream& in, const CStreamDigest& algorithm,
                                            std::string_view candidate, const CContext& c) {
    CCallStackDebugContext context;
    return detail::legacy_result_value(
        read_verified_digest_impl(in, algorithm, candidate, c, context));
}
#endif
} // namespace lo6rs::serialization::binary_detail
