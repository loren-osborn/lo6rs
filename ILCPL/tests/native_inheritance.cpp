#include <ilcpl/ilcpl.hpp>
#include <array>
#include <cstdio>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__)) {                                                                      \
            std::fprintf(stderr, "inheritance check failed at %d: %s\n", __LINE__, #__VA_ARGS__);  \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
using namespace ilcpl;
struct Prefix {
    int prefix = 3;
};
struct Base {
    int value = 7;
    int read() const {
        return value;
    }
    void write(int n) {
        value = n;
    }
    int access() {
        return 1;
    }
    int access() const {
        return 2;
    }
};
struct Derived : Prefix, Base {};
struct VirtualDerived : virtual Base {};
struct Further : Derived {};
struct Constructed {
    int value;
    explicit Constructed(const Base& b) : value(b.value) {}
};
struct PrivateDerived : private Base {};
struct Left : Base {};
struct Right : Base {};
struct Ambiguous : Left, Right {};
struct Consumer {
    int read(const Base& b) const {
        return b.read();
    }
    int ptr(const Base* b) const {
        return b ? b->read() : -1;
    }
    void change(Base& b) const {
        b.write(14);
    }
    int by_value(Base b) const {
        b.write(99);
        return b.read();
    }
    int choose(const Base&) const {
        return 1;
    }
    int choose(const Derived&) const {
        return 2;
    }
    int qualify(Base&) const {
        return 3;
    }
    int qualify(const Base&) const {
        return 4;
    }
};
template <class D, class B>
concept CanRegisterBase = requires(ObjectRegistry& r) { r.template register_base<D, B>(); };
static_assert(CanRegisterBase<Derived, Base>);
static_assert(!CanRegisterBase<PrivateDerived, Base>);
static_assert(!CanRegisterBase<Ambiguous, Base>);
static_assert(!CanRegisterBase<Base, Derived>);
static_assert(!CanRegisterBase<Base, Base>);
static_assert(!CanRegisterBase<Derived, int>);
static int result_int(const InvocationResult& result) {
    if (!result || !result.value)
        return -999;
    return static_cast<int>(std::get<std::int64_t>(std::get<Number>(*result.value).storage));
}
int main() {
    ObjectRegistry objects;
    CTypeCatalog types;
    auto derived = objects.make<Derived>();
    auto consumer = objects.make<Consumer>();
    CHECK(!derived.get<Base>() && !derived.get_compatible<Base>());
    const auto getter = CMethod::bind<&Base::read>(types);
    const auto setter = CMethod::bind<&Base::write>(types);
    CHECK(getter.invoke(objects, derived, {}).error == InvocationError::invalid_receiver);
    objects.register_base<Derived, Base>();
    objects.register_base<Derived, Base>();
    CHECK(!derived.get<Base>() &&
          derived.get_compatible<Base>() == static_cast<Base*>(derived.get<Derived>()));
    CHECK(derived.as_const().get_compatible<const Base>() ==
          static_cast<const Base*>(derived.get<Derived>()));
    CHECK(!derived.as_const().get_compatible<Base>());
    CHECK(result_int(getter.invoke(objects, derived, {})) == 7);
    const std::array<BoundaryValue, 1> arg{Number{std::int64_t{9}, {}}};
    CHECK(setter.invoke(objects, derived, arg));
    CHECK(derived.get<Derived>()->value == 9 && derived.get<Derived>()->prefix == 3);
    CHECK(setter.invoke(objects, derived.as_const(), arg).error ==
          InvocationError::invalid_receiver);
    const auto read = CMethod::bind<&Consumer::read>(types);
    const auto ptr = CMethod::bind<&Consumer::ptr>(types);
    const auto change = CMethod::bind<&Consumer::change>(types);
    const auto by_value = CMethod::bind<&Consumer::by_value>(types);
    const std::array<BoundaryValue, 1> object_arg{derived};
    CHECK(result_int(read.invoke(objects, consumer, object_arg)) == 9);
    CHECK(result_int(ptr.invoke(objects, consumer, object_arg)) == 9);
    CHECK(result_int(ptr.invoke(objects, consumer, std::array<BoundaryValue, 1>{Null{}})) == -1);
    CHECK(change.invoke(objects, consumer, object_arg));
    CHECK(derived.get<Derived>()->value == 14);
    CHECK(!change.invoke(objects, consumer, std::array<BoundaryValue, 1>{derived.as_const()}));
    CHECK(result_int(by_value.invoke(objects, consumer, object_arg)) == 99);
    CHECK(derived.get<Derived>()->value == 14);
    const std::array<MethodCandidate, 2> overloads{
        {{CMethod::bind<static_cast<int (Consumer::*)(const Base&) const>(&Consumer::choose)>(
             types)},
         {CMethod::bind<static_cast<int (Consumer::*)(const Derived&) const>(&Consumer::choose)>(
             types)}}};
    CHECK(result_int(invoke_method(objects, consumer, overloads, object_arg).invocation) == 2);
    const std::array<MethodCandidate, 2> qualification{
        {{CMethod::bind<static_cast<int (Consumer::*)(Base&) const>(&Consumer::qualify)>(types)},
         {CMethod::bind<static_cast<int (Consumer::*)(const Base&) const>(&Consumer::qualify)>(
             types)}}};
    CHECK(result_int(invoke_method(objects, consumer, qualification, object_arg).invocation) == 3);
    CHECK(result_int(invoke_method(objects, consumer, qualification,
                                   std::array<BoundaryValue, 1>{derived.as_const()})
                         .invocation) == 4);
    const std::array<MethodCandidate, 2> receivers{
        {{CMethod::bind<static_cast<int (Base::*)()>(&Base::access)>(types)},
         {CMethod::bind<static_cast<int (Base::*)() const>(&Base::access)>(types)}}};
    CHECK(result_int(invoke_method(objects, derived, receivers, {}).invocation) == 1);
    CHECK(result_int(invoke_method(objects, derived.as_const(), receivers, {}).invocation) == 2);
    const auto constructed =
        CConstructor::bind<Constructed, const Base&>(types).invoke(objects, object_arg);
    CHECK(constructed &&
          std::get<ObjectHandle>(*constructed.value).get<Constructed>()->value == 14);
    auto base = objects.make<Base>();
    CHECK(!base.get_compatible<Derived>());
    CHECK(result_int(invoke_method(objects, consumer, overloads, std::array<BoundaryValue, 1>{base})
                         .invocation) == 1);
    const std::array<NamedProperty, 1> properties{{{"value", getter, setter}}};
    const std::array<MethodCandidate, 1> methods{{{getter}}};
    const std::array<NamedMethod, 1> groups{{{"read", methods}}};
    CHECK(!CClass::bind<Derived>(types, "Derived", groups, properties));
    const auto descriptor = CClass::bind<Derived, Base>(types, "Derived", groups, properties);
    CHECK(descriptor && result_int(descriptor->read(objects, derived, "value")) == 14);
    CHECK(descriptor->write(objects, derived, "value", arg[0]));
    CHECK(result_int(descriptor->invoke(objects, derived, "read", {})) == 9);
    auto virt = objects.make<VirtualDerived>();
    objects.register_base<VirtualDerived, Base>();
    CHECK(virt.get_compatible<Base>() == static_cast<Base*>(virt.get<VirtualDerived>()));
    CHECK(result_int(getter.invoke(objects, virt, {})) == 7);
    auto further = objects.make<Further>();
    objects.register_base<Further, Derived>();
    CHECK(further.get_compatible<Derived>() && !further.get_compatible<Base>());
    objects.register_base<Further, Base>();
    CHECK(further.get_compatible<Base>() == static_cast<Base*>(further.get<Further>()));
    ObjectRegistry separate;
    auto foreign = separate.make<Derived>();
    CHECK(!foreign.get_compatible<Base>());
    Derived external;
    auto borrowed = objects.borrow(external);
    CHECK(borrowed.get_compatible<Base>() == static_cast<Base*>(&external));
    CHECK(objects.invalidate(borrowed) && !borrowed.get_compatible<Base>());
    ObjectHandle retained;
    {
        ObjectRegistry short_lived;
        short_lived.register_base<Derived, Base>();
        retained = short_lived.make<Derived>();
    }
    CHECK(retained.get_compatible<Base>()->value == 7);
    return 0;
}
