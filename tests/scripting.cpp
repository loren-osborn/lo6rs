#include <lo6rs/scripting.hpp>
#include <lo6rs/serialization.hpp>
#include <ilcpl/native_objects.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::scripting;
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
LO6RS_METHOD_NAMED("target_actor", "Target Actor", &CActor::targetActor, void_type(),
                   object_pointer_type<CActor>());
LO6RS_METHOD_NAMED("get_target", "Get Target", &CActor::getTarget, object_pointer_type<CActor>());
LO6RS_METHOD_NAMED("const_target", "Const Target", &CActor::constTarget,
                   object_pointer_type<const CActor>());
LO6RS_METHOD(see, "See", integer_type<int>(), object_type<CActor>());
LO6RS_METHOD(self, "Self", object_type<CActor>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CHero, "Hero", "Hero")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(COther, "Other", "Other")
LO6RS_END_CLASS()

// A separate fixture keeps the established Actor script surface unchanged.
struct COverloadProbe : CObject {
    int m_calls = 0;
    int pick(int) const {
        return 1;
    }
    int pick(double) const {
        return 2;
    }
    int choose(int) {
        return ++m_calls;
    }
    int choose(int) const {
        return 42;
    }
    int pair(int, double) {
        return ++m_calls;
    }
    int pair(double, int) {
        return ++m_calls;
    }
    int text(const std::string&) const {
        return 3;
    }
    int withDefault(int n, int extra) const {
        return n + extra;
    }
    int withDefault(const std::string&) const {
        return 4;
    }
    int constrained(int n) {
        ++m_calls;
        return n;
    }
    int constrained(double n) {
        ++m_calls;
        return static_cast<int>(n);
    }
    LO6RS_DECLARE_CLASS(COverloadProbe, CObject);
};
struct COverloadChild : COverloadProbe {
    int pick(bool) const {
        return 7;
    }
    LO6RS_DECLARE_CLASS(COverloadChild, COverloadProbe);
};
LO6RS_BEGIN_CLASS_NAMED(COverloadProbe, "OverloadProbe", "Overload Probe")
LO6RS_METHOD_NAMED("pick", "Pick",
                   static_cast<int (COverloadProbe::*)(int) const>(&COverloadProbe::pick),
                   integer_type<int>(), integer_type<int>());
LO6RS_METHOD_NAMED("pick", "Pick",
                   static_cast<int (COverloadProbe::*)(double) const>(&COverloadProbe::pick),
                   integer_type<int>(), float_type<double>());
LO6RS_METHOD_NAMED("choose", "Choose",
                   static_cast<int (COverloadProbe::*)(int)>(&COverloadProbe::choose),
                   integer_type<int>(), integer_type<int>());
LO6RS_METHOD_NAMED("choose", "Choose",
                   static_cast<int (COverloadProbe::*)(int) const>(&COverloadProbe::choose),
                   integer_type<int>(), integer_type<int>());
LO6RS_METHOD_NAMED("pair", "Pair",
                   static_cast<int (COverloadProbe::*)(int, double)>(&COverloadProbe::pair),
                   integer_type<int>(), integer_type<int>(), float_type<double>());
LO6RS_METHOD_NAMED("pair", "Pair",
                   static_cast<int (COverloadProbe::*)(double, int)>(&COverloadProbe::pair),
                   integer_type<int>(), float_type<double>(), integer_type<int>());
LO6RS_METHOD_NAMED("text", "Text", &COverloadProbe::text, integer_type<int>(), string_type());
LO6RS_METHOD_NAMED("text", "Text",
                   static_cast<int (COverloadProbe::*)(int) const>(&COverloadProbe::pick),
                   integer_type<int>(), integer_type<int>());
LO6RS_METHOD_NAMED(
    "default", "Default",
    static_cast<int (COverloadProbe::*)(int, int) const>(&COverloadProbe::withDefault),
    integer_type<int>(), parameter("n", integer_type<int>()),
    parameter("extra", integer_type<int>(), 5));
LO6RS_METHOD_NAMED(
    "default", "Default",
    static_cast<int (COverloadProbe::*)(const std::string&) const>(&COverloadProbe::withDefault),
    integer_type<int>(), string_type());
LO6RS_METHOD_NAMED("constrained", "Constrained",
                   static_cast<int (COverloadProbe::*)(int)>(&COverloadProbe::constrained),
                   integer_type<int>(), integer_type<int>(0, 9));
