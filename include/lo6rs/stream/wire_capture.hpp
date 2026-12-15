/** @file
 * @brief Bounded negotiation captures and deterministic receiver-side replay.
 */
#pragma once
#include <lo6rs/stream/wire_session.hpp>

namespace lo6rs::serialization {
/// Messages in observed chronological order, including both directions.
using CWireNegotiationCapture = memory::Vector<CWireDictionaryMessage>;
/** Prototype LWC1 capture: magic, network-order 32-bit message count,
 * followed by exact LWN1 frames. Direction is implied by each message kind.
 * Starting dictionaries and the agreed protocol configuration are external;
 * a capture of a matching branch does not contain the matched dictionary.
 * This codec checks framing, not the state-machine path.
 */
class CWireCaptureCodec {
    CWireMessageCodec m_messages;
    std::size_t m_maxBytes, m_maxCount;

public:
    explicit CWireCaptureCodec(const CContext& limits = {})
        : m_messages(limits), m_maxBytes(limits.limits().m_maxGraphBytes),
          m_maxCount(limits.limits().m_maxCollection) {}
    std::string encode(const CWireNegotiationCapture& messages) const {
        if (messages.size() > m_maxCount)
            throw CLegacyException("Wire capture count limit exceeded");
        std::stringbuf buffer;
        auto remaining = m_maxBytes;
        detail::CLimitedOutput limited(&buffer, remaining);
        std::ostream out(&limited);
        detail::literal(out, "LWC1");
        network_index32()->write(out, messages.size());
        for (const auto& message : messages)
            m_messages.write(out, message);
        return std::move(buffer).str();
    }
    CWireNegotiationCapture decode(std::string_view bytes) const {
        if (bytes.size() > m_maxBytes)
            throw CLegacyException("Wire capture byte limit exceeded");
        std::istringstream in{std::string(bytes)};
        if (detail::sized_string_read(in, 4, 4, std::string{}) != "LWC1")
            throw CLegacyException("invalid Wire capture header");
        const auto count = network_index32()->read(in);
        if (count > m_maxCount || count > (bytes.size() - 8) / 8)
            throw CLegacyException("invalid Wire capture count");
        CWireNegotiationCapture result;
        // The outer bound also prevents a forged message length from allocating
        // more than the remaining capture bytes (not merely the per-frame limit).
        detail::CLimitedInput limited(in.rdbuf(), bytes.size() - 8);
        std::istream body(&limited);
        for (std::size_t i = 0; i < count; ++i) {
            // The existing codec retains the caller's field limit; clamp the
            // frame extent separately through its bounded-read overload.
            result.push_back(m_messages.read(body, limited.remaining()));
        }
        if (limited.remaining())
            throw CLegacyException("trailing Wire capture data");
        return result;
    }
};
/** Replay from fresh, caller-selected receiver subjects and initial knowledge.
 * Every generated reply must equal its recorded counterpart. Publish the
 * session only after the entire path is consumed and all subjects agree.
 * Subjects are handed over for exclusive use: do not retain mutable aliases;
 * on failure discard them. No transport, native installation or object data
 * is replayed by this negotiation-only helper.
 */
inline std::shared_ptr<CWireNegotiationReceiver>
replay_wire_receiver(const CWireNegotiationCapture& messages,
                     CWireNegotiationReceiver::Subjects subjects, const CContext& limits = {}) {
    if (messages.size() > limits.limits().m_maxCollection || messages.size() % 2)
        throw CLegacyException("invalid Wire replay message count");
    auto session_ptr = std::make_shared<CWireNegotiationReceiver>(std::move(subjects), limits);
    const CWireMessageCodec codec(limits);
    auto remaining = limits.limits().m_maxGraphBytes;
    for (std::size_t i = 0; i < messages.size(); i += 2) {
        const auto incoming = codec.encode(messages[i]);
        const auto recorded = codec.encode(messages[i + 1]);
        if (incoming.size() > remaining || recorded.size() > remaining - incoming.size())
            throw CLegacyException("Wire replay byte limit exceeded");
        remaining -= incoming.size() + recorded.size();
        if (codec.encode(session_ptr->receive(messages[i])) != recorded)
            throw CLegacyException("Wire replay decision disagrees with capture");
    }
    if (!session_ptr->ready())
        throw CLegacyException("incomplete Wire replay agreement");
    return session_ptr;
}
} // namespace lo6rs::serialization
