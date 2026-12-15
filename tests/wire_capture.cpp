#include <lo6rs/stream/wire_capture.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition_bool, const char* message) {
    if (!condition_bool)
        throw std::runtime_error(message);
}
template <class F> void rejects(F action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected Wire capture rejection");
}
void capture() {
    const CWireStringDictionaryContract contract(
        "strings",
        std::make_shared<const CStoredStringDictionaryCodec>(decimal_index(), quoted_string()),
        crc32_digest());
    const CWireClassDictionaryContract class_contract(
        "classes",
        std::make_shared<const CStoredClassDictionaryCodec>(decimal_index(), quoted_string()),
        crc32_digest());
    const memory::Vector<std::string> words{"Wood", "Steel"};
    const memory::Vector<CBinaryClassLayout> layouts{{"Root", std::nullopt, {}}};
    auto subjects = [&](bool matching) {
        return CWireNegotiationReceiver::Subjects{
            std::make_shared<CWireStringDictionaryReceiver>(
                contract, matching ? std::optional(words) : std::nullopt),
            std::make_shared<CWireClassDictionaryReceiver>(class_contract)};
    };
    const CWireCaptureCodec codec;
    for (bool match : {false, true}) {
        CWireNegotiationAuthority sender(
            {std::make_shared<CWireStringDictionaryAuthority>(contract, words),
             std::make_shared<CWireClassDictionaryAuthority>(class_contract, layouts)});
        CWireNegotiationReceiver reader(subjects(match));
        CWireNegotiationCapture trace;
        while (!sender.ready()) {
            trace.push_back(sender.offer());
            trace.push_back(reader.receive(trace.back()));
            auto transfer = sender.receive(trace.back());
            if (transfer) {
                trace.push_back(*transfer);
                trace.push_back(reader.receive(trace.back()));
                check(!sender.receive(trace.back()), "unexpected authority output");
            }
        }
        const auto bytes = codec.encode(trace);
        check(codec.encode(codec.decode(bytes)) == bytes, "capture round trip not exact");
        auto replay_ptr = replay_wire_receiver(codec.decode(bytes), subjects(match));
        check(replay_ptr->ready() &&
                  session_string_dictionary_provider(replay_ptr, "strings")({}) ==
                      std::optional(words) &&
                  session_class_dictionary_provider(replay_ptr, "classes")({}).has_value(),
              "replay did not restore knowledge");
        rejects([&] { (void)replay_wire_receiver(trace, subjects(!match)); });
        auto bad = trace;
        bad.pop_back();
        rejects([&] { (void)replay_wire_receiver(bad, subjects(match)); });
        bad = trace;
        std::swap(bad[0], bad[1]);
        rejects([&] { (void)replay_wire_receiver(bad, subjects(match)); });
        bad = trace;
        std::get<CWireDictionaryReply>(bad[1]).m_token.m_evidence.m_digest[0] ^= 1;
        rejects([&] { (void)replay_wire_receiver(bad, subjects(match)); });
        bad = trace;
        bad.push_back(trace[0]);
        bad.push_back(trace[1]);
        rejects([&] { (void)replay_wire_receiver(bad, subjects(match)); });
        for (std::size_t i = 0; i < bytes.size(); ++i)
            rejects([&] { (void)codec.decode(std::string_view(bytes).substr(0, i)); });
        rejects([&] { (void)codec.decode(bytes + "!"); });
        CContext limits;
        limits.limits().m_maxGraphBytes = bytes.size() - 1;
        rejects([&] { (void)CWireCaptureCodec(limits).encode(trace); });
        rejects([&] { (void)CWireCaptureCodec(limits).decode(bytes); });
        limits.limits().m_maxGraphBytes = bytes.size();
        check(CWireCaptureCodec(limits).encode(trace) == bytes, "exact aggregate budget rejected");
        limits.limits().m_maxCollection = trace.size() - 1;
        rejects([&] { (void)CWireCaptureCodec(limits).decode(bytes); });
        rejects([&] { (void)CWireCaptureCodec(limits).encode(trace); });
    }
    rejects([&] { (void)replay_wire_receiver({}, subjects(true)); });
}
} // namespace
int main() try {
    capture();
    std::cout << "Wire capture PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
