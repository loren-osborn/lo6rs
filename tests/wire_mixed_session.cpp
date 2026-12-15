#include <lo6rs/stream/wire_mixed_session.hpp>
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
    throw std::runtime_error("expected mixed Wire session rejection");
}
void exchange() {
    const memory::Vector<std::string> names{"Wood", "Steel"};
    const memory::Vector<CBinaryClassLayout> classes{{"ZRoot", {}, {}}, {"AChild", 0, {}}};
    const CWireStringDictionaryContract full_strings(
        "strings",
        std::make_shared<const CStoredStringDictionaryCodec>(decimal_index(), quoted_string()),
        crc32_digest());
    const CWireClassDictionaryContract full_classes(
        "classes",
        std::make_shared<const CStoredClassDictionaryCodec>(decimal_index(), quoted_string()),
        crc32_digest());
    for (bool reconcile_strings : {false, true})
        for (bool reconcile_classes : {false, true}) {
            for (bool match : {false, true}) {
                CWireMixedAuthority::Subjects sending;
                CWireMixedReceiver::Subjects receiving;
                if (reconcile_strings) {
                    sending.push_back(std::make_shared<CWireReconciledStringAuthority>(
                        "strings", crc32_digest(), names));
                    receiving.push_back(std::make_shared<CWireReconciledStringReceiver>(
                        "strings", crc32_digest(),
                        match ? names : memory::Vector<std::string>{"Steel", "Extra"}));
                } else {
                    sending.push_back(
                        std::make_shared<CWireStringDictionaryAuthority>(full_strings, names));
                    receiving.push_back(std::make_shared<CWireStringDictionaryReceiver>(
                        full_strings, match ? std::optional(names) : std::nullopt));
                }
                if (reconcile_classes) {
                    sending.push_back(std::make_shared<CWireReconciledClassAuthority>(
                        "classes", crc32_digest(), classes));
                    receiving.push_back(std::make_shared<CWireReconciledClassReceiver>(
                        "classes", crc32_digest(),
                        match ? classes : memory::Vector<CBinaryClassLayout>{}));
                } else {
                    sending.push_back(
                        std::make_shared<CWireClassDictionaryAuthority>(full_classes, classes));
                    receiving.push_back(std::make_shared<CWireClassDictionaryReceiver>(
                        full_classes, match ? std::optional(classes) : std::nullopt));
                }
                sending.push_back(std::make_shared<CWireReconciledResourceAuthority>(
                    "resources", crc32_digest(), names));
                receiving.push_back(std::make_shared<CWireReconciledResourceReceiver>(
                    "resources", crc32_digest(), match ? names : memory::Vector<std::string>{}));
                auto authority = std::make_shared<CWireMixedAuthority>(std::move(sending));
                auto receiver = std::make_shared<CWireMixedReceiver>(std::move(receiving));
                auto sp = session_string_dictionary_provider(authority, "strings");
                auto cp = session_class_dictionary_provider(receiver, "classes");
                auto rp = session_resource_mapping_provider(receiver, "resources");
                rejects([&] { (void)session_class_dictionary_provider(receiver, "strings"); });
                rejects([&] { (void)session_string_dictionary_provider(authority, "resources"); });
                rejects([&] { (void)session_resource_mapping_provider(receiver, "missing"); });
                check(!sp({}) && !cp({}) && !rp({}), "premature mixed providers");
                std::size_t rounds = 0, transfers = 0, patches = 0;
                for (std::size_t i = 0; i < 3; ++i) {
                    std::optional<CWireMixedEvent> message = authority->offer();
                    auto wrong = std::get<CWireDictionaryToken>(*message);
                    wrong.m_scope = "wrong";
                    rejects([&] { (void)receiver->receive(wrong); });
                    rejects([&] { (void)authority->offer(); });
                    while (message) {
                        ++rounds;
                        if (std::holds_alternative<CWireDictionaryTransfer>(*message))
                            ++transfers;
                        if (std::holds_alternative<CWireReconciliationPatch>(*message))
                            ++patches;
                        auto reply = receiver->receive(*message);
                        check(!sp({}), "authority advanced before response");
                        message = authority->receive(reply);
                    }
                    if (i != 2)
                        check(!sp({}) && !cp({}) && !rp({}), "partial agreement unlocked session");
                }
                check(authority->ready() && receiver->ready(), "incomplete mixed agreement");
                check(*sp({}) == (reconcile_strings ? memory::Vector<std::string>{"Steel", "Wood"}
                                                    : names),
                      "wrong mixed strings");
                check(canonical_class_dictionary(*cp({})) == canonical_class_dictionary(classes),
                      "wrong mixed classes");
                check(*rp({}) == ResourceMapping{"Steel", "Wood"}, "wrong mixed resources");
                check(transfers == (match ? 0u
                                          : static_cast<unsigned>(!reconcile_strings) +
                                                static_cast<unsigned>(!reconcile_classes)),
                      "wrong complete transfer count");
                check(patches == (match ? 0u
                                        : 1u + static_cast<unsigned>(reconcile_strings) +
                                              static_cast<unsigned>(reconcile_classes)),
                      "wrong patch count");
                check(rounds >= 3, "wrong round count");
                rejects([&] { (void)authority->offer(); });
                rejects([&] { (void)receiver->receive(CWireDictionaryToken{}); });
            }
        }
    rejects([&] { (void)CWireReconciledResourceAuthority("resources", crc32_digest(), {""}); });
    rejects([&] { (void)CWireMixedAuthority({}); });
    auto endpoint =
        std::make_shared<CWireReconciledStringAuthority>("strings", crc32_digest(), names);
    rejects([&] { (void)CWireMixedAuthority({endpoint, endpoint}); });
    (void)endpoint->offer();
    rejects([&] { (void)CWireMixedAuthority({endpoint}); });
}
} // namespace
int main() try {
    exchange();
    std::cout << "Mixed Wire session PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
