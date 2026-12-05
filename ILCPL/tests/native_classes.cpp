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
            std::fprintf(stderr, "native class check failed at %d: %s\n", __LINE__, #__VA_ARGS__); \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
using namespace ilcpl;
struct Counter {
    int n;
    explicit Counter(int v) : n(v) {}
    Counter(int a, int b) : n(a + b) {}
    int read() const {
        return n;
    }
    void write(int v) {
        n = v;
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
static int result_int(const InvocationResult& result) {
    if (!result || !result.value)
        return -999;
    return static_cast<int>(std::get<std::int64_t>(std::get<Number>(*result.value).storage));
}
int main() {
    CTypeCatalog types;
    ObjectRegistry objects;
    const auto getter = CMethod::bind<&Counter::read>(types);
    const auto setter = CMethod::bind<&Counter::write>(types);
    const std::array<MethodCandidate, 2> select{
        {{CMethod::bind<static_cast<int (Counter::*)(int)>(&Counter::select)>(types)},
         {CMethod::bind<static_cast<int (Counter::*)(double)>(&Counter::select)>(types)}}};
    const std::array<MethodCandidate, 2> access{
        {{CMethod::bind<static_cast<int (Counter::*)()>(&Counter::access)>(types)},
         {CMethod::bind<static_cast<int (Counter::*)() const>(&Counter::access)>(types)}}};
    const std::array<NamedMethod, 2> methods{{{"select", select}, {"access", access}}};
    const std::array<NamedProperty, 2> props{{{"value", getter, setter}, {"readonly", getter, {}}}};
    const std::array<BoundaryValue, 1> defaults{Number{std::int64_t{10}, {}}};
    const std::array<ConstructorCandidate, 2> ctors{
        {{CConstructor::bind<Counter, int>(types)},
         {CConstructor::bind<Counter, int, int>(types), defaults}}};
    const auto descriptor = CClass::bind<Counter>(types, "Counter", methods, props, ctors);
    CHECK(descriptor && descriptor->name() == "Counter");
    CHECK(descriptor->methods().size() == 2 && descriptor->methods()[0].overloads.size() == 2);
    CHECK(descriptor->properties().size() == 2);
    std::array<BoundaryValue, 1> args{Number{std::int64_t{2}, {NumericCategory::integer, {}, {}}}};
    CHECK(descriptor->construct(objects, args).error == InvocationError::ambiguous_overload);
    const auto with_default =
        invoke_constructor(objects, std::span<const ConstructorCandidate>{ctors}.last(1), args);
    CHECK(with_default &&
          std::get<ObjectHandle>(*with_default.invocation.value).get<Counter>()->n == 12);
    const std::array<BoundaryValue, 2> two{args[0], args[0]};
    const auto instance = descriptor->construct(objects, two);
    CHECK(instance && instance.value);
    auto handle = std::get<ObjectHandle>(*instance.value);
    CHECK(descriptor->matches(handle));
    CHECK(result_int(descriptor->read(objects, handle, "value")) == 4);
    CHECK(descriptor->write(objects, handle, "value", args[0]));
    CHECK(descriptor->write(objects, handle, "value", Null{}).error ==
          InvocationError::argument_conversion);
    CHECK(result_int(descriptor->read(objects, handle, "readonly")) == 2);
    CHECK(descriptor->write(objects, handle, "readonly", args[0]).error ==
          InvocationError::read_only_member);
    CHECK(descriptor->write(objects, handle.as_const(), "value", args[0]).error ==
          InvocationError::invalid_receiver);
    CHECK(descriptor->write(objects, handle, "class", args[0]).error ==
          InvocationError::read_only_member);
    const auto class_value = descriptor->read(objects, handle, "class");
    CHECK(class_value && std::get<std::pmr::string>(*class_value.value) == "Counter");
    CHECK(result_int(descriptor->invoke(objects, handle, "select", args)) == 1);
    args[0] = Number{2.0L, {}};
    CHECK(descriptor->invoke(objects, handle, "select", args).error ==
          InvocationError::ambiguous_overload);
    args[0] = Number{2.25L, {}};
    CHECK(result_int(descriptor->invoke(objects, handle, "select", args)) == 2);
    CHECK(result_int(descriptor->invoke(objects, handle, "access", {})) == 3);
    CHECK(result_int(descriptor->invoke(objects, handle.as_const(), "access", {})) == 4);
    CHECK(descriptor->invoke(objects, handle.as_const(), "select", args).error ==
          InvocationError::no_viable_overload);
    CHECK(descriptor->invoke(objects, handle, "absent", {}).error ==
          InvocationError::unknown_member);
    CHECK(descriptor->read(objects, objects.make<int>(0), "value").error ==
          InvocationError::invalid_receiver);
    const std::array<NamedMethod, 2> duplicate{{methods[0], methods[0]}};
    CHECK(!CClass::bind<Counter>(types, "Counter", duplicate, props, ctors));
    const std::array<NamedProperty, 1> reserved{{{"class", getter, {}}}};
    CHECK(!CClass::bind<Counter>(types, "Counter", methods, reserved, ctors));
    const std::array<NamedProperty, 1> conflicting{{{"access", getter, {}}}};
    CHECK(!CClass::bind<Counter>(types, "Counter", methods, conflicting, ctors));
    const std::array<NamedProperty, 1> bad_getter{{{"bad", setter, {}}}};
    CHECK(!CClass::bind<Counter>(types, "Counter", methods, bad_getter, ctors));
    const std::array<NamedProperty, 1> bad_setter{{{"bad", getter, getter}}};
    CHECK(!CClass::bind<Counter>(types, "Counter", methods, bad_setter, ctors));
    CHECK(!CClass::bind<Counter>(types, "", methods, props, ctors));
    return 0;
}
