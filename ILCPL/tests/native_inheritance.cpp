#include <ilcpl/ilcpl.hpp>
#include <array>
#include <cstdio>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif
#define ILCPL_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__)) {                                                                      \
            std::fprintf(stderr, "inheritance check failed at %d: %s\n", __LINE__, #__VA_ARGS__);  \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
using namespace ilcpl;
struct CPrefix {
    int m_prefix = 3;
};
struct CBase {
    int m_value = 7;
    int read() const {
        return m_value;
    }
    void write(int n) {
        m_value = n;
    }
    int access() {
        return 1;
    }
    int access() const {
        return 2;
    }
};
struct CDerived : CPrefix, CBase {};
struct CVirtualDerived : virtual CBase {};
struct CFurther : CDerived {};
struct CConstructed {
    int m_value;
    explicit CConstructed(const CBase& b) : m_value(b.m_value) {}
};
struct CPrivateDerived : private CBase {};
struct CLeft : CBase {};
struct CRight : CBase {};
struct CAmbiguous : CLeft, CRight {};
struct CConsumer {
    int read(const CBase& b) const {
        return b.read();
    }
    int ptr(const CBase* b_ptr) const {
        return b_ptr ? b_ptr->read() : -1;
    }
    void change(CBase& b) const {
        b.write(14);
    }
    int byValue(CBase b) const {
        b.write(99);
        return b.read();
    }
    int choose(const CBase&) const {
        return 1;
    }
    int choose(const CDerived&) const {
        return 2;
    }
    int qualify(CBase&) const {
        return 3;
    }
    int qualify(const CBase&) const {
        return 4;
    }
};
template <class D, class B>
concept CanRegisterBase = requires(CObjectRegistry& r) { r.template registerBase<D, B>(); };
static_assert(CanRegisterBase<CDerived, CBase>);
static_assert(!CanRegisterBase<CPrivateDerived, CBase>);
static_assert(!CanRegisterBase<CAmbiguous, CBase>);
static_assert(!CanRegisterBase<CBase, CDerived>);
static_assert(!CanRegisterBase<CBase, CBase>);
static_assert(!CanRegisterBase<CDerived, int>);
static int result_int(const CInvocationResult& result) {
    if (!result || !result.m_value)
        return -999;
    return static_cast<int>(std::get<std::int64_t>(std::get<CNumber>(*result.m_value).m_storage));
}
int main() {
    CObjectRegistry objects;
    CTypeCatalog types;
    auto derived = objects.make<CDerived>();
    auto consumer = objects.make<CConsumer>();
    ILCPL_TEST_CHECK(!derived.get<CBase>() && !derived.getCompatible<CBase>());
    const auto getter = CMethod::bind<&CBase::read>(types);
    const auto setter = CMethod::bind<&CBase::write>(types);
    ILCPL_TEST_CHECK(getter.invoke(objects, derived, {}).m_error ==
                     InvocationError::INVALID_RECEIVER);
    objects.registerBase<CDerived, CBase>();
    objects.registerBase<CDerived, CBase>();
    ILCPL_TEST_CHECK(!derived.get<CBase>() && derived.getCompatible<CBase>() ==
                                                  static_cast<CBase*>(derived.get<CDerived>()));
    ILCPL_TEST_CHECK(derived.asConst().getCompatible<const CBase>() ==
                     static_cast<const CBase*>(derived.get<CDerived>()));
    ILCPL_TEST_CHECK(!derived.asConst().getCompatible<CBase>());
    ILCPL_TEST_CHECK(result_int(getter.invoke(objects, derived, {})) == 7);
    const std::array<BoundaryValue, 1> arg{CNumber{std::int64_t{9}, {}}};
    ILCPL_TEST_CHECK(setter.invoke(objects, derived, arg));
    ILCPL_TEST_CHECK(derived.get<CDerived>()->m_value == 9 &&
                     derived.get<CDerived>()->m_prefix == 3);
    ILCPL_TEST_CHECK(setter.invoke(objects, derived.asConst(), arg).m_error ==
                     InvocationError::INVALID_RECEIVER);
    const auto read = CMethod::bind<&CConsumer::read>(types);
    const auto ptr = CMethod::bind<&CConsumer::ptr>(types);
    const auto change = CMethod::bind<&CConsumer::change>(types);
    const auto by_value = CMethod::bind<&CConsumer::byValue>(types);
    const std::array<BoundaryValue, 1> object_arg{derived};
    ILCPL_TEST_CHECK(result_int(read.invoke(objects, consumer, object_arg)) == 9);
    ILCPL_TEST_CHECK(result_int(ptr.invoke(objects, consumer, object_arg)) == 9);
    ILCPL_TEST_CHECK(
        result_int(ptr.invoke(objects, consumer, std::array<BoundaryValue, 1>{CNull{}})) == -1);
    ILCPL_TEST_CHECK(change.invoke(objects, consumer, object_arg));
    ILCPL_TEST_CHECK(derived.get<CDerived>()->m_value == 14);
    ILCPL_TEST_CHECK(
        !change.invoke(objects, consumer, std::array<BoundaryValue, 1>{derived.asConst()}));
    ILCPL_TEST_CHECK(result_int(by_value.invoke(objects, consumer, object_arg)) == 99);
    ILCPL_TEST_CHECK(derived.get<CDerived>()->m_value == 14);
    const std::array<CMethodCandidate, 2> overloads{
        {{CMethod::bind<static_cast<int (CConsumer::*)(const CBase&) const>(&CConsumer::choose)>(
             types)},
         {CMethod::bind<static_cast<int (CConsumer::*)(const CDerived&) const>(&CConsumer::choose)>(
             types)}}};
    ILCPL_TEST_CHECK(
        result_int(invoke_method(objects, consumer, overloads, object_arg).m_invocation) == 2);
    const std::array<CMethodCandidate, 2> qualification{
        {{CMethod::bind<static_cast<int (CConsumer::*)(CBase&) const>(&CConsumer::qualify)>(types)},
         {CMethod::bind<static_cast<int (CConsumer::*)(const CBase&) const>(&CConsumer::qualify)>(
             types)}}};
    ILCPL_TEST_CHECK(
        result_int(invoke_method(objects, consumer, qualification, object_arg).m_invocation) == 3);
    ILCPL_TEST_CHECK(result_int(invoke_method(objects, consumer, qualification,
                                              std::array<BoundaryValue, 1>{derived.asConst()})
                                    .m_invocation) == 4);
    const std::array<CMethodCandidate, 2> receivers{
        {{CMethod::bind<static_cast<int (CBase::*)()>(&CBase::access)>(types)},
         {CMethod::bind<static_cast<int (CBase::*)() const>(&CBase::access)>(types)}}};
    ILCPL_TEST_CHECK(result_int(invoke_method(objects, derived, receivers, {}).m_invocation) == 1);
    ILCPL_TEST_CHECK(
        result_int(invoke_method(objects, derived.asConst(), receivers, {}).m_invocation) == 2);
    const auto constructed =
        CConstructor::bind<CConstructed, const CBase&>(types).invoke(objects, object_arg);
    ILCPL_TEST_CHECK(constructed &&
                     std::get<CObjectHandle>(*constructed.m_value).get<CConstructed>()->m_value ==
                         14);
    auto base = objects.make<CBase>();
    ILCPL_TEST_CHECK(!base.getCompatible<CDerived>());
    ILCPL_TEST_CHECK(
        result_int(invoke_method(objects, consumer, overloads, std::array<BoundaryValue, 1>{base})
                       .m_invocation) == 1);
    const std::array<CNamedProperty, 1> properties{{{"value", getter, setter}}};
    const std::array<CMethodCandidate, 1> methods{{{getter}}};
    const std::array<CNamedMethod, 1> groups{{{"read", methods}}};
    ILCPL_TEST_CHECK(!CClass::bind<CDerived>(types, "Derived", groups, properties));
    const auto descriptor = CClass::bind<CDerived, CBase>(types, "Derived", groups, properties);
    ILCPL_TEST_CHECK(descriptor && result_int(descriptor->read(objects, derived, "value")) == 14);
    ILCPL_TEST_CHECK(descriptor->write(objects, derived, "value", arg[0]));
    ILCPL_TEST_CHECK(result_int(descriptor->invoke(objects, derived, "read", {})) == 9);
    auto virt = objects.make<CVirtualDerived>();
    objects.registerBase<CVirtualDerived, CBase>();
    ILCPL_TEST_CHECK(virt.getCompatible<CBase>() ==
                     static_cast<CBase*>(virt.get<CVirtualDerived>()));
    ILCPL_TEST_CHECK(result_int(getter.invoke(objects, virt, {})) == 7);
    auto further = objects.make<CFurther>();
    objects.registerBase<CFurther, CDerived>();
    ILCPL_TEST_CHECK(further.getCompatible<CDerived>() && !further.getCompatible<CBase>());
    objects.registerBase<CFurther, CBase>();
    ILCPL_TEST_CHECK(further.getCompatible<CBase>() ==
                     static_cast<CBase*>(further.get<CFurther>()));
    CObjectRegistry separate;
    auto foreign = separate.make<CDerived>();
    ILCPL_TEST_CHECK(!foreign.getCompatible<CBase>());
    CDerived external;
    auto borrowed = objects.borrow(external);
    ILCPL_TEST_CHECK(borrowed.getCompatible<CBase>() == static_cast<CBase*>(&external));
    ILCPL_TEST_CHECK(objects.invalidate(borrowed) && !borrowed.getCompatible<CBase>());
    CObjectHandle retained;
    {
        CObjectRegistry short_lived;
        short_lived.registerBase<CDerived, CBase>();
        retained = short_lived.make<CDerived>();
    }
    ILCPL_TEST_CHECK(retained.getCompatible<CBase>()->m_value == 7);
    return 0;
}
