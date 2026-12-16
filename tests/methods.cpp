#include <lo6rs/serialization.hpp>
#include <iostream>
using namespace lo6rs;
#define LO6RS_TEST_CHECK(x)                                                                        \
    do {                                                                                           \
        if (!(x))                                                                                  \
            throw std::runtime_error(#x);                                                          \
    } while (false)
#define LO6RS_TEST_THROWS(x)                                                                       \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(x);                                                                             \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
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
LO6RS_METHOD_NAMED("set_target", "Set Target", &CActor::setTarget, void_type(),
                   object_pointer_type<CActor>());
LO6RS_METHOD_NAMED("get_target", "Get Target", &CActor::getTarget, object_pointer_type<CActor>());
LO6RS_METHOD(increase, "Increase", void_type(), integer_type<int>());
LO6RS_METHOD_NAMED("health_ref", "Health Ref", &CActor::healthRef, integer_type<int>());
LO6RS_METHOD_NAMED("const_target", "Const Target", &CActor::constTarget,
                   object_pointer_type<const CActor>());
LO6RS_METHOD(see, "See", integer_type<int>(), object_type<CActor>());
LO6RS_METHOD(self, "Self", object_type<CActor>());
LO6RS_METHOD_NAMED("root_ref", "Root Ref", &CActor::rootRef, object_type<CObject>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CHero, "Hero", "Hero")
LO6RS_END_CLASS() LO6RS_BEGIN_CLASS_NAMED(COther, "Other", "Other") LO6RS_END_CLASS() int main() {
    try {
        CClassInfo registration({"MethodRegistration", "Method Registration"}, nullptr);
        auto prepared = [] {
            return CMethod::createNative(CName{"health", "Health"}, &CActor::getHealth);
        };
        LO6RS_TEST_CHECK(registration.tryAddMethodDescriptor(prepared()).hasValue());
        LO6RS_TEST_CHECK(registration.tryAddMethodDescriptor(prepared()).encounteredError());
        LO6RS_TEST_CHECK(registration.ownMethods().size() == 1);
        CClassInfo inspection({"MethodInspection", "Method Inspection"}, nullptr);
        LO6RS_TEST_CHECK(inspection.tryMarkInspectionOnly().hasValue());
        LO6RS_TEST_CHECK(inspection
                             .tryAddMethodDescriptor(
                                 CMethod::createNative(CName{"damage", "Damage"}, &CActor::damage))
                             .encounteredError());
        LO6RS_TEST_CHECK(inspection.ownMethods().empty());
        LO6RS_TEST_CHECK(inspection.tryAddMethodDescriptor(prepared()).hasValue());
        CHero h;
        CActor a;
        COther other;
        LO6RS_TEST_CHECK(
            memory::any_cast<int>(h.GetClassInfo().method("scale_int").invoke(h, {5})) == 10);
        LO6RS_TEST_CHECK(
            memory::any_cast<double>(
                h.GetClassInfo().method("scale_float").invoke(std::as_const(h), {4.0})) == 2.0);
        LO6RS_TEST_THROWS(h.GetClassInfo().method("scale_int").invoke(h, {5.0}));
        auto& dmg = h.GetClassInfo().method("damage");
        LO6RS_TEST_CHECK(dmg.name().m_human == "Damage");
        LO6RS_TEST_CHECK(dmg.parameters().size() == 1);
        LO6RS_TEST_CHECK(memory::any_cast<int>(dmg.invoke(h, {memory::any(5)})) == 70);
        LO6RS_TEST_CHECK(h.m_health == 70);
        LO6RS_TEST_THROWS(dmg.invoke(h, {memory::any(-1)}));
        LO6RS_TEST_THROWS(dmg.invoke(h, {memory::any(1.0)}));
        LO6RS_TEST_THROWS(dmg.invoke(h, {}));
        LO6RS_TEST_THROWS(dmg.invoke(other, {memory::any(1)}));
        LO6RS_TEST_CHECK(h.m_health == 70);
        const CHero& ch = h;
        LO6RS_TEST_THROWS(dmg.invoke(ch, {memory::any(1)}));
        LO6RS_TEST_CHECK(
            memory::any_cast<int>(h.GetClassInfo().method("get_health").invoke(ch, {})) == 70);
        auto& set = h.GetClassInfo().method("set_target");
        set.invoke(a, {CObjectRef{&h, false}});
        LO6RS_TEST_CHECK(a.m_pTarget == &h);
        LO6RS_TEST_THROWS(set.invoke(a, {CObjectRef{&other, false}}));
        LO6RS_TEST_THROWS(set.invoke(a, {CObjectRef{&h, true}}));
        auto& get = h.GetClassInfo().method("get_target");
        LO6RS_TEST_CHECK(memory::any_cast<CActor*>(get.invoke(a, {})) == &h);
        auto& inc = h.GetClassInfo().method("increase");
        int n = 3;
        inc.invoke(h, {std::ref(n)});
        LO6RS_TEST_CHECK(n == 4);
        LO6RS_TEST_THROWS(inc.invoke(h, {memory::any(4)}));
        auto& ref = h.GetClassInfo().method("health_ref");
        LO6RS_TEST_CHECK(ref.returnPassing() == Passing::CONST_REFERENCE);
        LO6RS_TEST_CHECK(
            &memory::any_cast<std::reference_wrapper<const int>>(ref.invoke(ch, {})).get() ==
            &h.m_health);
        auto snapshot = ref.copyReturnReference(ref.invoke(ch, {}));
        LO6RS_TEST_CHECK(memory::any_cast<int>(snapshot) == 70);
        LO6RS_TEST_THROWS(ref.copyReturnReference(std::ref(h.m_health)));
        LO6RS_TEST_THROWS(ref.copyReturnReference(70));
        LO6RS_TEST_THROWS(dmg.copyReturnReference(memory::any(70)));
        LO6RS_TEST_CHECK(h.GetClassInfo().method("const_target").returnType().pointeeConst());
        LO6RS_TEST_CHECK(memory::any_cast<const CActor*>(
                             h.GetClassInfo().method("const_target").invoke(a, {})) == &h);
        LO6RS_TEST_CHECK(memory::any_cast<int>(h.GetClassInfo().method("see").invoke(
                             ch, {CObjectRef{&h, true}})) == 70);
        LO6RS_TEST_CHECK(&memory::any_cast<std::reference_wrapper<CActor>>(
                              h.GetClassInfo().method("self").invoke(h, {}))
                              .get() == &h);
        LO6RS_TEST_CHECK(&memory::any_cast<std::reference_wrapper<const CObject>>(
                              h.GetClassInfo().method("root_ref").invoke(h, {}))
                              .get() == &h);
        const auto& self = h.GetClassInfo().method("self");
        const auto& root = h.GetClassInfo().method("root_ref");
        LO6RS_TEST_CHECK(self.returnReferenceObject(self.invoke(h, {})) == &h);
        LO6RS_TEST_CHECK(root.returnReferenceObject(root.invoke(ch, {})) == &h);
        LO6RS_TEST_THROWS(root.returnReferenceObject(std::ref(static_cast<CObject&>(h))));
        LO6RS_TEST_THROWS(ref.returnReferenceObject(ref.invoke(ch, {})));
        auto exact_ptr = object_type<CActor>();
        LO6RS_TEST_THROWS(exact_ptr->validate(static_cast<CActor*>(&h)));
        std::cout << "methods: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
