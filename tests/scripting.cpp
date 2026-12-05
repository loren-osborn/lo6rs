#include <lo6rs/scripting.hpp>
#include <lo6rs/serialization.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::scripting;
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
struct Actor : CObject {
    int health = 75;
    Actor* target = nullptr;
    std::string name = "Guard";
    int damage(int n) {
        return health -= n;
    }
    void target_actor(Actor* pA) {
        target = pA;
    }
    Actor* get_target() const {
        return target;
    }
    const Actor* const_target() const {
        return target;
    }
    int see(const Actor& a) const {
        return a.health;
    }
    Actor& self() {
        return *this;
    }
    LO6RS_DECLARE_CLASS(Actor, CObject);
};
struct Hero : Actor {
    LO6RS_DECLARE_CLASS(Hero, Actor);
};
struct Other : CObject {
    LO6RS_DECLARE_CLASS(Other, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT(Actor, UnknownActor, "Unknown Actor")
LO6RS_BEGIN_CLASS(Actor, "Actor")
LO6RS_PROPERTY(health, "Health", integer_type<int>(0, 100));
LO6RS_PROPERTY(name, "Name", string_type());
LO6RS_PROPERTY(target, "Target", object_pointer_type<Actor>());
LO6RS_METHOD(damage, "Damage", integer_type<int>(), integer_type<int>(0, 100));
LO6RS_METHOD(target_actor, "Target Actor", void_type(), object_pointer_type<Actor>());
LO6RS_METHOD(get_target, "Get Target", object_pointer_type<Actor>());
LO6RS_METHOD(const_target, "Const Target", object_pointer_type<const Actor>());
LO6RS_METHOD(see, "See", integer_type<int>(), object_type<Actor>());
LO6RS_METHOD(self, "Self", object_type<Actor>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Hero, "Hero")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Other, "Other")
LO6RS_END_CLASS()

template <class T> void numeric_roundtrip(CSession& s, TypedType<T> descriptor, T native) {
    const std::vector<CParameter> parameters{{descriptor, Passing::VALUE, "number", {}}};
    auto echo = [](const Array& args) -> CValue { return args.at(0); };
    CHECK(memory::any_cast<T>(s.invoke_callable(echo, *descriptor, parameters, {native})) ==
          native);
    CHECK(memory::any_cast<T>(s.decode_value(*descriptor, static_cast<double>(native))) == native);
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
    THROWS(s.decode_value(*integer_type<int>(), 1.5));
    THROWS(s.decode_value(*integer_type<unsigned int>(), -1.0));
    THROWS(s.decode_value(*integer_type<unsigned long long>(), 9007199254740992.0));
    THROWS(s.decode_value(*integer_type<int>(0, 9), 10.0));
    THROWS(s.decode_value(*float_type<double>(), std::numeric_limits<double>::infinity()));
    THROWS(s.decode_value(*float_type<double>(), std::numeric_limits<double>::quiet_NaN()));
    THROWS(s.decode_value(*float_type<float>(), std::numeric_limits<double>::max()));
    auto pWide = integer_type<unsigned long long>();
    const std::vector<CParameter> signature{{pWide, Passing::VALUE, "number", {}}};
    THROWS(s.invoke_callable([](const Array& a) { return a.at(0); }, *pWide, signature,
                             {9007199254740992ULL}));
}

int main() {
    try {
        CSession s;
        check_numeric_contract(s);
        Actor a;
        Hero b;
        Other o;
        auto ta = s.bind(a);
        auto tb = s.bind(b);
        auto to = s.bind(o);
        CHECK(s.bind(a) == ta);
        // Copying a session copies its registry, not a reference to the original.
        CSession copied = s;
        Actor extra;
        const auto new_token = copied.bind(extra);
        CHECK(std::get<double>(copied.get(new_token, "health")) == 75);
        THROWS(s.get(new_token, "health"));
        CHECK(copied.bind(a) == ta);
        CHECK(std::get<double>(s.get(ta, "health")) == 75);
        s.set(ta, "health", 80.0);
        CHECK(a.health == 80);
        THROWS(s.set(ta, "health", 80.2));
        THROWS(s.set(ta, "health", 101.0));
        THROWS(s.set(ta, "health", std::string("80")));
        CHECK(a.health == 80);
        CHECK(std::get<double>(s.invoke(ta, "damage", {5.0})) == 75);
        s.invoke(ta, "target_actor", {tb});
        CHECK(a.target == &b);
        CHECK(std::get<CObjectToken>(s.invoke(ta, "get_target", {})) == tb);
        THROWS(s.invoke(ta, "target_actor", {to}));
        s.set(ta, "target", tb);
        CHECK(std::get<CObjectToken>(s.get(ta, "target")) == tb);
        s.set(ta, "target", std::monostate{});
        CHECK(a.target == nullptr);
        auto pDying = std::make_unique<Actor>();
        auto td = s.bind(*pDying);
        pDying.reset();
        THROWS(s.get(td, "health"));
        THROWS(s.invoke(td, "damage", {1.0}));
        CHECK(s.describe(ta).properties.size() == 3);
        CHECK(s.describe(ta).methods.size() == 6);
        s.set(ta, "target", tb);
        auto readonly = std::get<CObjectToken>(s.invoke(ta, "const_target", {}));
        CHECK(readonly != tb);
        CHECK(std::get<double>(s.get(readonly, "health")) == 75);
        THROWS(s.set(readonly, "health", 10.0));
        THROWS(s.invoke(readonly, "damage", {5.0}));
        THROWS(s.set(ta, "target", readonly));
        CHECK(std::get<double>(s.invoke(ta, "see", {readonly})) == 75);
        CHECK(std::get<CObjectToken>(s.invoke(tb, "self", {})) == tb);
        std::cout << "scripting: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
