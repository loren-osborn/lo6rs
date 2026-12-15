#include <lo6rs/stream/wire_reconciliation.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
template <class F> void rejects(F action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected reconciliation rejection");
}
void snapshots() {
    auto digest_ptr = crc32_digest();
    CReconciliationSnapshot::Entries entries{{"z", "last"},
                                             {"", "empty"},
                                             {"A", "first"},
                                             {"a", "lower"},
                                             {std::string(1, static_cast<char>(0x80)), "high"},
                                             {"a,b\"", "quoted"}};
    CReconciliationSnapshot snapshot(entries, digest_ptr);
    const auto& sorted = snapshot.entries();
    check(sorted[0].m_key.empty() && sorted[1].m_key == "A" && sorted[2].m_key == "a" &&
              sorted[3].m_key == "a,b\"" && sorted[4].m_key == "z" &&
              sorted[5].m_key == entries[4].m_key,
          "not unsigned-byte lexical order");
    std::reverse(entries.begin(), entries.end());
    CReconciliationSnapshot reordered(entries, digest_ptr);
    check(snapshot.evidence() == reordered.evidence(), "native order affected canonical evidence");
    entries[1].m_value += '\0';
    CReconciliationSnapshot changed(entries, digest_ptr);
    check(snapshot.evidence() != changed.evidence(), "changed value did not affect evidence");
    check(snapshot.fingerprint({"A", "z"}) == changed.fingerprint({"A", "z"}),
          "excluded endpoint changed range fingerprint");
    rejects([&] { (void)snapshot.fingerprint({"z", "A"}); });
    rejects([&] { (void)CReconciliationSnapshot({{"x", "1"}, {"x", "2"}}, digest_ptr); });
    rejects([&] { (void)CReconciliationSnapshot(entries, {}); });
    CReconciliationLimits limits;
    limits.m_maxEntries = 1;
    rejects([&] { (void)CReconciliationSnapshot(entries, digest_ptr, limits); });
    limits.m_maxEntries = 100;
    limits.m_maxBytes = 12;
    rejects([&] { (void)CReconciliationSnapshot(entries, digest_ptr, limits); });
}
void subdivision() {
    CReconciliationSnapshot::Entries entries;
    for (int i = 0; i < 63; ++i)
        entries.push_back({std::to_string(100 + i), "v"});
    CReconciliationSnapshot authority(entries, crc32_digest());
    entries.erase(entries.begin() + 15);
    entries[22].m_value = "changed";
    entries.push_back({"150a", "surplus"});
    CReconciliationSnapshot receiver(entries, crc32_digest());
    const auto query = authority.query({});
    check(query.m_pivots.size() == 7, "expected seven pivots");
    for (std::size_t i = 0; i < 7; ++i)
        check(query.m_pivots[i].m_key == std::to_string(107 + 8 * i), "unbalanced pivots");
    auto expected = authority.answer(query);
    auto reply = receiver.answer(query);
    check(reply.m_ranges.size() == 8 && reply.m_matches.size() == 7, "wrong answer arity");
    check(!reply.m_matches[1] && !reply.m_matches[2], "missing or changed pivots not found");
    check(reply.m_ranges[0] == expected.m_ranges[0] && reply.m_ranges[6] != expected.m_ranges[6],
          "surplus entry not detected in authoritative range");
    auto bad = query;
    bad.m_pivots[1].m_key = bad.m_pivots[0].m_key;
    rejects([&] { (void)receiver.answer(bad); });
    bad = query;
    bad.m_range.m_lower = "140";
    rejects([&] { (void)receiver.answer(bad); });
    auto small = authority.query({"100", "104"});
    check(small.m_pivots.size() == 3 && authority.answer(small).m_ranges.size() == 4,
          "small range should enumerate all keys");
    check(authority.query({"999", {}}).m_pivots.empty(), "empty range should have no pivots");
}
} // namespace
int main() try {
    snapshots();
    subdivision();
    std::cout << "Wire reconciliation snapshot PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
