#include <lo6rs/serialization/binary_object_values.hpp>
#include <lo6rs/stream/record_named_slots.hpp>
#include <iostream>
#include <source_location>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool ok, std::source_location where = std::source_location::current()) {
    if (!ok)
        throw std::runtime_error("named slot check at line " + std::to_string(where.line()));
}
template <class F> void rejects(F fn) {
    try {
        fn();
    } catch (const CLegacyException&) {
        return;
    } catch (const std::invalid_argument&) {
        return;
    } catch (const std::out_of_range&) {
        return;
    }
    throw std::runtime_error("expected named slot rejection");
}
struct CItem : CObject {
    std::uint8_t m_value{};
    LO6RS_DECLARE_CLASS(CItem, CObject);
};
LO6RS_BEGIN_CLASS(CItem, "Item")
LO6RS_PROPERTY(m_value, "Value", integer_type<std::uint8_t>(0, 100));
LO6RS_PROFILE("historical", "Historical", {{"m_value", "Value"}});
LO6RS_END_CLASS()
struct CBranch : CItem {
    std::uint8_t m_extra{};
    LO6RS_DECLARE_CLASS(CBranch, CItem);
};
LO6RS_BEGIN_CLASS(CBranch, "Branch")
LO6RS_PROPERTY(m_extra, "Extra", integer_type<std::uint8_t>());
LO6RS_PROFILE("historical", "Historical", {{"m_extra", "Extra"}});
LO6RS_END_CLASS()
struct CParent : CObject {
    std::vector<std::string> m_names;
    std::vector<std::shared_ptr<CItem>> m_items;
    std::uint8_t m_tail{};
    LO6RS_DECLARE_CLASS(CParent, CObject);
};
LO6RS_BEGIN_CLASS(CParent, "Parent")
LO6RS_PROPERTY(m_names, "Names", sequence_type(string_type()));
LO6RS_PROPERTY(m_items, "Items", sequence_type(shared_object_type<CItem>()));
LO6RS_PROPERTY(m_tail, "Tail", integer_type<std::uint8_t>());
LO6RS_PROFILE("historical", "Historical",
              {{"m_names", "Names"}, {"m_items", "Items"}, {"m_tail", "Tail"}});
