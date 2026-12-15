#include <lo6rs/stream/wire_mixed_messages.hpp>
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
    throw std::runtime_error("expected mixed Wire message rejection");
}
void frames() {
    const CWireStringDictionaryContract strings(
        "strings",
        std::make_shared<const CStoredStringDictionaryCodec>(decimal_index(), quoted_string()),
        crc32_digest());
    const auto classes = class_reconciliation_contract("classes", crc32_digest());
    const memory::Vector<CBinaryClassLayout> layouts{{"Root", {}, {}}};
    CWireMixedAuthority authority(
        {std::make_shared<CWireStringDictionaryAuthority>(strings,
                                                          memory::Vector<std::string>{"a"}),
         std::make_shared<CWireReconciledClassAuthority>("classes", crc32_digest(), layouts)});
    CWireMixedReceiver receiver(
        {std::make_shared<CWireStringDictionaryReceiver>(strings),
         std::make_shared<CWireReconciledClassReceiver>("classes", crc32_digest(),
                                                        memory::Vector<CBinaryClassLayout>{})});
    const CWireMixedMessageCodec codec({classes});
    std::vector<std::string> frames;
    auto exchange = [&](const CWireMixedEvent& event) {
        auto bytes = codec.encode(event);
        check(codec.encode(codec.decode(bytes)) == bytes, "mixed frame round trip");
        for (std::size_t i = 0; i < bytes.size(); ++i)
            rejects([&] { (void)codec.decode(std::string_view(bytes).substr(0, i)); });
        rejects([&] { (void)codec.decode(bytes + "!"); });
        frames.push_back(bytes);
        return codec.decode(bytes);
    };
    while (!authority.ready()) {
        std::optional<CWireMixedEvent> next = authority.offer();
        while (next)
            next = authority.receive(exchange(receiver.receive(exchange(*next))));
    }
    check(receiver.ready(), "mixed framed negotiation incomplete");
    std::ostringstream out;
    for (const auto& frame : frames)
        out << frame;
    std::istringstream in(out.str() + "!");
    for (const auto& frame : frames)
        check(codec.encode(codec.read(in)) == frame, "sequential mixed frames");
    check(in.get() == '!', "mixed frame overread");
    const CWireMixedMessageCodec no_reconciliation;
    bool found = false;
    for (const auto& frame : frames)
        if (frame.substr(0, 4) == "LWR1") {
            found = true;
            rejects([&] { (void)no_reconciliation.decode(frame); });
            std::istringstream bounded(frame);
            rejects([&] { (void)codec.read(bounded, frame.size() - 1); });
            break;
        }
    check(found, "no refinement frames");
    auto token = classes.token(classes.snapshot(reconciliation_class_entries(layouts)));
    CWireDictionaryTransfer wrong{token, "not allowed"};
    rejects([&] { (void)codec.encode(wrong); });
    rejects([&] { (void)codec.decode(CWireMessageCodec().encode(wrong)); });
    // Full transfers remain valid for scopes without a reconciliation contract.
    const CWireDictionaryTransfer full{strings.evidence({"a"}), "payload"};
    const auto full_frame = CWireMessageCodec().encode(full);
    check(codec.encode(full) == full_frame, "full transfer encoding changed");
    check(codec.encode(codec.decode(full_frame)) == full_frame, "full transfer decoding changed");
    // The non-transfer specialization must still validate reconciliation evidence.
    auto invalid = token;
    invalid.m_evidence.m_algorithm = "wrong";
    rejects([&] { (void)codec.encode(invalid); });
    rejects([&] { (void)codec.decode(CWireMessageCodec().encode(invalid)); });
    rejects([&] { (void)CWireMixedMessageCodec({classes, classes}); });
    CContext limits;
    limits.limits().m_maxGraphBytes = 8;
    rejects([&] { (void)CWireMixedMessageCodec({classes}, limits).decode(frames.front()); });
    rejects([&] { (void)CWireMixedMessageCodec({classes}, limits).encode(token); });
}
} // namespace
int main() try {
    frames();
    std::cout << "Mixed Wire messages PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
