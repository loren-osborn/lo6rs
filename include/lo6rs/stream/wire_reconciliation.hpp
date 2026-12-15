/** @file
 * @brief Immutable canonical key/value snapshots and batched range reconciliation.
 */
#pragma once
#include <lo6rs/stream/checksums.hpp>
#include <algorithm>
#include <optional>
#include <vector>

namespace lo6rs::serialization {
/// Logical snapshot bounds; independent of any native resource index assignment.
struct CReconciliationLimits {
    std::size_t m_maxEntries = 1u << 20;
    std::size_t m_maxBytes = 64u * 1024u * 1024u;
    std::size_t m_maxField = 16u * 1024u * 1024u;
    std::size_t m_fanout = 8;
    std::size_t m_maxQueries = 1u << 20;
    std::size_t m_maxRounds = 64;
};
/// Key and canonical value bytes, not a physical resource index or native object.
struct CReconciliationEntry {
    std::string m_key, m_value;
    bool operator==(const CReconciliationEntry&) const = default;
};
/// Open lexical interval. An absent bound is unbounded, not an empty key.
struct CReconciliationRange {
    std::optional<std::string> m_lower, m_upper;
    bool operator==(const CReconciliationRange&) const = default;
};
struct CReconciliationPivot {
    std::string m_key, m_digest;
};
struct CReconciliationQuery {
    CReconciliationRange m_range;
    std::vector<CReconciliationPivot> m_pivots;
};
struct CReconciliationAnswer {
    std::vector<std::string> m_ranges;
    std::vector<bool> m_matches;
};
namespace reconciliation_detail {
/// Explicit unsigned-byte order, independent of locale and signed char.
inline bool less(std::string_view a, std::string_view b) {
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                        [](unsigned char x, unsigned char y) { return x < y; });
}
class CCanonicalInput {
    std::string m_bytes;
    std::size_t m_limit;

public:
    explicit CCanonicalInput(std::size_t limit) : m_limit(limit) {}
    void append(std::string_view bytes) {
        if (bytes.size() > m_limit - m_bytes.size())
            throw CLegacyException("reconciliation byte budget exceeded");
        m_bytes.append(bytes);
    }
    void count(std::size_t size) {
        const auto n = static_cast<std::uint64_t>(size);
        char bytes[8];
        for (std::size_t i = 0; i < 8; ++i)
            bytes[i] = static_cast<char>((n >> (8 * (7 - i))) & 0xffu);
        append({bytes, 8});
    }
    void text(std::string_view bytes) {
        count(bytes.size());
        append(bytes);
    }
    std::string_view bytes() const noexcept {
        return m_bytes;
    }
};
inline void validateLimits(const CReconciliationLimits& limits) {
    if (limits.m_fanout < 2 || limits.m_fanout > 64 || !limits.m_maxRounds || !limits.m_maxQueries)
        throw CLegacyException("invalid reconciliation limits");
}
inline std::vector<CReconciliationRange> subranges(const CReconciliationQuery& query) {
    std::vector<CReconciliationRange> result;
    auto lower = query.m_range.m_lower;
    for (const auto& pivot : query.m_pivots) {
        result.push_back({lower, pivot.m_key});
        lower = pivot.m_key;
    }
    result.push_back({lower, query.m_range.m_upper});
    return result;
}
} // namespace reconciliation_detail
/** Canonical ASCIIbetically ordered snapshot. Values may contain arbitrary
 * bytes; key uniqueness, explicit framing and byte limits are enforced.
 * Range evidence hashes cached value digests; whole-snapshot evidence hashes
 * actual canonical values independently. Neither is proof of equality.
 */
