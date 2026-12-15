#include <lo6rs/stream/wire_dictionary.hpp>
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
    throw std::runtime_error("expected Wire dictionary rejection");
}
void negotiation() {
    auto codec_ptr =
        std::make_shared<const CStoredStringDictionaryCodec>(decimal_index(), quoted_string());
    const CWireStringDictionaryContract contract("shared strings", codec_ptr, crc32_digest());
    const memory::Vector<std::string> entries{"Wood", "Steel", "Stone", ""};
    CWireStringDictionaryAuthority authority(contract, entries);
    CWireStringDictionaryReceiver matching(contract, entries);
    rejects([&] { (void)authority.mapping(); });
    rejects([&] { (void)matching.mapping(); });
    const auto offer = authority.offer();
    rejects([&] { (void)authority.offer(); });
    auto wrong_offer = offer;
    wrong_offer.m_scope = "other";
    rejects([&] { (void)matching.answer(wrong_offer); });
    wrong_offer = offer;
    wrong_offer.m_evidence.m_algorithm = "unknown";
    rejects([&] { (void)matching.answer(wrong_offer); });
    const auto match = matching.answer(offer);
    check(match.m_decision == WireDictionaryDecision::MATCH && matching.ready() &&
              !authority.ready(),
          "matching branch not selected");
    check(!authority.respond(match) && authority.ready() && authority.mapping() == entries &&
              matching.mapping() == entries,
          "matching branch unexpectedly transferred dictionary");
    rejects([&] { (void)authority.respond(match); });
    rejects([&] { (void)matching.answer(offer); });

    for (auto candidate :
         {std::optional<memory::Vector<std::string>>{},
          std::optional<memory::Vector<std::string>>{{"Steel", "Wood", "Stone", ""}}}) {
        CWireStringDictionaryAuthority sender(contract, entries);
        CWireStringDictionaryReceiver receiver(contract, candidate);
        const auto next_offer = sender.offer();
        auto request = receiver.answer(next_offer);
        check(request.m_decision == WireDictionaryDecision::REQUEST && !receiver.ready(),
              "mismatch or absent candidate did not request dictionary");
        auto invalid = request;
        invalid.m_token.m_evidence.m_digest.at(0) ^= 1;
        rejects([&] { (void)sender.respond(invalid); });
        invalid = request;
        invalid.m_decision = static_cast<WireDictionaryDecision>(99);
        rejects([&] { (void)sender.respond(invalid); });
        auto transfer = sender.respond(request);
        check(transfer && transfer->m_bytes == codec_ptr->encode(entries) && !sender.ready(),
              "synchronization branch did not transfer expected encoding");
        auto corrupt = *transfer;
        corrupt.m_bytes = codec_ptr->encode({"Wood", "Stone", "Steel", ""});
        rejects([&] { (void)receiver.accept(corrupt); });
        corrupt = *transfer;
        corrupt.m_bytes.pop_back();
        rejects([&] { (void)receiver.accept(corrupt); });
        corrupt = *transfer;
        corrupt.m_token.m_scope = "other";
        rejects([&] { (void)receiver.accept(corrupt); });
        check(!receiver.ready(), "failed transfer published mapping");
        rejects([&] { (void)receiver.mapping(); });
        const auto confirmation = receiver.accept(*transfer);
        check(receiver.ready() && !sender.ready() && receiver.mapping() == entries,
              "verified transfer did not publish receiver mapping");
        auto wrong_confirmation = confirmation;
        wrong_confirmation.m_token.m_evidence.m_digest.at(0) ^= 1;
        rejects([&] { sender.confirm(wrong_confirmation); });
        sender.confirm(confirmation);
        check(sender.ready() && sender.mapping() == entries,
              "confirmation did not unlock authority");
        rejects([&] { sender.confirm(confirmation); });
        rejects([&] { (void)receiver.accept(*transfer); });
    }
    CWireStringDictionaryAuthority early(contract, entries);
    rejects([&] { (void)early.respond(match); });
    CWireStringDictionaryReceiver early_receiver(contract, entries);
    rejects([&] { (void)early_receiver.accept({offer, codec_ptr->encode(entries)}); });
    rejects([&] { (void)CWireStringDictionaryAuthority(contract, {"repeat", "repeat"}); });
    rejects([&] {
        (void)CWireStringDictionaryReceiver(contract, memory::Vector<std::string>{"x", "x"});
    });
    CContext limits;
    limits.limits().m_maxCollection = 1;
    const CWireStringDictionaryContract limited("shared strings", codec_ptr, crc32_digest(),
                                                limits);
    rejects([&] { (void)CWireStringDictionaryAuthority(limited, entries); });
    rejects([&] { (void)CWireStringDictionaryContract("", codec_ptr, crc32_digest()); });
    rejects([&] { (void)CWireStringDictionaryContract("shared strings", {}, crc32_digest()); });
    rejects([&] { (void)CWireStringDictionaryContract("shared strings", codec_ptr, {}); });
}
} // namespace
int main() try {
    negotiation();
    std::cout << "Wire dictionary negotiation PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
