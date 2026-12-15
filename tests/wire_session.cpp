#include <lo6rs/stream/wire_session.hpp>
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
    throw std::runtime_error("expected Wire session rejection");
}
void exchange() {
    const CWireStringDictionaryContract strings(
        "strings",
        std::make_shared<const CStoredStringDictionaryCodec>(decimal_index(), quoted_string()),
        crc32_digest());
    const CWireClassDictionaryContract classes(
        "classes",
        std::make_shared<const CStoredClassDictionaryCodec>(decimal_index(), quoted_string()),
        crc32_digest());
    const memory::Vector<std::string> words{"Wood", "Steel"};
    const memory::Vector<CBinaryClassLayout> layouts{{"Root", std::nullopt, {}}};
    for (bool string_match : {false, true})
        for (bool class_match : {false, true}) {
            auto s_ptr = std::make_shared<CWireStringDictionaryAuthority>(strings, words);
            auto c_ptr = std::make_shared<CWireClassDictionaryAuthority>(classes, layouts);
            auto rs_ptr = std::make_shared<CWireStringDictionaryReceiver>(
                strings, string_match ? std::optional(words) : std::nullopt);
            auto rc_ptr = std::make_shared<CWireClassDictionaryReceiver>(
                classes, class_match ? std::optional(layouts) : std::nullopt);
            auto sender_ptr = std::make_shared<CWireNegotiationAuthority>(
                CWireNegotiationAuthority::Subjects{s_ptr, c_ptr});
            auto reader_ptr = std::make_shared<CWireNegotiationReceiver>(
                CWireNegotiationReceiver::Subjects{rs_ptr, rc_ptr});
            const auto sp = session_string_dictionary_provider(sender_ptr, "strings");
            const auto cp = session_class_dictionary_provider(reader_ptr, "classes");
            rejects([&] { (void)session_class_dictionary_provider(sender_ptr, "strings"); });
            rejects([&] { (void)session_string_dictionary_provider(reader_ptr, "missing"); });
            check(!sp({}) && !cp({}), "early session providers");
            rejects([&] { (void)sender_ptr->receive(CWireDictionaryConfirmation{}); });
            rejects([&] { (void)reader_ptr->receive(CWireDictionaryReply{}); });
            std::size_t transfers = 0;
            for (std::size_t i = 0; i < 2; ++i) {
                auto offer = sender_ptr->offer();
                auto wrong = offer;
                std::get<CWireDictionaryToken>(wrong).m_scope = "wrong";
                rejects([&] { (void)reader_ptr->receive(wrong); });
                auto reply = reader_ptr->receive(offer);
                auto transfer = sender_ptr->receive(reply);
                if (transfer) {
                    ++transfers;
                    rejects([&] { (void)sender_ptr->offer(); });
                    auto confirmation = reader_ptr->receive(*transfer);
                    check(!sp({}), "authority ready before last confirmation");
                    check(!sender_ptr->receive(confirmation),
                          "unexpected response to confirmation");
                }
                if (!i)
                    check(!sp({}) && !cp({}), "first agreement unlocked complete session");
            }
            check(sender_ptr->ready() && reader_ptr->ready() && sp({}) == std::optional(words) &&
                      cp({}).has_value(),
                  "session did not establish all prerequisites");
            check(transfers == static_cast<std::size_t>(!string_match) +
                                   static_cast<std::size_t>(!class_match),
                  "wrong transfer count");
            rejects([&] { (void)sender_ptr->offer(); });
            rejects([&] { (void)reader_ptr->receive(CWireDictionaryToken{}); });
        }
    auto duplicate_ptr = std::make_shared<CWireStringDictionaryAuthority>(strings, words);
    rejects([&] { (void)CWireNegotiationAuthority({duplicate_ptr, duplicate_ptr}); });
    rejects([&] {
        (void)CWireNegotiationAuthority({std::shared_ptr<CWireStringDictionaryAuthority>{}});
    });
    (void)duplicate_ptr->offer();
    rejects([&] { (void)CWireNegotiationAuthority({duplicate_ptr}); });
    rejects([&] { (void)CWireNegotiationReceiver({}); });
    CContext limits;
    limits.limits().m_maxCollection = 0;
    rejects([&] { (void)CWireNegotiationAuthority({duplicate_ptr}, limits); });
}
} // namespace
int main() try {
    exchange();
    std::cout << "Wire session PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
