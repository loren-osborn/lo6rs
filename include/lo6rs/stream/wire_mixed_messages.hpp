/** @file
 * @brief Bounded mixed Wire messages using the existing LWN1 and LWR1 encodings.
 */
#pragma once
#include <lo6rs/stream/wire_mixed_session.hpp>
#include <lo6rs/stream/wire_reconciliation_messages.hpp>

namespace lo6rs::serialization {
/** A host-selected list of reconciliation contracts determines which scopes
 * permit LWR1. Other scopes use LWN1 complete replacement. Both frame families
 * retain their existing encodings. The session independently enforces the
 * actual subject order and message direction; this codec does not advance it.
 */
class CWireMixedMessageCodec {
    CWireMessageCodec m_full;
    std::map<std::string, CWireReconciliationContract, std::less<>> m_reconciliation;
    std::size_t m_maxFrame, m_maxString;
    const CWireReconciliationContract* contract(std::string_view scope) const {
        const auto found = m_reconciliation.find(scope);
        return found == m_reconciliation.end() ? nullptr : &found->second;
    }
    template <class Message> static const CWireDictionaryToken& token(const Message& message) {
        if constexpr (std::is_same_v<Message, CWireDictionaryToken>)
            return message;
        else
            return message.m_token;
    }
    template <class Message>
    static constexpr bool isRefinement = std::is_same_v<Message, CWireReconciliationBatch> ||
                                         std::is_same_v<Message, CWireReconciliationReply> ||
                                         std::is_same_v<Message, CWireReconciliationPatch>;
    template <class Message> void validateFull(const Message& message, std::size_t bytes) const {
        if (const auto* ptr = contract(token(message).m_scope)) {
            // Full transfers cannot reach token or extent validation for a
            // reconciliation scope. Discard that branch at instantiation time.
            if constexpr (std::is_same_v<Message, CWireDictionaryTransfer>) {
                throw CLegacyException("full transfer forbidden for reconciliation scope");
            } else {
                ptr->validate(token(message));
                if (bytes > ptr->limits().m_maxBytes)
                    throw CLegacyException("mixed reconciliation frame extent exceeded");
            }
        }
    }

public:
    explicit CWireMixedMessageCodec(std::vector<CWireReconciliationContract> contracts = {},
                                    const CContext& limits = {})
        : m_full(limits), m_maxFrame(limits.limits().m_maxGraphBytes),
          m_maxString(limits.limits().m_maxString) {
        if (contracts.size() > limits.limits().m_maxCollection)
            throw CLegacyException("mixed Wire contract count exceeded");
        for (auto& value : contracts) {
            auto scope = std::string(value.scope());
            if (scope.size() > m_maxString ||
                !m_reconciliation.emplace(std::move(scope), std::move(value)).second)
                throw CLegacyException("invalid or duplicate mixed Wire scope");
        }
    }
    std::string encode(const CWireMixedEvent& event) const {
        auto bytes = std::visit(
            [&](const auto& message) -> std::string {
                using T = std::decay_t<decltype(message)>;
                if constexpr (isRefinement<T>) {
                    const auto* ptr = contract(message.m_token.m_scope);
                    if (!ptr)
                        throw CLegacyException("unregistered mixed reconciliation scope");
                    return CWireReconciliationCodec(*ptr).encode(message);
                } else {
                    validateFull(message, 0);
                    auto frame = m_full.encode(message);
                    validateFull(message, frame.size());
                    return frame;
                }
            },
            event);
        if (bytes.size() > m_maxFrame)
            throw CLegacyException("mixed Wire frame extent exceeded");
        return bytes;
    }
    /// Decode exactly one frame. Never select a new scope or strategy from input.
    CWireMixedEvent decode(std::string_view bytes) const {
        if (bytes.size() < 8 || bytes.size() > m_maxFrame)
            throw CLegacyException("mixed Wire frame extent exceeded");
        if (bytes.substr(0, 4) == "LWN1") {
            auto full = m_full.decode(bytes);
            return std::visit(
                [&](auto&& message) -> CWireMixedEvent {
                    validateFull(message, bytes.size());
                    return std::move(message);
                },
                std::move(full));
        }
        if (bytes.substr(0, 4) != "LWR1")
            throw CLegacyException("unknown mixed Wire frame family");
        // Only inspect the common, length-framed scope prefix to choose the
        // already registered codec. The selected codec then validates all bytes.
        std::istringstream prefix{std::string(bytes.substr(4))};
        if (network_index32()->read(prefix) != bytes.size() - 8 || bytes.size() < 13)
            throw CLegacyException("invalid mixed Wire frame extent");
        (void)detail::get(prefix);
        const auto size = network_index32()->read(prefix);
        if (!size || size > m_maxString || size > bytes.size() - 13)
            throw CLegacyException("invalid mixed Wire scope extent");
        const auto* ptr = contract(bytes.substr(13, size));
        if (!ptr)
            throw CLegacyException("unregistered mixed reconciliation scope");
        auto refinement = CWireReconciliationCodec(*ptr).decode(bytes);
        return std::visit([](auto&& message) -> CWireMixedEvent { return std::move(message); },
                          std::move(refinement));
    }
    /// Read one frame from a sequential transport, with an optional outer limit.
    CWireMixedEvent read(std::istream& in, std::size_t available = SIZE_MAX) const {
        const auto limit = std::min(available, m_maxFrame);
        if (limit < 8)
            throw CLegacyException("mixed Wire frame extent exceeded");
        auto magic = detail::sized_string_read(in, 4, 4, std::string{});
        if (magic != "LWN1" && magic != "LWR1")
            throw CLegacyException("unknown mixed Wire frame family");
        const auto extent = network_index32()->read(in);
        if (!extent || extent > limit - 8)
            throw CLegacyException("mixed Wire frame extent exceeded");
        std::ostringstream frame;
        detail::literal(frame, magic);
        network_index32()->write(frame, extent);
        detail::literal(frame, detail::sized_string_read(in, extent, limit - 8, std::string{}));
        return decode(std::move(frame).str());
    }
    void write(std::ostream& out, const CWireMixedEvent& event) const {
        detail::literal(out, encode(event));
    }
};
} // namespace lo6rs::serialization
