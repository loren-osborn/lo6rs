#include <ilcpl/native_function.hpp>

#include <array>
#include <cstdio>
#include <limits>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif

#define ILCPL_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__)) {                                                                      \
            std::fprintf(stderr, "native function check failed at %d: %s\n", __LINE__,             \
                         #__VA_ARGS__);                                                            \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

using namespace ilcpl;
static unsigned g_calls = 0;
static int add(int x, int y) {
    ++g_calls;
    return x + y;
}
static void record(bool enabled_bool) noexcept {
    if (enabled_bool)
        ++g_calls;
}
static std::uint64_t maximum() {
    return std::numeric_limits<std::uint64_t>::max();
}
static std::nullptr_t nothing() {
    return nullptr;
}
static std::string_view echo(std::string_view value) {
    return value;
}
struct CMath {
    static double twice(double x) {
        return x * 2;
    }
};
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
static int throws() {
    throw 7;
}
#endif

int main() {
    CTypeCatalog catalog;
    const auto sum = CFunction::bind<&add>(catalog);
    ILCPL_TEST_CHECK(sum.signature().m_pReturnType->id() == type_id<int>());
    ILCPL_TEST_CHECK(sum.signature().m_parameters.size() == 2);
    ILCPL_TEST_CHECK(sum.signature().m_parameters[0].m_pType->id() == type_id<int>());
    ILCPL_TEST_CHECK(sum.signature().m_parameters[1].m_pType->id() == type_id<int>());
    ILCPL_TEST_CHECK(catalog.find(type_id<int>()));
    ILCPL_TEST_CHECK(catalog.find(type_id<decltype(&add)>()));
    const std::array<BoundaryValue, 2> args{CNumber{std::int64_t{3}, {}}, CNumber{4.0L, {}}};
    const auto result = sum.invoke(args);
    ILCPL_TEST_CHECK(result && result.m_value);
    const auto* n_ptr = std::get_if<CNumber>(&*result.m_value);
    ILCPL_TEST_CHECK(n_ptr && std::get<std::int64_t>(n_ptr->m_storage) == 7);
    ILCPL_TEST_CHECK(n_ptr->m_preference.m_nativeType == type_id<int>());
    ILCPL_TEST_CHECK(n_ptr->m_preference.m_widthBits == sizeof(int) * CHAR_BIT);
    ILCPL_TEST_CHECK(g_calls == 1);
    ILCPL_TEST_CHECK(sum.invoke(std::span<const BoundaryValue>{args}.first(1)).m_error ==
                     InvocationError::WRONG_ARITY);
    auto bad = args;
    bad[1] = std::pmr::string("not a number");
    const auto invalid = sum.invoke(bad);
    ILCPL_TEST_CHECK(invalid.m_error == InvocationError::ARGUMENT_CONVERSION);
    ILCPL_TEST_CHECK(invalid.m_argumentIndex == 1);
    ILCPL_TEST_CHECK(invalid.m_conversionError == ConversionError::INVALID_TEXT);
    ILCPL_TEST_CHECK(g_calls == 1);
    const std::array<BoundaryValue, 3> extra{args[0], args[1], args[0]};
    ILCPL_TEST_CHECK(sum.invoke(extra).m_error == InvocationError::WRONG_ARITY);
    bad[0] = CNull{};
    ILCPL_TEST_CHECK(sum.invoke(bad).m_argumentIndex == 0);
    ILCPL_TEST_CHECK(g_calls == 1);
    const auto recorder = CFunction::bind<&record>(catalog);
    ILCPL_TEST_CHECK(recorder.signature().m_bIsNoexcept);
    ILCPL_TEST_CHECK(recorder.signature().m_pReturnType->id() == type_id<void>());
    const std::array<BoundaryValue, 1> flag{true};
    const auto recorded = recorder.invoke(flag);
    ILCPL_TEST_CHECK(recorded && !recorded.m_value && g_calls == 2);
    const auto null_result = CFunction::bind<&nothing>(catalog).invoke({});
    ILCPL_TEST_CHECK(null_result && null_result.m_value &&
                     std::holds_alternative<CNull>(*null_result.m_value));
    const auto max = CFunction::bind<&maximum>(catalog).invoke({});
    ILCPL_TEST_CHECK(max && std::get<std::uint64_t>(std::get<CNumber>(*max.m_value).m_storage) ==
                                std::numeric_limits<std::uint64_t>::max());
    ILCPL_TEST_CHECK(std::get<CNumber>(*max.m_value).m_preference.m_widthBits ==
                     sizeof(std::uint64_t) * CHAR_BIT);
    const auto twice = CFunction::bind<&CMath::twice>(catalog);
    const std::array<BoundaryValue, 1> fraction{CNumber{1.5L, {}}};
    const auto doubled = twice.invoke(fraction);
    ILCPL_TEST_CHECK(doubled &&
                     std::get<long double>(std::get<CNumber>(*doubled.m_value).m_storage) == 3.0L);
    ILCPL_TEST_CHECK(std::get<CNumber>(*doubled.m_value).m_preference.m_widthBits ==
                     sizeof(double) * CHAR_BIT);
    std::pmr::monotonic_buffer_resource resource;
    CInvocationResult echoed;
    {
        const std::array<BoundaryValue, 1> input{std::pmr::string("hello\0world", 11)};
        echoed = CFunction::bind<&echo>(catalog).invoke(input, {}, &resource);
    }
    ILCPL_TEST_CHECK(echoed && std::get<std::pmr::string>(*echoed.m_value).size() == 11);
    ILCPL_TEST_CHECK(std::get<std::pmr::string>(*echoed.m_value).get_allocator().resource() ==
                     &resource);
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    ILCPL_TEST_CHECK(CFunction::bind<&throws>(catalog).invoke({}).m_error ==
                     InvocationError::NATIVE_EXCEPTION);
#endif
    return 0;
}
