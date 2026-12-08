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
            std::fprintf(stderr, "native class check failed at %d: %s\n", __LINE__, #__VA_ARGS__); \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
using namespace ilcpl;
struct CCounter {
    int m_n;
    explicit CCounter(int v) : m_n(v) {}
    CCounter(int a, int b) : m_n(a + b) {}
    int read() const {
        return m_n;
    }
    void write(int v) {
        m_n = v;
    }
    int select(int) {
        return 1;
    }
    int select(double) {
        return 2;
    }
    int access() {
        return 3;
    }
    int access() const {
        return 4;
    }
};
static int result_int(const CInvocationResult& result) {
    if (!result || !result.m_value)
        return -999;
    return static_cast<int>(std::get<std::int64_t>(std::get<CNumber>(*result.m_value).m_storage));
}
int main() {
    CTypeCatalog types;
    CObjectRegistry objects;
    const auto getter = CMethod::bind<&CCounter::read>(types);
    const auto setter = CMethod::bind<&CCounter::write>(types);
    const std::array<CMethodCandidate, 2> select{
        {{CMethod::bind<static_cast<int (CCounter::*)(int)>(&CCounter::select)>(types)},
         {CMethod::bind<static_cast<int (CCounter::*)(double)>(&CCounter::select)>(types)}}};
    const std::array<CMethodCandidate, 2> access{
        {{CMethod::bind<static_cast<int (CCounter::*)()>(&CCounter::access)>(types)},
         {CMethod::bind<static_cast<int (CCounter::*)() const>(&CCounter::access)>(types)}}};
    const std::array<CNamedMethod, 2> methods{{{"select", select}, {"access", access}}};
    const std::array<CNamedProperty, 2> props{
        {{"value", getter, setter}, {"readonly", getter, {}}}};
    const std::array<BoundaryValue, 1> defaults{CNumber{std::int64_t{10}, {}}};
    const std::array<CConstructorCandidate, 2> ctors{
        {{CConstructor::bind<CCounter, int>(types)},
         {CConstructor::bind<CCounter, int, int>(types), defaults}}};
    const auto descriptor = CClass::bind<CCounter>(types, "Counter", methods, props, ctors);
    ILCPL_TEST_CHECK(descriptor && descriptor->name() == "Counter");
    ILCPL_TEST_CHECK(descriptor->methods().size() == 2 &&
                     descriptor->methods()[0].m_overloads.size() == 2);
    ILCPL_TEST_CHECK(descriptor->properties().size() == 2);
    std::array<BoundaryValue, 1> args{CNumber{std::int64_t{2}, {NumericCategory::INTEGER, {}, {}}}};
    ILCPL_TEST_CHECK(descriptor->construct(objects, args).m_error ==
                     InvocationError::AMBIGUOUS_OVERLOAD);
    const auto with_default =
        invoke_constructor(objects, std::span<const CConstructorCandidate>{ctors}.last(1), args);
    ILCPL_TEST_CHECK(
        with_default &&
        std::get<CObjectHandle>(*with_default.m_invocation.m_value).get<CCounter>()->m_n == 12);
    const std::array<BoundaryValue, 2> two{args[0], args[0]};
    const auto instance = descriptor->construct(objects, two);
    ILCPL_TEST_CHECK(instance && instance.m_value);
    auto handle = std::get<CObjectHandle>(*instance.m_value);
    ILCPL_TEST_CHECK(descriptor->matches(handle));
    ILCPL_TEST_CHECK(result_int(descriptor->read(objects, handle, "value")) == 4);
    ILCPL_TEST_CHECK(descriptor->write(objects, handle, "value", args[0]));
    ILCPL_TEST_CHECK(descriptor->write(objects, handle, "value", CNull{}).m_error ==
                     InvocationError::ARGUMENT_CONVERSION);
    ILCPL_TEST_CHECK(result_int(descriptor->read(objects, handle, "readonly")) == 2);
    ILCPL_TEST_CHECK(descriptor->write(objects, handle, "readonly", args[0]).m_error ==
                     InvocationError::READ_ONLY_MEMBER);
    ILCPL_TEST_CHECK(descriptor->write(objects, handle.asConst(), "value", args[0]).m_error ==
                     InvocationError::INVALID_RECEIVER);
    ILCPL_TEST_CHECK(descriptor->write(objects, handle, "class", args[0]).m_error ==
                     InvocationError::READ_ONLY_MEMBER);
    const auto class_value = descriptor->read(objects, handle, "class");
    ILCPL_TEST_CHECK(class_value && std::get<std::pmr::string>(*class_value.m_value) == "Counter");
    ILCPL_TEST_CHECK(result_int(descriptor->invoke(objects, handle, "select", args)) == 1);
    args[0] = CNumber{2.0L, {}};
    ILCPL_TEST_CHECK(descriptor->invoke(objects, handle, "select", args).m_error ==
                     InvocationError::AMBIGUOUS_OVERLOAD);
    args[0] = CNumber{2.25L, {}};
    ILCPL_TEST_CHECK(result_int(descriptor->invoke(objects, handle, "select", args)) == 2);
    ILCPL_TEST_CHECK(result_int(descriptor->invoke(objects, handle, "access", {})) == 3);
    ILCPL_TEST_CHECK(result_int(descriptor->invoke(objects, handle.asConst(), "access", {})) == 4);
    ILCPL_TEST_CHECK(descriptor->invoke(objects, handle.asConst(), "select", args).m_error ==
                     InvocationError::NO_VIABLE_OVERLOAD);
    ILCPL_TEST_CHECK(descriptor->invoke(objects, handle, "absent", {}).m_error ==
                     InvocationError::UNKNOWN_MEMBER);
    ILCPL_TEST_CHECK(descriptor->read(objects, objects.make<int>(0), "value").m_error ==
                     InvocationError::INVALID_RECEIVER);
    const std::array<CNamedMethod, 2> duplicate{{methods[0], methods[0]}};
    ILCPL_TEST_CHECK(!CClass::bind<CCounter>(types, "Counter", duplicate, props, ctors));
    const std::array<CNamedProperty, 1> reserved{{{"class", getter, {}}}};
    ILCPL_TEST_CHECK(!CClass::bind<CCounter>(types, "Counter", methods, reserved, ctors));
    const std::array<CNamedProperty, 1> conflicting{{{"access", getter, {}}}};
    ILCPL_TEST_CHECK(!CClass::bind<CCounter>(types, "Counter", methods, conflicting, ctors));
    const std::array<CNamedProperty, 1> bad_getter{{{"bad", setter, {}}}};
    ILCPL_TEST_CHECK(!CClass::bind<CCounter>(types, "Counter", methods, bad_getter, ctors));
    const std::array<CNamedProperty, 1> bad_setter{{{"bad", getter, getter}}};
    ILCPL_TEST_CHECK(!CClass::bind<CCounter>(types, "Counter", methods, bad_setter, ctors));
    ILCPL_TEST_CHECK(!CClass::bind<CCounter>(types, "", methods, props, ctors));
    // Distinguish an absent member from a valid member on an invalid receiver.
    const auto wrong_receiver = objects.make<int>(0);
    ILCPL_TEST_CHECK(descriptor->invoke(objects, wrong_receiver, "select", args).m_error ==
                     InvocationError::INVALID_RECEIVER);
    ILCPL_TEST_CHECK(descriptor->write(objects, wrong_receiver, "value", args[0]).m_error ==
                     InvocationError::INVALID_RECEIVER);
    ILCPL_TEST_CHECK(descriptor->read(objects, handle, "absent").m_error ==
                     InvocationError::UNKNOWN_MEMBER);
    ILCPL_TEST_CHECK(descriptor->write(objects, handle, "absent", args[0]).m_error ==
                     InvocationError::UNKNOWN_MEMBER);
    ILCPL_TEST_CHECK(result_int(descriptor->read(objects, handle, "value")) == 2);
    const std::array<CNamedMethod, 1> empty_group{{{"empty", {}}}};
    ILCPL_TEST_CHECK(!CClass::bind<CCounter>(types, "Counter", empty_group, props, ctors));
    const std::array<CNamedProperty, 2> duplicate_props{{props[0], props[0]}};
    ILCPL_TEST_CHECK(!CClass::bind<CCounter>(types, "Counter", methods, duplicate_props, ctors));
    const std::array<CConstructorCandidate, 1> invalid_ctor{{{ctors[0].m_function, two}}};
    ILCPL_TEST_CHECK(!CClass::bind<CCounter>(types, "Counter", methods, props, invalid_ctor));
    return 0;
}
