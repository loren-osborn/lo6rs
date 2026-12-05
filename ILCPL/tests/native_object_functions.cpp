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
            std::fprintf(stderr, "native object function check failed at %d: %s\n", __LINE__,      \
                         #__VA_ARGS__);                                                            \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
using namespace ilcpl;
struct Base {
    int value = 7;
};
struct Prefix {
    int prefix = 3;
};
struct Derived : Prefix, Base {};
static int calls = 0;
static int read_base(const Base& object) noexcept {
    ++calls;
    return object.value;
}
static int read_derived(const Derived& object) {
    ++calls;
    return object.value + 1;
}
static int pointer(const Base* object) {
    ++calls;
    return object ? object->value : -1;
}
static void change(Base& object, int n) {
    ++calls;
    object.value = n;
}
static Base copy(Base object) {
    ++calls;
    ++object.value;
    return object;
}
static void output(const Base& object, int& n) {
    ++calls;
    n = object.value;
}
static int result_int(const InvocationResult& result) {
    if (!result || !result.value)
        return -999;
    return static_cast<int>(std::get<std::int64_t>(std::get<Number>(*result.value).storage));
}
int main() {
    ObjectRegistry objects;
    CTypeCatalog types;
    auto handle = objects.make<Derived>();
    const auto getter = CFunction::bind<&read_base>(types);
    const auto setter = CFunction::bind<&change>(types);
    const auto ptr = CFunction::bind<&pointer>(types);
    const auto copier = CFunction::bind<&copy>(types);
    const auto writer = CFunction::bind<&output>(types);
    CHECK(getter.signature().is_noexcept &&
          getter.signature().parameters[0].type->id() == type_id<const Base&>());
    const std::array<BoundaryValue, 1> arg{handle};
    CHECK(getter.invoke(objects, arg).error == InvocationError::argument_conversion && calls == 0);
    objects.register_base<Derived, Base>();
    CHECK(getter.invoke(arg).error == InvocationError::missing_object_registry && calls == 0);
    CHECK(result_int(getter.invoke(objects, arg)) == 7 && calls == 1);
    CHECK(result_int(ptr.invoke(objects, std::array<BoundaryValue, 1>{Null{}})) == -1);
    CHECK(result_int(ptr.invoke(objects, arg)) == 7);
    const BoundaryValue n = Number{std::int64_t{11}, {}};
    CHECK(setter.invoke(objects, std::array<BoundaryValue, 2>{handle, n}));
    CHECK(handle.get<Derived>()->value == 11);
    const auto before = calls;
    CHECK(
        setter.invoke(objects, std::array<BoundaryValue, 2>{handle.as_const(), n}).argument_index ==
        0);
    CHECK(setter.invoke(objects, std::array<BoundaryValue, 2>{handle, Null{}}).argument_index == 1);
    CHECK(setter.invoke(objects, arg).error == InvocationError::wrong_arity);
    CHECK(calls == before);
    auto copied = copier.invoke(objects, arg);
    CHECK(copied && copied.value);
    auto result = std::get<ObjectHandle>(*copied.value);
    CHECK(result.id() != handle.id() && result.get<Base>()->value == 12 &&
          handle.get<Derived>()->value == 11);
    auto cell = objects.make<int>(0);
    CHECK(writer.invoke(objects, std::array<BoundaryValue, 2>{handle, cell}));
    CHECK(*cell.get<int>() == 11);
    const std::array<OverloadCandidate, 2> candidates{
        {{getter}, {CFunction::bind<&read_derived>(types)}}};
    CHECK(result_int(invoke_overload(objects, candidates, arg).invocation) == 12);
    const std::array<OverloadCandidate, 1> defaults{
        {{setter, std::span<const BoundaryValue>(&n, 1)}}};
    handle.get<Derived>()->value = 0;
    CHECK(invoke_overload(objects, defaults, arg));
    CHECK(handle.get<Derived>()->value == 11);
    Base external;
    auto borrowed = objects.borrow(external);
    CHECK(objects.invalidate(borrowed));
    CHECK(!getter.invoke(objects, std::array<BoundaryValue, 1>{borrowed}));
    return 0;
}
