#include <ilcpl/overload.hpp>
#include <ilcpl/type_names.hpp>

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
            std::fprintf(stderr, "overload check failed at %d: %s\n", __LINE__, #__VA_ARGS__);     \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

using namespace ilcpl;
static int calls = 0;
static int select_int(int) {
    ++calls;
    return 1;
}
static int select_short(short) {
    ++calls;
    return 2;
}
static int select_double(double) {
    ++calls;
    return 3;
}
static int select_float(float) {
    ++calls;
    return 4;
}
static int select_string(std::string_view) {
    ++calls;
    return 5;
}
static int select_long_long(long long) {
    ++calls;
    return 6;
}
static int select_unsigned(unsigned) {
    ++calls;
    return 7;
}
static int select_bool(bool) {
    ++calls;
    return 8;
}
static int sum(int a, int b) {
    ++calls;
    return a + b;
}
static int left(int, double) {
    ++calls;
    return 10;
}
static int right(double, int) {
    ++calls;
    return 11;
}
static double same_parameters(int) {
    ++calls;
    return 12;
}
static int no_args() {
    ++calls;
    return 13;
}
static std::string_view echo_default(std::string_view value) {
    ++calls;
    return value;
}
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
static int fails(int) {
    ++calls;
    throw 1;
}
#endif

static BoundaryValue number(NumericStorage value, CNumericPreference preference = {}) {
    return CNumber{value, preference};
}
static BoundaryValue text(const char* value) {
    return std::pmr::string(value);
}
static bool result_is(const COverloadCallResult& result, int value) {
    if (!result || !result.invocation.value)
        return false;
    const auto* n = std::get_if<CNumber>(&*result.invocation.value);
    return n && std::get<std::int64_t>(n->storage) == value;
}

int main() {
    CTypeCatalog catalog;
    const COverloadCandidate i{CFunction::bind<&select_int>(catalog)};
    const COverloadCandidate s{CFunction::bind<&select_short>(catalog)};
    const COverloadCandidate d{CFunction::bind<&select_double>(catalog)};
    const COverloadCandidate f{CFunction::bind<&select_float>(catalog)};
    const COverloadCandidate str{CFunction::bind<&select_string>(catalog)};
    const COverloadCandidate ll{CFunction::bind<&select_long_long>(catalog)};
    const COverloadCandidate u{CFunction::bind<&select_unsigned>(catalog)};
    const COverloadCandidate b{CFunction::bind<&select_bool>(catalog)};
    const std::array numeric{i, d};
    std::array<BoundaryValue, 1> args{number(56.0L)};
    const auto ambiguous = resolve_overload(numeric, args);
    CHECK(ambiguous.error == InvocationError::AMBIGUOUS_OVERLOAD);
    CHECK(ambiguous.best_candidates.size() == 2);
    CHECK(invoke_overload(numeric, args).invocation.error == InvocationError::AMBIGUOUS_OVERLOAD);
    CHECK(calls == 0);
    args[0] = number(56.25L);
    CHECK(result_is(invoke_overload(numeric, args), 3));
    args[0] = number(static_cast<long double>(56.001));
    CHECK(result_is(invoke_overload(numeric, args), 3));
    CHECK(result_is(invoke_overload(std::array{i}, args), 1));
    CHECK(!resolve_overload(std::array{i}, args, {.allow_lossy = false}));
    args[0] = number(std::int64_t{56}, {NumericCategory::INTEGER, {}, {}});
    CHECK(result_is(invoke_overload(numeric, args), 1));
    CHECK(result_is(invoke_overload(std::array{s, ll, i}, args), 1));
    CHECK(result_is(invoke_overload(std::array{i, ll, s}, args), 1));
    CHECK(resolve_overload(std::array{i, u}, args).error == InvocationError::AMBIGUOUS_OVERLOAD);
    args[0] =
        number(std::int64_t{56}, {NumericCategory::SIGNED_INTEGER, sizeof(short) * CHAR_BIT, {}});
    CHECK(result_is(invoke_overload(std::array{i, s}, args), 2));
    args[0] =
        number(std::int64_t{56}, {NumericCategory::SIGNED_INTEGER, sizeof(int) * CHAR_BIT, {}});
    CHECK(result_is(invoke_overload(std::array{ll, s}, args), 6));
    args[0] = number(56.0L, {NumericCategory::FLOATING_POINT, sizeof(double) * CHAR_BIT, {}});
    CHECK(result_is(invoke_overload(std::array{f, d, i}, args), 3));
    args[0] = number(56.0L, {NumericCategory::FLOATING_POINT, {}, {}});
    CHECK(resolve_overload(std::array{f, d}, args).error == InvocationError::AMBIGUOUS_OVERLOAD);
    args[0] = number(56.0L);
    CTypeNames names(catalog);
    const auto* short_type = names.find("signed short int");
    CHECK(short_type);
    auto cast = cast_native(short_type->id(), args[0]);
    CHECK(cast && std::get<CNumber>(*cast.value).preference.native_type == type_id<short>());
    args[0] = *cast.value;
    CHECK(result_is(invoke_overload(std::array{i, s, d}, args), 2));
    CHECK(!cast_native<short>(number(std::numeric_limits<std::uint64_t>::max())));
    CHECK(!cast_native<int>(text("56.0")));
    CHECK(!cast_native(type_id<void>(), args[0]));
    CHECK(!cast_native(type_id<int*>(), args[0]));
    CHECK(i.function.assessArgument(1, args[0]).error == ConversionError::INCOMPATIBLE);
    CHECK(cast_native(type_id<bool>(), BoundaryValue{true}));
    CHECK(cast_native(type_id<std::nullptr_t>(), BoundaryValue{CNull{}}));
    args[0] = text("56.");
    CHECK(result_is(invoke_overload(std::array{i, d, str}, args), 5));
    CHECK(result_is(invoke_overload(numeric, args), 1));
    args[0] = text("56.0");
    CHECK(result_is(invoke_overload(numeric, args), 3));
    args[0] = true;
    CHECK(result_is(invoke_overload(std::array{i, b}, args), 8));
    args[0] = text("bad");
    const auto no_match = resolve_overload(numeric, args);
    CHECK(no_match.error == InvocationError::NO_VIABLE_OVERLOAD && no_match.rejected.size() == 2);
    CHECK(no_match.rejected[0].argument_index == 0);
    CHECK(no_match.rejected[0].conversion_error == ConversionError::INVALID_TEXT);
    CHECK(resolve_overload({}, args).error == InvocationError::NO_VIABLE_OVERLOAD);
    CHECK(resolve_overload(numeric, {}).rejected[0].error == InvocationError::WRONG_ARITY);
    const auto before = calls;
    const std::array<BoundaryValue, 2> two{
        number(std::int64_t{5}, {NumericCategory::INTEGER, {}, {}}),
        number(std::int64_t{6}, {NumericCategory::INTEGER, {}, {}})};
    const std::array crossed{COverloadCandidate{CFunction::bind<&left>(catalog)},
                             COverloadCandidate{CFunction::bind<&right>(catalog)}};
    CHECK(resolve_overload(crossed, two).error == InvocationError::AMBIGUOUS_OVERLOAD);
    CHECK(calls == before);
    const std::array<BoundaryValue, 1> defaults{number(std::int64_t{7})};
    const COverloadCandidate with_default{CFunction::bind<&sum>(catalog), defaults};
    CHECK(resolve_overload(std::array{i, with_default}, std::span{two}.first(1)).error ==
          InvocationError::AMBIGUOUS_OVERLOAD);
    CHECK(result_is(invoke_overload(std::array{with_default}, std::span{two}.first(1)), 12));
    CHECK(result_is(invoke_overload(std::array{i, with_default}, two), 11));
    const auto dominant = resolve_overload(std::array{s, d, i}, std::span{two}.first(1));
    CHECK(dominant.selected() == 2 && dominant.best_candidates.size() == 1);
    const std::array<BoundaryValue, 2> all_defaults{two[0], two[1]};
    CHECK(result_is(
        invoke_overload(std::array{COverloadCandidate{with_default.function, all_defaults}}, {}),
        11));
    const std::array<BoundaryValue, 1> invalid_default{text("invalid")};
    const auto bad_default =
        resolve_overload(std::array{COverloadCandidate{with_default.function, invalid_default}},
                         std::span{two}.first(1));
    CHECK(!bad_default && bad_default.rejected[0].argument_index == 1);
    CHECK(resolve_overload(std::array{COverloadCandidate{i.function, all_defaults}}, args)
              .rejected[0]
              .error == InvocationError::WRONG_ARITY);
    CHECK(resolve_overload(
              std::array{i, COverloadCandidate{CFunction::bind<&same_parameters>(catalog)}},
              std::span{two}.first(1))
              .error == InvocationError::AMBIGUOUS_OVERLOAD);
    CHECK(result_is(
        invoke_overload(std::array{COverloadCandidate{CFunction::bind<&no_args>(catalog)}}, {}),
        13));
    std::pmr::monotonic_buffer_resource resource;
    const std::array<BoundaryValue, 1> string_default{std::pmr::string(120, 'x')};
    const std::array echo{
        COverloadCandidate{CFunction::bind<&echo_default>(catalog), string_default}};
    const auto echoed = invoke_overload(echo, {}, {}, &resource);
    CHECK(echoed && echoed.resolution.best_candidates.get_allocator().resource() == &resource);
    CHECK(std::get<std::pmr::string>(*echoed.invocation.value) ==
          std::get<std::pmr::string>(string_default[0]));
    CHECK(std::get<std::pmr::string>(*echoed.invocation.value).get_allocator().resource() ==
          &resource);
    const auto cast_string =
        cast_native(type_id<std::string_view>(), string_default[0], {}, &resource);
    CHECK(cast_string &&
          std::get<std::pmr::string>(*cast_string.value).get_allocator().resource() == &resource);
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    const auto before_throw = calls;
    const auto thrown =
        invoke_overload(std::array{d, COverloadCandidate{CFunction::bind<&fails>(catalog)}},
                        std::span{two}.first(1));
    CHECK(thrown.resolution.selected() == 1 &&
          thrown.invocation.error == InvocationError::NATIVE_EXCEPTION);
    CHECK(calls == before_throw + 1);
#endif
    return 0;
}
