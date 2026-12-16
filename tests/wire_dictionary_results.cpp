#include <lo6rs/stream/wire_class_dictionary.hpp>
#include <cstdlib>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition) {
    if (!condition)
        std::abort();
}
template <class Authority, class Receiver, class Contract, class Codec, class Mapping>
void exchange(const Contract& contract, const Codec& codec, const Mapping& entries,
              const Mapping& wrong) {
    CCallStackDebugContext ctx;
    CContext c;
    const auto sender = Authority::createImpl(contract, entries, ctx);
    const auto receiver = Receiver::createImpl(contract, wrong, ctx);
    check(!sender.encounteredError() && !receiver.encounteredError());
    auto& a = *sender.value();
    auto& r = *receiver.value();
    check(!a.mappingIfReady() && r.mappingImpl(ctx).encounteredError());
    const auto offer = a.offerImpl(ctx);
    check(!offer.encounteredError() && a.offerImpl(ctx).encounteredError());
    auto wrong_offer = offer.value();
    wrong_offer.m_scope = "other";
    check(r.answerImpl(wrong_offer, ctx).encounteredError() && r.initial());
    const auto reply = r.answerImpl(offer.value(), ctx);
    check(!reply.encounteredError() && reply.value().m_decision == WireDictionaryDecision::REQUEST);
    auto bad_reply = reply.value();
    bad_reply.m_decision = static_cast<WireDictionaryDecision>(99);
    check(a.respondImpl(bad_reply, ctx).encounteredError() && !a.ready());
    bad_reply = reply.value();
    bad_reply.m_token.m_evidence.m_digest += "!";
    check(a.respondImpl(bad_reply, ctx).encounteredError() && !a.ready());
    const auto transfer = a.respondImpl(reply.value(), ctx);
    check(!transfer.encounteredError() && transfer.value() && !a.ready());
    auto corrupt = *transfer.value();
    const auto bad_bytes = codec.encodeImpl(wrong, c, ctx);
    check(!bad_bytes.encounteredError());
    corrupt.m_bytes = bad_bytes.value();
    check(r.acceptImpl(corrupt, ctx).encounteredError() && !r.ready());
    corrupt = *transfer.value();
    corrupt.m_bytes.pop_back();
    check(r.acceptImpl(corrupt, ctx).encounteredError() && !r.ready());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)r.acceptImpl(corrupt, throwing);
    } catch (const CException& error) {
        caught = error.context() != nullptr;
    }
    check(caught && !r.ready());
#endif
    const auto confirmation = r.acceptImpl(*transfer.value(), ctx);
    check(!confirmation.encounteredError() && r.ready() && !a.ready());
    auto bad_confirmation = confirmation.value();
    bad_confirmation.m_token.m_scope = "other";
    check(a.confirmImpl(bad_confirmation, ctx).encounteredError() && !a.ready());
    check(!a.confirmImpl(confirmation.value(), ctx).encounteredError() && a.ready());
    check(a.confirmImpl(confirmation.value(), ctx).encounteredError());
    const auto expected = codec.encodeImpl(entries, c, ctx);
    const auto actual = codec.encodeImpl(*r.mappingIfReady(), c, ctx);
    check(!actual.encounteredError() && actual.value() == expected.value());
    // Matching branch must not transfer bytes.
    const auto sender2 = Authority::createImpl(contract, entries, ctx);
    const auto receiver2 = Receiver::createImpl(contract, entries, ctx);
    const auto offer2 = sender2.value()->offerImpl(ctx);
    const auto reply2 = receiver2.value()->answerImpl(offer2.value(), ctx);
    check(!reply2.encounteredError() && reply2.value().m_decision == WireDictionaryDecision::MATCH);
    const auto transfer2 = sender2.value()->respondImpl(reply2.value(), ctx);
    check(!transfer2.encounteredError() && !transfer2.value() && sender2.value()->ready() &&
          receiver2.value()->ready());
}
void run() {
    CCallStackDebugContext ctx;
    CContext c;
    const auto string_codec =
        CStoredStringDictionaryCodec::createImpl(decimal_index(), quoted_string(), ctx);
    auto string_ptr = std::make_shared<const CStoredStringDictionaryCodec>(string_codec.value());
    check(CWireStringDictionaryContract::createImpl("", string_ptr, crc32_digest(), c, ctx)
              .encounteredError());
    check(CWireStringDictionaryContract::createImpl("strings", {}, crc32_digest(), c, ctx)
              .encounteredError());
    const auto strings =
        CWireStringDictionaryContract::createImpl("strings", string_ptr, crc32_digest(), c, ctx);
    check(!strings.encounteredError());
    check(CWireStringDictionaryAuthority::createImpl(strings.value(), {"a", "a"}, ctx)
              .encounteredError());
    check(CWireStringDictionaryReceiver::createImpl(strings.value(),
                                                    memory::Vector<std::string>{"a", "a"}, ctx)
              .encounteredError());
    exchange<CWireStringDictionaryAuthority, CWireStringDictionaryReceiver>(
        strings.value(), *string_ptr, memory::Vector<std::string>{"a", "b"},
        memory::Vector<std::string>{"b", "a"});
    const auto endpoint = CWireStringDictionaryReceiver::createImpl(strings.value(), {}, ctx);
    const auto provider = negotiated_string_dictionary_provider_impl(
        std::shared_ptr<const CWireStringDictionaryReceiver>(endpoint.value()), ctx);
    check(!provider.encounteredError() && !provider.value()(c));
    check(negotiated_string_dictionary_provider_impl(
              std::shared_ptr<const CWireStringDictionaryReceiver>{}, ctx)
              .encounteredError());
    const auto class_codec =
        CStoredClassDictionaryCodec::createImpl(decimal_index(), quoted_string(), ctx);
    auto class_ptr = std::make_shared<const CStoredClassDictionaryCodec>(class_codec.value());
    const auto classes =
        CWireClassDictionaryContract::createImpl("classes", class_ptr, crc32_digest(), c, ctx);
    check(!classes.encounteredError());
    check(CWireClassDictionaryAuthority::createImpl(classes.value(), {{"A", 0, {}}}, ctx)
              .encounteredError());
    exchange<CWireClassDictionaryAuthority, CWireClassDictionaryReceiver>(
        classes.value(), *class_ptr,
        memory::Vector<CBinaryClassLayout>{{"A", {}, {{"p", {"i", {}, {}}}}}, {"B", 0, {}}},
        memory::Vector<CBinaryClassLayout>{{"A", {}, {}}, {"B", 0, {}}});
    const auto class_endpoint =
        CWireClassDictionaryAuthority::createImpl(classes.value(), {{"A", {}, {}}}, ctx);
    const auto class_provider = negotiated_class_dictionary_provider_impl(
        std::shared_ptr<const CWireClassDictionaryAuthority>(class_endpoint.value()), ctx);
    check(!class_provider.encounteredError() && !class_provider.value()(c));
}
} // namespace
int main() {
    run();
    std::cout << "Wire dictionary result negotiation PASS\n";
}
