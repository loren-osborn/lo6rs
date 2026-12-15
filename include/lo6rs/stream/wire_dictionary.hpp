/** @file
 * @brief Transport-independent decision tree for synchronizing an ordered string dictionary.
 */
#pragma once
#include <lo6rs/binary/dictionary_storage.hpp>
#include <lo6rs/binary/schema_fingerprints.hpp>

namespace lo6rs::serialization {
/// Scoped offer token, echoed by replies to prevent accidental cross-scope use.
/// This is not a nonce, authentication token or replay protection mechanism.
struct CWireDictionaryToken {
    std::string m_scope;
    CDigestEvidence m_evidence;
};
enum class WireDictionaryDecision { MATCH, REQUEST };
struct CWireDictionaryReply {
    CWireDictionaryToken m_token;
    WireDictionaryDecision m_decision;
};
struct CWireDictionaryTransfer {
    CWireDictionaryToken m_token;
    std::string m_bytes;
};
struct CWireDictionaryConfirmation {
    CWireDictionaryToken m_token;
};
/** The peers independently select an agreed scope, physical dictionary codec,
 * digest and resource limits. These cannot be changed by received messages.
 * This is a typed, synchronous state-machine contract, not yet a byte protocol.
 */
namespace wire_detail {
template <class Entry, class Codec, class Canonical> class CDictionaryContract {
    std::string m_scope;
    std::shared_ptr<const Codec> m_pCodec;
    std::shared_ptr<const CStreamDigest> m_pDigest;
    CContext m_limits;

    std::string canonical(const memory::Vector<Entry>& entries) const {
        return Canonical{}(entries, m_limits);
    }

public:
    using Mapping = memory::Vector<Entry>;
    CDictionaryContract(std::string scope, std::shared_ptr<const Codec> codec_ptr,
                        std::shared_ptr<const CStreamDigest> digest_ptr,
                        const CContext& limits = {})
        : m_scope(std::move(scope)), m_pCodec(std::move(codec_ptr)),
          m_pDigest(std::move(digest_ptr)) {
        // Retain only resource ceilings, not borrowed services or asset transactions.
        m_limits.limits().m_maxDepth = limits.limits().m_maxDepth;
        m_limits.limits().m_maxString = limits.limits().m_maxString;
        m_limits.limits().m_maxCollection = limits.limits().m_maxCollection;
        m_limits.limits().m_maxGraphBytes = limits.limits().m_maxGraphBytes;
        m_limits.limits().m_maxBlobBytes = limits.limits().m_maxBlobBytes;
        if (m_scope.empty() || m_scope.size() > m_limits.limits().m_maxString || !m_pCodec ||
            !m_pDigest || m_pDigest->identity().empty() ||
            m_pDigest->identity().size() > m_limits.limits().m_maxString)
            throw CLegacyException("invalid Wire dictionary contract");
    }
    std::string_view scope() const noexcept {
        return m_scope;
    }
    /// Validate scope and digest algorithm before examining a candidate mapping.
    void validate(const CWireDictionaryToken& token) const {
        if (token.m_scope != m_scope || token.m_evidence.m_algorithm != m_pDigest->identity() ||
            token.m_evidence.m_digest.empty() ||
            token.m_evidence.m_digest.size() > m_limits.limits().m_maxString ||
            token.m_evidence.m_digest.size() > m_limits.limits().m_maxGraphBytes)
            throw CLegacyException("invalid Wire dictionary offer token");
    }
    void requireSame(const CWireDictionaryToken& expected,
                     const CWireDictionaryToken& supplied) const {
        validate(supplied);
        if (expected.m_evidence.m_digest != supplied.m_evidence.m_digest)
            throw CLegacyException("Wire dictionary reply does not match pending offer");
    }
    CWireDictionaryToken evidence(const memory::Vector<Entry>& mapping) const {
        CWireDictionaryToken token{m_scope, make_digest_evidence(*m_pDigest, canonical(mapping))};
        validate(token);
        return token;
    }
    bool matches(const CWireDictionaryToken& token, const memory::Vector<Entry>& mapping) const {
        validate(token);
        return verify_digest(*m_pDigest, token.m_evidence, canonical(mapping)) ==
               DigestVerification::MATCH;
    }
    std::string encode(const memory::Vector<Entry>& mapping) const {
        return m_pCodec->encode(mapping, m_limits);
    }
    memory::Vector<Entry> decode(std::string_view bytes) const {
        return m_pCodec->decode(bytes, m_limits);
    }
};
struct CStringCanonical {
    std::string operator()(const memory::Vector<std::string>& entries,
                           const CContext& limits) const {
        if (entries.size() > limits.limits().m_maxCollection)
            throw CLegacyException("Wire dictionary count limit exceeded");
        for (const auto& entry : entries)
            if (entry.size() > limits.limits().m_maxString)
                throw CLegacyException("Wire dictionary entry limit exceeded");
        return canonical_string_dictionary(
            entries, {limits.limits().m_maxGraphBytes, limits.limits().m_maxDepth});
    }
};
} // namespace wire_detail
/// Fixed contract for an ordered string dictionary.
class CWireStringDictionaryContract
    : public wire_detail::CDictionaryContract<std::string, CStoredStringDictionaryCodec,
                                              wire_detail::CStringCanonical> {
    using Base = wire_detail::CDictionaryContract<std::string, CStoredStringDictionaryCodec,
                                                  wire_detail::CStringCanonical>;

public:
    using Base::Base;
};
namespace wire_detail {
/** Authoritative snapshot and fixed match-or-synchronize decision tree.
 * A matched reply, or confirmation after transfer, unlocks dependent sends.
 * Invalid messages do not advance state. Only one exchange per instance.
 */
template <class Contract> class CDictionaryAuthority {
    enum class State { INITIAL, WAIT_REPLY, WAIT_CONFIRMATION, READY };
    const Contract m_contract;
    const typename Contract::Mapping m_mapping;
    const CWireDictionaryToken m_token;
    State m_state = State::INITIAL;

public:
    CDictionaryAuthority(Contract contract, typename Contract::Mapping mapping)
        : m_contract(std::move(contract)), m_mapping(std::move(mapping)),
          m_token(m_contract.evidence(m_mapping)) {}
    CDictionaryAuthority(const CDictionaryAuthority&) = delete;
    CDictionaryAuthority& operator=(const CDictionaryAuthority&) = delete;
    CWireDictionaryToken offer() {
        if (m_state != State::INITIAL)
            throw CLegacyException("Wire dictionary offer out of order");
        auto result = m_token;
        m_state = State::WAIT_REPLY;
        return result;
    }
    /// Nullopt means the matching branch needs no dictionary transfer.
    std::optional<CWireDictionaryTransfer> respond(const CWireDictionaryReply& reply) {
        if (m_state != State::WAIT_REPLY)
            throw CLegacyException("Wire dictionary reply out of order");
        m_contract.requireSame(m_token, reply.m_token);
        if (reply.m_decision == WireDictionaryDecision::MATCH) {
            m_state = State::READY;
            return std::nullopt;
        }
        if (reply.m_decision != WireDictionaryDecision::REQUEST)
            throw CLegacyException("invalid Wire dictionary decision");
        CWireDictionaryTransfer transfer{m_token, m_contract.encode(m_mapping)};
        m_state = State::WAIT_CONFIRMATION;
        return transfer;
    }
    void confirm(const CWireDictionaryConfirmation& confirmation) {
        if (m_state != State::WAIT_CONFIRMATION)
            throw CLegacyException("Wire dictionary confirmation out of order");
        m_contract.requireSame(m_token, confirmation.m_token);
        m_state = State::READY;
    }
    std::string_view scope() const noexcept {
        return m_contract.scope();
    }
    bool initial() const noexcept {
        return m_state == State::INITIAL;
    }
    bool ready() const noexcept {
        return m_state == State::READY;
    }
    /// The authority must not encode dependent indices before peer agreement.
    const typename Contract::Mapping& mapping() const {
        if (!ready())
            throw CLegacyException("Wire dictionary agreement not established");
        return m_mapping;
    }
};
/** Receiver's immutable candidate or newly verified ordered mapping.
 * A hash alone never provides a mapping. Failed synchronization leaves the
 * receiver waiting; the transport may reject the exchange or retry explicitly.
 */
template <class Contract> class CDictionaryReceiver {
    enum class State { INITIAL, WAIT_TRANSFER, READY };
    const Contract m_contract;
    std::optional<typename Contract::Mapping> m_mapping;
    std::optional<CWireDictionaryToken> m_token;
    State m_state = State::INITIAL;

public:
    explicit CDictionaryReceiver(Contract contract,
                                 std::optional<typename Contract::Mapping> candidate = std::nullopt)
        : m_contract(std::move(contract)), m_mapping(std::move(candidate)) {
        if (m_mapping)
            (void)m_contract.evidence(*m_mapping);
    }
    CDictionaryReceiver(const CDictionaryReceiver&) = delete;
    CDictionaryReceiver& operator=(const CDictionaryReceiver&) = delete;
    CWireDictionaryReply answer(const CWireDictionaryToken& offer) {
        if (m_state != State::INITIAL)
            throw CLegacyException("Wire dictionary offer out of order");
        m_contract.validate(offer);
        const bool matches_bool = m_mapping && m_contract.matches(offer, *m_mapping);
        CWireDictionaryReply reply{offer, matches_bool ? WireDictionaryDecision::MATCH
                                                       : WireDictionaryDecision::REQUEST};
        m_token = offer;
        m_state = matches_bool ? State::READY : State::WAIT_TRANSFER;
        return reply;
    }
    CWireDictionaryConfirmation accept(const CWireDictionaryTransfer& transfer) {
        if (m_state != State::WAIT_TRANSFER)
            throw CLegacyException("Wire dictionary transfer out of order");
        m_contract.requireSame(*m_token, transfer.m_token);
        auto mapping = m_contract.decode(transfer.m_bytes);
        if (!m_contract.matches(*m_token, mapping))
            throw CLegacyException("Wire dictionary synchronization digest mismatch");
        CWireDictionaryConfirmation confirmation{*m_token};
        m_mapping = std::move(mapping);
        m_state = State::READY;
        return confirmation;
    }
    std::string_view scope() const noexcept {
        return m_contract.scope();
    }
    bool initial() const noexcept {
        return m_state == State::INITIAL;
    }
    bool ready() const noexcept {
        return m_state == State::READY;
    }
    const typename Contract::Mapping& mapping() const {
        if (!ready())
            throw CLegacyException("Wire dictionary agreement not established");
        return *m_mapping;
    }
};
} // namespace wire_detail
/// Authoritative ordered string dictionary exchange.
class CWireStringDictionaryAuthority
    : public wire_detail::CDictionaryAuthority<CWireStringDictionaryContract> {
public:
    using wire_detail::CDictionaryAuthority<CWireStringDictionaryContract>::CDictionaryAuthority;
};
/// Receiver of an ordered string dictionary exchange.
class CWireStringDictionaryReceiver
    : public wire_detail::CDictionaryReceiver<CWireStringDictionaryContract> {
public:
    using wire_detail::CDictionaryReceiver<CWireStringDictionaryContract>::CDictionaryReceiver;
};
namespace wire_detail {
template <class Entry, class Endpoint>
std::function<std::optional<memory::Vector<Entry>>(const CContext&)>
provider(std::shared_ptr<const Endpoint> endpoint_ptr) {
    if (!endpoint_ptr)
        throw CLegacyException("missing Wire dictionary endpoint");
    return [endpoint_ptr =
                std::move(endpoint_ptr)](const CContext&) -> std::optional<memory::Vector<Entry>> {
        if (!endpoint_ptr->ready())
            return std::nullopt;
        return endpoint_ptr->mapping();
    };
}
} // namespace wire_detail
/// Bind a negotiated mapping to existing external dictionary consumers.
/// The provider retains its endpoint, returns unavailable until agreement, and
/// supplies the immutable ordered snapshot afterward. Use synchronously; the
/// state machine is not thread-safe. The dependent document verifies its own
/// digest as usual, independently of the negotiation evidence.
inline CExternalStringDictionaryProvider negotiated_string_dictionary_provider(
    std::shared_ptr<const CWireStringDictionaryAuthority> endpoint_ptr) {
    return wire_detail::provider<std::string>(std::move(endpoint_ptr));
}
/// Receiver-side equivalent of the authoritative external dictionary provider.
inline CExternalStringDictionaryProvider negotiated_string_dictionary_provider(
    std::shared_ptr<const CWireStringDictionaryReceiver> endpoint_ptr) {
    return wire_detail::provider<std::string>(std::move(endpoint_ptr));
}
} // namespace lo6rs::serialization
