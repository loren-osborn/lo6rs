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
struct CBase {
    int value = 7;
};
struct CPrefix {
    int prefix = 3;
};
struct CDerived : CPrefix, CBase {};
static int calls = 0;
static int read_base(const CBase& object) noexcept {
    ++calls;
    return object.value;
}
static int read_derived(const CDerived& object) {
    ++calls;
    return object.value + 1;
}
static int pointer(const CBase* object) {
    ++calls;
    return object ? object->value : -1;
}
static void change(CBase& object, int n) {
    ++calls;
    object.value = n;
}
static CBase copy(CBase object) {
    ++calls;
    ++object.value;
    return object;
}
static void output(const CBase& object, int& n) {
    ++calls;
    n = object.value;
}
static int result_int(const CInvocationResult& result) {
    if (!result || !result.value)
        return -999;
    return static_cast<int>(std::get<std::int64_t>(std::get<CNumber>(*result.value).storage));
}
int main() {
    CObjectRegistry objects;
    CTypeCatalog types;
    auto handle = objects.make<CDerived>();
    const auto getter = CFunction::bind<&read_base>(types);
    const auto setter = CFunction::bind<&change>(types);
    const auto ptr = CFunction::bind<&pointer>(types);
    const auto copier = CFunction::bind<&copy>(types);
    const auto writer = CFunction::bind<&output>(types);
    CHECK(getter.signature().is_noexcept &&
          getter.signature().parameters[0].type->id() == type_id<const CBase&>());
    const std::array<BoundaryValue, 1> arg{handle};
    CHECK(getter.invoke(objects, arg).error == InvocationError::ARGUMENT_CONVERSION && calls == 0);
    objects.registerBase<CDerived, CBase>();
    CHECK(getter.invoke(arg).error == InvocationError::MISSING_OBJECT_REGISTRY && calls == 0);
    CHECK(result_int(getter.invoke(objects, arg)) == 7 && calls == 1);
    CHECK(result_int(ptr.invoke(objects, std::array<BoundaryValue, 1>{CNull{}})) == -1);
    CHECK(result_int(ptr.invoke(objects, arg)) == 7);
    const BoundaryValue n = CNumber{std::int64_t{11}, {}};
    CHECK(setter.invoke(objects, std::array<BoundaryValue, 2>{handle, n}));
    CHECK(handle.get<CDerived>()->value == 11);
    const auto before = calls;
    CHECK(
        setter.invoke(objects, std::array<BoundaryValue, 2>{handle.asConst(), n}).argument_index ==
        0);
    CHECK(setter.invoke(objects, std::array<BoundaryValue, 2>{handle, CNull{}}).argument_index == 1);
    CHECK(setter.invoke(objects, arg).error == InvocationError::WRONG_ARITY);
    CHECK(calls == before);
    auto copied = copier.invoke(objects, arg);
    CHECK(copied && copied.value);
    auto result = std::get<CObjectHandle>(*copied.value);
    CHECK(result.id() != handle.id() && result.get<CBase>()->value == 12 &&
          handle.get<CDerived>()->value == 11);
    auto cell = objects.make<int>(0);
    CHECK(writer.invoke(objects, std::array<BoundaryValue, 2>{handle, cell}));
    CHECK(*cell.get<int>() == 11);
    const std::array<COverloadCandidate, 2> candidates{
        {{getter}, {CFunction::bind<&read_derived>(types)}}};
    CHECK(result_int(invoke_overload(objects, candidates, arg).invocation) == 12);
    const std::array<COverloadCandidate, 1> defaults{
        {{setter, std::span<const BoundaryValue>(&n, 1)}}};
    handle.get<CDerived>()->value = 0;
    CHECK(invoke_overload(objects, defaults, arg));
    CHECK(handle.get<CDerived>()->value == 11);
    CBase external;
    auto borrowed = objects.borrow(external);
    CHECK(objects.invalidate(borrowed));
    CHECK(!getter.invoke(objects, std::array<BoundaryValue, 1>{borrowed}));
    return 0;
}
