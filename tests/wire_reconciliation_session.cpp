#include <lo6rs/stream/wire_reconciliation_session.hpp>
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
    throw std::runtime_error("expected reconciliation rejection");
}
using Entries = CReconciliationSnapshot::Entries;
Entries sample() {
    Entries result;
    for (int i = 0; i < 511; ++i)
        result.push_back({std::to_string(1000 + i), std::string(50, 'x')});
    return result;
}
void synchronize() {
    auto entries = sample();
    auto candidate = entries;
    candidate[2].m_value = "changed";
    candidate.erase(candidate.begin() + 400);
    candidate.push_back({"0999", "extra"});
    candidate.push_back({"1300a", "extra"});
    candidate.push_back({"9999", "extra"});
    const CWireReconciliationContract contract("dictionary", crc32_digest());
    CWireReconciliationAuthority sender(contract, entries);
    CWireReconciliationReceiver receiver(contract, candidate);
    rejects([&] { (void)sender.mapping(); });
    rejects([&] { (void)receiver.mapping(); });
    const auto token = sender.offer();
    check(contract.tryValidate(token).hasValue(), "valid token");
    auto invalid_token = token;
    invalid_token.m_scope.clear();
    check(contract.tryValidate(invalid_token).encounteredError(), "missing scope");
    check(contract.tryValidate(CWireReconciliationBatch{token, 0, {}}).encounteredError(),
          "empty batch");
    check(contract.tryValidate(CWireReconciliationReply{token, 0, {}}).encounteredError(),
          "empty reply");
    check(contract.tryValidate(CWireReconciliationPatch{token, 0, {}, {}}).hasValue(),
          "empty patch");
    auto initial = receiver.answer(token);
    check(initial.m_decision == WireDictionaryDecision::REQUEST, "mismatch should refine");
    sender.start(initial);
    std::size_t rounds = 0;
    bool batched = false;
    while (sender.hasQueries()) {
        auto batch = sender.nextBatch();
        ++rounds;
        batched = batched || batch.m_queries.size() > 1;
        auto wrong = batch;
        ++wrong.m_sequence;
        rejects([&] { (void)receiver.answer(wrong); });
        auto reply = receiver.answer(batch);
        rejects([&] { (void)receiver.answer(batch); });
        auto bad_reply = reply;
        bad_reply.m_answers[0].m_ranges.pop_back();
        rejects([&] { sender.receive(bad_reply); });
        sender.receive(reply);
        rejects([&] { sender.receive(reply); });
    }
    check(rounds == 3 && batched, "sparse mismatches should use three batched rounds");
    auto patch = sender.patch();
    check(patch.m_updates.size() == 2 && patch.m_removals.size() == 3, "unexpected patch contents");
    auto wrong = patch;
    wrong.m_updates[0].m_value = "bad";
    rejects([&] { (void)receiver.accept(wrong); });
    check(!receiver.ready() && !sender.ready(), "corrupt patch published knowledge");
    auto confirmation = receiver.accept(patch);
    check(receiver.ready() && receiver.mapping() == entries && !sender.ready(),
          "verified patch failed");
    auto invalid = confirmation;
    invalid.m_evidence.m_digest = "wrong";
    rejects([&] { sender.confirm(invalid); });
    sender.confirm(confirmation);
    check(sender.ready() && sender.mapping() == entries, "confirmation failed");
    rejects([&] { (void)receiver.accept(patch); });
}
void edge_cases() {
    const CWireReconciliationContract contract("dictionary", crc32_digest());
    for (const auto& pair : std::vector<std::pair<Entries, Entries>>{
             {{}, {{"x", "1"}}},
             {{{"", "zero"}, {"a", "1"}}, {}},
             {{{"a", "1"}, {"b", "2"}}, {{"b", "2"}, {"a", "1"}}},
             {{}, {}}}) {
        CWireReconciliationAuthority sender(contract, pair.first);
        CWireReconciliationReceiver receiver(contract, pair.second);
        sender.start(receiver.answer(sender.offer()));
        while (sender.hasQueries())
            sender.receive(receiver.answer(sender.nextBatch()));
        if (!sender.ready())
            sender.confirm(receiver.accept(sender.patch()));
        check(sender.ready() && receiver.ready() && receiver.mapping() == pair.first,
              "edge case sync failed");
    }
    CReconciliationLimits limits;
    limits.m_maxRounds = 1;
    const CWireReconciliationContract limited("dictionary", crc32_digest(), limits);
    CWireReconciliationAuthority sender(limited, sample());
    CWireReconciliationReceiver receiver(limited, {});
    sender.start(receiver.answer(sender.offer()));
    sender.receive(receiver.answer(sender.nextBatch()));
    rejects([&] { (void)sender.nextBatch(); });
    rejects([&] { (void)sender.patch(); });
    rejects([&] { (void)receiver.mapping(); });
}
} // namespace
int main() try {
    synchronize();
    edge_cases();
    std::cout << "Wire reconciliation session PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
