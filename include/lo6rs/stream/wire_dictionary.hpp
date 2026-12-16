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
template <class Derived, class Entry, class Codec, class Canonical> class CDictionaryContract {
    std::string m_scope;
    std::shared_ptr<const Codec> m_pCodec;
    std::shared_ptr<const CStreamDigest> m_pDigest;
    CContext m_limits;
    using Status = CResult<std::monostate>;

    static Status validateConfigurationImpl(std::string_view scope, const Codec* codec_ptr,
                                            const CStreamDigest* digest_ptr, const CContext& limits,
                                            CCallStackDebugContext& ctx) {
        if (scope.empty() || scope.size() > limits.limits().m_maxString || !codec_ptr ||
            !digest_ptr || digest_ptr->identity().empty() ||
            digest_ptr->identity().size() > limits.limits().m_maxString)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                   "invalid Wire dictionary contract"));
        return std::monostate{};
    }

protected:
    struct CValidated {};
    CDictionaryContract(CValidated, std::string scope, std::shared_ptr<const Codec> codec_ptr,
                        std::shared_ptr<const CStreamDigest> digest_ptr, const CContext& limits)
        : m_scope(std::move(scope)), m_pCodec(std::move(codec_ptr)),
          m_pDigest(std::move(digest_ptr)) {
        // Retain only resource ceilings, not borrowed services or asset transactions.
        m_limits.limits().m_maxDepth = limits.limits().m_maxDepth;
        m_limits.limits().m_maxString = limits.limits().m_maxString;
        m_limits.limits().m_maxCollection = limits.limits().m_maxCollection;
        m_limits.limits().m_maxGraphBytes = limits.limits().m_maxGraphBytes;
        m_limits.limits().m_maxBlobBytes = limits.limits().m_maxBlobBytes;
    }

public:
    using Mapping = memory::Vector<Entry>;
    static CResult<Derived> createImpl(std::string scope, std::shared_ptr<const Codec> codec_ptr,
                                       std::shared_ptr<const CStreamDigest> digest_ptr,
                                       const CContext& limits, CCallStackDebugContext& ctx) {
        const auto valid =
            validateConfigurationImpl(scope, codec_ptr.get(), digest_ptr.get(), limits, ctx);
        if (valid.encounteredError())
            return CResult<Derived>::propagateFailure(valid);
        return Derived(CValidated{}, std::move(scope), std::move(codec_ptr), std::move(digest_ptr),
                       limits);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CDictionaryContract(std::string scope, std::shared_ptr<const Codec> codec_ptr,
                        std::shared_ptr<const CStreamDigest> digest_ptr,
                        const CContext& limits = {})
        : CDictionaryContract(CValidated{}, std::move(scope), std::move(codec_ptr),
                              std::move(digest_ptr), limits) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(
            validateConfigurationImpl(m_scope, m_pCodec.get(), m_pDigest.get(), m_limits, ctx));
    }
