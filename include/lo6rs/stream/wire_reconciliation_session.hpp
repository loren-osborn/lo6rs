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

    CWireReconciliationContract() = default;

public:
    static CResult<CWireReconciliationContract>
    tryCreate(std::string scope, std::shared_ptr<const CStreamDigest> digest_ptr,
              CReconciliationLimits limits = {}, SnapshotValidator validator = {}) {
        CCallStackDebugContext ctx;
        if (auto valid = reconciliation_detail::validateLimits(limits); valid.encounteredError())
            return CResult<CWireReconciliationContract>::propagateFailure(valid);
        if (scope.empty() || scope.size() > limits.m_maxField || !digest_ptr ||
            digest_ptr->identity().empty() || digest_ptr->identity().size() > limits.m_maxField)
            LO6RS_FAIL(ctx, CError("invalid reconciliation contract"));
        CWireReconciliationContract result;
        result.m_scope = std::move(scope);
        result.m_pDigest = std::move(digest_ptr);
        result.m_limits = limits;
        result.m_validator = std::move(validator);
        return result;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CWireReconciliationContract(std::string scope, std::shared_ptr<const CStreamDigest> digest_ptr,
                                CReconciliationLimits limits = {}, SnapshotValidator validator = {})
        : CWireReconciliationContract(detail::legacy_result_value(
              tryCreate(std::move(scope), std::move(digest_ptr), limits, std::move(validator)))) {}
#endif
    std::string_view scope() const noexcept {
        return m_scope;
    }
    const CReconciliationLimits& limits() const noexcept {
        return m_limits;
    }
    CResult<CReconciliationSnapshot> trySnapshot(CReconciliationSnapshot::Entries entries) const {
        auto result = CReconciliationSnapshot::tryCreate(std::move(entries), m_pDigest, m_limits);
        if (result.hasValue() && m_validator)
            m_validator(result.value().entries());
        return result;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CReconciliationSnapshot snapshot(CReconciliationSnapshot::Entries entries) const {
        return detail::legacy_result_value(trySnapshot(std::move(entries)));
    }
#endif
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
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void validate(const CWireDictionaryToken& token) const {
        (void)detail::legacy_result_value(tryValidate(token));
    }
#endif
    CResult<CWireDictionaryToken> tryToken(const CReconciliationSnapshot& snapshot) const {
        using Result = CResult<CWireDictionaryToken>;
        CWireDictionaryToken result{m_scope,
                                    {std::string(snapshot.algorithm()), snapshot.evidence()}};
        const auto valid = tryValidate(result);
        if (valid.encounteredError())
            return Result::propagateFailure(valid);
        return result;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CWireDictionaryToken token(const CReconciliationSnapshot& snapshot) const {
        return detail::legacy_result_value(tryToken(snapshot));
    }
#endif
    CResult<std::monostate> tryRequireSame(const CWireDictionaryToken& expected,
                                           const CWireDictionaryToken& supplied) const {
        CCallStackDebugContext ctx;
        if (auto status = tryValidate(supplied); status.encounteredError())
            return status;
        if (expected.m_evidence.m_digest != supplied.m_evidence.m_digest)
            LO6RS_FAIL(ctx, CError("reconciliation token mismatch"));
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void requireSame(const CWireDictionaryToken& expected,
                     const CWireDictionaryToken& supplied) const {
        (void)detail::legacy_result_value(tryRequireSame(expected, supplied));
    }
#endif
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
            if (auto status =
                    reconciliation_detail::validateRangeOrder(query.m_range, previous_ptr);
                status.encounteredError())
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
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void validate(const CWireReconciliationBatch& batch) const {
        (void)detail::legacy_result_value(tryValidate(batch));
    }
#endif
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
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void validate(const CWireReconciliationReply& reply) const {
        (void)detail::legacy_result_value(tryValidate(reply));
    }
#endif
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
            if (auto status = reconciliation_detail::validateRangeOrder(range, previous_ptr);
                status.encounteredError())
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
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void validate(const CWireReconciliationPatch& patch) const {
        (void)detail::legacy_result_value(tryValidate(patch));
    }
#endif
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

    CWireReconciliationAuthority(CWireReconciliationContract contract,
                                 CReconciliationSnapshot snapshot, CWireDictionaryToken token)
        : m_contract(std::move(contract)), m_snapshot(std::move(snapshot)),
          m_token(std::move(token)) {}

public:
    static CResult<std::unique_ptr<CWireReconciliationAuthority>>
    tryCreate(CWireReconciliationContract contract, CReconciliationSnapshot::Entries entries) {
        using Result = CResult<std::unique_ptr<CWireReconciliationAuthority>>;
        auto snapshot = contract.trySnapshot(std::move(entries));
        if (snapshot.encounteredError())
            return Result::propagateFailure(snapshot);
        auto token = contract.tryToken(snapshot.value());
        if (token.encounteredError())
            return Result::propagateFailure(token);
        return std::unique_ptr<CWireReconciliationAuthority>(new CWireReconciliationAuthority(
            std::move(contract), ::lo6rs::detail::take_fresh_success(std::move(snapshot)),
            ::lo6rs::detail::take_fresh_success(std::move(token))));
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CWireReconciliationAuthority(CWireReconciliationContract contract,
                                 CReconciliationSnapshot::Entries entries)
        : m_contract(std::move(contract)), m_snapshot(m_contract.snapshot(std::move(entries))),
          m_token(m_contract.token(m_snapshot)) {}
#endif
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
    CResult<const CReconciliationSnapshot::Entries*> tryMapping() const {
        CCallStackDebugContext ctx;
        if (!ready())
            LO6RS_FAIL(ctx, CError("reconciliation agreement unavailable"));
        return &m_snapshot.entries();
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    const CReconciliationSnapshot::Entries& mapping() const {
        return *detail::legacy_result_value(tryMapping());
    }
#endif
    CResult<CWireDictionaryToken> tryOffer() {
        CCallStackDebugContext ctx;
        if (m_state != State::INITIAL)
            LO6RS_FAIL(ctx, CError("reconciliation offer out of order"));
        auto result = m_token;
        m_state = State::WAIT_REPLY;
        return result;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CWireDictionaryToken offer() {
        return detail::legacy_result_value(tryOffer());
    }
#endif
    CResult<std::monostate> tryStart(const CWireDictionaryReply& reply) {
        using Result = CResult<std::monostate>;
        CCallStackDebugContext ctx;
        if (m_state != State::WAIT_REPLY)
            LO6RS_FAIL(ctx, CError("reconciliation reply out of order"));
        if (auto status = m_contract.tryRequireSame(m_token, reply.m_token);
            status.encounteredError())
            return Result::propagateFailure(status);
        if (reply.m_decision == WireDictionaryDecision::MATCH) {
            m_state = State::READY;
            return std::monostate{};
        }
        if (reply.m_decision != WireDictionaryDecision::REQUEST)
            LO6RS_FAIL(ctx, CError("invalid reconciliation decision"));
        m_pending.push_back({});
        m_state = State::REFINE;
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void start(const CWireDictionaryReply& reply) {
        (void)detail::legacy_result_value(tryStart(reply));
    }
#endif
    bool hasQueries() const noexcept {
        return m_state == State::REFINE && !m_pending.empty();
    }
    CResult<CWireReconciliationBatch> tryNextBatch() {
        using Result = CResult<CWireReconciliationBatch>;
        CCallStackDebugContext ctx;
        const auto& limits = m_contract.limits();
        if (!hasQueries() || m_sequence >= limits.m_maxRounds ||
            m_pending.size() > limits.m_maxQueries - m_queries)
            LO6RS_FAIL(ctx, CError("reconciliation refinement limit or state exceeded"));
        CWireReconciliationBatch batch{m_token, m_sequence + 1, {}};
        for (const auto& range : m_pending) {
            auto query = m_snapshot.tryQuery(range);
            if (query.encounteredError())
                return Result::propagateFailure(query);
            batch.m_queries.push_back(::lo6rs::detail::take_fresh_success(std::move(query)));
        }
        if (auto status = m_contract.tryValidate(batch); status.encounteredError())
            return Result::propagateFailure(status);
        m_sent = batch.m_queries;
        m_queries += m_sent.size();
        ++m_sequence;
        m_state = State::WAIT_BATCH;
        return batch;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CWireReconciliationBatch nextBatch() {
        return detail::legacy_result_value(tryNextBatch());
    }
#endif
    CResult<std::monostate> tryReceive(const CWireReconciliationReply& reply) {
        using Result = CResult<std::monostate>;
        CCallStackDebugContext ctx;
        if (m_state != State::WAIT_BATCH || reply.m_sequence != m_sequence ||
            reply.m_answers.size() != m_sent.size())
            LO6RS_FAIL(ctx, CError("reconciliation answer out of order"));
        if (auto status = m_contract.tryRequireSame(m_token, reply.m_token);
            status.encounteredError())
            return Result::propagateFailure(status);
        if (auto status = m_contract.tryValidate(reply); status.encounteredError())
            return Result::propagateFailure(status);
        std::vector<CReconciliationRange> pending, removals = m_removals;
        auto updates = m_updates;
        for (std::size_t i = 0; i < m_sent.size(); ++i) {
            const auto& query = m_sent[i];
            const auto& answer = reply.m_answers[i];
            if (answer.m_matches.size() != query.m_pivots.size())
                LO6RS_FAIL(ctx, CError("reconciliation answer arity mismatch"));
            const auto expected = m_snapshot.tryAnswer(query);
            if (expected.encounteredError())
                return Result::propagateFailure(expected);
            for (std::size_t j = 0; j < query.m_pivots.size(); ++j)
                if (!answer.m_matches[j])
                    updates.push_back(*m_snapshot.find(query.m_pivots[j].m_key));
            auto ranges = reconciliation_detail::subranges(query);
            for (std::size_t j = 0; j < ranges.size(); ++j) {
                if (answer.m_ranges[j] == expected.value().m_ranges[j])
                    continue;
                const auto size = m_snapshot.trySize(ranges[j]);
                if (size.encounteredError())
                    return Result::propagateFailure(size);
                if (size.value())
                    pending.push_back(std::move(ranges[j]));
                else
                    removals.push_back(std::move(ranges[j]));
            }
        }
        if (pending.size() > m_contract.limits().m_maxQueries - m_queries ||
            removals.size() > m_contract.limits().m_maxQueries)
            LO6RS_FAIL(ctx, CError("reconciliation accumulated range limit exceeded"));
        std::sort(removals.begin(), removals.end(), reconciliation_detail::rangeLess);
        std::sort(updates.begin(), updates.end(), [](const auto& a, const auto& b) {
            return reconciliation_detail::less(a.m_key, b.m_key);
        });
        // Bound staged data before changing state, including cumulative patch bytes.
        if (auto status = m_contract.tryValidate(
                CWireReconciliationPatch{m_token, m_sequence, removals, updates});
            status.encounteredError())
            return Result::propagateFailure(status);
        m_pending = std::move(pending);
        m_removals = std::move(removals);
        m_updates = std::move(updates);
        m_sent.clear();
        m_state = State::REFINE;
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void receive(const CWireReconciliationReply& reply) {
        (void)detail::legacy_result_value(tryReceive(reply));
    }
#endif
    CResult<CWireReconciliationPatch> tryPatch() {
        using Result = CResult<CWireReconciliationPatch>;
        CCallStackDebugContext ctx;
        if (m_state != State::REFINE || !m_pending.empty())
            LO6RS_FAIL(ctx, CError("reconciliation patch out of order"));
        CWireReconciliationPatch result{m_token, m_sequence, m_removals, m_updates};
        if (auto status = m_contract.tryValidate(result); status.encounteredError())
            return Result::propagateFailure(status);
        m_state = State::WAIT_CONFIRM;
        return result;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CWireReconciliationPatch patch() {
        return detail::legacy_result_value(tryPatch());
    }
#endif
    CResult<std::monostate> tryConfirm(const CWireDictionaryToken& token) {
        using Result = CResult<std::monostate>;
        CCallStackDebugContext ctx;
        if (m_state != State::WAIT_CONFIRM)
            LO6RS_FAIL(ctx, CError("reconciliation confirmation out of order"));
        if (auto status = m_contract.tryRequireSame(m_token, token); status.encounteredError())
            return Result::propagateFailure(status);
        m_state = State::READY;
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void confirm(const CWireDictionaryToken& token) {
        (void)detail::legacy_result_value(tryConfirm(token));
    }
#endif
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

    CWireReconciliationReceiver(std::in_place_t, CWireReconciliationContract contract,
                                CReconciliationSnapshot snapshot)
        : m_contract(std::move(contract)), m_snapshot(std::move(snapshot)) {}

public:
    static CResult<std::unique_ptr<CWireReconciliationReceiver>>
    tryCreate(CWireReconciliationContract contract, CReconciliationSnapshot::Entries entries) {
        using Result = CResult<std::unique_ptr<CWireReconciliationReceiver>>;
        auto snapshot = contract.trySnapshot(std::move(entries));
        if (snapshot.encounteredError())
            return Result::propagateFailure(snapshot);
        return std::unique_ptr<CWireReconciliationReceiver>(new CWireReconciliationReceiver(
            std::in_place, std::move(contract),
            ::lo6rs::detail::take_fresh_success(std::move(snapshot))));
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CWireReconciliationReceiver(CWireReconciliationContract contract,
                                CReconciliationSnapshot::Entries entries)
        : m_contract(std::move(contract)), m_snapshot(m_contract.snapshot(std::move(entries))) {}
#endif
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
    CResult<const CReconciliationSnapshot::Entries*> tryMapping() const {
        CCallStackDebugContext ctx;
        if (!ready())
            LO6RS_FAIL(ctx, CError("reconciliation agreement unavailable"));
        return &m_snapshot.entries();
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    const CReconciliationSnapshot::Entries& mapping() const {
        return *detail::legacy_result_value(tryMapping());
    }
#endif
    CResult<CWireDictionaryReply> tryAnswer(const CWireDictionaryToken& token) {
        using Result = CResult<CWireDictionaryReply>;
        CCallStackDebugContext ctx;
        if (m_state != State::INITIAL)
            LO6RS_FAIL(ctx, CError("reconciliation offer out of order"));
        if (auto status = m_contract.tryValidate(token); status.encounteredError())
            return Result::propagateFailure(status);
        const bool match = m_snapshot.evidence() == token.m_evidence.m_digest;
        CWireDictionaryReply reply{token, match ? WireDictionaryDecision::MATCH
                                                : WireDictionaryDecision::REQUEST};
        m_token = token;
        m_state = match ? State::READY : State::REFINE;
        return reply;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CWireDictionaryReply answer(const CWireDictionaryToken& token) {
        return detail::legacy_result_value(tryAnswer(token));
    }
#endif
    CResult<CWireReconciliationReply> tryAnswer(const CWireReconciliationBatch& batch) {
        using Result = CResult<CWireReconciliationReply>;
        CCallStackDebugContext ctx;
        const auto& limits = m_contract.limits();
        if (m_state != State::REFINE || m_sequence >= limits.m_maxRounds ||
            batch.m_sequence != m_sequence + 1 ||
            batch.m_queries.size() > limits.m_maxQueries - m_queries)
            LO6RS_FAIL(ctx, CError("reconciliation batch out of order or over budget"));
        if (auto status = m_contract.tryRequireSame(*m_token, batch.m_token);
            status.encounteredError())
            return Result::propagateFailure(status);
        if (auto status = m_contract.tryValidate(batch); status.encounteredError())
            return Result::propagateFailure(status);
        CWireReconciliationReply result{batch.m_token, batch.m_sequence, {}};
        for (const auto& query : batch.m_queries) {
            auto answer = m_snapshot.tryAnswer(query);
            if (answer.encounteredError())
                return Result::propagateFailure(answer);
            result.m_answers.push_back(::lo6rs::detail::take_fresh_success(std::move(answer)));
        }
        if (auto status = m_contract.tryValidate(result); status.encounteredError())
            return Result::propagateFailure(status);
        m_queries += batch.m_queries.size();
        ++m_sequence;
        return result;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CWireReconciliationReply answer(const CWireReconciliationBatch& batch) {
        return detail::legacy_result_value(tryAnswer(batch));
    }
#endif
    CResult<CWireDictionaryToken> tryAccept(const CWireReconciliationPatch& patch) {
        using Result = CResult<CWireDictionaryToken>;
        CCallStackDebugContext ctx;
        if (m_state != State::REFINE || !m_sequence || patch.m_sequence != m_sequence)
            LO6RS_FAIL(ctx, CError("reconciliation patch out of order"));
        if (auto status = m_contract.tryRequireSame(*m_token, patch.m_token);
            status.encounteredError())
            return Result::propagateFailure(status);
        if (auto status = m_contract.tryValidate(patch); status.encounteredError())
            return Result::propagateFailure(status);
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
            LO6RS_FAIL(ctx, CError("reconciliation mapping count limit exceeded"));
        CReconciliationSnapshot::Entries entries;
        for (auto& [key, value] : staged)
            entries.push_back({key, std::move(value)});
        auto candidate = m_contract.trySnapshot(std::move(entries));
        if (candidate.encounteredError())
            return Result::propagateFailure(candidate);
        auto snapshot = ::lo6rs::detail::take_fresh_success(std::move(candidate));
        if (snapshot.evidence() != m_token->m_evidence.m_digest)
            LO6RS_FAIL(ctx, CError("reconciliation final digest mismatch"));
        auto result = *m_token;
        m_snapshot = std::move(snapshot);
        m_state = State::READY;
        return result;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CWireDictionaryToken accept(const CWireReconciliationPatch& patch) {
        return detail::legacy_result_value(tryAccept(patch));
    }
#endif
};
} // namespace lo6rs::serialization
