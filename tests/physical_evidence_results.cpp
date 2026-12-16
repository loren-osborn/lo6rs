#include <lo6rs/formats/numbers.hpp>
#include <lo6rs/stream/region_digest_values.hpp>
#include <array>
#include <cstdlib>
#include <iostream>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition) {
    if (!condition)
        std::abort();
}
void exact_evidence() {
    std::ostringstream out;
    check(tryWriteExactFloat(out, 0.1f).hasValue());
    check(out.str() == "0.100000001490116119384765625");
    out.str("");
    check(tryWriteExactFloat(out, -0.0).hasValue() && out.str() == "-0");
    out.str("");
    check(tryWriteExactFloat(out, std::numeric_limits<double>::denorm_min()).hasValue());
    check(out.str().starts_with("0.") && out.str().size() == 1076 && out.str().back() == '5');
    out.str("");
    check(tryWriteExactFloat(out, std::numeric_limits<double>::max()).hasValue());
    check(out.str().size() == 309 && out.str().find('.') == std::string::npos);
    out.str("");
    auto invalid = tryWriteExactFloat(out, std::numeric_limits<double>::infinity());
    check(invalid.encounteredError() && out.str().empty());
    check(invalid.getError()->code() == ErrorCode::INVALID_EXACT_NUMERIC_EVIDENCE);
    check(invalid.context()->m_operation == "exact numeric evidence");
    check(tryWriteExactFloat(out, std::numeric_limits<float>::quiet_NaN()).encounteredError());
    CCallStackDebugContext context;
    out.iword(serialization::detail::exact_numeric_evidence_slot()) = 1;
    check(serialization::detail::number_write_impl(out, 0.1f, context).hasValue());
    check(out.str() == "0.100000001490116119384765625");
    out.str("");
    out.iword(serialization::detail::exact_numeric_evidence_slot()) = 0;
    check(serialization::detail::number_write_impl(out, 0.1f, context).hasValue());
    check(out.str() == "0.1");
    out.setstate(std::ios::badbit);
    check(tryWriteExactFloat(out, 1.0).encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    bool caught = false;
    try {
        writeExactFloat(out, std::numeric_limits<double>::infinity());
    } catch (const CSpecificException<CError>& e) {
        caught = e.describe() == invalid.describeError();
    }
    check(caught);
#endif
}
class CEmptyDigest final : public CStreamDigest {
public:
    std::string_view identity() const noexcept override {
        return {};
    }
    std::string digest(std::string_view) const override {
        std::abort();
    }
};
void digest_evidence() {
    const auto crc = crc32_digest();
    auto evidence = tryMakeDigestEvidence(*crc, "123456789");
    check(evidence.hasValue() && evidence.value().m_digest == std::string("\xcb\xf4\x39\x26", 4));
    check(tryMakeDigestEvidence(CEmptyDigest{}, "x").getError()->code() ==
          ErrorCode::INVALID_DIGEST_ALGORITHM);
    auto selected = trySelectByteRegion("abcdef", {1, 2, 2, 1, 0, 2});
    check(selected.hasValue() && selected.value() == "cd");
    check(trySelectByteRegion("abcdef", {SIZE_MAX, 0, SIZE_MAX}).encounteredError());
    check(trySelectByteRegion("abcdef", {1, 0, 1, 1, 0, 2}).encounteredError());
    check(trySelectByteRegion("abcdef", {6, 0}).hasValue());
    const std::array<CByteDigestRegion, 3> regions{
        {{"456123", {3, 3}}, {"456123", {0, 3}}, {"789", {0, 3}}}};
    CSerializationLimits limits;
    limits.m_maxCollection = 3;
    limits.m_maxBlobBytes = 9;
    auto combined = tryMakeRegionDigestEvidence(*crc, regions, limits);
    check(combined.hasValue() && combined.value().m_digest == evidence.value().m_digest);
    auto verified = tryVerifyRegionDigest(*crc, combined.value(), regions, limits);
    check(verified.hasValue() && verified.value() == DigestVerification::MATCH);
    auto bad = regions;
    bad.back().m_region.m_extent = 4;
    auto failed = tryVerifyRegionDigest(*crc, combined.value(), bad, limits);
    check(failed.encounteredError() && failed.getError()->code() == ErrorCode::INVALID_BYTE_REGION);
    check(failed.describeError().find(
              "verify region digest evidence: gather digest regions: select byte region") !=
          std::string::npos);
    auto wrong = tryVerifyRegionDigest(*adler32_digest(), combined.value(), bad, limits);
    check(wrong.hasValue() && wrong.value() == DigestVerification::WRONG_ALGORITHM);
    --limits.m_maxBlobBytes;
    check(tryMakeRegionDigestEvidence(*crc, regions, limits).getError()->code() ==
          ErrorCode::DIGEST_REGION_LIMIT);
    --limits.m_maxCollection;
    check(tryMakeRegionDigestEvidence(*crc, regions, limits).getError()->code() ==
          ErrorCode::DIGEST_REGION_LIMIT);
#if LO6RS_ENABLE_EXCEPTIONS
    ++limits.m_maxCollection;
    ++limits.m_maxBlobBytes;
    bool caught = false;
    try {
        (void)verifyRegionDigest(*crc, combined.value(), bad, limits);
    } catch (const CSpecificException<CError>& e) {
        caught = e.describe() == failed.describeError();
    }
    check(caught);
#endif
}
} // namespace
int main() {
    exact_evidence();
    digest_evidence();
    std::cout << "physical evidence results PASS\n";
}
