/** @file
 * @brief Bounded sequential byte frames for reconciliation refinement and patches.
 */
#pragma once
#include <lo6rs/stream/wire_reconciliation_session.hpp>
#include <variant>

namespace lo6rs::serialization {
using CWireReconciliationMessage =
    std::variant<CWireReconciliationBatch, CWireReconciliationReply, CWireReconciliationPatch>;
/** LWR1: four magic bytes, network-order u32 body extent, kind byte,
 * counted scope/algorithm/digest, u32 sequence, then counted message fields.
 * An optional bound uses a strict 0/1 presence byte followed by a counted key.
 * Initial offer/reply and final confirmation use the existing LWN1 codec under
 * an explicitly preselected reconciliation strategy. No implicit fallback.
 * All lengths count bytes; a failed read is not rewound.
 */
class CWireReconciliationCodec {
    const CWireReconciliationContract m_contract;
    static constexpr std::size_t HEADER_BYTES = 8;
    static void putCount(std::ostream& out, std::size_t n) {
        network_index32()->write(out, n);
    }
    static std::size_t getCount(std::istream& in, const detail::CLimitedInput& bound,
                                std::size_t limit, std::size_t minimum) {
        auto n = network_index32()->read(in);
        if (n > limit || n > bound.remaining() / minimum)
            throw CLegacyException("reconciliation message count exceeded");
        return n;
    }
    static void putText(std::ostream& out, std::string_view value) {
        putCount(out, value.size());
        detail::literal(out, value);
    }
    std::string getText(std::istream& in, const detail::CLimitedInput& bound) const {
        auto n = getCount(in, bound, m_contract.limits().m_maxField, 1);
        return detail::sized_string_read(in, n, m_contract.limits().m_maxField, std::string{});
    }
    static void putOptional(std::ostream& out, const std::optional<std::string>& value) {
        detail::put(out, value ? 1 : 0);
        if (value)
            putText(out, *value);
    }
    static bool getFlag(std::istream& in) {
        auto flag = detail::get(in);
        if (flag != 0 && flag != 1)
            throw CLegacyException("invalid reconciliation flag");
        return flag == 1;
    }
    std::optional<std::string> getOptional(std::istream& in,
                                           const detail::CLimitedInput& bound) const {
        if (!getFlag(in))
            return std::nullopt;
        return getText(in, bound);
    }
    static void putRange(std::ostream& out, const CReconciliationRange& value) {
        putOptional(out, value.m_lower);
        putOptional(out, value.m_upper);
    }
    CReconciliationRange getRange(std::istream& in, const detail::CLimitedInput& bound) const {
        return {getOptional(in, bound), getOptional(in, bound)};
    }
    template <class Message> static void putHeader(std::ostream& out, const Message& msg) {
        putText(out, msg.m_token.m_scope);
        putText(out, msg.m_token.m_evidence.m_algorithm);
        putText(out, msg.m_token.m_evidence.m_digest);
        putCount(out, msg.m_sequence);
    }

public:
    explicit CWireReconciliationCodec(CWireReconciliationContract contract)
        : m_contract(std::move(contract)) {}
    std::string encode(const CWireReconciliationMessage& message) const {
        const auto max_frame = m_contract.limits().m_maxBytes;
        if (max_frame < HEADER_BYTES)
            throw CLegacyException("reconciliation frame limit exceeded");
        std::stringbuf buffer;
        auto remaining = std::min(max_frame - HEADER_BYTES, static_cast<std::size_t>(UINT32_MAX));
        detail::CLimitedOutput limited(&buffer, remaining);
        std::ostream body(&limited);
        std::visit(
            [&](const auto& msg) {
                m_contract.validate(msg);
                using T = std::decay_t<decltype(msg)>;
                if constexpr (std::is_same_v<T, CWireReconciliationBatch>) {
                    detail::put(body, 1);
                    putHeader(body, msg);
                    putCount(body, msg.m_queries.size());
                    for (const auto& query : msg.m_queries) {
                        putRange(body, query.m_range);
                        putCount(body, query.m_pivots.size());
                        for (const auto& pivot : query.m_pivots) {
                            putText(body, pivot.m_key);
                            putText(body, pivot.m_digest);
                        }
                    }
                } else if constexpr (std::is_same_v<T, CWireReconciliationReply>) {
                    detail::put(body, 2);
                    putHeader(body, msg);
                    putCount(body, msg.m_answers.size());
                    for (const auto& answer : msg.m_answers) {
                        putCount(body, answer.m_ranges.size());
                        for (const auto& hash : answer.m_ranges)
                            putText(body, hash);
                        for (const auto match : answer.m_matches)
                            detail::put(body, match ? 1 : 0);
                    }
                } else {
                    detail::put(body, 3);
                    putHeader(body, msg);
                    putCount(body, msg.m_removals.size());
                    for (const auto& range : msg.m_removals)
                        putRange(body, range);
                    putCount(body, msg.m_updates.size());
                    for (const auto& entry : msg.m_updates) {
                        putText(body, entry.m_key);
                        putText(body, entry.m_value);
                    }
                }
            },
            message);
        if (!body)
            throw CLegacyException("reconciliation frame write failed");
        auto bytes = std::move(buffer).str();
        std::ostringstream out;
        detail::literal(out, "LWR1");
        putCount(out, bytes.size());
        detail::literal(out, bytes);
        return std::move(out).str();
    }
    void write(std::ostream& out, const CWireReconciliationMessage& message) const {
        detail::literal(out, encode(message));
    }
    CWireReconciliationMessage read(std::istream& in, std::size_t available = SIZE_MAX) const {
        const auto& limits = m_contract.limits();
        const auto max_frame = std::min(available, limits.m_maxBytes);
        if (max_frame < HEADER_BYTES ||
            detail::sized_string_read(in, 4, 4, std::string{}) != "LWR1")
            throw CLegacyException("invalid reconciliation message header");
        const auto size = network_index32()->read(in);
        if (!size || size > max_frame - HEADER_BYTES)
            throw CLegacyException("reconciliation frame extent exceeded");
        detail::CLimitedInput limited(in.rdbuf(), size);
        std::istream body(&limited);
        const auto kind = detail::get(body);
        if (kind < 1 || kind > 3)
            throw CLegacyException("unknown reconciliation message kind");
        CWireDictionaryToken token{getText(body, limited),
                                   {getText(body, limited), getText(body, limited)}};
        m_contract.validate(token);
        const auto sequence = network_index32()->read(body);
        if (sequence > limits.m_maxRounds)
            throw CLegacyException("reconciliation sequence limit exceeded");
        CWireReconciliationMessage result;
        if (kind == 1) {
            CWireReconciliationBatch batch{std::move(token), sequence, {}};
            const auto count = getCount(body, limited, limits.m_maxQueries, 6);
            for (std::size_t i = 0; i < count; ++i) {
                CReconciliationQuery query{getRange(body, limited), {}};
                const auto pivots = getCount(body, limited, limits.m_fanout - 1, 8);
                for (std::size_t j = 0; j < pivots; ++j)
                    query.m_pivots.push_back({getText(body, limited), getText(body, limited)});
                batch.m_queries.push_back(std::move(query));
            }
            m_contract.validate(batch);
            result = std::move(batch);
        } else if (kind == 2) {
            CWireReconciliationReply reply{std::move(token), sequence, {}};
            const auto count = getCount(body, limited, limits.m_maxQueries, 8);
            for (std::size_t i = 0; i < count; ++i) {
                CReconciliationAnswer answer;
                const auto hashes = getCount(body, limited, limits.m_fanout, 4);
                if (!hashes)
                    throw CLegacyException("missing reconciliation range digest");
                for (std::size_t j = 0; j < hashes; ++j)
                    answer.m_ranges.push_back(getText(body, limited));
                for (std::size_t j = 1; j < hashes; ++j)
                    answer.m_matches.push_back(getFlag(body));
                reply.m_answers.push_back(std::move(answer));
            }
            m_contract.validate(reply);
            result = std::move(reply);
        } else {
            CWireReconciliationPatch patch{std::move(token), sequence, {}, {}};
            const auto removals = getCount(body, limited, limits.m_maxQueries, 2);
            for (std::size_t i = 0; i < removals; ++i)
                patch.m_removals.push_back(getRange(body, limited));
            const auto updates = getCount(body, limited, limits.m_maxEntries, 8);
            for (std::size_t i = 0; i < updates; ++i)
                patch.m_updates.push_back({getText(body, limited), getText(body, limited)});
            m_contract.validate(patch);
            result = std::move(patch);
        }
        if (limited.remaining() || !body)
            throw CLegacyException("reconciliation message extent mismatch");
        return result;
    }
    CWireReconciliationMessage decode(std::string_view bytes) const {
        if (bytes.size() > m_contract.limits().m_maxBytes)
            throw CLegacyException("reconciliation frame limit exceeded");
        std::istringstream in{std::string(bytes)};
        auto result = read(in, bytes.size());
        binary_detail::require_end(in);
        return result;
    }
};
} // namespace lo6rs::serialization
