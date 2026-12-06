#include <lo6rs/lo6rs.hpp>
#include <lo6rs/metadata.hpp>
#include <iostream>
using namespace lo6rs;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
enum class Mode : std::uint8_t { IDLE = 0, ACTIVE = 3, SLEEPING = 7 };
auto mode_type() {
    return enum_type<Mode>({{Mode::IDLE, {"idle", "Idle"}},
                            {Mode::ACTIVE, {"active", "Active"}},
                            {Mode::SLEEPING, {"sleeping", "Sleeping"}}},
                           Mode::ACTIVE);
}
auto packed_type() {
    return bitfield_type<std::uint16_t>(
        {{{"enabled", "Enabled"}, 0, 1, boolean_type(true)},
         {{"mode", "Mode"}, 1, 3, mode_type()},
         {{"bias", "Bias"}, 4, 4, integer_type<int>(-8, 7, -3)},
         {{"level", "Level"}, 8, 7, integer_type<unsigned>(0, 127, 85)}});
}
struct CCountedValue {
    static inline int sm_copies = 0;
    int m_number = 17;
    CCountedValue() = default;
    explicit CCountedValue(int n) : m_number(n) {}
    CCountedValue(const CCountedValue& other) : m_number(other.m_number) {
        ++sm_copies;
    }
    CCountedValue& operator=(const CCountedValue&) = default;
    bool operator==(const CCountedValue&) const = default;
};
class CObservedValueType final : public CNativeType<CCountedValue> {
public:
    mutable int m_assignments = 0;
    mutable int m_constructions = 0;
    memory::any defaultValue() const override {
        return CCountedValue(73);
    }
    void assignValue(void* p_ptr, const memory::any& value) const override {
        CNativeType<CCountedValue>::assignValue(p_ptr, value);
        ++m_assignments;
    }
    void constructOwnedValue(void* p_ptr, const memory::any& value) const override {
        CNativeType<CCountedValue>::constructOwnedValue(p_ptr, value);
        ++m_constructions;
    }
};
struct CSample final : CObject {
    CCountedValue m_counted;
    int m_energy = 20;
    std::vector<int> m_ratings{3};
    std::uint16_t m_packed = memory::any_cast<std::uint16_t>(packed_type()->defaultValue());
    int heal(int amount) {
        m_energy += amount;
        return m_energy;
    }
    int total(int a, int b) const {
        return a + b;
    }
    void change(int&) {}
    int labelSize(const std::string& label) const {
        return static_cast<int>(label.size());
    }
    const int& echo(const int& value, int) const {
        return value;
    }
    LO6RS_DECLARE_CLASS(CSample, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSample, "Sample", "Sample")
LO6RS_PROPERTY_NAMED(m_energy, "energy", "Energy", integer_type<int>(1, 100, 20));
LO6RS_PROPERTY_NAMED(m_packed, "packed", "Packed", packed_type());
LO6RS_PROPERTY_NAMED(m_ratings, "ratings", "Ratings",
                     sequence_type<int>(integer_type<int>(1, 10, 7)));
LO6RS_METHOD(heal, "Heal", integer_type<int>(),
             parameter("amount", integer_type<int>(1, 30, 5), 10));
LO6RS_METHOD(total, "Total", integer_type<int>(), parameter("first", integer_type<int>()),
             parameter("second", integer_type<int>(), 4));
LO6RS_METHOD_NAMED("label_size", "Label size", &Lo6rsSelf::labelSize, integer_type<int>(),
                   parameter("label", string_type(), std::string("preset")));
LO6RS_METHOD(echo, "Echo", integer_type<int>(), parameter("value", integer_type<int>()),
             parameter("unused", integer_type<int>(), 0));
LO6RS_END_CLASS()
int main() {
    try {
        auto percent_ptr = integer_type(0, 100, 100);
        auto pmr_ptr = memory::resource();
        std::pmr::string label(100, 'x');
        auto pmr_type_ptr = value_type(label);
        auto pmr_default = pmr_type_ptr->defaultValue();
        LO6RS_TEST_CHECK(
            memory::any_cast<const std::pmr::string&>(pmr_default).get_allocator().resource() ==
            pmr_ptr);
        LO6RS_TEST_CHECK(memory::any_cast<const std::pmr::string&>(pmr_default) == label);
        LO6RS_TEST_CHECK(memory::any_cast<int>(percent_ptr->defaultValue()) == 100);
        LO6RS_TEST_CHECK(percent_ptr == integer_type<int>(0, 100, 100));
        LO6RS_TEST_CHECK(percent_ptr != integer_type<int>(0, 100, 50));
        LO6RS_TEST_CHECK(memory::any_cast<int>(integer_type<int>(5, 10)->defaultValue()) == 5);
        LO6RS_TEST_CHECK(memory::any_cast<int>(integer_type<int>(-10, -5)->defaultValue()) == -5);
        LO6RS_TEST_THROWS(integer_type<int>(1, 10, 0));
        LO6RS_TEST_THROWS(float_type<double>(0, 1, 2));
        LO6RS_TEST_CHECK(memory::any_cast<double>(float_type<double>(0, 1, 1)->defaultValue()) ==
                         1);
        LO6RS_TEST_CHECK(memory::any_cast<bool>(boolean_type(true)->defaultValue()));
        LO6RS_TEST_CHECK(memory::any_cast<std::string>(
                             value_type(std::string("Untitled"))->defaultValue()) == "Untitled");
        LO6RS_TEST_CHECK(
            memory::any_cast<std::array<int, 2>>(array_type<int, 2>(percent_ptr)->defaultValue()) ==
            std::array<int, 2>{100, 100});
        LO6RS_TEST_CHECK(
            !memory::any_cast<std::optional<int>>(optional_type<int>(percent_ptr)->defaultValue()));
        LO6RS_TEST_CHECK(memory::any_cast<Mode>(mode_type()->defaultValue()) == Mode::ACTIVE);
        auto plain_ptr = enum_type<int>({{3, {"three", "Three"}}, {9, {"nine", "Nine"}}}, 9);
        LO6RS_TEST_CHECK(memory::any_cast<int>(plain_ptr->defaultValue()) == 9);
        LO6RS_TEST_THROWS(plain_ptr->enumValue("missing"));
        LO6RS_TEST_THROWS(enum_type<Mode>({{Mode::IDLE, {"idle", "Idle"}}}, Mode::SLEEPING));
        CSample obj;
        auto counted_ptr = value_type<CCountedValue>();
        CProperty direct({"counted", "Counted"}, &CSample::m_counted, counted_ptr);
        CCountedValue supplied(34);
        CCountedValue::sm_copies = 0;
        direct.set(obj, supplied);
        LO6RS_TEST_CHECK(obj.m_counted.m_number == 34 && CCountedValue::sm_copies == 0);
        direct.set(obj, obj.m_counted);
        LO6RS_TEST_CHECK(obj.m_counted.m_number == 34);
        LO6RS_TEST_THROWS(direct.set(obj, 9));
        int setter_calls = 0;
        CProperty managed({"counted", "Counted"}, &CSample::m_counted, counted_ptr,
                          [&](CSample& sample, const CCountedValue& value) {
                              ++setter_calls;
                              sample.m_counted = value;
                          });
        managed.set(obj, CCountedValue(57));
        LO6RS_TEST_CHECK(setter_calls == 1 && obj.m_counted.m_number == 57);
        auto observed_ptr = memory::make_shared<CObservedValueType>();
        CProperty custom({"counted", "Counted"}, &CSample::m_counted,
                         TypedType<CCountedValue>(observed_ptr));
        custom.set(obj, supplied);
        LO6RS_TEST_CHECK(observed_ptr->m_assignments == 1 && obj.m_counted.m_number == 34);
        CCountedValue::sm_copies = 0;
        CRuntimeValue runtime(counted_ptr);
        LO6RS_TEST_CHECK(runtime.get<CCountedValue>().m_number == 17 &&
                         CCountedValue::sm_copies == 0);
        runtime.assign(supplied);
        CCountedValue::sm_copies = 0;
        runtime.reset();
        LO6RS_TEST_CHECK(runtime.get<CCountedValue>().m_number == 17 &&
                         CCountedValue::sm_copies == 0);
        CRuntimeValue custom_runtime(observed_ptr);
        LO6RS_TEST_CHECK(custom_runtime.get<CCountedValue>().m_number == 73 &&
                         observed_ptr->m_constructions == 1);
        custom_runtime.reset();
        LO6RS_TEST_CHECK(custom_runtime.get<CCountedValue>().m_number == 73 &&
                         observed_ptr->m_constructions == 2);
        auto counted_array_ptr = array_type<CCountedValue, 2>(counted_ptr);
        std::array<CCountedValue, 2> destination{CCountedValue(1), CCountedValue(2)};
        memory::any replacement = std::array<CCountedValue, 2>{CCountedValue(3), CCountedValue(4)};
        CCountedValue::sm_copies = 0;
        counted_array_ptr->restoreValue(&destination, replacement);
        LO6RS_TEST_CHECK(destination[0].m_number == 3 && destination[1].m_number == 4);
        LO6RS_TEST_CHECK(CCountedValue::sm_copies == 0);
        CCountedValue::sm_copies = 0;
        counted_array_ptr->assignValue(&destination, replacement);
        LO6RS_TEST_CHECK(CCountedValue::sm_copies == 2); // Only the rollback snapshot is copied.
        LO6RS_TEST_THROWS(counted_array_ptr->assignValue(&destination, 17));
        LO6RS_TEST_CHECK(destination[0].m_number == 3 && destination[1].m_number == 4);
        auto custom_array_ptr = array_type<CCountedValue, 2>(observed_ptr);
        custom_array_ptr->assignValue(&destination, replacement);
        LO6RS_TEST_CHECK(observed_ptr->m_assignments == 3);
        auto explicit_default_ptr = value_type(CCountedValue(81));
        CCountedValue::sm_copies = 0;
        CRuntimeValue explicit_runtime(explicit_default_ptr);
        LO6RS_TEST_CHECK(explicit_runtime.get<CCountedValue>().m_number == 81 &&
                         CCountedValue::sm_copies == 1);
        auto& p = obj.classInfo().property("energy");
        LO6RS_TEST_CHECK(reinterpret_cast<std::uintptr_t>(dynamic_cast<const void*>(&obj)) +
                             p.offset(obj) ==
                         reinterpret_cast<std::uintptr_t>(p.address(obj)));
        p.set(obj, 42);
        LO6RS_TEST_THROWS(p.set(obj, 101));
        LO6RS_TEST_CHECK(obj.m_energy == 42);
        p.reset(obj);
        LO6RS_TEST_CHECK(obj.m_energy == 20);
        auto& heal = obj.classInfo().method("heal");
        LO6RS_TEST_CHECK(heal.parameters()[0].m_internalName == "amount" &&
                         heal.requiredParameters() == 0);
        LO6RS_TEST_CHECK(memory::any_cast<int>(heal.parameters()[0].m_pType->defaultValue()) == 5);
        LO6RS_TEST_CHECK(memory::any_cast<int>(*heal.parameters()[0].m_defaultValue) == 10);
        LO6RS_TEST_CHECK(memory::any_cast<int>(heal.invoke(obj, {})) == 30);
        LO6RS_TEST_CHECK(memory::any_cast<int>(heal.invoke(obj, {2})) == 32);
        LO6RS_TEST_THROWS(heal.invoke(obj, {0}));
        LO6RS_TEST_THROWS(heal.invoke(obj, {1, 2}));
        auto& total = obj.classInfo().method("total");
        LO6RS_TEST_CHECK(
            memory::any_cast<int>(obj.classInfo().method("label_size").invoke(obj, {})) == 6);
        std::vector<memory::any> argument{42};
        auto echoed = obj.classInfo().method("echo").invoke(obj, argument);
        LO6RS_TEST_CHECK(&memory::any_cast<std::reference_wrapper<const int>>(echoed).get() ==
                         &memory::any_cast<const int&>(argument[0]));
        LO6RS_TEST_CHECK(memory::any_cast<int>(total.invoke(std::as_const(obj), {2})) == 6);
        LO6RS_TEST_THROWS(total.invoke(obj, {}));
        LO6RS_TEST_THROWS(CMethod::create({"bad", "Bad"}, &CSample::total, integer_type<int>(),
                                          parameter("a", integer_type<int>(), 1),
                                          parameter("b", integer_type<int>())));
        LO6RS_TEST_THROWS(CMethod::create({"bad", "Bad"}, &CSample::total, integer_type<int>(),
                                          parameter("a", integer_type<int>()),
                                          parameter("a", integer_type<int>())));
        LO6RS_TEST_THROWS(CMethod::create({"bad", "Bad"}, &CSample::heal, integer_type<int>(),
                                          parameter("", integer_type<int>())));
        LO6RS_TEST_THROWS(CMethod::create({"bad", "Bad"}, &CSample::heal, integer_type<int>(),
                                          parameter("amount", integer_type<int>(1, 2), 3)));
        LO6RS_TEST_THROWS(CMethod::create({"bad", "Bad"}, &CSample::change, void_type(),
                                          parameter("value", integer_type<int>(), 1)));
        auto packed_ptr = packed_type();
        auto initial = obj.m_packed;
        LO6RS_TEST_CHECK(packed_ptr == packed_type());
        LO6RS_TEST_CHECK(packed_ptr->size() == 2);
        LO6RS_TEST_CHECK(initial == 0x55d7);
        LO6RS_TEST_CHECK(memory::any_cast<int>(packed_ptr->bitfieldGet(initial, "bias")) == -3);
        LO6RS_TEST_CHECK(memory::any_cast<Mode>(packed_ptr->bitfieldGet(initial, "mode")) ==
                         Mode::ACTIVE);
        auto changed =
            memory::any_cast<std::uint16_t>(packed_ptr->bitfieldSet(initial, "bias", -8));
        LO6RS_TEST_CHECK((changed & 0xff0f) == (initial & 0xff0f));
        LO6RS_TEST_CHECK(memory::any_cast<int>(packed_ptr->bitfieldGet(changed, "bias")) == -8);
        LO6RS_TEST_THROWS(packed_ptr->bitfieldSet(initial, "bias", -9));
        LO6RS_TEST_THROWS(packed_ptr->bitfieldSet(initial, "level", 128u));
        LO6RS_TEST_THROWS(packed_ptr->bitfieldSet(initial, "mode", static_cast<Mode>(2)));
        LO6RS_TEST_THROWS(packed_ptr->bitfieldGet(initial, "missing"));
        LO6RS_TEST_THROWS(packed_ptr->validateBoxed(std::uint16_t(initial | 0x8000)));
        LO6RS_TEST_THROWS(bitfield_type<std::uint8_t>(
            {{{"a", "A"}, 0, 1, boolean_type()}, {{"b", "B"}, 0, 1, boolean_type()}}));
        LO6RS_TEST_THROWS(bitfield_type<std::uint8_t>({{{"a", "A"}, 8, 1, boolean_type()}}));
        LO6RS_TEST_THROWS(CBitfieldField({"bad", "Bad"}, 0, 2, boolean_type()));
        LO6RS_TEST_THROWS(CBitfieldField({"bad", "Bad"}, 0, 2, mode_type()));
        LO6RS_TEST_THROWS(bitfield_type<std::uint8_t>(
            {{{"a", "A"}, 0, 1, boolean_type()}, {{"a", "B"}, 1, 1, boolean_type()}}));
        LO6RS_TEST_THROWS(bitfield_type<std::uint8_t>(
            {{{"a", "A"}, 0, 1, boolean_type()}, {{"b", "A"}, 1, 1, boolean_type()}}));
        LO6RS_TEST_THROWS(CBitfieldField({"bad", "Bad"}, 0, 3, integer_type<int>(0, 100, 9)));
        auto narrower_ptr = bitfield_type<std::uint8_t>(
            {{{"signed", "Signed"}, 0, 4, integer_type<int>(-100, 100)},
             {{"unsigned", "Unsigned"}, 4, 4, integer_type<unsigned>(0, 100)}});
        LO6RS_TEST_THROWS(narrower_ptr->bitfieldSet(std::uint8_t{0}, "signed", 8));
        LO6RS_TEST_THROWS(narrower_ptr->bitfieldSet(std::uint8_t{0}, "signed", -9));
        LO6RS_TEST_THROWS(narrower_ptr->bitfieldSet(std::uint8_t{0}, "unsigned", 16u));
        LO6RS_TEST_CHECK(memory::any_cast<std::uint8_t>(
                             narrower_ptr->bitfieldSet(std::uint8_t{0}, "unsigned", 15u)) == 0xf0);
        auto wide_ptr = bitfield_type<std::uint64_t>(
            {{{"signed", "Signed"}, 0, 64, integer_type<std::int64_t>()}});
        auto min = wide_ptr->bitfieldSet(std::uint64_t{0}, "signed",
                                         std::numeric_limits<std::int64_t>::min());
        LO6RS_TEST_CHECK(memory::any_cast<std::int64_t>(wide_ptr->bitfieldGet(min, "signed")) ==
                         std::numeric_limits<std::int64_t>::min());
        auto uwide_ptr = bitfield_type<std::uint64_t>(
            {{{"unsigned", "Unsigned"}, 0, 64, integer_type<std::uint64_t>()}});
        LO6RS_TEST_CHECK(memory::any_cast<std::uint64_t>(uwide_ptr->bitfieldGet(
                             std::uint64_t{UINT64_MAX}, "unsigned")) == UINT64_MAX);
        for (auto f_ptr : serialization::formats()) {
            std::stringstream ss;
            serialization::write_object(ss, obj, *f_ptr, {});
            CSample restored;
            restored.m_packed = changed;
            serialization::read_object(ss, restored, *f_ptr, {});
            LO6RS_TEST_CHECK(restored.m_packed == initial && restored.m_energy == obj.m_energy);
            std::stringstream field;
            packed_ptr->writeValue(field, initial, *f_ptr, {});
            if (f_ptr->m_bHumanReadable)
                LO6RS_TEST_CHECK(field.str().find("\"Mode\" = \"Active\"") != std::string::npos);
            if (f_ptr->m_id == "binary")
                LO6RS_TEST_CHECK(field.str().find("active") != std::string::npos);
            LO6RS_TEST_CHECK(memory::any_cast<std::uint16_t>(
                                 packed_ptr->readDefault(field, *f_ptr, {})) == initial);
        }
        std::istringstream malformed("{\"Enabled\" = true; \"Mode\" = \"Active\";}");
        LO6RS_TEST_THROWS(packed_ptr->read(malformed, &obj.m_packed,
                                           serialization::format<serialization::CText>(), {}));
        LO6RS_TEST_CHECK(obj.m_packed == initial);
        auto& text = serialization::format<serialization::CText>();
        std::istringstream reordered(
            "{\"Level\" = 85; \"Bias\" = -3; \"Mode\" = \"Active\"; \"Enabled\" = true;}");
        LO6RS_TEST_CHECK(memory::any_cast<std::uint16_t>(
                             packed_ptr->readDefault(reordered, text, {})) == initial);
        std::istringstream duplicate("{\"Enabled\" = true; \"Enabled\" = true;}");
        LO6RS_TEST_THROWS(packed_ptr->read(duplicate, &obj.m_packed, text, {}));
        LO6RS_TEST_CHECK(obj.m_packed == initial);
        std::istringstream invalid_binary(std::string("\x00\x80", 2));
        LO6RS_TEST_THROWS(packed_ptr->read(invalid_binary, &obj.m_packed,
                                           serialization::format<serialization::CBinary>(), {}));
        LO6RS_TEST_CHECK(obj.m_packed == initial);
        editor::CSession edit;
        edit.select(obj);
        edit.insertDefault("ratings", 1);
        LO6RS_TEST_CHECK(obj.m_ratings == std::vector<int>({3, 7}));
        edit.undo();
        LO6RS_TEST_CHECK(obj.m_ratings == std::vector<int>({3}));
        edit.editBitfieldText("packed", "bias", "-8");
        LO6RS_TEST_CHECK(obj.m_packed == changed);
        LO6RS_TEST_THROWS(edit.editBitfieldText("packed", "bias", "-9"));
        LO6RS_TEST_CHECK(obj.m_packed == changed);
        edit.undo();
        LO6RS_TEST_CHECK(obj.m_packed == initial);
        edit.redo();
        LO6RS_TEST_CHECK(obj.m_packed == changed);
        edit.reset("packed");
        LO6RS_TEST_CHECK(obj.m_packed == initial);
        scripting::CSession script;
        auto token = script.bind(obj);
        LO6RS_TEST_CHECK(std::get<double>(script.invoke(token, "heal", {})) == 42);
        LO6RS_TEST_CHECK(std::get<std::string>(script.getBitfield(token, "packed", "mode")) ==
                         "active");
        script.setBitfield(token, "packed", "mode", std::string("sleeping"));
        LO6RS_TEST_CHECK(memory::any_cast<Mode>(packed_ptr->bitfieldGet(obj.m_packed, "mode")) ==
                         Mode::SLEEPING);
        LO6RS_TEST_THROWS(script.setBitfield(token, "packed", "mode", std::string("missing")));
        LO6RS_TEST_THROWS(script.set(token, "packed", scripting::Array{true}));
        auto values = std::get<scripting::Array>(script.get(token, "packed"));
        LO6RS_TEST_CHECK(values.size() == 4);
        values[0] = false;
        script.set(token, "packed", values);
        LO6RS_TEST_CHECK(!memory::any_cast<bool>(packed_ptr->bitfieldGet(obj.m_packed, "enabled")));
        auto ro = script.bind(std::as_const(obj));
        LO6RS_TEST_THROWS(script.setBitfield(ro, "packed", "enabled", true));
        metadata::CSnapshot metadata;
        LO6RS_TEST_CHECK(metadata.root().m_children.size() == 3);
        std::cout << "semantic defaults and bitfields: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