#endif
    std::string_view scope() const noexcept {
        return m_scope;
    }
    /// Validate scope and digest algorithm before examining a candidate mapping.
    Status validateImpl(const CWireDictionaryToken& token, CCallStackDebugContext& ctx) const {
        if (token.m_scope != m_scope || token.m_evidence.m_algorithm != m_pDigest->identity() ||
            token.m_evidence.m_digest.empty() ||
            token.m_evidence.m_digest.size() > m_limits.limits().m_maxString ||
            token.m_evidence.m_digest.size() > m_limits.limits().m_maxGraphBytes)
            LO6RS_FAIL(ctx, CError("invalid Wire dictionary offer token"));
        return std::monostate{};
    }
    Status requireSameImpl(const CWireDictionaryToken& expected,
                           const CWireDictionaryToken& supplied,
                           CCallStackDebugContext& ctx) const {
        if (const auto valid = validateImpl(supplied, ctx); valid.encounteredError())
            return valid;
        if (expected.m_evidence.m_digest != supplied.m_evidence.m_digest)
            LO6RS_FAIL(ctx, CError("Wire dictionary reply does not match pending offer"));
        return std::monostate{};
    }
    CResult<CWireDictionaryToken> evidenceImpl(const Mapping& mapping,
                                               CCallStackDebugContext& ctx) const {
        using Result = CResult<CWireDictionaryToken>;
        const auto canonical = Canonical{}(mapping, m_limits, ctx);
        if (canonical.encounteredError())
            return Result::propagateFailure(canonical);
        auto evidence =
            stream_detail::make_digest_evidence_impl(*m_pDigest, canonical.value(), ctx);
        if (evidence.encounteredError())
            return Result::propagateFailure(evidence);
        CWireDictionaryToken token{m_scope,
                                   ::lo6rs::detail::take_fresh_success(std::move(evidence))};
        if (const auto valid = validateImpl(token, ctx); valid.encounteredError())
            return Result::propagateFailure(valid);
        return token;
    }
    CResult<bool> matchesImpl(const CWireDictionaryToken& token, const Mapping& mapping,
                              CCallStackDebugContext& ctx) const {
        if (const auto valid = validateImpl(token, ctx); valid.encounteredError())
            return CResult<bool>::propagateFailure(valid);
        const auto canonical = Canonical{}(mapping, m_limits, ctx);
        if (canonical.encounteredError())
            return CResult<bool>::propagateFailure(canonical);
        return verify_digest(*m_pDigest, token.m_evidence, canonical.value()) ==
               DigestVerification::MATCH;
    }
    CResult<std::string> encodeImpl(const Mapping& mapping, CCallStackDebugContext& ctx) const {
        return m_pCodec->encodeImpl(mapping, m_limits, ctx);
    }
    CResult<Mapping> decodeImpl(std::string_view bytes, CCallStackDebugContext& ctx) const {
        return m_pCodec->decodeImpl(bytes, m_limits, ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void validate(const CWireDictionaryToken& token) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(validateImpl(token, ctx));
    }
    /// @exceptionsonly
    void requireSame(const CWireDictionaryToken& expected,
                     const CWireDictionaryToken& supplied) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(requireSameImpl(expected, supplied, ctx));
    }
    /// @exceptionsonly
    CWireDictionaryToken evidence(const Mapping& mapping) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(evidenceImpl(mapping, ctx));
    }
    /// @exceptionsonly
    bool matches(const CWireDictionaryToken& token, const Mapping& mapping) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(matchesImpl(token, mapping, ctx));
    }
    /// @exceptionsonly
    std::string encode(const Mapping& mapping) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(encodeImpl(mapping, ctx));
    }
    /// @exceptionsonly
    Mapping decode(std::string_view bytes) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(decodeImpl(bytes, ctx));
    }
