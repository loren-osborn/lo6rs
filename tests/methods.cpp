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
        bool caught_bool = false;                                                                       \
        try {                                                                                      \
            (void)(x);                                                                             \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                         \
        }                                                                                          \
        CHECK(caught_bool);                                                                             \
    } while (false)
struct CActor : CObject {
    int m_health = 75;
    CActor* m_pTarget = nullptr;
    int scale(int x) {
        return x * 2;
    }
    double scale(double x) const {
        return x * 0.5;
    }
    int damage(int amount) {
        m_health -= amount;
        return m_health;
    }
    int getHealth() const {
        return m_health;
    }
    void setTarget(CActor* a_ptr) {
        m_pTarget = a_ptr;
    }
    CActor* getTarget() const {
        return m_pTarget;
    }
    void increase(int& amount) {
        ++amount;
    }
    const int& healthRef() const {
        return m_health;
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
    const CObject& rootRef() const {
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
LO6RS_BEGIN_CLASS_NAMED(CActor, "Actor", "Actor")
LO6RS_PROPERTY_NAMED(m_health, "health", "Health", integer_type<int>(0, 100));
LO6RS_METHOD_NAMED("scale_int", "Scale Integer", static_cast<int (CActor::*)(int)>(&CActor::scale),
                   integer_type<int>(), integer_type<int>());
LO6RS_METHOD_NAMED("scale_float", "Scale Float",
                   static_cast<double (CActor::*)(double) const>(&CActor::scale),
                   float_type<double>(), float_type<double>());
LO6RS_METHOD(damage, "Damage", integer_type<int>(), integer_type<int>(0, 100));
LO6RS_METHOD_NAMED("get_health", "Get Health", &CActor::getHealth, integer_type<int>());
LO6RS_METHOD_NAMED("set_target", "Set Target", &CActor::setTarget, void_type(), object_pointer_type<CActor>());
LO6RS_METHOD_NAMED("get_target", "Get Target", &CActor::getTarget, object_pointer_type<CActor>());
LO6RS_METHOD(increase, "Increase", void_type(), integer_type<int>());
LO6RS_METHOD_NAMED("health_ref", "Health Ref", &CActor::healthRef, integer_type<int>());
LO6RS_METHOD_NAMED("const_target", "Const Target", &CActor::constTarget, object_pointer_type<const CActor>());
LO6RS_METHOD(see, "See", integer_type<int>(), object_type<CActor>());
LO6RS_METHOD(self, "Self", object_type<CActor>());
LO6RS_METHOD_NAMED("root_ref", "Root Ref", &CActor::rootRef, object_type<CObject>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CHero, "Hero", "Hero")
LO6RS_END_CLASS() LO6RS_BEGIN_CLASS_NAMED(COther, "Other", "Other") LO6RS_END_CLASS() int main() {
    try {
        CHero h;
        CActor a;
        COther other;
        CHECK(memory::any_cast<int>(h.classInfo().method("scale_int").invoke(h, {5})) == 10);
        CHECK(memory::any_cast<double>(
                  h.classInfo().method("scale_float").invoke(std::as_const(h), {4.0})) == 2.0);
        THROWS(h.classInfo().method("scale_int").invoke(h, {5.0}));
        auto& dmg = h.classInfo().method("damage");
        CHECK(dmg.name().m_human == "Damage");
        CHECK(dmg.parameters().size() == 1);
        CHECK(memory::any_cast<int>(dmg.invoke(h, {memory::any(5)})) == 70);
        CHECK(h.m_health == 70);
        THROWS(dmg.invoke(h, {memory::any(-1)}));
        THROWS(dmg.invoke(h, {memory::any(1.0)}));
        THROWS(dmg.invoke(h, {}));
        THROWS(dmg.invoke(other, {memory::any(1)}));
        CHECK(h.m_health == 70);
        const CHero& ch = h;
        THROWS(dmg.invoke(ch, {memory::any(1)}));
        CHECK(memory::any_cast<int>(h.classInfo().method("get_health").invoke(ch, {})) == 70);
        auto& set = h.classInfo().method("set_target");
        set.invoke(a, {CObjectRef{&h, false}});
        CHECK(a.m_pTarget == &h);
        THROWS(set.invoke(a, {CObjectRef{&other, false}}));
        THROWS(set.invoke(a, {CObjectRef{&h, true}}));
        auto& get = h.classInfo().method("get_target");
        CHECK(memory::any_cast<CActor*>(get.invoke(a, {})) == &h);
        auto& inc = h.classInfo().method("increase");
        int n = 3;
        inc.invoke(h, {std::ref(n)});
        CHECK(n == 4);
        THROWS(inc.invoke(h, {memory::any(4)}));
        auto& ref = h.classInfo().method("health_ref");
        CHECK(ref.returnPassing() == Passing::CONST_REFERENCE);
        CHECK(&memory::any_cast<std::reference_wrapper<const int>>(ref.invoke(ch, {})).get() ==
              &h.m_health);
        CHECK(h.classInfo().method("const_target").returnType().pointeeConst());
        CHECK(memory::any_cast<const CActor*>(h.classInfo().method("const_target").invoke(a, {})) ==
              &h);
        CHECK(memory::any_cast<int>(
                  h.classInfo().method("see").invoke(ch, {CObjectRef{&h, true}})) == 70);
        CHECK(&memory::any_cast<std::reference_wrapper<CActor>>(
                   h.classInfo().method("self").invoke(h, {}))
                   .get() == &h);
        CHECK(&memory::any_cast<std::reference_wrapper<const CObject>>(
                   h.classInfo().method("root_ref").invoke(h, {}))
                   .get() == &h);
        auto exact_ptr = object_type<CActor>();
        THROWS(exact_ptr->validate(static_cast<CActor*>(&h)));
        std::cout << "methods: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
