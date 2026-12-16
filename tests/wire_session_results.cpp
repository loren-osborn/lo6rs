#include <lo6rs/stream/wire_reconciliation_session.hpp>
#include <cstdio>
#include <cstdlib>
#include <source_location>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool good, std::source_location where = std::source_location::current()) {
    if (!good) {
        std::fprintf(stderr, "wire session failure on line %u\n", where.line());
        std::abort();
    }
}
} // namespace
int main() {
    using Contract = CWireReconciliationContract;
    using Authority = CWireReconciliationAuthority;
    using Receiver = CWireReconciliationReceiver;
    using Entries = CReconciliationSnapshot::Entries;
    check(Contract::tryCreate("", crc32_digest()).encounteredError());
    check(Contract::tryCreate("items", nullptr).encounteredError());
    CReconciliationLimits small;
    small.m_fanout = 1;
    check(Contract::tryCreate("items", crc32_digest(), small).encounteredError());
    small = {};
    small.m_maxBytes = 2;
    check(CReconciliationSnapshot::tryCreate({}, crc32_digest(), small).encounteredError());
    const auto contract = Contract::tryCreate("items", crc32_digest());
    check(contract.hasValue());
    const Entries target{{"a", "1"}, {"b", "2"}, {"c", "3"}};
    check(Authority::tryCreate(contract.value(), {{"a", "1"}, {"a", "2"}}).encounteredError());
    const auto sender = Authority::tryCreate(contract.value(), target);
    const auto receiver = Receiver::tryCreate(contract.value(), {{"b", "old"}, {"z", "4"}});
    check(sender.hasValue() && receiver.hasValue());
    auto& a = *sender.value();
    auto& b = *receiver.value();
    check(a.tryMapping().encounteredError() && b.tryMapping().encounteredError());
    check(a.tryNextBatch().encounteredError());
    const auto offer = a.tryOffer();
    check(offer.hasValue() && a.tryOffer().encounteredError());
    const auto request = b.tryAnswer(offer.value());
    check(request.hasValue() && a.tryStart(request.value()).hasValue());
    while (a.hasQueries()) {
        const auto batch = a.tryNextBatch();
        check(batch.hasValue());
        auto invalid = batch.value();
        ++invalid.m_sequence;
        check(b.tryAnswer(invalid).encounteredError());
        const auto reply = b.tryAnswer(batch.value());
        check(reply.hasValue());
        auto bad = reply.value();
        bad.m_answers.clear();
        check(a.tryReceive(bad).encounteredError());
        check(a.tryReceive(reply.value()).hasValue());
    }
    const auto patch = a.tryPatch();
    check(patch.hasValue());
    auto bad = patch.value();
    bad.m_updates.clear();
    check(b.tryAccept(bad).encounteredError() && !b.ready());
    const auto ack = b.tryAccept(patch.value());
    check(ack.hasValue() && a.tryConfirm(ack.value()).hasValue());
    const auto left = a.tryMapping(), right = b.tryMapping();
    check(left.hasValue() && right.hasValue() && *left.value() == target &&
          *right.value() == target);
}