#endif
};
struct CStringCanonical {
    CResult<std::string> operator()(const memory::Vector<std::string>& entries,
                                    const CContext& limits, CCallStackDebugContext& ctx) const {
        if (entries.size() > limits.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("Wire dictionary count limit exceeded"));
        for (const auto& entry : entries)
            if (entry.size() > limits.limits().m_maxString)
                LO6RS_FAIL(ctx, CError(ErrorCode::STRING_LIMIT_EXCEEDED,
                                       "Wire dictionary entry limit exceeded"));
        return canonical_string_dictionary_impl(
            entries, {limits.limits().m_maxGraphBytes, limits.limits().m_maxDepth}, ctx);
    }
};
} // namespace wire_detail
/// Fixed contract for an ordered string dictionary.
class CWireStringDictionaryContract
    : public wire_detail::CDictionaryContract<CWireStringDictionaryContract, std::string,
                                              CStoredStringDictionaryCodec,
                                              wire_detail::CStringCanonical> {
    using Base = wire_detail::CDictionaryContract<CWireStringDictionaryContract, std::string,
                                                  CStoredStringDictionaryCodec,
                                                  wire_detail::CStringCanonical>;

public:
    using Base::Base;
};
namespace wire_detail {
/** Authoritative snapshot and fixed match-or-synchronize decision tree.
 * A matched reply, or confirmation after transfer, unlocks dependent sends.
 * Invalid messages do not advance state. Only one exchange per instance.
 */
template <class Derived, class Contract> class CDictionaryAuthority {
    enum class State { INITIAL, WAIT_REPLY, WAIT_CONFIRMATION, READY };
    const Contract m_contract;
    const typename Contract::Mapping m_mapping;
    const CWireDictionaryToken m_token;
    State m_state = State::INITIAL;
    using Mapping = typename Contract::Mapping;
    using Status = CResult<std::monostate>;

protected:
    struct CValidated {};
    CDictionaryAuthority(CValidated, Contract contract, Mapping mapping, CWireDictionaryToken token)
        : m_contract(std::move(contract)), m_mapping(std::move(mapping)),
          m_token(std::move(token)) {}

public:
    static CResult<std::shared_ptr<Derived>> createImpl(Contract contract, Mapping mapping,
                                                        CCallStackDebugContext& ctx) {
        auto token = contract.evidenceImpl(mapping, ctx);
        if (token.encounteredError())
            return CResult<std::shared_ptr<Derived>>::propagateFailure(token);
        return std::shared_ptr<Derived>(
            new Derived(CValidated{}, std::move(contract), std::move(mapping),
                        ::lo6rs::detail::take_fresh_success(std::move(token))));
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CDictionaryAuthority(Contract contract, Mapping mapping)
        : m_contract(std::move(contract)), m_mapping(std::move(mapping)),
          m_token(m_contract.evidence(m_mapping)) {}
#endif
    CDictionaryAuthority(const CDictionaryAuthority&) = delete;
    CDictionaryAuthority& operator=(const CDictionaryAuthority&) = delete;
    CResult<CWireDictionaryToken> offerImpl(CCallStackDebugContext& ctx) {
        if (m_state != State::INITIAL)
            LO6RS_FAIL(ctx, CError("Wire dictionary offer out of order"));
        auto result = m_token;
        m_state = State::WAIT_REPLY;
        return result;
    }
    /// Nullopt means the matching branch needs no dictionary transfer.
    CResult<std::optional<CWireDictionaryTransfer>> respondImpl(const CWireDictionaryReply& reply,
                                                                CCallStackDebugContext& ctx) {
        using Result = CResult<std::optional<CWireDictionaryTransfer>>;
        if (m_state != State::WAIT_REPLY)
            LO6RS_FAIL(ctx, CError("Wire dictionary reply out of order"));
        if (const auto valid = m_contract.requireSameImpl(m_token, reply.m_token, ctx);
            valid.encounteredError())
            return Result::propagateFailure(valid);
        if (reply.m_decision == WireDictionaryDecision::MATCH) {
            m_state = State::READY;
            return std::optional<CWireDictionaryTransfer>{};
        }
        if (reply.m_decision != WireDictionaryDecision::REQUEST)
            LO6RS_FAIL(ctx, CError("invalid Wire dictionary decision"));
        auto encoded = m_contract.encodeImpl(m_mapping, ctx);
        if (encoded.encounteredError())
            return Result::propagateFailure(encoded);
        CWireDictionaryTransfer transfer{m_token,
                                         ::lo6rs::detail::take_fresh_success(std::move(encoded))};
        m_state = State::WAIT_CONFIRMATION;
        return std::optional<CWireDictionaryTransfer>(std::move(transfer));
    }
    Status confirmImpl(const CWireDictionaryConfirmation& confirmation,
                       CCallStackDebugContext& ctx) {
        if (m_state != State::WAIT_CONFIRMATION)
            LO6RS_FAIL(ctx, CError("Wire dictionary confirmation out of order"));
        if (const auto valid = m_contract.requireSameImpl(m_token, confirmation.m_token, ctx);
            valid.encounteredError())
            return valid;
        m_state = State::READY;
        return std::monostate{};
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
    const Mapping* mappingIfReady() const noexcept {
        return ready() ? &m_mapping : nullptr;
    }
    /// The authority must not encode dependent indices before peer agreement.
    CResult<const Mapping*> mappingImpl(CCallStackDebugContext& ctx) const {
        if (!ready())
            LO6RS_FAIL(ctx, CError("Wire dictionary agreement not established"));
        return &m_mapping;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CWireDictionaryToken offer() {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(offerImpl(ctx));
    }
    /// @exceptionsonly
    std::optional<CWireDictionaryTransfer> respond(const CWireDictionaryReply& reply) {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(respondImpl(reply, ctx));
    }
    /// @exceptionsonly
    void confirm(const CWireDictionaryConfirmation& confirmation) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(confirmImpl(confirmation, ctx));
    }
    /// @exceptionsonly
    const Mapping& mapping() const {
        CCallStackDebugContext ctx;
        return *detail::legacy_result_value(mappingImpl(ctx));
    }
#endif
};
/** Receiver's immutable candidate or newly verified ordered mapping.
 * A hash alone never provides a mapping. Failed synchronization leaves the
 * receiver waiting; the transport may reject the exchange or retry explicitly.
 */
template <class Derived, class Contract> class CDictionaryReceiver {
    enum class State { INITIAL, WAIT_TRANSFER, READY };
    const Contract m_contract;
    std::optional<typename Contract::Mapping> m_mapping;
    std::optional<CWireDictionaryToken> m_token;
    State m_state = State::INITIAL;
    using Mapping = typename Contract::Mapping;

protected:
    struct CValidated {};
    CDictionaryReceiver(CValidated, Contract contract, std::optional<Mapping> candidate)
        : m_contract(std::move(contract)), m_mapping(std::move(candidate)) {}

public:
    static CResult<std::shared_ptr<Derived>>
    createImpl(Contract contract, std::optional<Mapping> candidate, CCallStackDebugContext& ctx) {
        if (candidate) {
            const auto valid = contract.evidenceImpl(*candidate, ctx);
            if (valid.encounteredError())
                return CResult<std::shared_ptr<Derived>>::propagateFailure(valid);
        }
        return std::shared_ptr<Derived>(
            new Derived(CValidated{}, std::move(contract), std::move(candidate)));
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    explicit CDictionaryReceiver(Contract contract, std::optional<Mapping> candidate = std::nullopt)
        : CDictionaryReceiver(CValidated{}, std::move(contract), std::move(candidate)) {
        if (m_mapping)
            (void)m_contract.evidence(*m_mapping);
    }
#endif
    CDictionaryReceiver(const CDictionaryReceiver&) = delete;
    CDictionaryReceiver& operator=(const CDictionaryReceiver&) = delete;
    CResult<CWireDictionaryReply> answerImpl(const CWireDictionaryToken& offer,
                                             CCallStackDebugContext& ctx) {
        using Result = CResult<CWireDictionaryReply>;
        if (m_state != State::INITIAL)
            LO6RS_FAIL(ctx, CError("Wire dictionary offer out of order"));
        if (const auto valid = m_contract.validateImpl(offer, ctx); valid.encounteredError())
            return Result::propagateFailure(valid);
        bool matches_bool = false;
        if (m_mapping) {
            const auto matches = m_contract.matchesImpl(offer, *m_mapping, ctx);
            if (matches.encounteredError())
                return Result::propagateFailure(matches);
            matches_bool = matches.value();
        }
        CWireDictionaryReply reply{offer, matches_bool ? WireDictionaryDecision::MATCH
                                                       : WireDictionaryDecision::REQUEST};
        m_token = offer;
        m_state = matches_bool ? State::READY : State::WAIT_TRANSFER;
        return reply;
    }
    CResult<CWireDictionaryConfirmation> acceptImpl(const CWireDictionaryTransfer& transfer,
                                                    CCallStackDebugContext& ctx) {
        using Result = CResult<CWireDictionaryConfirmation>;
        if (m_state != State::WAIT_TRANSFER)
            LO6RS_FAIL(ctx, CError("Wire dictionary transfer out of order"));
        if (const auto valid = m_contract.requireSameImpl(*m_token, transfer.m_token, ctx);
            valid.encounteredError())
            return Result::propagateFailure(valid);
        auto mapping = m_contract.decodeImpl(transfer.m_bytes, ctx);
        if (mapping.encounteredError())
            return Result::propagateFailure(mapping);
        const auto matches = m_contract.matchesImpl(*m_token, mapping.value(), ctx);
        if (matches.encounteredError())
            return Result::propagateFailure(matches);
        if (!matches.value())
            LO6RS_FAIL(ctx, CError("Wire dictionary synchronization digest mismatch"));
        CWireDictionaryConfirmation confirmation{*m_token};
        m_mapping = ::lo6rs::detail::take_fresh_success(std::move(mapping));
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
    const Mapping* mappingIfReady() const noexcept {
        return ready() ? &*m_mapping : nullptr;
    }
    CResult<const Mapping*> mappingImpl(CCallStackDebugContext& ctx) const {
        if (!ready())
            LO6RS_FAIL(ctx, CError("Wire dictionary agreement not established"));
        return &*m_mapping;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CWireDictionaryReply answer(const CWireDictionaryToken& offer) {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(answerImpl(offer, ctx));
    }
    /// @exceptionsonly
    CWireDictionaryConfirmation accept(const CWireDictionaryTransfer& transfer) {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(acceptImpl(transfer, ctx));
    }
    /// @exceptionsonly
    const Mapping& mapping() const {
        CCallStackDebugContext ctx;
        return *detail::legacy_result_value(mappingImpl(ctx));
    }
#endif
};
} // namespace wire_detail
/// Authoritative ordered string dictionary exchange.
class CWireStringDictionaryAuthority
    : public wire_detail::CDictionaryAuthority<CWireStringDictionaryAuthority,
                                               CWireStringDictionaryContract> {
public:
    using wire_detail::CDictionaryAuthority<CWireStringDictionaryAuthority,
                                            CWireStringDictionaryContract>::CDictionaryAuthority;
};
/// Receiver of an ordered string dictionary exchange.
class CWireStringDictionaryReceiver
    : public wire_detail::CDictionaryReceiver<CWireStringDictionaryReceiver,
                                              CWireStringDictionaryContract> {
public:
    using wire_detail::CDictionaryReceiver<CWireStringDictionaryReceiver,
                                           CWireStringDictionaryContract>::CDictionaryReceiver;
};
namespace wire_detail {
template <class Entry, class Endpoint>
CResult<std::function<std::optional<memory::Vector<Entry>>(const CContext&)>>
provider_impl(std::shared_ptr<const Endpoint> endpoint_ptr, CCallStackDebugContext& ctx) {
    using Provider = std::function<std::optional<memory::Vector<Entry>>(const CContext&)>;
    if (!endpoint_ptr)
        LO6RS_FAIL(ctx, CError("missing Wire dictionary endpoint"));
    return Provider([endpoint_ptr = std::move(endpoint_ptr)](
                        const CContext&) -> std::optional<memory::Vector<Entry>> {
        if (const auto* mapping_ptr = endpoint_ptr->mappingIfReady())
            return *mapping_ptr;
        return std::nullopt;
    });
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class Entry, class Endpoint>
std::function<std::optional<memory::Vector<Entry>>(const CContext&)>
provider(std::shared_ptr<const Endpoint> endpoint_ptr) {
    CCallStackDebugContext ctx;
    return detail::legacy_result_value(provider_impl<Entry>(std::move(endpoint_ptr), ctx));
}
#endif
} // namespace wire_detail
/// Bind a negotiated mapping to existing external dictionary consumers.
/// The provider retains its endpoint, returns unavailable until agreement, and
/// supplies the immutable ordered snapshot afterward. Use synchronously; the
/// state machine is not thread-safe. The dependent document verifies its own
/// digest as usual, independently of the negotiation evidence.
template <class Endpoint>
    requires(std::same_as<Endpoint, CWireStringDictionaryAuthority> ||
             std::same_as<Endpoint, CWireStringDictionaryReceiver>)
CResult<CExternalStringDictionaryProvider>
negotiated_string_dictionary_provider_impl(std::shared_ptr<const Endpoint> endpoint_ptr,
                                           CCallStackDebugContext& ctx) {
    return wire_detail::provider_impl<std::string>(std::move(endpoint_ptr), ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline CExternalStringDictionaryProvider negotiated_string_dictionary_provider(
    std::shared_ptr<const CWireStringDictionaryAuthority> endpoint_ptr) {
    return wire_detail::provider<std::string>(std::move(endpoint_ptr));
}
/// Receiver-side equivalent of the authoritative external dictionary provider.
/// @exceptionsonly
inline CExternalStringDictionaryProvider negotiated_string_dictionary_provider(
    std::shared_ptr<const CWireStringDictionaryReceiver> endpoint_ptr) {
    return wire_detail::provider<std::string>(std::move(endpoint_ptr));
}
#endif
} // namespace lo6rs::serialization
