/** @file
 * @brief Pluggable byte fingerprints for identification and mismatch detection.
 */
#pragma once
#include <lo6rs/failure_reporting.hpp>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace lo6rs::serialization {
/** A trusted, immutable byte digest implementation. The identity must name
 * the exact algorithm and digest representation, not merely its C++ type.
 * A matching digest is evidence, not proof of equality or authentication.
 */
class CStreamDigest {
public:
    virtual ~CStreamDigest() = default;
    virtual std::string_view identity() const noexcept = 0;
    virtual std::string digest(std::string_view bytes) const = 0;
};
/// Digest bytes and the algorithm which produced them; contains no source data.
struct CDigestEvidence {
    std::string m_algorithm, m_digest;
};
enum class DigestVerification { MATCH, MISMATCH, WRONG_ALGORITHM };
namespace checksum_detail {
class CCRC32 final : public CStreamDigest {
public:
    std::string_view identity() const noexcept override {
        return "lo6rs.crc32-iso-hdlc.v1";
    }
    std::string digest(std::string_view bytes) const override {
        std::uint32_t crc = UINT32_MAX;
        for (const char byte : bytes) {
            crc ^= static_cast<unsigned char>(byte);
            for (unsigned bit = 0; bit < 8; ++bit)
                crc = (crc >> 1) ^ ((crc & 1u) ? UINT32_C(0xedb88320) : 0u);
        }
        crc ^= UINT32_MAX;
        // Fixed network byte order, independent of host endian and char signedness.
        std::string result(4, '\0');
        for (std::size_t i = 0; i < result.size(); ++i)
            result[i] = static_cast<char>((crc >> (8 * (3 - i))) & 0xffu);
        return result;
    }
};
class CAdler32 final : public CStreamDigest {
public:
    std::string_view identity() const noexcept override {
        return "lo6rs.adler32.v1";
    }
    std::string digest(std::string_view bytes) const override {
        std::uint32_t a = 1, b = 0;
        for (const char byte : bytes) {
            a = (a + static_cast<unsigned char>(byte)) % 65521u;
            b = (b + a) % 65521u;
        }
        const auto checksum = (b << 16) | a;
        std::string result(4, '\0');
        for (std::size_t i = 0; i < result.size(); ++i)
            result[i] = static_cast<char>((checksum >> (8 * (3 - i))) & 0xffu);
        return result;
    }
};
} // namespace checksum_detail
/// Provisional CRC-32/ISO-HDLC (four big-endian digest bytes), not a security hash.
inline std::shared_ptr<const CStreamDigest> crc32_digest() {
    static const auto instance = std::make_shared<const checksum_detail::CCRC32>();
    return instance;
}
/// Adler-32 (four big-endian digest bytes), not a security hash.
inline std::shared_ptr<const CStreamDigest> adler32_digest() {
    static const auto instance = std::make_shared<const checksum_detail::CAdler32>();
    return instance;
}
namespace stream_detail {
inline CResult<CDigestEvidence> make_digest_evidence_impl(const CStreamDigest& algorithm,
                                                          std::string_view bytes,
                                                          CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"make digest evidence"});
    if (algorithm.identity().empty())
        LO6RS_FAIL(context, CError(ErrorCode::INVALID_DIGEST_ALGORITHM,
                                   "empty stream digest algorithm identity"));
    return CDigestEvidence{std::string(algorithm.identity()), algorithm.digest(bytes)};
}
} // namespace stream_detail
/// The configured digest implementation is trusted application code; its own
/// exceptions, if any, are not automatically translated by this interface.
[[nodiscard]] inline CResult<CDigestEvidence> tryMakeDigestEvidence(const CStreamDigest& algorithm,
                                                                    std::string_view bytes) {
    CCallStackDebugContext context;
    return stream_detail::make_digest_evidence_impl(algorithm, bytes, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
inline CDigestEvidence makeDigestEvidence(const CStreamDigest& algorithm, std::string_view bytes) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return ::lo6rs::detail::take_fresh_success(
        stream_detail::make_digest_evidence_impl(algorithm, bytes, context));
}
#endif
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline CDigestEvidence make_digest_evidence(const CStreamDigest& algorithm,
                                            std::string_view bytes) {
    return detail::legacy_result_value(tryMakeDigestEvidence(algorithm, bytes));
}
#endif
/// Check candidate bytes under an explicitly selected algorithm. Does not
/// obtain the candidate or promote it to an exact knowledge fact.
inline DigestVerification verify_digest(const CStreamDigest& algorithm,
                                        const CDigestEvidence& evidence,
                                        std::string_view candidate) {
    if (algorithm.identity().empty() || algorithm.identity() != evidence.m_algorithm)
        return DigestVerification::WRONG_ALGORITHM;
    return algorithm.digest(candidate) == evidence.m_digest ? DigestVerification::MATCH
                                                            : DigestVerification::MISMATCH;
}
} // namespace lo6rs::serialization
