#include <lo6rs/stream/wire_reconciliation_dictionaries.hpp>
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
    throw std::runtime_error("expected class reconciliation rejection");
}
void classes() {
    const memory::Vector<CBinaryClassLayout> layouts{
        {"ZBase", {}, {{"x", {"int", {}, {}}}}},
        {"AChild", 0, {{"y", {"list", {}, {{"string", {}, {}}}}}}},
        {"BRoot", {}, {}}};
    const memory::Vector<CBinaryClassLayout> reordered{
        layouts[2], layouts[0], {"AChild", 1, layouts[1].m_properties}};
    auto entries = reconciliation_class_entries(layouts);
    check(entries == reconciliation_class_entries(reordered),
          "class values depend on native indices");
    auto canonical = reconciled_class_layouts(entries);
    check(canonical_class_dictionary(canonical) == canonical_class_dictionary(layouts),
          "wrong deterministic parent-first layout");
    auto changed = layouts;
    changed[0].m_properties[0].m_type.m_tag = "uint";
    auto candidate = reconciliation_class_entries(changed);
    const CWireReconciliationContract contract("classes", crc32_digest());
    auto sender = std::make_shared<CWireReconciliationAuthority>(contract, entries);
    auto receiver = std::make_shared<CWireReconciliationReceiver>(contract, candidate);
    auto send = reconciled_class_dictionary_provider(sender);
    auto receive = reconciled_class_dictionary_provider(receiver);
    check(!send({}) && !receive({}), "premature class provider");
    sender->start(receiver->answer(sender->offer()));
    while (sender->hasQueries())
        sender->receive(receiver->answer(sender->nextBatch()));
    auto patch = sender->patch();
    check(patch.m_updates.size() == 1 && patch.m_updates[0].m_key == "ZBase",
          "base change retransmitted descendants");
    auto confirmation = receiver->accept(patch);
    check(!send({}) && receive({}).has_value(), "authority confirmation gate");
    sender->confirm(confirmation);
    check(canonical_class_dictionary(*send({})) == canonical_class_dictionary(*receive({})),
          "agreed class layouts differ");
    auto bad = entries;
    bad.pop_back();
    rejects([&] { (void)reconciled_class_layouts(bad); });
    bad = entries;
    bad[0].m_key = "Wrong";
    rejects([&] { (void)reconciled_class_layouts(bad); });
    bad = entries;
    bad[0].m_value.pop_back();
    rejects([&] { (void)reconciled_class_layouts(bad); });
    bad = entries;
    bad.push_back(bad[0]);
    rejects([&] { (void)reconciled_class_layouts(bad); });
    bad = entries;
    bad.back().m_value = reconciliation_detail::classEntryBytes(layouts[0], "AChild", {});
    rejects([&] { (void)reconciled_class_layouts(bad); });
    bad = entries;
    auto duplicate = layouts[1];
    duplicate.m_properties[0].m_name = "x";
    bad.front().m_value = reconciliation_detail::classEntryBytes(duplicate, "ZBase", {});
    rejects([&] { (void)reconciled_class_layouts(bad); });
    CContext limits;
    limits.limits().m_maxDepth = 1;
    rejects([&] { (void)reconciled_class_layouts(entries, limits); });
    limits = {};
    limits.limits().m_maxGraphBytes = 20;
    rejects([&] { (void)reconciliation_class_entries(layouts, limits); });
    auto invalid = layouts;
    invalid[1].m_properties[0].m_name = "x";
    rejects([&] { (void)reconciliation_class_entries(invalid); });
    // An authority with a generic byte contract can offer a structurally invalid
    // class set with a perfectly valid digest. A typed receiver must not confirm it.
    bad = entries;
    bad.pop_back();
    const auto typed = class_reconciliation_contract("classes", crc32_digest());
    rejects([&] { (void)CWireReconciliationAuthority(typed, bad); });
    rejects([&] { (void)CWireReconciliationReceiver(typed, bad); });
    CWireReconciliationAuthority malformed(contract, bad);
    CWireReconciliationReceiver strict(typed, entries);
    malformed.start(strict.answer(malformed.offer()));
    while (malformed.hasQueries())
        malformed.receive(strict.answer(malformed.nextBatch()));
    rejects([&] { (void)strict.accept(malformed.patch()); });
    check(!strict.ready() && !malformed.ready(),
          "invalid inheritance published despite valid digest");
}
} // namespace
int main() try {
    classes();
    std::cout << "Wire reconciled classes PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
