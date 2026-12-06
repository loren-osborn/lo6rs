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
            std::fprintf(stderr, "native object function check failed at %d: %s\n", __LINE__,      \
                         #__VA_ARGS__);                                                            \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
using namespace ilcpl;
struct CBase {
    int m_value = 7;
};
struct CPrefix {
    int m_prefix = 3;
};
struct CDerived : CPrefix, CBase {};
static int g_calls = 0;
static int read_base(const CBase& object) noexcept {
    ++g_calls;
    return object.m_value;
}
static int read_derived(const CDerived& object) {
    ++g_calls;
    return object.m_value + 1;
}
static int pointer(const CBase* object_ptr) {
    ++g_calls;
    return object_ptr ? object_ptr->m_value : -1;
}
static void change(CBase& object, int n) {
    ++g_calls;
    object.m_value = n;
}
static CBase copy(CBase object) {
    ++g_calls;
    ++object.m_value;
    return object;
}
static void output(const CBase& object, int& n) {
    ++g_calls;
    n = object.m_value;
}
static int result_int(const CInvocationResult& result) {
    if (!result || !result.m_value)
        return -999;
    return static_cast<int>(std::get<std::int64_t>(std::get<CNumber>(*result.m_value).m_storage));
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
    ILCPL_TEST_CHECK(getter.signature().m_bIsNoexcept &&
                     getter.signature().m_parameters[0].m_pType->id() == type_id<const CBase&>());
    const std::array<BoundaryValue, 1> arg{handle};
    ILCPL_TEST_CHECK(getter.invoke(objects, arg).m_error == InvocationError::ARGUMENT_CONVERSION &&
                     g_calls == 0);
    objects.registerBase<CDerived, CBase>();
    ILCPL_TEST_CHECK(getter.invoke(arg).m_error == InvocationError::MISSING_OBJECT_REGISTRY &&
                     g_calls == 0);
    ILCPL_TEST_CHECK(result_int(getter.invoke(objects, arg)) == 7 && g_calls == 1);
    ILCPL_TEST_CHECK(result_int(ptr.invoke(objects, std::array<BoundaryValue, 1>{CNull{}})) == -1);
    ILCPL_TEST_CHECK(result_int(ptr.invoke(objects, arg)) == 7);
    const BoundaryValue n = CNumber{std::int64_t{11}, {}};
    ILCPL_TEST_CHECK(setter.invoke(objects, std::array<BoundaryValue, 2>{handle, n}));
    ILCPL_TEST_CHECK(handle.get<CDerived>()->m_value == 11);
    const auto before = g_calls;
    ILCPL_TEST_CHECK(
        setter.invoke(objects, std::array<BoundaryValue, 2>{handle.asConst(), n}).m_argumentIndex ==
        0);
    ILCPL_TEST_CHECK(
        setter.invoke(objects, std::array<BoundaryValue, 2>{handle, CNull{}}).m_argumentIndex == 1);
    ILCPL_TEST_CHECK(setter.invoke(objects, arg).m_error == InvocationError::WRONG_ARITY);
    ILCPL_TEST_CHECK(g_calls == before);
    auto copied = copier.invoke(objects, arg);
    ILCPL_TEST_CHECK(copied && copied.m_value);
    auto result = std::get<CObjectHandle>(*copied.m_value);
    ILCPL_TEST_CHECK(result.id() != handle.id() && result.get<CBase>()->m_value == 12 &&
                     handle.get<CDerived>()->m_value == 11);
    auto cell = objects.make<int>(0);
    ILCPL_TEST_CHECK(writer.invoke(objects, std::array<BoundaryValue, 2>{handle, cell}));
    ILCPL_TEST_CHECK(*cell.get<int>() == 11);
    const std::array<COverloadCandidate, 2> candidates{
        {{getter}, {CFunction::bind<&read_derived>(types)}}};
    ILCPL_TEST_CHECK(result_int(invoke_overload(objects, candidates, arg).m_invocation) == 12);
    const std::array<COverloadCandidate, 1> defaults{
        {{setter, std::span<const BoundaryValue>(&n, 1)}}};
    handle.get<CDerived>()->m_value = 0;
    ILCPL_TEST_CHECK(invoke_overload(objects, defaults, arg));
    ILCPL_TEST_CHECK(handle.get<CDerived>()->m_value == 11);
    CBase external;
    auto borrowed = objects.borrow(external);
    ILCPL_TEST_CHECK(objects.invalidate(borrowed));
    ILCPL_TEST_CHECK(!getter.invoke(objects, std::array<BoundaryValue, 1>{borrowed}));
    return 0;
}