LO6RS_METHOD_NAMED("constrained", "Constrained",
                   static_cast<int (COverloadProbe::*)(double)>(&COverloadProbe::constrained),
                   integer_type<int>(), float_type<double>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(COverloadChild, "OverloadChild", "Overload Child")
LO6RS_METHOD(pick, "Pick", integer_type<int>(), boolean_type());
LO6RS_END_CLASS()

static void check_overloads() {
    CSession session;
    COverloadProbe probe;
    auto token = session.bind(probe);
    auto readonly = session.bind(std::as_const(probe));
    const auto& cls = probe.GetClassInfo();
    LO6RS_TEST_CHECK(cls.methodOverloads("pick").size() == 2);
    CClassInfo builder(CName{"OverloadBuilder", "Overload Builder"},
                       &CObject::GetStaticClassInfo());
    builder.addNativeMethod(CName{"pick", "Pick"},
                            static_cast<int (COverloadProbe::*)(int) const>(&COverloadProbe::pick));
    LO6RS_TEST_THROWS(builder.addNativeMethod(
        CName{"pick", "Pick"},
        static_cast<int (COverloadProbe::*)(int) const>(&COverloadProbe::pick)));
    LO6RS_TEST_THROWS(builder.addNativeMethod(
        CName{"pick", "Another"},
        static_cast<int (COverloadProbe::*)(double) const>(&COverloadProbe::pick)));
    builder.addNativeMethod(
        CName{"pick", "Pick"},
        static_cast<int (COverloadProbe::*)(double) const>(&COverloadProbe::pick));
    LO6RS_TEST_THROWS(builder.markRuntimeExtensible("pick", RuntimeOverride::REQUIRED));
    LO6RS_TEST_CHECK(builder.methodOverloads("pick").size() == 2);
    LO6RS_TEST_THROWS(cls.method("pick"));
    LO6RS_TEST_CHECK(session.describe(token).m_methods.size() == 6);
    LO6RS_TEST_CHECK(std::get<double>(session.invoke(token, "pick", {std::string("56.")})) == 1);
    LO6RS_TEST_CHECK(std::get<double>(session.invoke(token, "pick", {std::string("56.0")})) == 2);
    LO6RS_TEST_CHECK(std::get<double>(session.invoke(token, "pick", {56.25})) == 2);
    LO6RS_TEST_THROWS(session.invoke(token, "pick", {56.0}));
    LO6RS_TEST_THROWS(session.invoke(token, "pick", {true}));
    LO6RS_TEST_THROWS(session.invoke(token, "pick", {}));
    LO6RS_TEST_THROWS(session.invoke(token, "pair", {1.0, 2.0}));
    LO6RS_TEST_CHECK(probe.m_calls == 0);
    LO6RS_TEST_CHECK(std::get<double>(session.invoke(token, "choose", {1.0})) == 1);
    LO6RS_TEST_CHECK(std::get<double>(session.invoke(readonly, "choose", {1.0})) == 42);
    LO6RS_TEST_CHECK(std::get<double>(session.invoke(token, "text", {std::string("56")})) == 3);
    LO6RS_TEST_CHECK(std::get<double>(session.invoke(token, "default", {2.0})) == 7);
    LO6RS_TEST_CHECK(std::get<double>(session.invoke(token, "default", {2.0, 3.0})) == 5);
    LO6RS_TEST_CHECK(std::get<double>(session.invoke(token, "default", {std::string("2")})) == 4);
    // Semantic ranges validate the selected native overload, never cause a retry.
    LO6RS_TEST_THROWS(session.invoke(token, "constrained", {std::string("12")}));
    LO6RS_TEST_CHECK(probe.m_calls == 1);
    COverloadChild child;
    auto child_token = session.bind(child);
    LO6RS_TEST_CHECK(child.GetClassInfo().methodOverloads("pick").size() == 1);
    LO6RS_TEST_CHECK(std::get<double>(session.invoke(child_token, "pick", {true})) == 7);
    LO6RS_TEST_THROWS(session.invoke(child_token, "pick", {56.25}));
}

// No serialization codec or CType is needed to register this native payload.
struct CInvocationPayload {
    int m_value;
};
struct CNativeProbe : CObject {
    int m_counter = 9;
    int add(int n) const {
        return n + 2;
    }
    CInvocationPayload bump(CInvocationPayload value) const {
        return {value.m_value + 1};
    }
    CActor* target(CActor* target_ptr) const {
        return target_ptr;
    }
    const CActor& observe(const CActor& actor) const {
        return actor;
    }
    int& counter() {
        return m_counter;
    }
    std::string_view echo(std::string_view text) const {
        return text;
    }
    void setCounter(int n) {
        m_counter = n;
    }
    LO6RS_DECLARE_CLASS(CNativeProbe, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CNativeProbe, "NativeProbe", "Native Probe")
LO6RS_NATIVE_METHOD(add, "Add", native_parameter<int>("n", 3));
LO6RS_NATIVE_METHOD(bump, "Bump");
LO6RS_NATIVE_METHOD(target, "Target");
LO6RS_NATIVE_METHOD(observe, "Observe");
LO6RS_NATIVE_METHOD(counter, "Counter");
LO6RS_NATIVE_METHOD(echo, "Echo");
LO6RS_NATIVE_METHOD_NAMED("set_counter", "Set Counter", &CNativeProbe::setCounter);
LO6RS_END_CLASS()

static void check_native_only_methods() {
    CNativeProbe probe;
    const auto& method = probe.GetClassInfo().method("bump");
    LO6RS_TEST_CHECK(!method.semanticReturnType() && !method.parameters()[0].m_pType);
    LO6RS_TEST_CHECK(method.nativeSignature().m_pReturnType->id() ==
                     ilcpl::type_id<CInvocationPayload>());
    LO6RS_TEST_CHECK(
        memory::any_cast<CInvocationPayload>(method.invoke(probe, {CInvocationPayload{4}}))
            .m_value == 5);
    LO6RS_TEST_THROWS(method.invoke(probe, {4}));
    LO6RS_TEST_THROWS(method.returnType());
    LO6RS_TEST_THROWS(
        CMethod::createNative(CName{"bad", "Bad"}, &CNativeProbe::add,
                              CNativeNamedParameter<int>{"n", memory::any(std::string("bad"))}));
    LO6RS_TEST_THROWS(CMethod::createNative(
        CName{"bad", "Bad"}, static_cast<int (CNativeProbe::*)(int) const>(nullptr)));
    CSession session;
    auto token = session.bind(probe);
    CActor actor;
    auto target = session.bind(actor);
    auto readonly = session.bind(std::as_const(actor));
    LO6RS_TEST_CHECK(std::get<double>(session.invoke(token, "add", {})) == 5);
    LO6RS_TEST_CHECK(std::get<double>(session.invoke(token, "add", {std::string("4.")})) == 6);
    LO6RS_TEST_THROWS(session.invoke(token, "add", {std::string("4.0")}));
    LO6RS_TEST_CHECK(std::get<std::string>(session.invoke(token, "echo", {std::string("hello")})) ==
                     "hello");
    LO6RS_TEST_CHECK(std::get<CObjectToken>(session.invoke(token, "target", {target})) == target);
    LO6RS_TEST_CHECK(std::holds_alternative<std::monostate>(
        session.invoke(token, "target", {std::monostate{}})));
    LO6RS_TEST_THROWS(session.invoke(token, "target", {readonly}));
    LO6RS_TEST_CHECK(std::get<CObjectToken>(session.invoke(token, "observe", {target})) ==
                     readonly);
    LO6RS_TEST_CHECK(std::get<double>(session.invoke(token, "counter", {})) == 9);
    LO6RS_TEST_CHECK(
        std::holds_alternative<std::monostate>(session.invoke(token, "set_counter", {12.0})));
    LO6RS_TEST_CHECK(probe.m_counter == 12);
    LO6RS_TEST_THROWS(session.invoke(token, "bump", {4.0}));
    session.registerValueConversion<CInvocationPayload>(
        [](const CInvocationPayload& value) -> CValue {
            return static_cast<double>(value.m_value);
        },
        [](const CValue& value) {
            return CInvocationPayload{static_cast<int>(std::get<double>(value))};
        });
    LO6RS_TEST_CHECK(std::get<double>(session.invoke(token, "bump", {4.0})) == 5);
}

template <class T> void numeric_roundtrip(CSession& s, TypedType<T> descriptor, T native) {
    const std::vector<CParameter> parameters{{descriptor, Passing::VALUE, "number", {}}};
    auto echo = [](const Array& args) -> CValue { return args.at(0); };
    LO6RS_TEST_CHECK(
        memory::any_cast<T>(s.invokeCallable(echo, *descriptor, parameters, {native})) == native);
    LO6RS_TEST_CHECK(memory::any_cast<T>(s.decodeValue(*descriptor, static_cast<double>(native))) ==
                     native);
}

static void check_native_signatures() {
    const auto& cls = CActor::GetStaticClassInfo();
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
    LO6RS_TEST_CHECK(getter.nativeMemberPointerType().id() ==
                     ilcpl::type_id<decltype(&CActor::getTarget)>());
    LO6RS_TEST_CHECK(getter.nativeSignature().m_pReturnType->id() == ilcpl::type_id<CActor*>());
    LO6RS_TEST_CHECK(see.nativeSignature().m_parameters[0].m_pType->id() ==
                     ilcpl::type_id<const CActor&>());
    LO6RS_TEST_CHECK(!see.nativeSignature().m_bIsNoexcept);
    LO6RS_TEST_CHECK(self.nativeSignature().m_pReturnType->id() == ilcpl::type_id<CActor&>());
    LO6RS_TEST_CHECK(target.nativeSignature().m_pReturnType->id() == ilcpl::type_id<void>());
    LO6RS_TEST_CHECK(catalog.find(ilcpl::type_id<const CActor>()) &&
                     catalog.find(ilcpl::type_id<CActor>()));
    LO6RS_TEST_CHECK(catalog.find(ilcpl::type_id<CActor*>()) &&
                     catalog.find(ilcpl::type_id<CActor&>()));
    LO6RS_TEST_CHECK(&CHero::GetStaticClassInfo().method("see").nativeSignature() ==
                     &see.nativeSignature());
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
    LO6RS_TEST_CHECK(
        memory::any_cast<int>(s.invokeCallable(
            [](const Array&) -> CValue { return std::string("7."); }, *result_ptr, {}, {})) == 7);
    LO6RS_TEST_THROWS(s.invokeCallable([](const Array&) -> CValue { return std::string("7.0"); },
                                       *result_ptr, {}, {}));
    LO6RS_TEST_THROWS(s.invokeCallable([](const Array&) -> CValue { return std::string("11"); },
                                       *result_ptr, {}, {}));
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
    LO6RS_TEST_THROWS(
        s.decodeValue(*float_type<double>(), std::numeric_limits<double>::infinity()));
    LO6RS_TEST_THROWS(
        s.decodeValue(*float_type<double>(), std::numeric_limits<double>::quiet_NaN()));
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
        check_overloads();
        check_native_only_methods();
        check_numeric_contract(s);
        check_call_numeric_contract(s);
        CActor a;
        CHero b;
        COther o;
        auto ta = s.bind(a);
        auto tb = s.bind(b);
        auto to = s.bind(o);
        LO6RS_TEST_CHECK(s.bind(a) == ta);
        auto native_handle = s.nativeHandle(ta);
        LO6RS_TEST_CHECK(native_handle.get<CActor>() == &a);
        LO6RS_TEST_CHECK(native_handle.getCompatible<CObject>() == &a);
        auto hero_handle = s.nativeHandle(tb);
        LO6RS_TEST_CHECK(hero_handle.get<CHero>() == &b);
        LO6RS_TEST_CHECK(hero_handle.getCompatible<CActor>() == &b);
        ilcpl::CTypeCatalog native_types;
        const auto native_see = ilcpl::CMethod::bind<&CActor::see>(native_types);
        const std::array<ilcpl::BoundaryValue, 1> native_args{native_handle};
        const auto native_result =
            native_see.invoke(s.nativeObjectRegistry(), hero_handle, native_args);
        LO6RS_TEST_CHECK(native_result &&
                         ilcpl::convert<int>(*native_result.m_value).m_value == 75);
        const auto readonly_token = s.bind(std::as_const(a));
        auto constant_handle = s.nativeHandle(readonly_token);
        LO6RS_TEST_CHECK(constant_handle.id() == native_handle.id());
        LO6RS_TEST_CHECK(!constant_handle.get<CActor>() &&
                         constant_handle.getCompatible<const CObject>() == &a);
        // Copying a session copies its token table, retaining the underlying handles.
        CSession copied = s;
        CActor extra;
        const auto new_token = copied.bind(extra);
        LO6RS_TEST_CHECK(std::get<double>(copied.get(new_token, "health")) == 75);
        LO6RS_TEST_THROWS(s.get(new_token, "health"));
        LO6RS_TEST_CHECK(copied.bind(a) == ta);
        LO6RS_TEST_CHECK(copied.nativeHandle(ta).id() == native_handle.id());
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
        auto expired_handle = s.nativeHandle(td);
        dying_ptr.reset();
        LO6RS_TEST_CHECK(!expired_handle);
        LO6RS_TEST_THROWS(s.nativeHandle(td));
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
