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

#define ILCPL_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__)) {                                                                      \
            std::fprintf(stderr, "overload check failed at %d: %s\n", __LINE__, #__VA_ARGS__);     \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

using namespace ilcpl;
static int g_calls = 0;
static int select_int(int) {
    ++g_calls;
    return 1;
}
static int select_short(short) {
    ++g_calls;
    return 2;
}
static int select_double(double) {
    ++g_calls;
    return 3;
}
static int select_float(float) {
    ++g_calls;
    return 4;
}
static int select_string(std::string_view) {
    ++g_calls;
    return 5;
}
static int select_long_long(long long) {
    ++g_calls;
    return 6;
}
static int select_unsigned(unsigned) {
    ++g_calls;
    return 7;
}
static int select_bool(bool) {
    ++g_calls;
    return 8;
}
static int sum(int a, int b) {
    ++g_calls;
    return a + b;
}
static int left(int, double) {
    ++g_calls;
    return 10;
}
static int right(double, int) {
    ++g_calls;
    return 11;
}
static double same_parameters(int) {
    ++g_calls;
    return 12;
}
static int no_args() {
    ++g_calls;
    return 13;
}
static std::string_view echo_default(std::string_view value) {
    ++g_calls;
    return value;
}
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
static int fails(int) {
    ++g_calls;
    throw 1;
}
#endif

static BoundaryValue number(NumericStorage value, CNumericPreference preference = {}) {
    return CNumber{value, preference};
}
static BoundaryValue text(const char* value_ptr) {
    return std::pmr::string(value_ptr);
}
static bool result_is(const COverloadCallResult& result, int value) {
    if (!result || !result.m_invocation.m_value)
        return false;
    const auto* n_ptr = std::get_if<CNumber>(&*result.m_invocation.m_value);
    return n_ptr && std::get<std::int64_t>(n_ptr->m_storage) == value;
}

int main() {
    // Adapter candidates share the same dominance policy, including ties,
    // independent candidate identities and rejection of malformed score rows.
    using enum ConversionRank;
    std::array assessed{CAssessedCandidate{42, {{PREFERRED}, {LOSSLESS}}},
                        CAssessedCandidate{17, {{LOSSLESS}, {PREFERRED}}},
                        CAssessedCandidate{19, {{INCOMPATIBLE}, {PREFERRED}}},
                        CAssessedCandidate{20, {{PREFERRED}}}};
    auto ranked = rank_assessed_overloads(assessed);
    ILCPL_TEST_CHECK(ranked.m_error == InvocationError::AMBIGUOUS_OVERLOAD);
    ILCPL_TEST_CHECK(ranked.m_bestCandidates.size() == 2 && ranked.m_rejected.size() == 2);
    assessed[1].m_scores[0] = {PREFERRED};
    ranked = rank_assessed_overloads(assessed);
    ILCPL_TEST_CHECK(ranked.selected() == 17);
    ILCPL_TEST_CHECK(rank_assessed_overloads({}).m_error == InvocationError::NO_VIABLE_OVERLOAD);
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
    ILCPL_TEST_CHECK(ambiguous.m_error == InvocationError::AMBIGUOUS_OVERLOAD);
    ILCPL_TEST_CHECK(ambiguous.m_bestCandidates.size() == 2);
    ILCPL_TEST_CHECK(invoke_overload(numeric, args).m_invocation.m_error ==
                     InvocationError::AMBIGUOUS_OVERLOAD);
    ILCPL_TEST_CHECK(g_calls == 0);
    args[0] = number(56.25L);
    ILCPL_TEST_CHECK(result_is(invoke_overload(numeric, args), 3));
    args[0] = number(static_cast<long double>(56.001));
    ILCPL_TEST_CHECK(result_is(invoke_overload(numeric, args), 3));
    ILCPL_TEST_CHECK(result_is(invoke_overload(std::array{i}, args), 1));
    ILCPL_TEST_CHECK(!resolve_overload(std::array{i}, args, {.m_bAllowLossy = false}));
    args[0] = number(std::int64_t{56}, {NumericCategory::INTEGER, {}, {}});
    ILCPL_TEST_CHECK(result_is(invoke_overload(numeric, args), 1));
    ILCPL_TEST_CHECK(result_is(invoke_overload(std::array{s, ll, i}, args), 1));
    ILCPL_TEST_CHECK(result_is(invoke_overload(std::array{i, ll, s}, args), 1));
    ILCPL_TEST_CHECK(resolve_overload(std::array{i, u}, args).m_error ==
                     InvocationError::AMBIGUOUS_OVERLOAD);
    args[0] = number(std::int64_t{56}, {NumericCategory::SIGNED_INTEGER,
                                        static_cast<unsigned>(sizeof(short) * CHAR_BIT), {}});
    ILCPL_TEST_CHECK(result_is(invoke_overload(std::array{i, s}, args), 2));
    args[0] = number(std::int64_t{56}, {NumericCategory::SIGNED_INTEGER,
                                        static_cast<unsigned>(sizeof(int) * CHAR_BIT), {}});
    ILCPL_TEST_CHECK(result_is(invoke_overload(std::array{ll, s}, args), 6));
    args[0] = number(56.0L, {NumericCategory::FLOATING_POINT,
                            static_cast<unsigned>(sizeof(double) * CHAR_BIT), {}});
    ILCPL_TEST_CHECK(result_is(invoke_overload(std::array{f, d, i}, args), 3));
    args[0] = number(56.0L, {NumericCategory::FLOATING_POINT, {}, {}});
    ILCPL_TEST_CHECK(resolve_overload(std::array{f, d}, args).m_error ==
                     InvocationError::AMBIGUOUS_OVERLOAD);
    args[0] = number(56.0L);
    CTypeNames names(catalog);
    const auto* short_type_ptr = names.find("signed short int");
    ILCPL_TEST_CHECK(short_type_ptr);
    auto cast = cast_native(short_type_ptr->id(), args[0]);
    ILCPL_TEST_CHECK(cast && std::get<CNumber>(*cast.m_value).m_preference.m_nativeType ==
                                 type_id<short>());
    args[0] = *cast.m_value;
    ILCPL_TEST_CHECK(result_is(invoke_overload(std::array{i, s, d}, args), 2));
    ILCPL_TEST_CHECK(!cast_native<short>(number(std::numeric_limits<std::uint64_t>::max())));
    ILCPL_TEST_CHECK(!cast_native<int>(text("56.0")));
    ILCPL_TEST_CHECK(!cast_native(type_id<void>(), args[0]));
    ILCPL_TEST_CHECK(!cast_native(type_id<int*>(), args[0]));
    ILCPL_TEST_CHECK(i.m_function.assessArgument(1, args[0]).m_error ==
                     ConversionError::INCOMPATIBLE);
    ILCPL_TEST_CHECK(cast_native(type_id<bool>(), BoundaryValue{true}));
    ILCPL_TEST_CHECK(cast_native(type_id<std::nullptr_t>(), BoundaryValue{CNull{}}));
    args[0] = text("56.");
    ILCPL_TEST_CHECK(result_is(invoke_overload(std::array{i, d, str}, args), 5));
    ILCPL_TEST_CHECK(result_is(invoke_overload(numeric, args), 1));
    args[0] = text("56.0");
    ILCPL_TEST_CHECK(result_is(invoke_overload(numeric, args), 3));
    args[0] = true;
    ILCPL_TEST_CHECK(result_is(invoke_overload(std::array{i, b}, args), 8));
    args[0] = text("bad");
    const auto no_match = resolve_overload(numeric, args);
    ILCPL_TEST_CHECK(no_match.m_error == InvocationError::NO_VIABLE_OVERLOAD &&
                     no_match.m_rejected.size() == 2);
    ILCPL_TEST_CHECK(no_match.m_rejected[0].m_argumentIndex == 0);
    ILCPL_TEST_CHECK(no_match.m_rejected[0].m_conversionError == ConversionError::INVALID_TEXT);
    ILCPL_TEST_CHECK(resolve_overload({}, args).m_error == InvocationError::NO_VIABLE_OVERLOAD);
    ILCPL_TEST_CHECK(resolve_overload(numeric, {}).m_rejected[0].m_error ==
                     InvocationError::WRONG_ARITY);
    const auto before = g_calls;
    const std::array<BoundaryValue, 2> two{
        number(std::int64_t{5}, {NumericCategory::INTEGER, {}, {}}),
        number(std::int64_t{6}, {NumericCategory::INTEGER, {}, {}})};
    const std::array crossed{COverloadCandidate{CFunction::bind<&left>(catalog)},
                             COverloadCandidate{CFunction::bind<&right>(catalog)}};
    ILCPL_TEST_CHECK(resolve_overload(crossed, two).m_error == InvocationError::AMBIGUOUS_OVERLOAD);
    ILCPL_TEST_CHECK(g_calls == before);
    const std::array<BoundaryValue, 1> defaults{number(std::int64_t{7})};
    const COverloadCandidate with_default{CFunction::bind<&sum>(catalog), defaults};
    ILCPL_TEST_CHECK(
        resolve_overload(std::array{i, with_default}, std::span{two}.first(1)).m_error ==
        InvocationError::AMBIGUOUS_OVERLOAD);
    ILCPL_TEST_CHECK(
        result_is(invoke_overload(std::array{with_default}, std::span{two}.first(1)), 12));
    ILCPL_TEST_CHECK(result_is(invoke_overload(std::array{i, with_default}, two), 11));
    const auto dominant = resolve_overload(std::array{s, d, i}, std::span{two}.first(1));
    ILCPL_TEST_CHECK(dominant.selected() == 2 && dominant.m_bestCandidates.size() == 1);
    const std::array<BoundaryValue, 2> all_defaults{two[0], two[1]};
    ILCPL_TEST_CHECK(result_is(
        invoke_overload(std::array{COverloadCandidate{with_default.m_function, all_defaults}}, {}),
        11));
    const std::array<BoundaryValue, 1> invalid_default{text("invalid")};
    const auto bad_default =
        resolve_overload(std::array{COverloadCandidate{with_default.m_function, invalid_default}},
                         std::span{two}.first(1));
    ILCPL_TEST_CHECK(!bad_default && bad_default.m_rejected[0].m_argumentIndex == 1);
    ILCPL_TEST_CHECK(
        resolve_overload(std::array{COverloadCandidate{i.m_function, all_defaults}}, args)
            .m_rejected[0]
            .m_error == InvocationError::WRONG_ARITY);
    ILCPL_TEST_CHECK(
        resolve_overload(
            std::array{i, COverloadCandidate{CFunction::bind<&same_parameters>(catalog)}},
            std::span{two}.first(1))
            .m_error == InvocationError::AMBIGUOUS_OVERLOAD);
    ILCPL_TEST_CHECK(result_is(
        invoke_overload(std::array{COverloadCandidate{CFunction::bind<&no_args>(catalog)}}, {}),
        13));
    std::pmr::monotonic_buffer_resource resource;
    const std::array<BoundaryValue, 1> string_default{std::pmr::string(120, 'x')};
    const std::array echo{
        COverloadCandidate{CFunction::bind<&echo_default>(catalog), string_default}};
    const auto echoed = invoke_overload(echo, {}, {}, &resource);
    ILCPL_TEST_CHECK(echoed &&
                     echoed.m_resolution.m_bestCandidates.get_allocator().resource() == &resource);
    ILCPL_TEST_CHECK(std::get<std::pmr::string>(*echoed.m_invocation.m_value) ==
                     std::get<std::pmr::string>(string_default[0]));
    ILCPL_TEST_CHECK(
        std::get<std::pmr::string>(*echoed.m_invocation.m_value).get_allocator().resource() ==
        &resource);
    const auto cast_string =
        cast_native(type_id<std::string_view>(), string_default[0], {}, &resource);
    ILCPL_TEST_CHECK(cast_string &&
                     std::get<std::pmr::string>(*cast_string.m_value).get_allocator().resource() ==
                         &resource);
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    const auto before_throw = g_calls;
    const auto thrown =
        invoke_overload(std::array{d, COverloadCandidate{CFunction::bind<&fails>(catalog)}},
                        std::span{two}.first(1));
    ILCPL_TEST_CHECK(thrown.m_resolution.selected() == 1 &&
                     thrown.m_invocation.m_error == InvocationError::NATIVE_EXCEPTION);
    ILCPL_TEST_CHECK(g_calls == before_throw + 1);
#endif
    return 0;
}
