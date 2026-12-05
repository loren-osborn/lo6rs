#include <lo6rs/serialization.hpp>
#include <iostream>
using namespace lo6rs;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            throw std::runtime_error(#x);                                                          \
    } while (false)
#define THROWS(x)                                                                                  \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(x);                                                                             \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct Actor : CObject {
    int health = 75;
    Actor* target = nullptr;
    int scale(int x) {
        return x * 2;
    }
    double scale(double x) const {
        return x * 0.5;
    }
    int damage(int amount) {
        health -= amount;
        return health;
    }
    int get_health() const {
        return health;
    }
    void set_target(Actor* a) {
        target = a;
    }
    Actor* get_target() const {
        return target;
    }
    void increase(int& amount) {
        ++amount;
    }
    const int& health_ref() const {
        return health;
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
    const CObject& root_ref() const {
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
LO6RS_BEGIN_CLASS(Actor, "Actor")
LO6RS_PROPERTY(health, "Health", integer_type<int>(0, 100));
LO6RS_METHOD_NAMED("scale_int", "Scale Integer", static_cast<int (Actor::*)(int)>(&Actor::scale),
                   integer_type<int>(), integer_type<int>());
LO6RS_METHOD_NAMED("scale_float", "Scale Float",
                   static_cast<double (Actor::*)(double) const>(&Actor::scale),
                   float_type<double>(), float_type<double>());
LO6RS_METHOD(damage, "Damage", integer_type<int>(), integer_type<int>(0, 100));
LO6RS_METHOD(get_health, "Get Health", integer_type<int>());
LO6RS_METHOD(set_target, "Set Target", void_type(), object_pointer_type<Actor>());
LO6RS_METHOD(get_target, "Get Target", object_pointer_type<Actor>());
LO6RS_METHOD(increase, "Increase", void_type(), integer_type<int>());
LO6RS_METHOD(health_ref, "Health Ref", integer_type<int>());
LO6RS_METHOD(const_target, "Const Target", object_pointer_type<const Actor>());
LO6RS_METHOD(see, "See", integer_type<int>(), object_type<Actor>());
LO6RS_METHOD(self, "Self", object_type<Actor>());
LO6RS_METHOD(root_ref, "Root Ref", object_type<CObject>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Hero, "Hero")
LO6RS_END_CLASS() LO6RS_BEGIN_CLASS(Other, "Other") LO6RS_END_CLASS() int main() {
    try {
        Hero h;
        Actor a;
        Other other;
        CHECK(memory::any_cast<int>(h.class_info().method("scale_int").invoke(h, {5})) == 10);
        CHECK(memory::any_cast<double>(
                  h.class_info().method("scale_float").invoke(std::as_const(h), {4.0})) == 2.0);
        THROWS(h.class_info().method("scale_int").invoke(h, {5.0}));
        auto& dmg = h.class_info().method("damage");
        CHECK(dmg.name().human == "Damage");
        CHECK(dmg.parameters().size() == 1);
        CHECK(memory::any_cast<int>(dmg.invoke(h, {memory::any(5)})) == 70);
        CHECK(h.health == 70);
        THROWS(dmg.invoke(h, {memory::any(-1)}));
        THROWS(dmg.invoke(h, {memory::any(1.0)}));
        THROWS(dmg.invoke(h, {}));
        THROWS(dmg.invoke(other, {memory::any(1)}));
        CHECK(h.health == 70);
        const Hero& ch = h;
        THROWS(dmg.invoke(ch, {memory::any(1)}));
        CHECK(memory::any_cast<int>(h.class_info().method("get_health").invoke(ch, {})) == 70);
        auto& set = h.class_info().method("set_target");
        set.invoke(a, {CObjectRef{&h, false}});
        CHECK(a.target == &h);
        THROWS(set.invoke(a, {CObjectRef{&other, false}}));
        THROWS(set.invoke(a, {CObjectRef{&h, true}}));
        auto& get = h.class_info().method("get_target");
        CHECK(memory::any_cast<Actor*>(get.invoke(a, {})) == &h);
        auto& inc = h.class_info().method("increase");
        int n = 3;
        inc.invoke(h, {std::ref(n)});
        CHECK(n == 4);
        THROWS(inc.invoke(h, {memory::any(4)}));
        auto& ref = h.class_info().method("health_ref");
        CHECK(ref.return_passing() == Passing::const_reference);
        CHECK(&memory::any_cast<std::reference_wrapper<const int>>(ref.invoke(ch, {})).get() ==
              &h.health);
        CHECK(h.class_info().method("const_target").return_type().pointee_const());
        CHECK(memory::any_cast<const Actor*>(h.class_info().method("const_target").invoke(a, {})) ==
              &h);
        CHECK(memory::any_cast<int>(
                  h.class_info().method("see").invoke(ch, {CObjectRef{&h, true}})) == 70);
        CHECK(&memory::any_cast<std::reference_wrapper<Actor>>(
                   h.class_info().method("self").invoke(h, {}))
                   .get() == &h);
        CHECK(&memory::any_cast<std::reference_wrapper<const CObject>>(
                   h.class_info().method("root_ref").invoke(h, {}))
                   .get() == &h);
        auto exact = object_type<Actor>();
        THROWS(exact->validate(static_cast<Actor*>(&h)));
        std::cout << "methods: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
