/** @file
 * @brief Unified bounded mixed negotiation and graph recording.
 */
#pragma once
#include <lo6rs/stream/wire_mixed_messages.hpp>

namespace lo6rs::serialization {
/** A negotiation prefix followed by authority-originated graph frames.
 * Initial candidate knowledge and the protocol/graph configuration are external.
 * Graph payloads are opaque here; the ordinary graph reader validates them.
 */
struct CWireMixedRecording {
    std::vector<CWireMixedEvent> m_negotiation;
    std::vector<std::string> m_graphFrames;
};
/** LWM1: magic, network-order u32 negotiation count and graph count, then
 * complete LWN1/LWR1 events and LWG1 frames in their original order. Every
 * negotiation pair is an authority event followed by a receiver response;
 * replay (not this framing codec) checks direction and the state machine.
 * No timestamps, renegotiation, configuration discovery or authentication.
 */
class CWireMixedRecordingCodec {
    CWireMixedMessageCodec m_messages;
    std::size_t m_maxBytes, m_maxCount;
    static constexpr std::size_t HEADER_BYTES = 12;
    void counts(std::size_t events, std::size_t graphs) const {
        if (!events || events % 2 || events > m_maxCount || graphs > m_maxCount - events)
            throw CLegacyException("invalid mixed recording count");
    }
    static std::size_t graphExtent(std::istream& in, std::size_t available) {
        if (available < 8 || detail::sized_string_read(in, 4, 4, std::string{}) != "LWG1")
            throw CLegacyException("invalid recorded graph frame header");
        auto extent = network_index32()->read(in);
        if (!extent || extent > available - 8)
            throw CLegacyException("invalid recorded graph frame extent");
        return extent;
    }
    static void validateGraph(std::string_view frame) {
        std::istringstream in{std::string(frame)};
        if (graphExtent(in, frame.size()) != frame.size() - 8)
            throw CLegacyException("trailing recorded graph frame bytes");
    }

public:
    explicit CWireMixedRecordingCodec(CWireMixedMessageCodec messages, const CContext& limits = {})
        : m_messages(std::move(messages)), m_maxBytes(limits.limits().m_maxGraphBytes),
          m_maxCount(limits.limits().m_maxCollection) {}
    std::string encodeEvent(const CWireMixedEvent& event) const {
        return m_messages.encode(event);
    }
    std::string encode(const CWireMixedRecording& recording) const {
        counts(recording.m_negotiation.size(), recording.m_graphFrames.size());
        std::stringbuf buffer;
        auto remaining = m_maxBytes;
        detail::CLimitedOutput limited(&buffer, remaining);
        std::ostream out(&limited);
        detail::literal(out, "LWM1");
        network_index32()->write(out, recording.m_negotiation.size());
        network_index32()->write(out, recording.m_graphFrames.size());
        for (const auto& event : recording.m_negotiation)
            detail::literal(out, encodeEvent(event));
        for (const auto& frame : recording.m_graphFrames) {
            if (frame.size() > remaining)
                throw CLegacyException("mixed recording byte limit exceeded");
            validateGraph(frame);
            detail::literal(out, frame);
        }
        if (!out)
            throw CLegacyException("mixed recording write failed");
        return std::move(buffer).str();
    }
    CWireMixedRecording decode(std::string_view bytes) const {
        if (bytes.size() < HEADER_BYTES || bytes.size() > m_maxBytes)
            throw CLegacyException("invalid mixed recording extent");
        std::istringstream in{std::string(bytes)};
        if (detail::sized_string_read(in, 4, 4, std::string{}) != "LWM1")
            throw CLegacyException("invalid mixed recording header");
        const auto events = network_index32()->read(in);
        const auto graphs = network_index32()->read(in);
        counts(events, graphs);
        if (events + graphs > (bytes.size() - HEADER_BYTES) / 9)
            throw CLegacyException("invalid mixed recording extent/count");
        detail::CLimitedInput limited(in.rdbuf(), bytes.size() - HEADER_BYTES);
        std::istream body(&limited);
        CWireMixedRecording result;
        for (std::size_t i = 0; i < events; ++i)
            result.m_negotiation.push_back(m_messages.read(body, limited.remaining()));
        for (std::size_t i = 0; i < graphs; ++i) {
            auto extent = graphExtent(body, limited.remaining());
            std::ostringstream frame;
            detail::literal(frame, "LWG1");
            network_index32()->write(frame, extent);
            detail::literal(
                frame, detail::sized_string_read(body, extent, limited.remaining(), std::string{}));
            result.m_graphFrames.push_back(std::move(frame).str());
        }
        if (limited.remaining() || !body)
            throw CLegacyException("mixed recording extent mismatch");
        return result;
    }
};
/** Replay against fresh, exclusively handed-over receiver subjects. All
 * generated responses must match the recording; a match branch still needs
 * the original candidate knowledge. No graph or native catalog is installed
 * here. Use the returned session and ordinary graph reader on each frame.
 * Discard the supplied subjects on failure, including retained aliases.
 */
inline std::shared_ptr<CWireMixedReceiver>
replay_mixed_wire_receiver(const CWireMixedRecording& recording,
                           CWireMixedReceiver::Subjects subjects,
                           const CWireMixedRecordingCodec& codec, const CContext& limits = {}) {
    (void)codec.encode(recording);
    auto session_ptr = std::make_shared<CWireMixedReceiver>(std::move(subjects), limits);
    for (std::size_t i = 0; i < recording.m_negotiation.size(); i += 2) {
        auto reply = session_ptr->receive(recording.m_negotiation[i]);
        if (codec.encodeEvent(reply) != codec.encodeEvent(recording.m_negotiation[i + 1]))
            throw CLegacyException("mixed Wire replay disagrees with recording");
    }
    if (!session_ptr->ready())
        throw CLegacyException("incomplete mixed Wire recording");
    return session_ptr;
}
} // namespace lo6rs::serialization