class CReconciliationSnapshot {
public:
    using Entries = std::vector<CReconciliationEntry>;

private:
    Entries m_entries;
    std::vector<std::string> m_valueDigests;
    std::shared_ptr<const CStreamDigest> m_pDigest;
    CReconciliationLimits m_limits;
    std::string m_evidence;
    std::string digest(std::string_view bytes) const {
        auto result = m_pDigest->digest(bytes);
        if (result.empty() || result.size() > m_limits.m_maxField ||
            result.size() > m_limits.m_maxBytes)
            throw CLegacyException("invalid reconciliation digest extent");
        return result;
    }
    void field(std::string_view bytes) const {
        if (bytes.size() > m_limits.m_maxField)
            throw CLegacyException("reconciliation field limit exceeded");
    }
    std::size_t lower(std::string_view key) const {
        return static_cast<std::size_t>(std::lower_bound(m_entries.begin(), m_entries.end(), key,
                                                         [](const auto& entry, auto name) {
                                                             return reconciliation_detail::less(
                                                                 entry.m_key, name);
                                                         }) -
                                        m_entries.begin());
    }
    std::size_t upper(std::string_view key) const {
        auto pos = lower(key);
        if (pos < m_entries.size() && m_entries[pos].m_key == key)
            ++pos;
        return pos;
    }
    std::pair<std::size_t, std::size_t> interval(const CReconciliationRange& range) const {
        if (range.m_lower)
            field(*range.m_lower);
        if (range.m_upper)
            field(*range.m_upper);
        if (range.m_lower && range.m_upper &&
            !reconciliation_detail::less(*range.m_lower, *range.m_upper))
            throw CLegacyException("invalid reconciliation range");
        return {range.m_lower ? upper(*range.m_lower) : 0,
                range.m_upper ? lower(*range.m_upper) : m_entries.size()};
    }

public:
    CReconciliationSnapshot(Entries entries, std::shared_ptr<const CStreamDigest> digest_ptr,
                            CReconciliationLimits limits = {})
        : m_entries(std::move(entries)), m_pDigest(std::move(digest_ptr)), m_limits(limits) {
        reconciliation_detail::validateLimits(limits);
        if (!m_pDigest || m_pDigest->identity().empty() || m_entries.size() > limits.m_maxEntries)
            throw CLegacyException("invalid reconciliation snapshot");
        field(m_pDigest->identity());
        std::sort(m_entries.begin(), m_entries.end(), [](const auto& a, const auto& b) {
            return reconciliation_detail::less(a.m_key, b.m_key);
        });
        reconciliation_detail::CCanonicalInput whole(limits.m_maxBytes);
        whole.text("lo6rs.reconciliation.snapshot.v1");
        whole.count(m_entries.size());
        std::size_t digest_bytes = 0;
        for (std::size_t i = 0; i < m_entries.size(); ++i) {
            const auto& entry = m_entries[i];
            if (i && entry.m_key == m_entries[i - 1].m_key)
                throw CLegacyException("duplicate reconciliation key");
            field(entry.m_key);
            field(entry.m_value);
            whole.text(entry.m_key);
            whole.text(entry.m_value);
            reconciliation_detail::CCanonicalInput value(limits.m_maxBytes);
            value.text("lo6rs.reconciliation.value.v1");
            value.text(entry.m_value);
            auto hash = digest(value.bytes());
            if (hash.size() > limits.m_maxBytes - digest_bytes)
                throw CLegacyException("reconciliation digest budget exceeded");
            digest_bytes += hash.size();
            m_valueDigests.push_back(std::move(hash));
        }
        m_evidence = digest(whole.bytes());
    }
    const Entries& entries() const noexcept {
        return m_entries;
    }
    const std::string& evidence() const noexcept {
        return m_evidence;
    }
    std::string_view algorithm() const noexcept {
        return m_pDigest->identity();
    }
    std::size_t size(const CReconciliationRange& range) const {
        auto [begin, end] = interval(range);
        return end - begin;
    }
    const CReconciliationEntry* find(std::string_view key) const {
        auto pos = lower(key);
        return pos < m_entries.size() && m_entries[pos].m_key == key ? &m_entries[pos] : nullptr;
    }
    std::string fingerprint(const CReconciliationRange& range) const {
        auto [begin, end] = interval(range);
        reconciliation_detail::CCanonicalInput input(m_limits.m_maxBytes);
        input.text("lo6rs.reconciliation.range.v1");
        input.count(end - begin);
        for (auto i = begin; i < end; ++i) {
            input.text(m_entries[i].m_key);
            input.text(m_valueDigests[i]);
        }
        return digest(input.bytes());
    }
    /// Choose at most fanout-1 authoritative pivots. Small ranges enumerate all keys.
    CReconciliationQuery query(const CReconciliationRange& range) const {
        auto [begin, end] = interval(range);
        CReconciliationQuery result{range, {}};
        const auto count = end - begin;
        const auto fanout = m_limits.m_fanout;
        const auto pivots = std::min(count, fanout - 1);
        // Distribute non-pivot entries across the gaps without multiplication overflow.
        const auto gaps = pivots + 1;
        const auto remaining = count - pivots;
        auto index = begin;
        for (std::size_t i = 0; i < pivots; ++i) {
            index += remaining / gaps + (i < remaining % gaps ? 1 : 0);
            result.m_pivots.push_back({m_entries[index].m_key, m_valueDigests[index]});
            ++index;
        }
        return result;
    }
    /// Compare the authority's exact open ranges and individual pivots.
    CReconciliationAnswer answer(const CReconciliationQuery& query) const {
        (void)interval(query.m_range);
        if (query.m_pivots.size() >= m_limits.m_fanout)
            throw CLegacyException("too many reconciliation pivots");
        CReconciliationAnswer result;
        auto previous = query.m_range.m_lower;
        for (const auto& pivot : query.m_pivots) {
            field(pivot.m_key);
            field(pivot.m_digest);
            if (pivot.m_digest.empty() ||
                (previous && !reconciliation_detail::less(*previous, pivot.m_key)) ||
                (query.m_range.m_upper &&
                 !reconciliation_detail::less(pivot.m_key, *query.m_range.m_upper)))
                throw CLegacyException("invalid reconciliation pivot");
            auto pos = lower(pivot.m_key);
            result.m_matches.push_back(pos < m_entries.size() &&
                                       m_entries[pos].m_key == pivot.m_key &&
                                       m_valueDigests[pos] == pivot.m_digest);
            previous = pivot.m_key;
        }
        for (const auto& range : reconciliation_detail::subranges(query))
            result.m_ranges.push_back(fingerprint(range));
        return result;
    }
};
} // namespace lo6rs::serialization
