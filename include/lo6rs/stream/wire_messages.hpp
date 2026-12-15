/** @file
 * @brief Bounded physical messages for the typed Wire dictionary exchange.
 */
#pragma once
#include <lo6rs/stream/wire_dictionary.hpp>
#include <variant>

namespace lo6rs::serialization {
/// Offer/transfer originate at the authority; reply/confirmation at the receiver.
using CWireDictionaryMessage = std::variant<CWireDictionaryToken, CWireDictionaryReply,
                                            CWireDictionaryTransfer, CWireDictionaryConfirmation>;
/** Prototype LWN1 message representation, independent of dictionary encoding.
 * Four magic bytes, a network-order 32-bit body extent, a one-byte kind, then
 * length-prefixed scope, algorithm and digest. Reply adds a decision byte;
 * transfer adds a length-prefixed payload. All lengths count octets.
 * Limits include the entire frame. A malformed input is not rewound; the
 * caller must abandon or explicitly recover the transport. No state changes
 * or authentication are performed by this codec.
 */
class CWireMessageCodec {
    std::size_t m_maxFrame, m_maxString;
    static constexpr std::size_t HEADER_BYTES = 8;
    static void putBytes(std::ostream& out, std::string_view bytes, std::size_t limit,
                         bool nonempty) {
        if (bytes.size() > limit || (nonempty && bytes.empty()))
            throw CLegacyException("invalid Wire message field extent");
        network_index32()->write(out, bytes.size());
        detail::literal(out, bytes);
    }
    static std::string getBytes(std::istream& in, const detail::CLimitedInput& bound,
                                std::size_t limit, bool nonempty) {
        const auto size = network_index32()->read(in);
        if (size > bound.remaining() || size > limit || (nonempty && !size))
            throw CLegacyException("invalid Wire message field extent");
        return detail::sized_string_read(in, size, limit, std::string{});
    }
    void putToken(std::ostream& out, const CWireDictionaryToken& token) const {
        putBytes(out, token.m_scope, m_maxString, true);
        putBytes(out, token.m_evidence.m_algorithm, m_maxString, true);
        putBytes(out, token.m_evidence.m_digest, m_maxString, true);
    }
    CWireDictionaryToken getToken(std::istream& in, const detail::CLimitedInput& bound) const {
        return {getBytes(in, bound, m_maxString, true),
                {getBytes(in, bound, m_maxString, true), getBytes(in, bound, m_maxString, true)}};
    }

public:
    explicit CWireMessageCodec(const CContext& limits = {})
        : m_maxFrame(limits.limits().m_maxGraphBytes), m_maxString(limits.limits().m_maxString) {}
    std::string encode(const CWireDictionaryMessage& message) const {
        if (m_maxFrame < HEADER_BYTES)
            throw CLegacyException("Wire message frame limit exceeded");
        std::stringbuf buffer;
        auto remaining = std::min(m_maxFrame - HEADER_BYTES, static_cast<std::size_t>(UINT32_MAX));
        detail::CLimitedOutput limited(&buffer, remaining);
        std::ostream body(&limited);
        std::visit(
            [&](const auto& value) {
                using T = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<T, CWireDictionaryToken>) {
                    detail::put(body, 1);
                    putToken(body, value);
                } else if constexpr (std::is_same_v<T, CWireDictionaryReply>) {
                    detail::put(body, 2);
                    putToken(body, value.m_token);
                    if (value.m_decision == WireDictionaryDecision::MATCH)
                        detail::put(body, 0);
                    else if (value.m_decision == WireDictionaryDecision::REQUEST)
                        detail::put(body, 1);
                    else
                        throw CLegacyException("invalid Wire message decision");
                } else if constexpr (std::is_same_v<T, CWireDictionaryTransfer>) {
                    detail::put(body, 3);
                    putToken(body, value.m_token);
                    putBytes(body, value.m_bytes, m_maxFrame, false);
                } else {
                    detail::put(body, 4);
                    putToken(body, value.m_token);
                }
            },
            message);
        auto payload = std::move(buffer).str();
        std::ostringstream out;
        detail::literal(out, "LWN1");
        network_index32()->write(out, payload.size());
        detail::literal(out, payload);
        return std::move(out).str();
    }
    /// Validate and stage a whole message before writing; I/O errors may partially publish.
    void write(std::ostream& out, const CWireDictionaryMessage& message) const {
        detail::literal(out, encode(message));
    }
    /// Consume one frame, without seeking or reading the next frame.
    /// A known enclosing extent may further cap the frame before allocation.
    CWireDictionaryMessage read(std::istream& in, std::size_t available = SIZE_MAX) const {
        const auto max_frame = std::min(m_maxFrame, available);
        if (max_frame < HEADER_BYTES ||
            detail::sized_string_read(in, 4, 4, std::string{}) != "LWN1")
            throw CLegacyException("invalid Wire message header");
        auto size = network_index32()->read(in);
        if (!size || size > max_frame - HEADER_BYTES)
            throw CLegacyException("Wire message frame limit exceeded");
        detail::CLimitedInput limited(in.rdbuf(), size);
        std::istream body(&limited);
        const auto kind = detail::get(body);
        if (kind < 1 || kind > 4)
            throw CLegacyException("unknown Wire message kind");
        auto token = getToken(body, limited);
        CWireDictionaryMessage result;
        switch (kind) {
        case 1:
            result = std::move(token);
            break;
        case 2: {
            const auto decision = detail::get(body);
            if (decision != 0 && decision != 1)
                throw CLegacyException("invalid Wire message decision");
            result = CWireDictionaryReply{std::move(token), decision == 0
                                                                ? WireDictionaryDecision::MATCH
                                                                : WireDictionaryDecision::REQUEST};
            break;
        }
        case 3:
            result = CWireDictionaryTransfer{std::move(token),
                                             getBytes(body, limited, m_maxFrame, false)};
            break;
        case 4:
            result = CWireDictionaryConfirmation{std::move(token)};
            break;
        default:
            throw CLegacyException("unknown Wire message kind");
        }
        if (limited.remaining() || !body)
            throw CLegacyException("Wire message body extent mismatch");
        return result;
    }
    CWireDictionaryMessage decode(std::string_view bytes) const {
        if (bytes.size() > m_maxFrame)
            throw CLegacyException("Wire message frame limit exceeded");
        std::istringstream in{std::string(bytes)};
        auto result = read(in, bytes.size());
        binary_detail::require_end(in);
        return result;
    }
};
} // namespace lo6rs::serialization
