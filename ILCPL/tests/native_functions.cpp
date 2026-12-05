#include <ilcpl/native_function.hpp>

#include <array>
#include <cstdio>
#include <limits>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif

#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__)) {                                                                      \
            std::fprintf(stderr, "native function check failed at %d: %s\n", __LINE__,             \
                         #__VA_ARGS__);                                                            \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

using namespace ilcpl;
static unsigned calls = 0;
static int add(int x, int y) {
    ++calls;
    return x + y;
}
static void record(bool enabled) noexcept {
    if (enabled)
        ++calls;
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
    CHECK(sum.signature().return_type->id() == type_id<int>());
    CHECK(sum.signature().parameters.size() == 2);
    CHECK(sum.signature().parameters[0].type->id() == type_id<int>());
    CHECK(sum.signature().parameters[1].type->id() == type_id<int>());
    CHECK(catalog.find(type_id<int>()));
    CHECK(catalog.find(type_id<decltype(&add)>()));
    const std::array<BoundaryValue, 2> args{CNumber{std::int64_t{3}, {}}, CNumber{4.0L, {}}};
    const auto result = sum.invoke(args);
    CHECK(result && result.value);
    const auto* n = std::get_if<CNumber>(&*result.value);
    CHECK(n && std::get<std::int64_t>(n->storage) == 7);
    CHECK(n->preference.native_type == type_id<int>());
    CHECK(calls == 1);
    CHECK(sum.invoke(std::span<const BoundaryValue>{args}.first(1)).error ==
          InvocationError::WRONG_ARITY);
    auto bad = args;
    bad[1] = std::pmr::string("not a number");
    const auto invalid = sum.invoke(bad);
    CHECK(invalid.error == InvocationError::ARGUMENT_CONVERSION);
    CHECK(invalid.argument_index == 1);
    CHECK(invalid.conversion_error == ConversionError::INVALID_TEXT);
    CHECK(calls == 1);
    const std::array<BoundaryValue, 3> extra{args[0], args[1], args[0]};
    CHECK(sum.invoke(extra).error == InvocationError::WRONG_ARITY);
    bad[0] = CNull{};
    CHECK(sum.invoke(bad).argument_index == 0);
    CHECK(calls == 1);
    const auto recorder = CFunction::bind<&record>(catalog);
    CHECK(recorder.signature().is_noexcept);
    CHECK(recorder.signature().return_type->id() == type_id<void>());
    const std::array<BoundaryValue, 1> flag{true};
    const auto recorded = recorder.invoke(flag);
    CHECK(recorded && !recorded.value && calls == 2);
    const auto null_result = CFunction::bind<&nothing>(catalog).invoke({});
    CHECK(null_result && null_result.value && std::holds_alternative<CNull>(*null_result.value));
    const auto max = CFunction::bind<&maximum>(catalog).invoke({});
    CHECK(max && std::get<std::uint64_t>(std::get<CNumber>(*max.value).storage) ==
                     std::numeric_limits<std::uint64_t>::max());
    const auto twice = CFunction::bind<&CMath::twice>(catalog);
    const std::array<BoundaryValue, 1> fraction{CNumber{1.5L, {}}};
    const auto doubled = twice.invoke(fraction);
    CHECK(doubled && std::get<long double>(std::get<CNumber>(*doubled.value).storage) == 3.0L);
    std::pmr::monotonic_buffer_resource resource;
    CInvocationResult echoed;
    {
        const std::array<BoundaryValue, 1> input{std::pmr::string("hello\0world", 11)};
        echoed = CFunction::bind<&echo>(catalog).invoke(input, {}, &resource);
    }
    CHECK(echoed && std::get<std::pmr::string>(*echoed.value).size() == 11);
    CHECK(std::get<std::pmr::string>(*echoed.value).get_allocator().resource() == &resource);
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    CHECK(CFunction::bind<&throws>(catalog).invoke({}).error == InvocationError::NATIVE_EXCEPTION);
#endif
    return 0;
}
