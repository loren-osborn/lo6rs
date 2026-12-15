#include <lo6rs/stream/wire_messages.hpp>
#include <iostream>
#include <sstream>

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
    throw std::runtime_error("expected Wire message rejection");
}
void framing() {
    const CWireMessageCodec codec;
    const CWireDictionaryToken token{"s", {"a", std::string("\0\xff", 2)}};
    const auto offer = codec.encode(token);
    check(offer == std::string("LWN1\0\0\0\x11\x01\0\0\0\x01s\0\0\0\x01"
                               "a\0\0\0\x02\0\xff",
                               25),
          "unexpected offer bytes");
    const auto match = codec.encode(CWireDictionaryReply{token, WireDictionaryDecision::MATCH});
    const auto request = codec.encode(CWireDictionaryReply{token, WireDictionaryDecision::REQUEST});
    const auto transfer = codec.encode(CWireDictionaryTransfer{token, std::string("\0x\xff", 3)});
    const auto confirmation = codec.encode(CWireDictionaryConfirmation{token});
    std::istringstream in(offer + match + request + transfer + confirmation + "!");
    auto result = std::get<CWireDictionaryToken>(codec.read(in));
    check(result.m_scope == "s" && result.m_evidence.m_digest == token.m_evidence.m_digest,
          "offer mismatch");
    check(std::get<CWireDictionaryReply>(codec.read(in)).m_decision ==
              WireDictionaryDecision::MATCH,
          "match mismatch");
    check(std::get<CWireDictionaryReply>(codec.read(in)).m_decision ==
              WireDictionaryDecision::REQUEST,
          "request mismatch");
    check(std::get<CWireDictionaryTransfer>(codec.read(in)).m_bytes == std::string("\0x\xff", 3),
          "transfer mismatch");
    check(std::get<CWireDictionaryConfirmation>(codec.read(in)).m_token.m_scope == "s" &&
              in.get() == '!',
          "frame consumed next byte");
    for (const auto& frame : {offer, match, request, transfer, confirmation}) {
        for (std::size_t n = 0; n < frame.size(); ++n)
            rejects([&] { (void)codec.decode(std::string_view(frame).substr(0, n)); });
        rejects([&] { (void)codec.decode(frame + "!"); });
    }
    auto bad = offer;
    bad[0] = 'X';
    rejects([&] { (void)codec.decode(bad); });
    bad = offer;
    bad[8] = '\x7f';
    rejects([&] { (void)codec.decode(bad); });
    bad = offer;
    bad[9] = '\x7f';
    rejects([&] { (void)codec.decode(bad); });
    bad = match;
    bad.back() = '\x7f';
    rejects([&] { (void)codec.decode(bad); });
    bad = offer;
    ++bad[7];
    rejects([&] { (void)codec.decode(bad + "!"); });
    std::istringstream oversized(offer);
    rejects([&] { (void)codec.read(oversized, offer.size() - 1); });
    check(oversized.tellg() == std::streampos(8), "enclosing frame budget read payload");
    rejects([&] { (void)codec.encode(CWireDictionaryToken{"", token.m_evidence}); });
    rejects([&] {
        (void)codec.encode(CWireDictionaryReply{token, static_cast<WireDictionaryDecision>(99)});
    });
    CContext limits;
    limits.limits().m_maxGraphBytes = offer.size() - 1;
    const CWireMessageCodec bounded(limits);
    std::ostringstream out;
    rejects([&] { bounded.write(out, token); });
    check(out.str().empty(), "invalid message published output");
    rejects([&] { (void)bounded.decode(offer); });
    limits.limits().m_maxGraphBytes = offer.size();
    check(CWireMessageCodec(limits).encode(token) == offer, "exact byte budget rejected");
    limits.limits().m_maxString = 1;
    rejects([&] { (void)CWireMessageCodec(limits).decode(offer); });
}
void exchange() {
    const CWireMessageCodec codec;
    const CWireStringDictionaryContract contract(
        "s", std::make_shared<const CStoredStringDictionaryCodec>(decimal_index(), quoted_string()),
        crc32_digest());
    for (bool match : {false, true}) {
        const memory::Vector<std::string> entries{"Wood", "Steel"};
        CWireStringDictionaryAuthority sender(contract, entries);
        CWireStringDictionaryReceiver receiver(contract,
                                               match ? std::optional(entries) : std::nullopt);
        const auto offer =
            std::get<CWireDictionaryToken>(codec.decode(codec.encode(sender.offer())));
        auto reply =
            std::get<CWireDictionaryReply>(codec.decode(codec.encode(receiver.answer(offer))));
        auto transfer = sender.respond(reply);
        check(transfer.has_value() != match, "incorrect byte exchange branch");
        if (transfer) {
            auto received =
                std::get<CWireDictionaryTransfer>(codec.decode(codec.encode(*transfer)));
            auto confirmation = std::get<CWireDictionaryConfirmation>(
                codec.decode(codec.encode(receiver.accept(received))));
            sender.confirm(confirmation);
        }
        check(sender.ready() && receiver.ready() && receiver.mapping() == entries,
              "byte exchange did not synchronize");
    }
}
} // namespace
int main() try {
    framing();
    exchange();
    std::cout << "Wire messages PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
