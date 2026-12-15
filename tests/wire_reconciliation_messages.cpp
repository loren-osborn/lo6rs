#include <lo6rs/stream/wire_reconciliation_messages.hpp>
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
    throw std::runtime_error("expected reconciliation message rejection");
}
void messages() {
    const CWireReconciliationContract contract("scope", crc32_digest());
    CWireReconciliationCodec codec(contract);
    CWireReconciliationAuthority authority(
        contract, {{"", ""}, {"A", "value"}, {"B", std::string("\0\xff", 2)}});
    CWireReconciliationReceiver receiver(contract, {{"C", "surplus"}});
    authority.start(receiver.answer(authority.offer()));
    const auto batch = authority.nextBatch();
    const auto batch_bytes = codec.encode(batch);
    check(batch_bytes.substr(0, 4) == "LWR1", "wrong frame magic");
    auto decoded_batch = std::get<CWireReconciliationBatch>(codec.decode(batch_bytes));
    check(decoded_batch.m_queries[0].m_pivots[0].m_key.empty(), "empty key lost");
    const auto reply = receiver.answer(decoded_batch);
    const auto reply_bytes = codec.encode(reply);
    authority.receive(std::get<CWireReconciliationReply>(codec.decode(reply_bytes)));
    auto patch = authority.patch();
    auto patch_bytes = codec.encode(patch);
    for (const auto& bytes : {batch_bytes, reply_bytes, patch_bytes}) {
        check(codec.encode(codec.decode(bytes)) == bytes, "message not canonical on round trip");
        for (std::size_t i = 0; i < bytes.size(); ++i)
            rejects([&] { (void)codec.decode(std::string_view(bytes).substr(0, i)); });
        rejects([&] { (void)codec.decode(bytes + 'x'); });
        auto bad = bytes;
        bad[8] = 0;
        rejects([&] { (void)codec.decode(bad); });
        bad = bytes;
        bad[4] = static_cast<char>(0xff);
        rejects([&] { (void)codec.decode(bad); });
    }
    std::istringstream in(batch_bytes + reply_bytes + patch_bytes + "sentinel");
    check(codec.encode(codec.read(in)) == batch_bytes &&
              codec.encode(codec.read(in)) == reply_bytes &&
              codec.encode(codec.read(in)) == patch_bytes && in.get() == 's',
          "frame read consumed next frame");
    auto wrong_scope = batch;
    wrong_scope.m_token.m_scope = "other";
    rejects([&] { (void)codec.encode(wrong_scope); });
    auto wrong_pivots = batch;
    wrong_pivots.m_queries[0].m_pivots[1].m_key = "";
    rejects([&] { (void)codec.encode(wrong_pivots); });
    auto wrong_ranges = reply;
    wrong_ranges.m_answers[0].m_ranges.clear();
    rejects([&] { (void)codec.encode(wrong_ranges); });
    // Exact extent is enforced before reading any body.
    std::istringstream short_frame(batch_bytes);
    rejects([&] { (void)codec.read(short_frame, batch_bytes.size() - 1); });
    authority.confirm(
        receiver.accept(std::get<CWireReconciliationPatch>(codec.decode(patch_bytes))));
    check(authority.ready() && receiver.ready() && authority.mapping() == receiver.mapping(),
          "serialized exchange failed");
}
} // namespace
int main() try {
    messages();
    std::cout << "Wire reconciliation messages PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
