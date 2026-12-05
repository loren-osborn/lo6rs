#include <lo6rs/lo6rs.hpp>
#include <lo6rs/metadata.hpp>
#include <iostream>
using namespace lo6rs;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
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
    static inline int copies = 0;
    int number = 17;
    CCountedValue() = default;
    explicit CCountedValue(int n) : number(n) {}
    CCountedValue(const CCountedValue& other) : number(other.number) {
        ++copies;
    }
    CCountedValue& operator=(const CCountedValue&) = default;
    bool operator==(const CCountedValue&) const = default;
};
class CObservedValueType final : public CNativeType<CCountedValue> {
public:
    mutable int assignments = 0;
    mutable int constructions = 0;
    memory::any defaultValue() const override {
        return CCountedValue(73);
    }
    void assignValue(void* p, const memory::any& value) const override {
        CNativeType<CCountedValue>::assignValue(p, value);
        ++assignments;
    }
    void constructOwnedValue(void* p, const memory::any& value) const override {
        CNativeType<CCountedValue>::constructOwnedValue(p, value);
        ++constructions;
    }
};
struct CSample final : CObject {
    CCountedValue counted;
    int energy = 20;
    std::vector<int> ratings{3};
    std::uint16_t packed = memory::any_cast<std::uint16_t>(packed_type()->defaultValue());
    int heal(int amount) {
        energy += amount;
        return energy;
    }
    int total(int a, int b) const {
        return a + b;
    }
    void change(int&) {}
    int label_size(const std::string& label) const {
        return static_cast<int>(label.size());
    }
    const int& echo(const int& value, int) const {
        return value;
    }
    LO6RS_DECLARE_CLASS(CSample, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSample, "Sample", "Sample")
LO6RS_PROPERTY(energy, "Energy", integer_type<int>(1, 100, 20));
LO6RS_PROPERTY(packed, "Packed", packed_type());
LO6RS_PROPERTY(ratings, "Ratings", sequence_type<int>(integer_type<int>(1, 10, 7)));
LO6RS_METHOD(heal, "Heal", integer_type<int>(),
             parameter("amount", integer_type<int>(1, 30, 5), 10));
LO6RS_METHOD(total, "Total", integer_type<int>(), parameter("first", integer_type<int>()),
             parameter("second", integer_type<int>(), 4));
LO6RS_METHOD(label_size, "Label size", integer_type<int>(),
             parameter("label", string_type(), std::string("preset")));
LO6RS_METHOD(echo, "Echo", integer_type<int>(), parameter("value", integer_type<int>()),
             parameter("unused", integer_type<int>(), 0));
LO6RS_END_CLASS()
int main() {
    try {
        auto percent = integer_type(0, 100, 100);
        auto pmr = memory::resource();
        std::pmr::string label(100, 'x');
        auto pmr_type = value_type(label);
        auto pmr_default = pmr_type->defaultValue();
        CHECK(memory::any_cast<const std::pmr::string&>(pmr_default).get_allocator().resource() ==
              pmr);
        CHECK(memory::any_cast<const std::pmr::string&>(pmr_default) == label);
        CHECK(memory::any_cast<int>(percent->defaultValue()) == 100);
        CHECK(percent == integer_type<int>(0, 100, 100));
        CHECK(percent != integer_type<int>(0, 100, 50));
        CHECK(memory::any_cast<int>(integer_type<int>(5, 10)->defaultValue()) == 5);
        CHECK(memory::any_cast<int>(integer_type<int>(-10, -5)->defaultValue()) == -5);
        THROWS(integer_type<int>(1, 10, 0));
        THROWS(float_type<double>(0, 1, 2));
        CHECK(memory::any_cast<double>(float_type<double>(0, 1, 1)->defaultValue()) == 1);
        CHECK(memory::any_cast<bool>(boolean_type(true)->defaultValue()));
        CHECK(memory::any_cast<std::string>(value_type(std::string("Untitled"))->defaultValue()) ==
              "Untitled");
        CHECK(memory::any_cast<std::array<int, 2>>(array_type<int, 2>(percent)->defaultValue()) ==
              std::array<int, 2>{100, 100});
        CHECK(!memory::any_cast<std::optional<int>>(optional_type<int>(percent)->defaultValue()));
        CHECK(memory::any_cast<Mode>(mode_type()->defaultValue()) == Mode::ACTIVE);
        auto plain = enum_type<int>({{3, {"three", "Three"}}, {9, {"nine", "Nine"}}}, 9);
        CHECK(memory::any_cast<int>(plain->defaultValue()) == 9);
        THROWS(plain->enumValue("missing"));
        THROWS(enum_type<Mode>({{Mode::IDLE, {"idle", "Idle"}}}, Mode::SLEEPING));
        CSample obj;
        auto counted = value_type<CCountedValue>();
        CProperty direct({"counted", "Counted"}, &CSample::counted, counted);
        CCountedValue supplied(34);
        CCountedValue::copies = 0;
        direct.set(obj, supplied);
        CHECK(obj.counted.number == 34 && CCountedValue::copies == 0);
        direct.set(obj, obj.counted);
        CHECK(obj.counted.number == 34);
        THROWS(direct.set(obj, 9));
        int setter_calls = 0;
        CProperty managed({"counted", "Counted"}, &CSample::counted, counted,
                          [&](CSample& sample, const CCountedValue& value) {
                              ++setter_calls;
                              sample.counted = value;
                          });
        managed.set(obj, CCountedValue(57));
        CHECK(setter_calls == 1 && obj.counted.number == 57);
        auto observed = memory::make_shared<CObservedValueType>();
        CProperty custom({"counted", "Counted"}, &CSample::counted,
                         TypedType<CCountedValue>(observed));
        custom.set(obj, supplied);
        CHECK(observed->assignments == 1 && obj.counted.number == 34);
        CCountedValue::copies = 0;
        CRuntimeValue runtime(counted);
        CHECK(runtime.get<CCountedValue>().number == 17 && CCountedValue::copies == 0);
        runtime.assign(supplied);
        CCountedValue::copies = 0;
        runtime.reset();
        CHECK(runtime.get<CCountedValue>().number == 17 && CCountedValue::copies == 0);
        CRuntimeValue custom_runtime(observed);
        CHECK(custom_runtime.get<CCountedValue>().number == 73 && observed->constructions == 1);
        custom_runtime.reset();
        CHECK(custom_runtime.get<CCountedValue>().number == 73 && observed->constructions == 2);
        auto counted_array = array_type<CCountedValue, 2>(counted);
        std::array<CCountedValue, 2> destination{CCountedValue(1), CCountedValue(2)};
        memory::any replacement = std::array<CCountedValue, 2>{CCountedValue(3), CCountedValue(4)};
        CCountedValue::copies = 0;
        counted_array->restoreValue(&destination, replacement);
        CHECK(destination[0].number == 3 && destination[1].number == 4);
        CHECK(CCountedValue::copies == 0);
        CCountedValue::copies = 0;
        counted_array->assignValue(&destination, replacement);
        CHECK(CCountedValue::copies == 2); // Only the rollback snapshot is copied.
        THROWS(counted_array->assignValue(&destination, 17));
        CHECK(destination[0].number == 3 && destination[1].number == 4);
        auto custom_array = array_type<CCountedValue, 2>(observed);
        custom_array->assignValue(&destination, replacement);
        CHECK(observed->assignments == 3);
        auto explicit_default = value_type(CCountedValue(81));
        CCountedValue::copies = 0;
        CRuntimeValue explicit_runtime(explicit_default);
        CHECK(explicit_runtime.get<CCountedValue>().number == 81 && CCountedValue::copies == 1);
        auto& p = obj.classInfo().property("energy");
        CHECK(reinterpret_cast<std::uintptr_t>(dynamic_cast<const void*>(&obj)) + p.offset(obj) ==
              reinterpret_cast<std::uintptr_t>(p.address(obj)));
        p.set(obj, 42);
        THROWS(p.set(obj, 101));
        CHECK(obj.energy == 42);
        p.reset(obj);
        CHECK(obj.energy == 20);
        auto& heal = obj.classInfo().method("heal");
        CHECK(heal.parameters()[0].m_internalName == "amount" && heal.requiredParameters() == 0);
        CHECK(memory::any_cast<int>(heal.parameters()[0].m_pType->defaultValue()) == 5);
        CHECK(memory::any_cast<int>(*heal.parameters()[0].m_defaultValue) == 10);
        CHECK(memory::any_cast<int>(heal.invoke(obj, {})) == 30);
        CHECK(memory::any_cast<int>(heal.invoke(obj, {2})) == 32);
        THROWS(heal.invoke(obj, {0}));
        THROWS(heal.invoke(obj, {1, 2}));
        auto& total = obj.classInfo().method("total");
        CHECK(memory::any_cast<int>(obj.classInfo().method("label_size").invoke(obj, {})) == 6);
        std::vector<memory::any> argument{42};
        auto echoed = obj.classInfo().method("echo").invoke(obj, argument);
        CHECK(&memory::any_cast<std::reference_wrapper<const int>>(echoed).get() ==
              &memory::any_cast<const int&>(argument[0]));
        CHECK(memory::any_cast<int>(total.invoke(std::as_const(obj), {2})) == 6);
        THROWS(total.invoke(obj, {}));
        THROWS(CMethod::create({"bad", "Bad"}, &CSample::total, integer_type<int>(),
                               parameter("a", integer_type<int>(), 1),
                               parameter("b", integer_type<int>())));
        THROWS(CMethod::create({"bad", "Bad"}, &CSample::total, integer_type<int>(),
                               parameter("a", integer_type<int>()),
                               parameter("a", integer_type<int>())));
        THROWS(CMethod::create({"bad", "Bad"}, &CSample::heal, integer_type<int>(),
                               parameter("", integer_type<int>())));
        THROWS(CMethod::create({"bad", "Bad"}, &CSample::heal, integer_type<int>(),
                               parameter("amount", integer_type<int>(1, 2), 3)));
        THROWS(CMethod::create({"bad", "Bad"}, &CSample::change, void_type(),
                               parameter("value", integer_type<int>(), 1)));
        auto packed = packed_type();
        auto initial = obj.packed;
        CHECK(packed == packed_type());
        CHECK(packed->size() == 2);
        CHECK(initial == 0x55d7);
        CHECK(memory::any_cast<int>(packed->bitfieldGet(initial, "bias")) == -3);
        CHECK(memory::any_cast<Mode>(packed->bitfieldGet(initial, "mode")) == Mode::ACTIVE);
        auto changed = memory::any_cast<std::uint16_t>(packed->bitfieldSet(initial, "bias", -8));
        CHECK((changed & 0xff0f) == (initial & 0xff0f));
        CHECK(memory::any_cast<int>(packed->bitfieldGet(changed, "bias")) == -8);
        THROWS(packed->bitfieldSet(initial, "bias", -9));
        THROWS(packed->bitfieldSet(initial, "level", 128u));
        THROWS(packed->bitfieldSet(initial, "mode", static_cast<Mode>(2)));
        THROWS(packed->bitfieldGet(initial, "missing"));
        THROWS(packed->validateBoxed(std::uint16_t(initial | 0x8000)));
        THROWS(bitfield_type<std::uint8_t>(
            {{{"a", "A"}, 0, 1, boolean_type()}, {{"b", "B"}, 0, 1, boolean_type()}}));
        THROWS(bitfield_type<std::uint8_t>({{{"a", "A"}, 8, 1, boolean_type()}}));
        THROWS(CBitfieldField({"bad", "Bad"}, 0, 2, boolean_type()));
        THROWS(CBitfieldField({"bad", "Bad"}, 0, 2, mode_type()));
        THROWS(bitfield_type<std::uint8_t>(
            {{{"a", "A"}, 0, 1, boolean_type()}, {{"a", "B"}, 1, 1, boolean_type()}}));
        THROWS(bitfield_type<std::uint8_t>(
            {{{"a", "A"}, 0, 1, boolean_type()}, {{"b", "A"}, 1, 1, boolean_type()}}));
        THROWS(CBitfieldField({"bad", "Bad"}, 0, 3, integer_type<int>(0, 100, 9)));
        auto narrower = bitfield_type<std::uint8_t>(
            {{{"signed", "Signed"}, 0, 4, integer_type<int>(-100, 100)},
             {{"unsigned", "Unsigned"}, 4, 4, integer_type<unsigned>(0, 100)}});
        THROWS(narrower->bitfieldSet(std::uint8_t{0}, "signed", 8));
        THROWS(narrower->bitfieldSet(std::uint8_t{0}, "signed", -9));
        THROWS(narrower->bitfieldSet(std::uint8_t{0}, "unsigned", 16u));
        CHECK(memory::any_cast<std::uint8_t>(
                  narrower->bitfieldSet(std::uint8_t{0}, "unsigned", 15u)) == 0xf0);
        auto wide = bitfield_type<std::uint64_t>(
            {{{"signed", "Signed"}, 0, 64, integer_type<std::int64_t>()}});
        auto min = wide->bitfieldSet(std::uint64_t{0}, "signed",
                                      std::numeric_limits<std::int64_t>::min());
        CHECK(memory::any_cast<std::int64_t>(wide->bitfieldGet(min, "signed")) ==
              std::numeric_limits<std::int64_t>::min());
        auto uwide = bitfield_type<std::uint64_t>(
            {{{"unsigned", "Unsigned"}, 0, 64, integer_type<std::uint64_t>()}});
        CHECK(memory::any_cast<std::uint64_t>(
                  uwide->bitfieldGet(std::uint64_t{UINT64_MAX}, "unsigned")) == UINT64_MAX);
        for (auto f : serialization::formats()) {
            std::stringstream ss;
            serialization::write_object(ss, obj, *f, {});
            CSample restored;
            restored.packed = changed;
            serialization::read_object(ss, restored, *f, {});
            CHECK(restored.packed == initial && restored.energy == obj.energy);
            std::stringstream field;
            packed->writeValue(field, initial, *f, {});
            if (f->m_bHumanReadable)
                CHECK(field.str().find("\"Mode\" = \"Active\"") != std::string::npos);
            if (f->m_id == "binary")
                CHECK(field.str().find("active") != std::string::npos);
            CHECK(memory::any_cast<std::uint16_t>(packed->readDefault(field, *f, {})) == initial);
        }
        std::istringstream malformed("{\"Enabled\" = true; \"Mode\" = \"Active\";}");
        THROWS(
            packed->read(malformed, &obj.packed, serialization::format<serialization::CText>(), {}));
        CHECK(obj.packed == initial);
        auto& text = serialization::format<serialization::CText>();
        std::istringstream reordered(
            "{\"Level\" = 85; \"Bias\" = -3; \"Mode\" = \"Active\"; \"Enabled\" = true;}");
        CHECK(memory::any_cast<std::uint16_t>(packed->readDefault(reordered, text, {})) ==
              initial);
        std::istringstream duplicate("{\"Enabled\" = true; \"Enabled\" = true;}");
        THROWS(packed->read(duplicate, &obj.packed, text, {}));
        CHECK(obj.packed == initial);
        std::istringstream invalid_binary(std::string("\x00\x80", 2));
        THROWS(packed->read(invalid_binary, &obj.packed,
                            serialization::format<serialization::CBinary>(), {}));
        CHECK(obj.packed == initial);
        editor::CSession edit;
        edit.select(obj);
        edit.insertDefault("ratings", 1);
        CHECK(obj.ratings == std::vector<int>({3, 7}));
        edit.undo();
        CHECK(obj.ratings == std::vector<int>({3}));
        edit.editBitfieldText("packed", "bias", "-8");
        CHECK(obj.packed == changed);
        THROWS(edit.editBitfieldText("packed", "bias", "-9"));
        CHECK(obj.packed == changed);
        edit.undo();
        CHECK(obj.packed == initial);
        edit.redo();
        CHECK(obj.packed == changed);
        edit.reset("packed");
        CHECK(obj.packed == initial);
        scripting::CSession script;
        auto token = script.bind(obj);
        CHECK(std::get<double>(script.invoke(token, "heal", {})) == 42);
        CHECK(std::get<std::string>(script.getBitfield(token, "packed", "mode")) == "active");
        script.setBitfield(token, "packed", "mode", std::string("sleeping"));
        CHECK(memory::any_cast<Mode>(packed->bitfieldGet(obj.packed, "mode")) == Mode::SLEEPING);
        THROWS(script.setBitfield(token, "packed", "mode", std::string("missing")));
        THROWS(script.set(token, "packed", scripting::Array{true}));
        auto values = std::get<scripting::Array>(script.get(token, "packed"));
        CHECK(values.size() == 4);
        values[0] = false;
        script.set(token, "packed", values);
        CHECK(!memory::any_cast<bool>(packed->bitfieldGet(obj.packed, "enabled")));
        auto ro = script.bind(std::as_const(obj));
        THROWS(script.setBitfield(ro, "packed", "enabled", true));
        metadata::CSnapshot metadata;
        CHECK(metadata.root().m_children.size() == 3);
        std::cout << "semantic defaults and bitfields: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
