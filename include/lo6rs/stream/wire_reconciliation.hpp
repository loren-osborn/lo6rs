/** @file
 * @brief Immutable canonical key/value snapshots and batched range reconciliation.
 */
#pragma once
#include <lo6rs/stream/checksums.hpp>
#include <lo6rs/failure_reporting.hpp>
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
    bool append(std::string_view bytes) {
        if (bytes.size() > m_limit - m_bytes.size())
            return false;
        m_bytes.append(bytes);
        return true;
    }
    bool count(std::size_t size) {
        const auto n = static_cast<std::uint64_t>(size);
        char bytes[8];
        for (std::size_t i = 0; i < 8; ++i)
            bytes[i] = static_cast<char>((n >> (8 * (7 - i))) & 0xffu);
        return append({bytes, 8});
    }
    bool text(std::string_view bytes) {
        return count(bytes.size()) && append(bytes);
    }
    std::string_view bytes() const noexcept {
        return m_bytes;
    }
};
inline CResult<std::monostate> validateLimits(const CReconciliationLimits& limits) {
    CCallStackDebugContext ctx;
    if (limits.m_fanout < 2 || limits.m_fanout > 64 || !limits.m_maxRounds || !limits.m_maxQueries)
        LO6RS_FAIL(ctx, CError("invalid reconciliation limits"));
    return std::monostate{};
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
    CResult<std::string> digest(std::string_view bytes) const {
        CCallStackDebugContext ctx;
        auto result = m_pDigest->digest(bytes);
        if (result.empty() || result.size() > m_limits.m_maxField ||
            result.size() > m_limits.m_maxBytes)
            LO6RS_FAIL(ctx, CError("invalid reconciliation digest extent"));
        return result;
    }
    bool fits(std::string_view bytes) const noexcept {
        return bytes.size() <= m_limits.m_maxField;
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
    using Interval = std::pair<std::size_t, std::size_t>;
    CResult<Interval> interval(const CReconciliationRange& range) const {
        CCallStackDebugContext ctx;
        if ((range.m_lower && !fits(*range.m_lower)) || (range.m_upper && !fits(*range.m_upper)))
            LO6RS_FAIL(ctx, CError("reconciliation field limit exceeded"));
        if (range.m_lower && range.m_upper &&
            !reconciliation_detail::less(*range.m_lower, *range.m_upper))
            LO6RS_FAIL(ctx, CError("invalid reconciliation range"));
        return Interval{range.m_lower ? upper(*range.m_lower) : 0,
                        range.m_upper ? lower(*range.m_upper) : m_entries.size()};
    }
    CReconciliationSnapshot() = default;
    CResult<std::monostate> initialize() {
        CCallStackDebugContext ctx;
        const auto& limits = m_limits;
        if (auto valid = reconciliation_detail::validateLimits(limits); valid.encounteredError())
            return valid;
        if (!m_pDigest || m_pDigest->identity().empty() || m_entries.size() > limits.m_maxEntries)
            LO6RS_FAIL(ctx, CError("invalid reconciliation snapshot"));
        if (!fits(m_pDigest->identity()))
            LO6RS_FAIL(ctx, CError("reconciliation field limit exceeded"));
        std::sort(m_entries.begin(), m_entries.end(), [](const auto& a, const auto& b) {
            return reconciliation_detail::less(a.m_key, b.m_key);
        });
        reconciliation_detail::CCanonicalInput whole(limits.m_maxBytes);
        if (!whole.text("lo6rs.reconciliation.snapshot.v1"))
            LO6RS_FAIL(ctx, CError("reconciliation byte budget exceeded"));
        if (!whole.count(m_entries.size()))
            LO6RS_FAIL(ctx, CError("reconciliation byte budget exceeded"));
        std::size_t digest_bytes = 0;
        for (std::size_t i = 0; i < m_entries.size(); ++i) {
            const auto& entry = m_entries[i];
            if (i && entry.m_key == m_entries[i - 1].m_key)
                LO6RS_FAIL(ctx, CError("duplicate reconciliation key"));
            if (!fits(entry.m_key))
                LO6RS_FAIL(ctx, CError("reconciliation field limit exceeded"));
            if (!fits(entry.m_value))
                LO6RS_FAIL(ctx, CError("reconciliation field limit exceeded"));
            if (!whole.text(entry.m_key))
                LO6RS_FAIL(ctx, CError("reconciliation byte budget exceeded"));
            if (!whole.text(entry.m_value))
                LO6RS_FAIL(ctx, CError("reconciliation byte budget exceeded"));
            reconciliation_detail::CCanonicalInput value(limits.m_maxBytes);
            if (!value.text("lo6rs.reconciliation.value.v1"))
                LO6RS_FAIL(ctx, CError("reconciliation byte budget exceeded"));
            if (!value.text(entry.m_value))
                LO6RS_FAIL(ctx, CError("reconciliation byte budget exceeded"));
            auto outcome = digest(value.bytes());
            if (outcome.encounteredError())
                return CResult<std::monostate>::propagateFailure(outcome);
            auto hash = ::lo6rs::detail::take_fresh_success(std::move(outcome));
            if (hash.size() > limits.m_maxBytes - digest_bytes)
                LO6RS_FAIL(ctx, CError("reconciliation digest budget exceeded"));
            digest_bytes += hash.size();
            m_valueDigests.push_back(std::move(hash));
        }
        auto evidence = digest(whole.bytes());
        if (evidence.encounteredError())
            return CResult<std::monostate>::propagateFailure(evidence);
        m_evidence = ::lo6rs::detail::take_fresh_success(std::move(evidence));
        return std::monostate{};
    }

public:
    static CResult<CReconciliationSnapshot>
    tryCreate(Entries entries, std::shared_ptr<const CStreamDigest> digest_ptr,
              CReconciliationLimits limits = {}) {
        CReconciliationSnapshot result;
        result.m_entries = std::move(entries);
        result.m_pDigest = std::move(digest_ptr);
        result.m_limits = limits;
        const auto status = result.initialize();
        if (status.encounteredError())
            return CResult<CReconciliationSnapshot>::propagateFailure(status);
        return result;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CReconciliationSnapshot(Entries entries, std::shared_ptr<const CStreamDigest> digest_ptr,
                            CReconciliationLimits limits = {})
        : CReconciliationSnapshot(detail::legacy_result_value(
              tryCreate(std::move(entries), std::move(digest_ptr), limits))) {}
#endif
    const Entries& entries() const noexcept {
        return m_entries;
    }
    const std::string& evidence() const noexcept {
        return m_evidence;
    }
    std::string_view algorithm() const noexcept {
        return m_pDigest->identity();
    }
    CResult<std::size_t> trySize(const CReconciliationRange& range) const {
        using Result = CResult<std::size_t>;
        const auto bounds = interval(range);
        if (bounds.encounteredError())
            return Result::propagateFailure(bounds);
        const auto [begin, end] = bounds.value();
        return end - begin;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    std::size_t size(const CReconciliationRange& range) const {
        return detail::legacy_result_value(trySize(range));
    }
#endif
    const CReconciliationEntry* find(std::string_view key) const {
        auto pos = lower(key);
        return pos < m_entries.size() && m_entries[pos].m_key == key ? &m_entries[pos] : nullptr;
    }
    CResult<std::string> tryFingerprint(const CReconciliationRange& range) const {
        using Result = CResult<std::string>;
        CCallStackDebugContext ctx;
        const auto bounds = interval(range);
        if (bounds.encounteredError())
            return Result::propagateFailure(bounds);
        const auto [begin, end] = bounds.value();
        reconciliation_detail::CCanonicalInput input(m_limits.m_maxBytes);
        if (!input.text("lo6rs.reconciliation.range.v1"))
            LO6RS_FAIL(ctx, CError("reconciliation byte budget exceeded"));
        if (!input.count(end - begin))
            LO6RS_FAIL(ctx, CError("reconciliation byte budget exceeded"));
        for (auto i = begin; i < end; ++i) {
            if (!input.text(m_entries[i].m_key))
                LO6RS_FAIL(ctx, CError("reconciliation byte budget exceeded"));
            if (!input.text(m_valueDigests[i]))
                LO6RS_FAIL(ctx, CError("reconciliation byte budget exceeded"));
        }
        return digest(input.bytes());
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    std::string fingerprint(const CReconciliationRange& range) const {
        return detail::legacy_result_value(tryFingerprint(range));
    }
#endif
    /// Choose at most fanout-1 authoritative pivots. Small ranges enumerate all keys.
    CResult<CReconciliationQuery> tryQuery(const CReconciliationRange& range) const {
        using Result = CResult<CReconciliationQuery>;
        const auto bounds = interval(range);
        if (bounds.encounteredError())
            return Result::propagateFailure(bounds);
        const auto [begin, end] = bounds.value();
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
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CReconciliationQuery query(const CReconciliationRange& range) const {
        return detail::legacy_result_value(tryQuery(range));
    }
#endif
    /// Compare the authority's exact open ranges and individual pivots.
    CResult<CReconciliationAnswer> tryAnswer(const CReconciliationQuery& query) const {
        using Result = CResult<CReconciliationAnswer>;
        CCallStackDebugContext ctx;
        if (const auto bounds = interval(query.m_range); bounds.encounteredError())
            return Result::propagateFailure(bounds);
        if (query.m_pivots.size() >= m_limits.m_fanout)
            LO6RS_FAIL(ctx, CError("too many reconciliation pivots"));
        CReconciliationAnswer result;
        auto previous = query.m_range.m_lower;
        for (const auto& pivot : query.m_pivots) {
            if (!fits(pivot.m_key))
                LO6RS_FAIL(ctx, CError("reconciliation field limit exceeded"));
            if (!fits(pivot.m_digest))
                LO6RS_FAIL(ctx, CError("reconciliation field limit exceeded"));
            if (pivot.m_digest.empty() ||
                (previous && !reconciliation_detail::less(*previous, pivot.m_key)) ||
                (query.m_range.m_upper &&
                 !reconciliation_detail::less(pivot.m_key, *query.m_range.m_upper)))
                LO6RS_FAIL(ctx, CError("invalid reconciliation pivot"));
            auto pos = lower(pivot.m_key);
            result.m_matches.push_back(pos < m_entries.size() &&
                                       m_entries[pos].m_key == pivot.m_key &&
                                       m_valueDigests[pos] == pivot.m_digest);
            previous = pivot.m_key;
        }
        for (const auto& range : reconciliation_detail::subranges(query)) {
            auto hash = tryFingerprint(range);
            if (hash.encounteredError())
                return Result::propagateFailure(hash);
            result.m_ranges.push_back(::lo6rs::detail::take_fresh_success(std::move(hash)));
        }
        return result;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CReconciliationAnswer answer(const CReconciliationQuery& query) const {
        return detail::legacy_result_value(tryAnswer(query));
    }
#endif
};
} // namespace lo6rs::serialization
