#include <lo6rs/stream/region_checksums.hpp>
#include <array>
#include <iostream>
#include <source_location>

namespace lo6rs_test_region_checksum {
using namespace lo6rs::serialization;
namespace {
void check(bool condition, std::source_location where = std::source_location::current()) {
    if (!condition)
        throw std::runtime_error("region checksum check failed at " + std::to_string(where.line()));
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected region checksum rejection");
}
void selectedCoverage() {
    const auto crc_ptr = crc32_digest();
    const auto adler_ptr = adler32_digest();
    std::string first = "--456--123--";
    std::string second = "x789y";
    const std::array<CByteDigestRegion, 3> regions{
        {{first, {7, 3}}, {first, {2, 3}}, {second, {1, 3}}}};
    CContext c;
    c.limits().m_maxGraphBytes = 9;
    c.limits().m_maxCollection = 3;
    const auto evidence = make_region_digest_evidence(*crc_ptr, regions, c);
    check(evidence.m_digest == std::string("\xcb\xf4\x39\x26", 4));
    check(make_region_digest_evidence(*adler_ptr, regions, c).m_digest ==
          std::string("\x09\x1e\x01\xde", 4));
    check(verify_region_digest(*crc_ptr, evidence, regions, c) == DigestVerification::MATCH);
    check(verify_region_digest(*adler_ptr, evidence, regions, c) ==
          DigestVerification::WRONG_ALGORITHM);
    first[0] = '!';
    check(verify_region_digest(*crc_ptr, evidence, regions, c) == DigestVerification::MATCH);
    second[2] = 'X';
    check(verify_region_digest(*crc_ptr, evidence, regions, c) == DigestVerification::MISMATCH);
    second[2] = '8';
    auto reordered = regions;
    std::swap(reordered[0], reordered[1]);
    check(verify_region_digest(*crc_ptr, evidence, reordered, c) == DigestVerification::MISMATCH);
    auto bad = regions;
    bad[2].m_region.m_extent = second.size();
    rejects([&] { (void)make_region_digest_evidence(*crc_ptr, bad, c); });
    rejects([&] { (void)verify_region_digest(*crc_ptr, evidence, bad, c); });
    --c.limits().m_maxGraphBytes;
    rejects([&] { (void)make_region_digest_evidence(*crc_ptr, regions, c); });
    ++c.limits().m_maxGraphBytes;
    --c.limits().m_maxCollection;
    rejects([&] { (void)make_region_digest_evidence(*crc_ptr, regions, c); });
    c.limits().m_maxCollection = 3;
    c.limits().m_maxBlobBytes = 8;
    rejects([&] { (void)make_region_digest_evidence(*crc_ptr, regions, c); });
}
void repetitionAndEmpty() {
    const auto crc_ptr = crc32_digest();
    const std::array<CByteDigestRegion, 4> regions{
        {{"abcd", {0, 2}}, {"abcd", {1, 2}}, {"abcd", {0, 2}}, {"abcd", {4, 0}}}};
    const CContext c;
    check(make_region_digest_evidence(*crc_ptr, regions, c).m_digest ==
          std::string("\x95\x7c\x49\x12", 4));
    auto empty = c;
    empty.limits().m_maxBlobBytes = 0;
    empty.limits().m_maxGraphBytes = 0;
    empty.limits().m_maxCollection = 0;
    check(make_region_digest_evidence(*crc_ptr, {}, empty).m_digest == std::string(4, '\0'));
    const std::array<CByteDigestRegion, 1> end{{{"abc", {3, 0}}}};
    empty.limits().m_maxCollection = 1;
    check(make_region_digest_evidence(*crc_ptr, end, empty).m_digest == std::string(4, '\0'));
    auto invalid = end;
    invalid[0].m_region.m_offset = 4;
    rejects([&] { (void)make_region_digest_evidence(*crc_ptr, invalid, empty); });
    invalid = end;
    invalid[0].m_region.m_extentUnitBytes = 0;
    rejects([&] { (void)make_region_digest_evidence(*crc_ptr, invalid, empty); });
}
} // namespace
int run() {
    try {
        selectedCoverage();
        repetitionAndEmpty();
        std::cout << "selected region checksum tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}

} // namespace lo6rs_test_region_checksum

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_region_checksum::run();
}
#endif
