/** @file
 * @brief Batched authoritative reconciliation with verified, transactional publication.
 */
#pragma once
#include <lo6rs/stream/wire_dictionary.hpp>
#include <lo6rs/stream/wire_reconciliation.hpp>
#include <lo6rs/failure_reporting.hpp>
#include <map>

namespace lo6rs::serialization {
/// A refinement round contains all currently mismatching nonempty ranges.
struct CWireReconciliationBatch {
    CWireDictionaryToken m_token;
    std::size_t m_sequence;
    std::vector<CReconciliationQuery> m_queries;
};
struct CWireReconciliationReply {
    CWireDictionaryToken m_token;
    std::size_t m_sequence;
    std::vector<CReconciliationAnswer> m_answers;
};
/// Open ranges known to be empty at the authority, and complete changed values.
struct CWireReconciliationPatch {
    CWireDictionaryToken m_token;
    std::size_t m_sequence;
    std::vector<CReconciliationRange> m_removals;
    CReconciliationSnapshot::Entries m_updates;
};
namespace reconciliation_detail {
inline bool rangeLess(const CReconciliationRange& a, const CReconciliationRange& b) {
    return b.m_lower && (!a.m_lower || less(*a.m_lower, *b.m_lower));
}
inline CResult<std::monostate> validateRangeOrder(const CReconciliationRange& range,
                               const CReconciliationRange* previous_ptr) {
    CCallStackDebugContext ctx;
    if ((range.m_lower && range.m_upper && !less(*range.m_lower, *range.m_upper)) ||
        (previous_ptr && (!previous_ptr->m_upper || !range.m_lower ||
                          less(*range.m_lower, *previous_ptr->m_upper))))
        LO6RS_FAIL(ctx, CError("invalid or overlapping reconciliation ranges"));
    return std::monostate{};
}
// A conservative logical message budget, independent of the physical codec.
class CMessageBudget {
    std::size_t m_remaining, m_maxField;

public:
    explicit CMessageBudget(const CReconciliationLimits& limits)
        : m_remaining(limits.m_maxBytes), m_maxField(limits.m_maxField) {}
    CResult<std::monostate> bytes(std::size_t size) {
        CCallStackDebugContext ctx;
        if (size > m_remaining)
            LO6RS_FAIL(ctx, CError("reconciliation message budget exceeded"));
        m_remaining -= size;
        return std::monostate{};
    }
    CResult<std::monostate> text(std::string_view value) {
        CCallStackDebugContext ctx;
        if (value.size() > m_maxField)
            LO6RS_FAIL(ctx, CError("reconciliation field limit exceeded"));
        if (auto status = bytes(8); status.encounteredError())
            return status;
        if (auto status = bytes(value.size()); status.encounteredError())
            return status;
        return std::monostate{};
    }
    CResult<std::monostate> range(const CReconciliationRange& value) {
        if (auto status = bytes(2); status.encounteredError())
            return status;
        if (value.m_lower)
            if (auto status = text(*value.m_lower); status.encounteredError())
                return status;
        if (value.m_upper)
            if (auto status = text(*value.m_upper); status.encounteredError())
                return status;
        return std::monostate{};
    }
    CResult<std::monostate> header(const CWireDictionaryToken& token) {
        if (auto status = bytes(16); status.encounteredError())
            return status;
        if (auto status = text(token.m_scope); status.encounteredError())
            return status;
        if (auto status = text(token.m_evidence.m_algorithm); status.encounteredError())
            return status;
        if (auto status = text(token.m_evidence.m_digest); status.encounteredError())
            return status;
        return std::monostate{};
    }
};
struct CKeyLess {
    bool operator()(std::string_view a, std::string_view b) const {
        return less(a, b);
    }
};
} // namespace reconciliation_detail
/** Fixed host-selected scope, digest and ceilings. The reconciliation offer
 * uses the canonical snapshot evidence domain, distinct from a full-transfer
 * dictionary offer. Both peers must select the same reconciliation contract.
 */
class CWireReconciliationContract {
    std::string m_scope;
    std::shared_ptr<const CStreamDigest> m_pDigest;
    CReconciliationLimits m_limits;

public:
    /// Trusted host semantic validation, applied to initial and staged final snapshots.
    using SnapshotValidator = std::function<void(const CReconciliationSnapshot::Entries&)>;

private:
    SnapshotValidator m_validator;

public:
    CWireReconciliationContract(std::string scope, std::shared_ptr<const CStreamDigest> digest_ptr,
                                CReconciliationLimits limits = {}, SnapshotValidator validator = {})
        : m_scope(std::move(scope)), m_pDigest(std::move(digest_ptr)), m_limits(limits),
          m_validator(std::move(validator)) {
        reconciliation_detail::validateLimits(limits);
        if (m_scope.empty() || m_scope.size() > limits.m_maxField || !m_pDigest ||
            m_pDigest->identity().empty() || m_pDigest->identity().size() > limits.m_maxField)
            throw CLegacyException("invalid reconciliation contract");
    }
    std::string_view scope() const noexcept {
        return m_scope;
    }
    const CReconciliationLimits& limits() const noexcept {
        return m_limits;
    }
    CReconciliationSnapshot snapshot(CReconciliationSnapshot::Entries entries) const {
        auto result = CReconciliationSnapshot(std::move(entries), m_pDigest, m_limits);
        if (m_validator)
            m_validator(result.entries());
        return result;
    }
    CResult<std::monostate> tryValidate(const CWireDictionaryToken& token) const {
        CCallStackDebugContext ctx;
        if (token.m_scope != m_scope || token.m_evidence.m_algorithm != m_pDigest->identity() ||
            token.m_evidence.m_digest.empty())
            LO6RS_FAIL(ctx, CError("invalid reconciliation offer"));
        reconciliation_detail::CMessageBudget budget(m_limits);
        if (auto status = budget.header(token); status.encounteredError())
            return status;
        return std::monostate{};
    }
    void validate(const CWireDictionaryToken& token) const {
        (void)detail::legacy_result_value(tryValidate(token));
    }
    CWireDictionaryToken token(const CReconciliationSnapshot& snapshot) const {
        CWireDictionaryToken result{m_scope,
                                    {std::string(snapshot.algorithm()), snapshot.evidence()}};
        validate(result);
        return result;
    }
    CResult<std::monostate> tryRequireSame(const CWireDictionaryToken& expected,
                     const CWireDictionaryToken& supplied) const {
        CCallStackDebugContext ctx;
        if (auto status = tryValidate(supplied); status.encounteredError())
            return status;
        if (expected.m_evidence.m_digest != supplied.m_evidence.m_digest)
            LO6RS_FAIL(ctx, CError("reconciliation token mismatch"));
        return std::monostate{};
    }
    void requireSame(const CWireDictionaryToken& expected,
                     const CWireDictionaryToken& supplied) const {
        (void)detail::legacy_result_value(tryRequireSame(expected, supplied));
    }
    CResult<std::monostate> tryValidate(const CWireReconciliationBatch& batch) const {
        CCallStackDebugContext ctx;
        if (auto status = tryValidate(batch.m_token); status.encounteredError())
            return status;
        if (!batch.m_sequence || batch.m_sequence > m_limits.m_maxRounds ||
            batch.m_queries.empty() || batch.m_queries.size() > m_limits.m_maxQueries)
            LO6RS_FAIL(ctx, CError("invalid reconciliation batch extent"));
        reconciliation_detail::CMessageBudget budget(m_limits);
        if (auto status = budget.header(batch.m_token); status.encounteredError())
            return status;
        const CReconciliationRange* previous_ptr = nullptr;
        for (const auto& query : batch.m_queries) {
            if (auto status = reconciliation_detail::validateRangeOrder(query.m_range, previous_ptr); status.encounteredError())
                return status;
            previous_ptr = &query.m_range;
            if (query.m_pivots.size() >= m_limits.m_fanout)
                LO6RS_FAIL(ctx, CError("too many reconciliation pivots"));
            if (auto status = budget.range(query.m_range); status.encounteredError())
                return status;
            if (auto status = budget.bytes(8); status.encounteredError())
                return status;
            auto previous = query.m_range.m_lower;
            for (const auto& pivot : query.m_pivots) {
                if (pivot.m_digest.empty() ||
                    (previous && !reconciliation_detail::less(*previous, pivot.m_key)) ||
                    (query.m_range.m_upper &&
                     !reconciliation_detail::less(pivot.m_key, *query.m_range.m_upper)))
                    LO6RS_FAIL(ctx, CError("invalid reconciliation pivot"));
                if (auto status = budget.text(pivot.m_key); status.encounteredError())
                    return status;
                if (auto status = budget.text(pivot.m_digest); status.encounteredError())
                    return status;
                previous = pivot.m_key;
            }
        }
        return std::monostate{};
    }
    void validate(const CWireReconciliationBatch& batch) const {
        (void)detail::legacy_result_value(tryValidate(batch));
    }
    CResult<std::monostate> tryValidate(const CWireReconciliationReply& reply) const {
        CCallStackDebugContext ctx;
        if (auto status = tryValidate(reply.m_token); status.encounteredError())
            return status;
        if (!reply.m_sequence || reply.m_sequence > m_limits.m_maxRounds ||
            reply.m_answers.empty() || reply.m_answers.size() > m_limits.m_maxQueries)
            LO6RS_FAIL(ctx, CError("invalid reconciliation reply extent"));
        reconciliation_detail::CMessageBudget budget(m_limits);
        if (auto status = budget.header(reply.m_token); status.encounteredError())
            return status;
        for (const auto& answer : reply.m_answers) {
            if (answer.m_ranges.empty() || answer.m_ranges.size() > m_limits.m_fanout ||
                answer.m_matches.size() != answer.m_ranges.size() - 1)
                LO6RS_FAIL(ctx, CError("invalid reconciliation answer arity"));
            if (auto status = budget.bytes(16); status.encounteredError())
                return status;
            if (auto status = budget.bytes(answer.m_matches.size()); status.encounteredError())
                return status;
            for (const auto& hash : answer.m_ranges) {
                if (hash.empty())
                    LO6RS_FAIL(ctx, CError("empty reconciliation range digest"));
                if (auto status = budget.text(hash); status.encounteredError())
                    return status;
            }
        }
        return std::monostate{};
    }
    void validate(const CWireReconciliationReply& reply) const {
        (void)detail::legacy_result_value(tryValidate(reply));
    }
    CResult<std::monostate> tryValidate(const CWireReconciliationPatch& patch) const {
        CCallStackDebugContext ctx;
        if (auto status = tryValidate(patch.m_token); status.encounteredError())
            return status;
        if (patch.m_sequence > m_limits.m_maxRounds ||
            patch.m_removals.size() > m_limits.m_maxQueries ||
            patch.m_updates.size() > m_limits.m_maxEntries)
            LO6RS_FAIL(ctx, CError("invalid reconciliation patch extent"));
        reconciliation_detail::CMessageBudget budget(m_limits);
        if (auto status = budget.header(patch.m_token); status.encounteredError())
            return status;
        if (auto status = budget.bytes(16); status.encounteredError())
            return status;
        const CReconciliationRange* previous_ptr = nullptr;
        for (const auto& range : patch.m_removals) {
            if (auto status = reconciliation_detail::validateRangeOrder(range, previous_ptr); status.encounteredError())
                return status;
            previous_ptr = &range;
            if (auto status = budget.range(range); status.encounteredError())
                return status;
        }
        const CReconciliationEntry* entry_ptr = nullptr;
        for (const auto& entry : patch.m_updates) {
            if (entry_ptr && !reconciliation_detail::less(entry_ptr->m_key, entry.m_key))
                LO6RS_FAIL(ctx, CError("unordered or duplicate reconciliation update"));
            entry_ptr = &entry;
            if (auto status = budget.text(entry.m_key); status.encounteredError())
                return status;
            if (auto status = budget.text(entry.m_value); status.encounteredError())
                return status;
        }
        return std::monostate{};
    }
    void validate(const CWireReconciliationPatch& patch) const {
        (void)detail::legacy_result_value(tryValidate(patch));
    }
};
/** Authoritative snapshot. Every refinement round is batched; exceeding a
 * negotiated ceiling rejects the exchange, permitting a fresh full-transfer
 * exchange chosen by the host. No partial patch becomes agreed knowledge.
 */
class CWireReconciliationAuthority {
    enum class State { INITIAL, WAIT_REPLY, REFINE, WAIT_BATCH, WAIT_CONFIRM, READY };
    const CWireReconciliationContract m_contract;
    const CReconciliationSnapshot m_snapshot;
    const CWireDictionaryToken m_token;
    State m_state = State::INITIAL;
    std::size_t m_sequence = 0, m_queries = 0;
    std::vector<CReconciliationRange> m_pending, m_removals;
    CReconciliationSnapshot::Entries m_updates;
    std::vector<CReconciliationQuery> m_sent;

public:
    CWireReconciliationAuthority(CWireReconciliationContract contract,
                                 CReconciliationSnapshot::Entries entries)
        : m_contract(std::move(contract)), m_snapshot(m_contract.snapshot(std::move(entries))),
          m_token(m_contract.token(m_snapshot)) {}
    CWireReconciliationAuthority(const CWireReconciliationAuthority&) = delete;
    CWireReconciliationAuthority& operator=(const CWireReconciliationAuthority&) = delete;
    std::string_view scope() const noexcept {
        return m_contract.scope();
    }
    bool initial() const noexcept {
        return m_state == State::INITIAL;
    }
    bool ready() const noexcept {
        return m_state == State::READY;
    }
    const CReconciliationSnapshot::Entries& mapping() const {
        if (!ready())
            throw CLegacyException("reconciliation agreement unavailable");
        return m_snapshot.entries();
    }
    CWireDictionaryToken offer() {
        if (m_state != State::INITIAL)
            throw CLegacyException("reconciliation offer out of order");
        auto result = m_token;
        m_state = State::WAIT_REPLY;
        return result;
    }
    void start(const CWireDictionaryReply& reply) {
        if (m_state != State::WAIT_REPLY)
            throw CLegacyException("reconciliation reply out of order");
        m_contract.requireSame(m_token, reply.m_token);
        if (reply.m_decision == WireDictionaryDecision::MATCH) {
            m_state = State::READY;
            return;
        }
        if (reply.m_decision != WireDictionaryDecision::REQUEST)
            throw CLegacyException("invalid reconciliation decision");
        m_pending.push_back({});
        m_state = State::REFINE;
    }
    bool hasQueries() const noexcept {
        return m_state == State::REFINE && !m_pending.empty();
    }
    CWireReconciliationBatch nextBatch() {
        const auto& limits = m_contract.limits();
        if (!hasQueries() || m_sequence >= limits.m_maxRounds ||
            m_pending.size() > limits.m_maxQueries - m_queries)
            throw CLegacyException("reconciliation refinement limit or state exceeded");
        CWireReconciliationBatch batch{m_token, m_sequence + 1, {}};
        for (const auto& range : m_pending)
            batch.m_queries.push_back(m_snapshot.query(range));
        m_contract.validate(batch);
        m_sent = batch.m_queries;
        m_queries += m_sent.size();
        ++m_sequence;
        m_state = State::WAIT_BATCH;
        return batch;
    }
    void receive(const CWireReconciliationReply& reply) {
        if (m_state != State::WAIT_BATCH || reply.m_sequence != m_sequence ||
            reply.m_answers.size() != m_sent.size())
            throw CLegacyException("reconciliation answer out of order");
        m_contract.requireSame(m_token, reply.m_token);
        m_contract.validate(reply);
        std::vector<CReconciliationRange> pending, removals = m_removals;
        auto updates = m_updates;
        for (std::size_t i = 0; i < m_sent.size(); ++i) {
            const auto& query = m_sent[i];
            const auto& answer = reply.m_answers[i];
            if (answer.m_matches.size() != query.m_pivots.size())
                throw CLegacyException("reconciliation answer arity mismatch");
            const auto expected = m_snapshot.answer(query);
            for (std::size_t j = 0; j < query.m_pivots.size(); ++j)
                if (!answer.m_matches[j])
                    updates.push_back(*m_snapshot.find(query.m_pivots[j].m_key));
            auto ranges = reconciliation_detail::subranges(query);
            for (std::size_t j = 0; j < ranges.size(); ++j) {
                if (answer.m_ranges[j] == expected.m_ranges[j])
                    continue;
                if (m_snapshot.size(ranges[j]))
                    pending.push_back(std::move(ranges[j]));
                else
                    removals.push_back(std::move(ranges[j]));
            }
        }
        if (pending.size() > m_contract.limits().m_maxQueries - m_queries ||
            removals.size() > m_contract.limits().m_maxQueries)
            throw CLegacyException("reconciliation accumulated range limit exceeded");
        std::sort(removals.begin(), removals.end(), reconciliation_detail::rangeLess);
        std::sort(updates.begin(), updates.end(), [](const auto& a, const auto& b) {
            return reconciliation_detail::less(a.m_key, b.m_key);
        });
        // Bound staged data before changing state, including cumulative patch bytes.
        m_contract.validate(CWireReconciliationPatch{m_token, m_sequence, removals, updates});
        m_pending = std::move(pending);
        m_removals = std::move(removals);
        m_updates = std::move(updates);
        m_sent.clear();
        m_state = State::REFINE;
    }
    CWireReconciliationPatch patch() {
        if (m_state != State::REFINE || !m_pending.empty())
            throw CLegacyException("reconciliation patch out of order");
        CWireReconciliationPatch result{m_token, m_sequence, m_removals, m_updates};
        m_contract.validate(result);
        m_state = State::WAIT_CONFIRM;
        return result;
    }
    void confirm(const CWireDictionaryToken& token) {
        if (m_state != State::WAIT_CONFIRM)
            throw CLegacyException("reconciliation confirmation out of order");
        m_contract.requireSame(m_token, token);
        m_state = State::READY;
    }
};
/** Receiver compares against one immutable candidate. Patch application uses
 * a private mapping and publishes it only after complete raw-value evidence
 * matches the original offer. The old candidate is never modified in place.
 */
class CWireReconciliationReceiver {
    enum class State { INITIAL, REFINE, READY };
    const CWireReconciliationContract m_contract;
    CReconciliationSnapshot m_snapshot;
    std::optional<CWireDictionaryToken> m_token;
    State m_state = State::INITIAL;
    std::size_t m_sequence = 0, m_queries = 0;

public:
    CWireReconciliationReceiver(CWireReconciliationContract contract,
                                CReconciliationSnapshot::Entries entries)
        : m_contract(std::move(contract)), m_snapshot(m_contract.snapshot(std::move(entries))) {}
    CWireReconciliationReceiver(const CWireReconciliationReceiver&) = delete;
    CWireReconciliationReceiver& operator=(const CWireReconciliationReceiver&) = delete;
    std::string_view scope() const noexcept {
        return m_contract.scope();
    }
    bool initial() const noexcept {
        return m_state == State::INITIAL;
    }
    bool ready() const noexcept {
        return m_state == State::READY;
    }
    const CReconciliationSnapshot::Entries& mapping() const {
        if (!ready())
            throw CLegacyException("reconciliation agreement unavailable");
        return m_snapshot.entries();
    }
    CWireDictionaryReply answer(const CWireDictionaryToken& token) {
        if (m_state != State::INITIAL)
            throw CLegacyException("reconciliation offer out of order");
        m_contract.validate(token);
        const bool match = m_snapshot.evidence() == token.m_evidence.m_digest;
        CWireDictionaryReply reply{token, match ? WireDictionaryDecision::MATCH
                                                : WireDictionaryDecision::REQUEST};
        m_token = token;
        m_state = match ? State::READY : State::REFINE;
        return reply;
    }
    CWireReconciliationReply answer(const CWireReconciliationBatch& batch) {
        const auto& limits = m_contract.limits();
        if (m_state != State::REFINE || m_sequence >= limits.m_maxRounds ||
            batch.m_sequence != m_sequence + 1 ||
            batch.m_queries.size() > limits.m_maxQueries - m_queries)
            throw CLegacyException("reconciliation batch out of order or over budget");
        m_contract.requireSame(*m_token, batch.m_token);
        m_contract.validate(batch);
        CWireReconciliationReply result{batch.m_token, batch.m_sequence, {}};
        for (const auto& query : batch.m_queries)
            result.m_answers.push_back(m_snapshot.answer(query));
        m_contract.validate(result);
        m_queries += batch.m_queries.size();
        ++m_sequence;
        return result;
    }
    CWireDictionaryToken accept(const CWireReconciliationPatch& patch) {
        if (m_state != State::REFINE || !m_sequence || patch.m_sequence != m_sequence)
            throw CLegacyException("reconciliation patch out of order");
        m_contract.requireSame(*m_token, patch.m_token);
        m_contract.validate(patch);
        std::map<std::string, std::string, reconciliation_detail::CKeyLess> staged;
        for (const auto& entry : m_snapshot.entries())
            staged.emplace(entry.m_key, entry.m_value);
        for (const auto& range : patch.m_removals) {
            const auto begin = range.m_lower ? staged.upper_bound(*range.m_lower) : staged.begin();
            const auto end = range.m_upper ? staged.lower_bound(*range.m_upper) : staged.end();
            staged.erase(begin, end);
        }
        for (const auto& entry : patch.m_updates)
            staged.insert_or_assign(entry.m_key, entry.m_value);
        if (staged.size() > m_contract.limits().m_maxEntries)
            throw CLegacyException("reconciliation mapping count limit exceeded");
        CReconciliationSnapshot::Entries entries;
        for (auto& [key, value] : staged)
            entries.push_back({key, std::move(value)});
        auto snapshot = m_contract.snapshot(std::move(entries));
        if (snapshot.evidence() != m_token->m_evidence.m_digest)
            throw CLegacyException("reconciliation final digest mismatch");
        auto result = *m_token;
        m_snapshot = std::move(snapshot);
        m_state = State::READY;
        return result;
    }
};
} // namespace lo6rs::serialization
