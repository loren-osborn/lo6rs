#include <lo6rs/stream/wire_mixed_recording.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
template <class F> void rejects(F action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected mixed recording rejection");
}
void recordings() {
    const CWireStringDictionaryContract strings(
        "strings",
        std::make_shared<const CStoredStringDictionaryCodec>(decimal_index(), quoted_string()),
        crc32_digest());
    const memory::Vector<std::string> names{"a", "b"};
    const memory::Vector<CBinaryClassLayout> layouts{{"Root", {}, {}}};
    const auto classes = class_reconciliation_contract("classes", crc32_digest());
    const CWireMixedMessageCodec messages({classes});
    const CWireMixedRecordingCodec codec(messages);
    auto subjects = [&](bool have_strings) {
        return CWireMixedReceiver::Subjects{
            std::make_shared<CWireStringDictionaryReceiver>(
                strings, have_strings ? std::optional(names) : std::nullopt),
            std::make_shared<CWireReconciledClassReceiver>("classes", crc32_digest(),
                                                           memory::Vector<CBinaryClassLayout>{})};
    };
    CWireMixedAuthority authority(
        {std::make_shared<CWireStringDictionaryAuthority>(strings, names),
         std::make_shared<CWireReconciledClassAuthority>("classes", crc32_digest(), layouts)});
    CWireMixedReceiver receiver(subjects(true));
    CWireMixedRecording recording;
    while (!authority.ready()) {
        std::optional<CWireMixedEvent> next = authority.offer();
        while (next) {
            recording.m_negotiation.push_back(*next);
            auto reply = receiver.receive(*next);
            recording.m_negotiation.push_back(reply);
            next = authority.receive(reply);
        }
    }
    // Payload bytes are deliberately opaque to this transport-only codec.
    std::ostringstream frame;
    lo6rs::serialization::detail::literal(frame, "LWG1");
    network_index32()->write(frame, 3);
    lo6rs::serialization::detail::literal(frame, std::string_view("a\0b", 3));
    recording.m_graphFrames = {frame.str(), frame.str()};
    const auto bytes = codec.encode(recording);
    const auto restored = codec.decode(bytes);
    check(codec.encode(restored) == bytes && restored.m_graphFrames == recording.m_graphFrames,
          "mixed recording round trip");
    for (std::size_t i = 0; i < bytes.size(); ++i)
        rejects([&] { (void)codec.decode(std::string_view(bytes).substr(0, i)); });
    rejects([&] { (void)codec.decode(bytes + "!"); });
    auto replay = replay_mixed_wire_receiver(restored, subjects(true), codec);
    check(replay->ready() && *session_string_dictionary_provider(replay, "strings")({}) == names,
          "recorded mixed agreement");
    check(canonical_class_dictionary(*session_class_dictionary_provider(replay, "classes")({})) ==
              canonical_class_dictionary(layouts),
          "recorded class agreement");
    rejects([&] { (void)replay_mixed_wire_receiver(restored, subjects(false), codec); });
    auto bad = restored;
    bad.m_negotiation.resize(bad.m_negotiation.size() - 2);
    rejects([&] { (void)replay_mixed_wire_receiver(bad, subjects(true), codec); });
    bad = restored;
    bad.m_negotiation.pop_back();
    rejects([&] { (void)codec.encode(bad); });
    bad = restored;
    bad.m_graphFrames[0].pop_back();
    rejects([&] { (void)codec.encode(bad); });
    bad = restored;
    std::swap(bad.m_negotiation[0], bad.m_negotiation[1]);
    rejects([&] { (void)replay_mixed_wire_receiver(bad, subjects(true), codec); });
    CContext limits;
    limits.limits().m_maxGraphBytes = bytes.size() - 1;
    rejects([&] { (void)CWireMixedRecordingCodec(messages, limits).encode(restored); });
    rejects([&] { (void)CWireMixedRecordingCodec(messages, limits).decode(bytes); });
    limits = {};
    limits.limits().m_maxCollection = restored.m_negotiation.size();
    rejects([&] { (void)CWireMixedRecordingCodec(messages, limits).decode(bytes); });
    rejects([&] { (void)CWireMixedRecordingCodec(messages, limits).encode(restored); });
}
} // namespace
int main() try {
    recordings();
    std::cout << "Mixed Wire recording PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
