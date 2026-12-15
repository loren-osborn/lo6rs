#include <lo6rs/stream/wire_reconciliation_capture.hpp>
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
    throw std::runtime_error("expected reconciliation capture rejection");
}
void captures() {
    const CWireReconciliationContract contract("recorded mapping", crc32_digest());
    const CWireReconciliationCaptureCodec codec(contract);
    CReconciliationSnapshot::Entries entries, candidate;
    for (int i = 0; i < 63; ++i)
        entries.push_back({std::to_string(100 + i), std::string(30, 'v')});
    candidate = entries;
    candidate[20].m_value = "different";
    candidate.emplace_back(CReconciliationEntry{"surplus", "x"});
    for (const auto& initial : {entries, candidate, CReconciliationSnapshot::Entries{}}) {
        CWireReconciliationAuthority sender(contract, entries);
        CWireReconciliationReceiver receiver(contract, initial);
        CWireReconciliationCapture capture;
        const auto offer = sender.offer();
        capture.emplace_back(offer);
        const auto reply = receiver.answer(offer);
        capture.emplace_back(reply);
        sender.start(reply);
        while (sender.hasQueries()) {
            auto batch = sender.nextBatch();
            capture.emplace_back(batch);
            auto answer = receiver.answer(batch);
            capture.emplace_back(answer);
            sender.receive(answer);
        }
        if (!sender.ready()) {
            auto patch = sender.patch();
            capture.emplace_back(patch);
            auto confirmation = receiver.accept(patch);
            capture.emplace_back(CWireDictionaryConfirmation{confirmation});
            sender.confirm(confirmation);
        }
        const auto bytes = codec.encode(capture);
        auto decoded = codec.decode(bytes);
        check(codec.encode(decoded) == bytes, "capture bytes changed");
        auto replayed = replay_reconciliation_receiver(decoded, contract, initial);
        check(replayed->ready() && replayed->mapping() == entries, "replayed mapping mismatch");
        for (std::size_t i = 0; i < bytes.size(); ++i)
            rejects([&] { (void)codec.decode(std::string_view(bytes).substr(0, i)); });
        rejects([&] { (void)codec.decode(bytes + 'x'); });
        if (!initial.empty())
            rejects([&] { (void)replay_reconciliation_receiver(decoded, contract, {}); });
        decoded.pop_back();
        rejects([&] { (void)replay_reconciliation_receiver(decoded, contract, initial); });
        decoded = capture;
        std::swap(decoded[0], decoded[1]);
        rejects([&] { (void)replay_reconciliation_receiver(decoded, contract, initial); });
        decoded = capture;
        decoded.push_back(capture[0]);
        decoded.push_back(capture[1]);
        rejects([&] { (void)replay_reconciliation_receiver(decoded, contract, initial); });
    }
}
} // namespace
int main() try {
    captures();
    std::cout << "Wire reconciliation capture PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
