/** @file
 * @brief Prototype framed graph messages dependent on agreed Wire knowledge.
 */
#pragma once
#include <lo6rs/binary/document.hpp>
#include <lo6rs/stream/wire_mixed_session.hpp>

namespace lo6rs::serialization {
namespace wire_detail {
template <class Session>
CBinaryConfiguration graphConfiguration(const std::shared_ptr<Session>& session_ptr,
                                        CBinaryConfiguration configuration,
                                        std::string_view strings, std::string_view classes) {
    if (configuration.m_externalStrings || configuration.m_externalClasses)
        throw CLegacyException("Wire graph configuration already has dictionary providers");
    configuration.m_externalStrings = session_string_dictionary_provider(session_ptr, strings);
    configuration.m_externalClasses = session_class_dictionary_provider(session_ptr, classes);
    // The ordinary Binary plan validates the required digest policies and revision.
    return configuration;
}
inline constexpr std::size_t GRAPH_HEADER_BYTES = 8;
inline CContext graphPayloadLimits(const CContext& options) {
    if (options.limits().m_maxGraphBytes < GRAPH_HEADER_BYTES)
        throw CLegacyException("Wire graph frame limit exceeded");
    auto result = options;
    result.limits().m_maxGraphBytes =
        std::min(options.limits().m_maxGraphBytes - GRAPH_HEADER_BYTES,
                 static_cast<std::size_t>(UINT32_MAX));
    return result;
}
} // namespace wire_detail
/** Authoritative graph messages using the immutable ordered session mappings.
 * Caller selects the agreed sectioned Binary plan and digest policies before
 * the exchange. LWG1 frames are magic + network-order 32-bit payload extent +
 * ordinary Binary graph. Each frame has fresh physical identities. Output is
 * staged before publication, but transport I/O failures can partially write.
 */
class CWireGraphWriter {
    std::function<bool()> m_ready;
    const CCompiledBinaryFormat m_format;

public:
    CWireGraphWriter(std::shared_ptr<CWireNegotiationAuthority> session_ptr,
                     CBinaryConfiguration configuration, std::string_view strings,
                     std::string_view classes)
        : m_ready([session_ptr] { return session_ptr->ready(); }),
          m_format(wire_detail::graphConfiguration(session_ptr, std::move(configuration), strings,
                                                   classes)) {}
    template <class Session>
        requires std::is_same_v<Session, CWireMixedAuthority>
    CWireGraphWriter(std::shared_ptr<Session> session_ptr, CBinaryConfiguration configuration,
                     std::string_view strings, std::string_view classes)
        : m_ready([session_ptr] { return session_ptr->ready(); }),
          m_format(wire_detail::graphConfiguration(session_ptr, std::move(configuration), strings,
                                                   classes)) {}
    void write(std::ostream& out, const CObject& root, const CContext& options = {}) const {
        if (!m_ready() || !out)
            throw CLegacyException(
                "Wire graph output unavailable before agreement or invalid stream");
        auto child = wire_detail::graphPayloadLimits(options);
        const auto bytes = stream_detail::stage_payload(
            child, [&](std::ostream& staged) { m_format.writeGraph(staged, root, child); });
        detail::literal(out, "LWG1");
        network_index32()->write(out, bytes.size());
        detail::literal(out, bytes);
    }
};
/** Receive exactly one graph using the verified session dictionaries. Reject
 * premature input without consuming bytes. The outer asset read transaction
 * covers both graph reconstruction and complete frame consumption. A failed
 * transport/frame is not rewound; discard it or explicitly recover outside.
 */
class CWireGraphReader {
    std::function<bool()> m_ready;
    const CCompiledBinaryFormat m_format;

public:
    CWireGraphReader(std::shared_ptr<CWireNegotiationReceiver> session_ptr,
                     CBinaryConfiguration configuration, std::string_view strings,
                     std::string_view classes)
        : m_ready([session_ptr] { return session_ptr->ready(); }),
          m_format(wire_detail::graphConfiguration(session_ptr, std::move(configuration), strings,
                                                   classes)) {}
    template <class Session>
        requires std::is_same_v<Session, CWireMixedReceiver>
    CWireGraphReader(std::shared_ptr<Session> session_ptr, CBinaryConfiguration configuration,
                     std::string_view strings, std::string_view classes)
        : m_ready([session_ptr] { return session_ptr->ready(); }),
          m_format(wire_detail::graphConfiguration(session_ptr, std::move(configuration), strings,
                                                   classes)) {}
    CObjectGraph read(std::istream& in, const CContext& options = {}) const {
        if (!m_ready() || !in)
            throw CLegacyException(
                "Wire graph input unavailable before agreement or invalid stream");
        auto child = wire_detail::graphPayloadLimits(options);
        if (detail::sized_string_read(in, 4, 4, std::string{}) != "LWG1")
            throw CLegacyException("invalid Wire graph frame header");
        const auto size = network_index32()->read(in);
        if (!size || size > child.limits().m_maxGraphBytes)
            throw CLegacyException("Wire graph payload extent exceeded");
        detail::CLimitedInput limited(in.rdbuf(), size);
        std::istream payload(&limited);
        detail::CAssetReadScope asset_scope(child);
        auto graph = m_format.readGraph(payload, asset_scope.options());
        if (limited.remaining() || !payload)
            throw CLegacyException("Wire graph frame extent mismatch");
        asset_scope.commit();
        return graph;
    }
};
} // namespace lo6rs::serialization
