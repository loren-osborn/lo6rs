#include <lo6rs/stream/wire_class_dictionary.hpp>
#include <lo6rs/stream/wire_messages.hpp>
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
    throw std::runtime_error("expected Wire class dictionary rejection");
}
void negotiation() {
    const auto codec_ptr =
        std::make_shared<const CStoredClassDictionaryCodec>(decimal_index(), quoted_string());
    const CWireClassDictionaryContract contract("classes", codec_ptr, crc32_digest());
    const CWireMessageCodec messages;
    const memory::Vector<CBinaryClassLayout> entries{
        {"Root", std::nullopt, {{"x", {"int", {}, {}}}}},
        {"Derived", 0, {{"label", {"string", {}, {}}}}}};
    auto mismatch = entries;
    mismatch[0].m_properties[0].m_name = "y";
    for (const auto& candidate : {std::optional<memory::Vector<CBinaryClassLayout>>{},
                                  std::optional(entries), std::optional(mismatch)}) {
        auto sender_ptr = std::make_shared<CWireClassDictionaryAuthority>(contract, entries);
        auto receiver_ptr = std::make_shared<CWireClassDictionaryReceiver>(contract, candidate);
        const auto send_provider = negotiated_class_dictionary_provider(sender_ptr);
        const auto receive_provider = negotiated_class_dictionary_provider(receiver_ptr);
        check(!send_provider({}) && !receive_provider({}), "provider available before agreement");
        const auto offer =
            std::get<CWireDictionaryToken>(messages.decode(messages.encode(sender_ptr->offer())));
        auto reply = std::get<CWireDictionaryReply>(
            messages.decode(messages.encode(receiver_ptr->answer(offer))));
        const bool match = candidate && canonical_class_dictionary(*candidate) ==
                                            canonical_class_dictionary(entries);
        check((reply.m_decision == WireDictionaryDecision::MATCH) == match,
              "wrong class dictionary branch");
        auto transfer = sender_ptr->respond(reply);
        check(transfer.has_value() != match, "wrong class transfer branch");
        if (transfer) {
            auto wrong = *transfer;
            wrong.m_bytes = codec_ptr->encode(mismatch);
            rejects([&] { (void)receiver_ptr->accept(wrong); });
            check(!receive_provider({}) && !send_provider({}),
                  "mismatched transfer published classes");
            const auto received =
                std::get<CWireDictionaryTransfer>(messages.decode(messages.encode(*transfer)));
            auto confirmation = receiver_ptr->accept(received);
            check(receive_provider({}).has_value() && !send_provider({}),
                  "authority ungated before confirmation");
            sender_ptr->confirm(std::get<CWireDictionaryConfirmation>(
                messages.decode(messages.encode(confirmation))));
        }
        check(sender_ptr->ready() && receiver_ptr->ready() &&
                  canonical_class_dictionary(*send_provider({})) ==
                      canonical_class_dictionary(entries) &&
                  canonical_class_dictionary(*receive_provider({})) ==
                      canonical_class_dictionary(entries),
              "wrong agreed classes");
    }
    auto invalid = entries;
    invalid[1].m_parent = 1;
    rejects([&] { (void)CWireClassDictionaryAuthority(contract, invalid); });
    invalid = entries;
    invalid[1].m_properties[0].m_name = "x";
    rejects([&] { (void)CWireClassDictionaryReceiver(contract, invalid); });
    CContext limits;
    limits.limits().m_maxCollection = 1;
    rejects([&] {
        (void)CWireClassDictionaryAuthority(
            CWireClassDictionaryContract("classes", codec_ptr, crc32_digest(), limits), entries);
    });
    limits.limits().m_maxCollection = 10;
    limits.limits().m_maxString = 7;
    invalid = entries;
    invalid[0].m_properties[0].m_name = "toolongname";
    // Use an algorithm with a short identifier for the metadata limit test.
    struct CShortDigest final : CStreamDigest {
        std::string_view identity() const noexcept override {
            return "crc";
        }
        std::string digest(std::string_view bytes) const override {
            return crc32_digest()->digest(bytes);
        }
    };
    rejects([&] {
        (void)CWireClassDictionaryAuthority(
            CWireClassDictionaryContract("classes", codec_ptr, std::make_shared<CShortDigest>(),
                                         limits),
            invalid);
    });
    rejects([&] {
        (void)negotiated_class_dictionary_provider(
            std::shared_ptr<const CWireClassDictionaryReceiver>{});
    });
}
} // namespace
int main() try {
    negotiation();
    std::cout << "Wire class dictionary PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