LO6RS_END_CLASS()
using Pointer = std::shared_ptr<CItem>;
auto byte() {
    return record_integer<std::uint8_t>(little_endian_integer());
}
auto presence() {
    return record_boolean(integer_boolean(little_endian_integer(), 1, 0, 1));
}
auto name_codec() {
    return record_string(length_prefixed_terminated_string(little_endian_index32()));
}
auto slot_codec() {
    CReflectedRecordLayout item(CItem::GetStaticClassInfo());
    item.value("m_value", byte());
    return record_named_slot(name_codec(), presence(), item.asSharedValue<CItem>(),
                             [](std::string_view name) { return name == "a" || name == "b"; });
}
auto slots_codec(NamedSlotDuplicates duplicates) {
    return record_named_slots(record_sequence<CNamedRecordSlots<Pointer>>(
                                  counted_collection(little_endian_index32()), slot_codec()),
                              duplicates);
}
CReflectedRecordLayout layout(NamedSlotDuplicates duplicates = NamedSlotDuplicates::REJECT) {
    CReflectedRecordLayout plan(CParent::GetStaticClassInfo());
    plan.namedSharedObjects("m_names", "m_items", slots_codec(duplicates)).value("m_tail", byte());
    return plan;
}
Pointer item(std::uint8_t value) {
    auto ptr = std::make_shared<CItem>();
    ptr->m_value = value;
    return ptr;
}
void reflected() {
    auto plan = layout();
    CParent source;
    source.m_names = {"a", "", "b"};
    source.m_items = {item(7), {}, item(9)};
    source.m_tail = 42;
    const std::string golden("\x03\x00\x00\x00\x01\x01\x00\x00\x00"
                             "a\x00\x07\x00\x01\x01\x00\x00\x00"
                             "b\x00\x09\x2a",
                             22);
    check(plan.encodeObject(source) == golden);
    CParent target;
    std::istringstream in(golden + "!");
    plan.readObject(in, golden.size(), target);
    check(in.get() == '!' && target.m_names == source.m_names && target.m_items.size() == 3);
    check(target.m_items[0] && !target.m_items[1] && target.m_items[2]);
    check(target.m_items[0]->m_value == 7 && target.m_items[2]->m_value == 9 &&
          target.m_tail == 42);
    auto old = target.m_items;
    for (std::size_t n = 0; n < golden.size(); ++n) {
        std::istringstream truncated(golden.substr(0, n));
        rejects([&] { plan.readObject(truncated, golden.size(), target); });
        check(target.m_items == old && target.m_names == source.m_names && target.m_tail == 42);
    }
    for (auto [offset, replacement] : std::array<std::pair<std::size_t, char>, 5>{
             {{4, 2}, {9, 'z'}, {10, 'x'}, {18, 'a'}, {20, 101}}}) {
        auto bad = golden;
        bad[offset] = replacement;
        std::istringstream malformed(bad);
        rejects([&] { plan.readObject(malformed, bad.size(), target); });
        check(target.m_items == old && target.m_names == source.m_names);
    }
    // Four slots exceed a limit of three even though the parent itself has
    // only three properties. The old target and its children remain intact.
    source.m_names.push_back("");
    source.m_items.push_back(nullptr);
    auto four = plan.encodeObject(source);
    auto limited = CContext{};
    limited.limits().m_maxCollection = 3;
    rejects([&] { (void)plan.encodeObject(source, limited); });
    std::istringstream oversized(four);
    rejects([&] { plan.readObject(oversized, four.size(), target, limited); });
    check(target.m_items == old && target.m_names.size() == 3);
    source.m_names.pop_back();
    source.m_items.pop_back();
    auto huge = golden;
    huge.replace(0, 4, std::string(4, '\xff'));
    std::istringstream huge_in(huge);
    rejects([&] { plan.readObject(huge_in, huge.size(), target); });
    source.m_names[0] = "unknown";
    rejects([&] { (void)plan.encodeObject(source); });
    source.m_names[0] = "a";
    // Existing decorated child must not be silently replaced, even when the
    // new slot would be absent; preflight must not consume input.
    target.m_items[0]->replaceGenericData(std::make_unique<CGenericData>());
    std::istringstream retained(golden);
    rejects([&] { plan.readObject(retained, golden.size(), target); });
    check(retained.tellg() == 0 && target.m_items == old && target.m_items[0]->genericData());
    rejects([&] { (void)plan.encodeObject(target); });
    target.m_items[0]->replaceGenericData(nullptr);
    source.m_names[1] = "a";
    rejects([&] { (void)plan.encodeObject(source); });
    source.m_names[1].clear();
    source.m_names.pop_back();
    rejects([&] { (void)plan.encodeObject(source); });
    source.m_names.push_back("a");
    rejects([&] { (void)plan.encodeObject(source); });
    auto allowing = layout(NamedSlotDuplicates::ALLOW);
    auto duplicates = allowing.encodeObject(source);
    std::istringstream duplicate_in(duplicates);
    allowing.readObject(duplicate_in, duplicates.size(), target);
    check(target.m_names == source.m_names && target.m_items[2]->m_value == 9);
    source.m_names[2] = "b";
    source.m_items[2] = source.m_items[0];
    rejects([&] { (void)plan.encodeObject(source); });
    source.m_items[2] = item(9);
    source.m_names.clear();
    source.m_items.clear();
    const std::string empty("\0\0\0\0\x2a", 5);
    check(plan.encodeObject(source) == empty);
    std::istringstream empty_in(empty);
    plan.readObject(empty_in, empty.size(), target);
    check(target.m_items.empty() && target.m_names.empty());
    source.m_names = {"", ""};
    source.m_items = {nullptr, nullptr};
    const std::string absent("\x02\0\0\0\0\0\x2a", 7);
    check(plan.encodeObject(source) == absent);
    std::istringstream absent_in(absent);
    plan.readObject(absent_in, absent.size(), target);
    check(target.m_items.size() == 2 && !target.m_items[0] && !target.m_items[1]);
    // Failed binding must not leave behind either property or ownership state.
    CReflectedRecordLayout invalid(CParent::GetStaticClassInfo());
    rejects([&] {
        invalid.namedSharedObjects("m_names", "m_tail", slots_codec(NamedSlotDuplicates::ALLOW));
    });
    invalid.namedSharedObjects("m_names", "m_items", slots_codec(NamedSlotDuplicates::ALLOW))
        .value("m_tail", byte());
    check(invalid.encodeObject(source) == absent);
}
void contextual_polymorphic() {
    CContext context;
    context.select(CParent::GetStaticClassInfo(), "historical");
    context.select(CItem::GetStaticClassInfo(), "historical");
    context.select(CBranch::GetStaticClassInfo(), "historical");
    CReflectedRecordLayout base(CItem::GetStaticClassInfo(), context);
    base.value("Value", byte());
    CReflectedRecordLayout branch(CBranch::GetStaticClassInfo(), context);
    branch.value("Value", byte()).value("Extra", byte());
    auto body =
        record_binary_shared_object<CItem>(length_prefixed_string(little_endian_index32()),
                                           {{"I", base.prepare()}, {"B", branch.prepare()}}, true);
    auto slot = record_named_slot(name_codec(), presence(), body);
    auto slots = record_named_slots(record_sequence<CNamedRecordSlots<Pointer>>(
                                        counted_collection(little_endian_index32()), slot),
                                    NamedSlotDuplicates::REJECT);
    CReflectedRecordLayout plan(CParent::GetStaticClassInfo(), context);
    plan.namedSharedObjects("Names", "Items", slots).value("Tail", byte());
    CParent source;
    auto branch_ptr = std::make_shared<CBranch>();
    branch_ptr->m_value = 5;
    branch_ptr->m_extra = 6;
    source.m_names = {"a", "", ""}; // last present name is empty, distinct from absence
    source.m_items = {branch_ptr, nullptr, item(7)};
    source.m_tail = 42;
    const unsigned char raw[] = {3, 0, 0, 0, 1, 1, 0, 0, 0, 'a', 0, 1, 0, 0,   0, 'B',
                                 5, 6, 0, 1, 0, 0, 0, 0, 0, 1,   0, 0, 0, 'I', 7, 42};
    const std::string golden(reinterpret_cast<const char*>(raw), sizeof(raw));
    check(plan.encodeObject(source, context) == golden);
    CParent target;
    std::istringstream input(golden);
    plan.readObject(input, golden.size(), target, context);
    auto restored_ptr = std::dynamic_pointer_cast<CBranch>(target.m_items[0]);
    check(restored_ptr && restored_ptr != branch_ptr && restored_ptr->m_extra == 6 &&
          target.m_names == source.m_names && !target.m_items[1] &&
          target.m_items[2]->m_value == 7);
    check(plan.encodeObject(target, context) == golden);
    auto bad = golden;
    bad[15] = 'Z';
    std::istringstream unknown(bad);
    rejects([&] { plan.readObject(unknown, bad.size(), target, context); });
    check(target.m_items[0] == restored_ptr);
    // Presence is authoritative. A present slot whose polymorphic body uses
    // an empty discriminator is malformed for this reflected binding.
    const unsigned char null_raw[] = {1, 0, 0, 0, 1, 1, 0, 0, 0, 'a', 0, 0, 0, 0, 0, 42};
    const std::string null_body(reinterpret_cast<const char*>(null_raw), sizeof(null_raw));
    std::istringstream null_in(null_body);
    rejects([&] { plan.readObject(null_in, null_body.size(), target, context); });
    check(target.m_items[0] == restored_ptr);
    std::istringstream wrong(golden);
    rejects([&] { plan.readObject(wrong, golden.size(), target); });
    check(wrong.tellg() == 0 && target.m_items[0] == restored_ptr);
    rejects([&] { (void)plan.encodeObject(source); });
}
struct CNative {
    CNamedRecordSlots<std::uint8_t> m_slots;
    std::uint8_t m_tail{};
};
void dependent() {
    CStreamRecordLayout<CNative> plan;
    CStreamRecordLocal<std::uint32_t> count;
    plan.local(
        "count", count, record_integer<std::uint32_t>(little_endian_integer()),
        [](const CNative& value) { return static_cast<std::uint32_t>(value.m_slots.size()); });
    plan.valueFrom("slots", &CNative::m_slots, count,
                   [](std::uint32_t n) {
                       return record_named_slots(
                           record_sequence<CNamedRecordSlots<std::uint8_t>>(
                               n, record_named_slot(name_codec(), presence(), byte())),
                           NamedSlotDuplicates::REJECT);
                   })
        .value("tail", &CNative::m_tail, byte());
    CNative source{{CNamedRecordItem<std::uint8_t>{"a", 7}, std::nullopt,
                    CNamedRecordItem<std::uint8_t>{"b", 9}},
                   42};
    const auto bytes = plan.encode(source);
    const auto target = plan.decode(bytes);
    check(target.m_slots.size() == 3 && !target.m_slots[1] && target.m_slots[2]->m_name == "b" &&
          target.m_tail == 42);
    check(plan.encode(target) == bytes);
}
} // namespace
int main() {
    try {
        reflected();
        contextual_polymorphic();
        dependent();
        std::cout << "named record slots passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
