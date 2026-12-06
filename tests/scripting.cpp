#include <lo6rs/scripting.hpp>
#include <lo6rs/serialization.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::scripting;
#define LO6RS_TEST_CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught_bool = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                         \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                                             \
    } while (false)
struct CActor : CObject {
    int m_health = 75;
    CActor* m_pTarget = nullptr;
    std::string m_name = "Guard";
    int damage(int n) {
        return m_health -= n;
    }
    void targetActor(CActor* a_ptr) {
        m_pTarget = a_ptr;
    }
    CActor* getTarget() const noexcept {
        return m_pTarget;
    }
    const CActor* constTarget() const {
        return m_pTarget;
    }
    int see(const CActor& a) const {
        return a.m_health;
    }
    CActor& self() {
        return *this;
    }
    LO6RS_DECLARE_CLASS(CActor, CObject);
};
struct CHero : CActor {
    LO6RS_DECLARE_CLASS(CHero, CActor);
};
struct COther : CObject {
    LO6RS_DECLARE_CLASS(COther, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CActor, CUnknownActor, "UnknownActor", "Unknown Actor")
LO6RS_BEGIN_CLASS_NAMED(CActor, "Actor", "Actor")
LO6RS_PROPERTY_NAMED(m_health, "health", "Health", integer_type<int>(0, 100));
LO6RS_PROPERTY_NAMED(m_name, "name", "Name", string_type());
LO6RS_PROPERTY_NAMED(m_pTarget, "target", "Target", object_pointer_type<CActor>());
LO6RS_METHOD(damage, "Damage", integer_type<int>(), integer_type<int>(0, 100));
LO6RS_METHOD_NAMED("target_actor", "Target Actor", &CActor::targetActor, void_type(), object_pointer_type<CActor>());
LO6RS_METHOD_NAMED("get_target", "Get Target", &CActor::getTarget, object_pointer_type<CActor>());
LO6RS_METHOD_NAMED("const_target", "Const Target", &CActor::constTarget, object_pointer_type<const CActor>());
LO6RS_METHOD(see, "See", integer_type<int>(), object_type<CActor>());
LO6RS_METHOD(self, "Self", object_type<CActor>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CHero, "Hero", "Hero")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(COther, "Other", "Other")
LO6RS_END_CLASS()

template <class T> void numeric_roundtrip(CSession& s, TypedType<T> descriptor, T native) {
    const std::vector<CParameter> parameters{{descriptor, Passing::VALUE, "number", {}}};
    auto echo = [](const Array& args) -> CValue { return args.at(0); };
    LO6RS_TEST_CHECK(memory::any_cast<T>(s.invokeCallable(echo, *descriptor, parameters, {native})) ==
          native);
    LO6RS_TEST_CHECK(memory::any_cast<T>(s.decodeValue(*descriptor, static_cast<double>(native))) == native);
}

static void check_native_signatures() {
    const auto& cls = CActor::staticClassInfo();
    const auto& getter = cls.method("get_target");
    const auto& see = cls.method("see");
    const auto& self = cls.method("self");
    const auto& target = cls.method("target_actor");
    ilcpl::CTypeCatalog catalog(memory::resource());
    getter.registerNativeTypes(catalog);
    see.registerNativeTypes(catalog);
    self.registerNativeTypes(catalog);
    target.registerNativeTypes(catalog);
    LO6RS_TEST_CHECK(getter.nativeSignature().m_bIsNoexcept);
    LO6RS_TEST_CHECK(getter.nativeReceiverType().id() == ilcpl::type_id<const CActor>());
    LO6RS_TEST_CHECK(getter.nativeMemberPointerType().id() == ilcpl::type_id<decltype(&CActor::getTarget)>());
    LO6RS_TEST_CHECK(getter.nativeSignature().m_pReturnType->id() == ilcpl::type_id<CActor*>());
    LO6RS_TEST_CHECK(see.nativeSignature().m_parameters[0].m_pType->id() == ilcpl::type_id<const CActor&>());
    LO6RS_TEST_CHECK(!see.nativeSignature().m_bIsNoexcept);
    LO6RS_TEST_CHECK(self.nativeSignature().m_pReturnType->id() == ilcpl::type_id<CActor&>());
    LO6RS_TEST_CHECK(target.nativeSignature().m_pReturnType->id() == ilcpl::type_id<void>());
    LO6RS_TEST_CHECK(catalog.find(ilcpl::type_id<const CActor>()) && catalog.find(ilcpl::type_id<CActor>()));
    LO6RS_TEST_CHECK(catalog.find(ilcpl::type_id<CActor*>()) && catalog.find(ilcpl::type_id<CActor&>()));
    LO6RS_TEST_CHECK(&CHero::staticClassInfo().method("see").nativeSignature() == &see.nativeSignature());
    const auto constrained_ptr = integer_type<int>(0, 9);
    const auto other_ptr = integer_type<int>(0, 20);
    LO6RS_TEST_CHECK(constrained_ptr->nativeDescriptor() == other_ptr->nativeDescriptor());
    LO6RS_TEST_CHECK(!constrained_ptr->equals(*other_ptr));
}

static void check_call_numeric_contract(CSession& s) {
    CActor actor;
    const auto token = s.bind(actor);
    LO6RS_TEST_CHECK(std::get<double>(s.invoke(token, "damage", {5.0 + 1.0 / 256})) == 70);
    LO6RS_TEST_CHECK(std::get<double>(s.invoke(token, "damage", {std::string(" +5. ")})) == 65);
    LO6RS_TEST_THROWS(s.invoke(token, "damage", {5.0 + 1.0 / 128}));
    LO6RS_TEST_THROWS(s.invoke(token, "damage", {std::string("5.0")}));
    LO6RS_TEST_THROWS(s.invoke(token, "damage", {std::string("5e0")}));
    LO6RS_TEST_THROWS(s.invoke(token, "damage", {std::string("101")}));
    LO6RS_TEST_THROWS(s.invoke(token, "damage", {9007199254740992.0}));
    LO6RS_TEST_THROWS(s.set(token, "health", 65.0 + 1.0 / 256));
    LO6RS_TEST_THROWS(s.set(token, "health", std::string("65")));
    LO6RS_TEST_CHECK(actor.m_health == 65);
    const auto original = s.callConversionPolicy();
    auto policy = original;
    policy.m_integerTolerance = 0;
    s.setCallConversionPolicy(policy);
    LO6RS_TEST_THROWS(s.invoke(token, "damage", {5.0 + 1.0 / 256}));
    policy.m_integerTolerance = 0.5;
    LO6RS_TEST_THROWS(s.setCallConversionPolicy(policy));
    LO6RS_TEST_CHECK(s.callConversionPolicy().m_integerTolerance == 0);
    s.setCallConversionPolicy(original);
    const auto result_ptr = integer_type<int>(0, 10);
    LO6RS_TEST_CHECK(memory::any_cast<int>(s.invokeCallable(
        [](const Array&) -> CValue { return std::string("7."); }, *result_ptr, {}, {})) == 7);
    LO6RS_TEST_THROWS(s.invokeCallable(
        [](const Array&) -> CValue { return std::string("7.0"); }, *result_ptr, {}, {}));
    LO6RS_TEST_THROWS(s.invokeCallable(
        [](const Array&) -> CValue { return std::string("11"); }, *result_ptr, {}, {}));
}

static void check_numeric_contract(CSession& s) {
    numeric_roundtrip(s, integer_type<signed char>(), static_cast<signed char>(-7));
    numeric_roundtrip(s, integer_type<unsigned char>(), static_cast<unsigned char>(7));
    numeric_roundtrip(s, integer_type<char>(), static_cast<char>(7));
    numeric_roundtrip(s, integer_type<short>(), short(-7));
    numeric_roundtrip(s, integer_type<unsigned short>(), static_cast<unsigned short>(7));
    numeric_roundtrip(s, integer_type<int>(), -7);
    numeric_roundtrip(s, integer_type<unsigned int>(), 7U);
    numeric_roundtrip(s, integer_type<long>(), -7L);
    numeric_roundtrip(s, integer_type<unsigned long>(), 7UL);
    numeric_roundtrip(s, integer_type<long long>(), -9007199254740991LL);
    numeric_roundtrip(s, integer_type<unsigned long long>(), 9007199254740991ULL);
    numeric_roundtrip(s, float_type<float>(), 1.25F);
    numeric_roundtrip(s, float_type<double>(), -1.25);
    LO6RS_TEST_THROWS(s.decodeValue(*integer_type<int>(), 1.5));
    LO6RS_TEST_THROWS(s.decodeValue(*integer_type<unsigned int>(), -1.0));
    LO6RS_TEST_THROWS(s.decodeValue(*integer_type<unsigned long long>(), 9007199254740992.0));
    LO6RS_TEST_THROWS(s.decodeValue(*integer_type<int>(0, 9), 10.0));
    LO6RS_TEST_THROWS(s.decodeValue(*float_type<double>(), std::numeric_limits<double>::infinity()));
    LO6RS_TEST_THROWS(s.decodeValue(*float_type<double>(), std::numeric_limits<double>::quiet_NaN()));
    LO6RS_TEST_THROWS(s.decodeValue(*float_type<float>(), std::numeric_limits<double>::max()));
    auto wide_ptr = integer_type<unsigned long long>();
    const std::vector<CParameter> signature{{wide_ptr, Passing::VALUE, "number", {}}};
    LO6RS_TEST_THROWS(s.invokeCallable([](const Array& a) { return a.at(0); }, *wide_ptr, signature,
                             {9007199254740992ULL}));
}

int main() {
    try {
        CSession s;
        check_native_signatures();
        check_numeric_contract(s);
        check_call_numeric_contract(s);
        CActor a;
        CHero b;
        COther o;
        auto ta = s.bind(a);
        auto tb = s.bind(b);
        auto to = s.bind(o);
        LO6RS_TEST_CHECK(s.bind(a) == ta);
        // Copying a session copies its registry, not a reference to the original.
        CSession copied = s;
        CActor extra;
        const auto new_token = copied.bind(extra);
        LO6RS_TEST_CHECK(std::get<double>(copied.get(new_token, "health")) == 75);
        LO6RS_TEST_THROWS(s.get(new_token, "health"));
        LO6RS_TEST_CHECK(copied.bind(a) == ta);
        LO6RS_TEST_CHECK(std::get<double>(s.get(ta, "health")) == 75);
        s.set(ta, "health", 80.0);
        LO6RS_TEST_CHECK(a.m_health == 80);
        LO6RS_TEST_THROWS(s.set(ta, "health", 80.2));
        LO6RS_TEST_THROWS(s.set(ta, "health", 101.0));
        LO6RS_TEST_THROWS(s.set(ta, "health", std::string("80")));
        LO6RS_TEST_CHECK(a.m_health == 80);
        LO6RS_TEST_CHECK(std::get<double>(s.invoke(ta, "damage", {5.0})) == 75);
        s.invoke(ta, "target_actor", {tb});
        LO6RS_TEST_CHECK(a.m_pTarget == &b);
        LO6RS_TEST_CHECK(std::get<CObjectToken>(s.invoke(ta, "get_target", {})) == tb);
        LO6RS_TEST_THROWS(s.invoke(ta, "target_actor", {to}));
        s.set(ta, "target", tb);
        LO6RS_TEST_CHECK(std::get<CObjectToken>(s.get(ta, "target")) == tb);
        s.set(ta, "target", std::monostate{});
        LO6RS_TEST_CHECK(a.m_pTarget == nullptr);
        auto dying_ptr = std::make_unique<CActor>();
        auto td = s.bind(*dying_ptr);
        dying_ptr.reset();
        LO6RS_TEST_THROWS(s.get(td, "health"));
        LO6RS_TEST_THROWS(s.invoke(td, "damage", {1.0}));
        LO6RS_TEST_CHECK(s.describe(ta).m_properties.size() == 3);
        LO6RS_TEST_CHECK(s.describe(ta).m_methods.size() == 6);
        s.set(ta, "target", tb);
        auto readonly = std::get<CObjectToken>(s.invoke(ta, "const_target", {}));
        LO6RS_TEST_CHECK(readonly != tb);
        LO6RS_TEST_CHECK(std::get<double>(s.get(readonly, "health")) == 75);
        LO6RS_TEST_THROWS(s.set(readonly, "health", 10.0));
        LO6RS_TEST_THROWS(s.invoke(readonly, "damage", {5.0}));
        LO6RS_TEST_THROWS(s.set(ta, "target", readonly));
        LO6RS_TEST_CHECK(std::get<double>(s.invoke(ta, "see", {readonly})) == 75);
        LO6RS_TEST_CHECK(std::get<CObjectToken>(s.invoke(tb, "self", {})) == tb);
        std::cout << "scripting: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
