#include <lo6rs/stream/checksums.hpp>
#include <iostream>

namespace lo6rs_test_knowledge_checksum {
using namespace lo6rs::serialization;
namespace {
void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
class CTestDigest final : public CStreamDigest {
public:
    std::string_view identity() const noexcept override {
        return "test.length.v1";
    }
    std::string digest(std::string_view bytes) const override {
        return std::to_string(bytes.size());
    }
};
void fingerprints() {
    const auto adler = adler32_digest();
    const auto adler_evidence = make_digest_evidence(*adler, "123456789");
    check(adler_evidence.m_algorithm == "lo6rs.adler32.v1" &&
              adler_evidence.m_digest == std::string("\x09\x1e\x01\xde", 4),
          "Adler32 golden vector");
    check(adler->digest("") == std::string("\0\0\0\1", 4), "empty Adler32");
    check(verify_digest(*adler, adler_evidence, "123456788") == DigestVerification::MISMATCH,
          "incorrect Adler32 accepted");
    const auto crc = crc32_digest();
    const auto evidence = make_digest_evidence(*crc, "123456789");
    check(evidence.m_algorithm == "lo6rs.crc32-iso-hdlc.v1" &&
              evidence.m_digest == std::string("\xcb\xf4\x39\x26", 4),
          "CRC32 golden vector");
    check(crc->digest("") == std::string(4, '\0'), "empty CRC32");
    check(verify_digest(*crc, evidence, "123456789") == DigestVerification::MATCH,
          "correct candidate rejected");
    check(verify_digest(*crc, evidence, "123456788") == DigestVerification::MISMATCH,
          "incorrect candidate accepted");
    check(verify_digest(CTestDigest{}, evidence, "123456789") ==
              DigestVerification::WRONG_ALGORITHM,
          "different algorithm accepted");
    auto malformed = evidence;
    malformed.m_digest.clear();
    check(verify_digest(*crc, malformed, "123456789") == DigestVerification::MISMATCH,
          "empty digest accepted");
    const CTestDigest custom;
    const auto other = make_digest_evidence(custom, "abcd");
    check(verify_digest(custom, other, "efgh") == DigestVerification::MATCH,
          "custom digest must not claim identity beyond its guarantees");
}
} // namespace
int run() try {
    fingerprints();
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}

} // namespace lo6rs_test_knowledge_checksum

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_knowledge_checksum::run();
}
#endif
