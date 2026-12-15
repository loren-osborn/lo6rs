/** @file
 * @brief Bounded reconciliation transcripts and deterministic receiver-side replay.
 */
#pragma once
#include <lo6rs/stream/wire_messages.hpp>
#include <lo6rs/stream/wire_reconciliation_messages.hpp>

namespace lo6rs::serialization {
using CWireReconciliationEvent =
    std::variant<CWireDictionaryToken, CWireDictionaryReply, CWireReconciliationBatch,
                 CWireReconciliationReply, CWireReconciliationPatch, CWireDictionaryConfirmation>;
using CWireReconciliationCapture = std::vector<CWireReconciliationEvent>;
/** LRC1: network-order count followed by a family byte (0 = LWN1, 1 = LWR1)
 * and a complete frame for each event. Full dictionary replacement is a
 * distinct strategy and is not valid in this capture. Initial candidate
 * knowledge and the fixed reconciliation contract remain external.
 */
class CWireReconciliationCaptureCodec {
    CWireReconciliationContract m_contract;
    CWireReconciliationCodec m_refinement;
    CWireMessageCodec m_initial;
    static CContext frameLimits(const CReconciliationLimits& limits) {
        CContext result;
        result.limits().m_maxGraphBytes = limits.m_maxBytes;
        result.limits().m_maxString = limits.m_maxField;
        return result;
    }
    void countLimit(std::size_t count) const {
        // At most an offer/reply, maxRounds query/reply pairs, and patch/confirmation.
        const auto rounds = count / 2;
        if (rounds > m_contract.limits().m_maxRounds &&
            rounds - m_contract.limits().m_maxRounds > 2)
            throw CLegacyException("reconciliation capture count exceeded");
    }

public:
    explicit CWireReconciliationCaptureCodec(CWireReconciliationContract contract)
        : m_contract(std::move(contract)), m_refinement(m_contract),
          m_initial(frameLimits(m_contract.limits())) {}
    /// Canonical encoded event, including family discriminator.
    std::string encodeEvent(const CWireReconciliationEvent& event) const {
        return std::visit(
            [&](const auto& message) -> std::string {
                using T = std::decay_t<decltype(message)>;
                if constexpr (std::is_same_v<T, CWireReconciliationBatch> ||
                              std::is_same_v<T, CWireReconciliationReply> ||
                              std::is_same_v<T, CWireReconciliationPatch>) {
                    return std::string(1, '\1') + m_refinement.encode(message);
                } else {
                    if constexpr (std::is_same_v<T, CWireDictionaryToken>)
                        m_contract.validate(message);
                    else
                        m_contract.validate(message.m_token);
                    return std::string(1, '\0') + m_initial.encode(message);
                }
            },
            event);
    }
    std::string encode(const CWireReconciliationCapture& capture) const {
        countLimit(capture.size());
        std::stringbuf buffer;
        auto remaining = m_contract.limits().m_maxBytes;
        detail::CLimitedOutput limited(&buffer, remaining);
        std::ostream out(&limited);
        detail::literal(out, "LRC1");
        network_index32()->write(out, capture.size());
        for (const auto& event : capture)
            detail::literal(out, encodeEvent(event));
        if (!out)
            throw CLegacyException("reconciliation capture byte limit exceeded");
        return std::move(buffer).str();
    }
    CWireReconciliationCapture decode(std::string_view bytes) const {
        if (bytes.size() < 8 || bytes.size() > m_contract.limits().m_maxBytes)
            throw CLegacyException("invalid reconciliation capture extent");
        std::istringstream in{std::string(bytes)};
        if (detail::sized_string_read(in, 4, 4, std::string{}) != "LRC1")
            throw CLegacyException("invalid reconciliation capture header");
        const auto count = network_index32()->read(in);
        countLimit(count);
        if (count > (bytes.size() - 8) / 9)
            throw CLegacyException("invalid reconciliation capture count");
        detail::CLimitedInput limited(in.rdbuf(), bytes.size() - 8);
        std::istream body(&limited);
        CWireReconciliationCapture result;
        for (std::size_t i = 0; i < count; ++i) {
            const auto family = detail::get(body);
            if (family == 0) {
                auto event = m_initial.read(body, limited.remaining());
                std::visit(
                    [&](auto&& message) {
                        using T = std::decay_t<decltype(message)>;
                        if constexpr (std::is_same_v<T, CWireDictionaryTransfer>) {
                            throw CLegacyException("full transfer is not a reconciliation event");
                        } else {
                            if constexpr (std::is_same_v<T, CWireDictionaryToken>)
                                m_contract.validate(message);
                            else
                                m_contract.validate(message.m_token);
                            result.emplace_back(std::move(message));
                        }
                    },
                    std::move(event));
            } else if (family == 1) {
                auto event = m_refinement.read(body, limited.remaining());
                std::visit([&](auto&& message) { result.emplace_back(std::move(message)); },
                           std::move(event));
            } else
                throw CLegacyException("unknown reconciliation capture frame family");
        }
        if (limited.remaining() || !body)
            throw CLegacyException("reconciliation capture extent mismatch");
        return result;
    }
};
/** Replay with a fresh immutable candidate. Every receiver response must match
 * its recorded encoding. Publish the endpoint only after complete agreement.
 * A recorded matching range does not supply the original values.
 */
inline std::shared_ptr<CWireReconciliationReceiver>
replay_reconciliation_receiver(const CWireReconciliationCapture& capture,
                               CWireReconciliationContract contract,
                               CReconciliationSnapshot::Entries candidate) {
    if (capture.size() % 2)
        throw CLegacyException("incomplete reconciliation capture");
    const CWireReconciliationCaptureCodec codec(contract);
    // Bound aggregate encoded size and validate all event representations.
    (void)codec.encode(capture);
    auto endpoint_ptr =
        std::make_shared<CWireReconciliationReceiver>(std::move(contract), std::move(candidate));
    for (std::size_t i = 0; i < capture.size(); i += 2) {
        const auto generated = std::visit(
            [&](const auto& message) -> CWireReconciliationEvent {
                using T = std::decay_t<decltype(message)>;
                if constexpr (std::is_same_v<T, CWireDictionaryToken> ||
                              std::is_same_v<T, CWireReconciliationBatch>)
                    return endpoint_ptr->answer(message);
                else if constexpr (std::is_same_v<T, CWireReconciliationPatch>)
                    return CWireDictionaryConfirmation{endpoint_ptr->accept(message)};
                else
                    throw CLegacyException("unexpected reconciliation capture direction");
            },
            capture[i]);
        if (codec.encodeEvent(generated) != codec.encodeEvent(capture[i + 1]))
            throw CLegacyException("reconciliation replay response disagrees with recording");
    }
    if (!endpoint_ptr->ready())
        throw CLegacyException("incomplete reconciliation replay agreement");
    return endpoint_ptr;
}
} // namespace lo6rs::serialization
