#include <ilcpl/conversions.hpp>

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
            std::fprintf(stderr, "conversion check failed at %d: %s\n", __LINE__, #__VA_ARGS__);   \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

using namespace ilcpl;
static BoundaryValue number(NumericStorage storage, CNumericPreference preference = {}) {
    return CNumber{storage, preference};
}
static BoundaryValue text(const char* value_ptr) {
    return std::pmr::string(value_ptr);
}
enum class Behavior : unsigned { IDLE = 0, HUNTING = 8, FEEDING = 16 };
enum class Other : unsigned { FEEDING = 16 };

int main() {
    using R = ConversionRank;
    using E = ConversionError;
    ILCPL_TEST_CHECK(convert<int>(number(56.0L)).m_value == 56);
    ILCPL_TEST_CHECK(convert<int>(number(56.0L)).m_rank == R::PREFERRED);
    ILCPL_TEST_CHECK(convert<double>(number(56.0L)).m_rank == R::PREFERRED);
    ILCPL_TEST_CHECK(convert<int>(number(56.0L + 1.0L / 256)).m_value == 56);
    ILCPL_TEST_CHECK(convert<int>(number(-56.0L - 1.0L / 256)).m_value == -56);
    ILCPL_TEST_CHECK(convert<int>(number(56.0L + 1.0L / 256)).m_rank == R::ROUNDED);
    ILCPL_TEST_CHECK(convert<int>(number(56.004L)).m_error == E::FRACTIONAL);
    ILCPL_TEST_CHECK(convert<int>(number(std::nextafter(56.0L + 1.0L / 256, 57.0L))).m_error ==
                     E::FRACTIONAL);
    ILCPL_TEST_CHECK(convert<int>(number(56.001L), {.m_bAllowLossy = false}).m_error ==
                     E::PRECISION_LOSS);
    ILCPL_TEST_CHECK(convert<int>(number(1.0L), {.m_integerTolerance =
                                                     std::numeric_limits<long double>::quiet_NaN()})
                         .m_error == E::INVALID_POLICY);
    ILCPL_TEST_CHECK(convert<signed char>(number(std::int64_t{127})).m_value == 127);
    ILCPL_TEST_CHECK(convert<signed char>(number(std::int64_t{128})).m_error == E::OUT_OF_RANGE);
    ILCPL_TEST_CHECK(convert<unsigned char>(number(std::uint64_t{256})).m_error == E::OUT_OF_RANGE);
    ILCPL_TEST_CHECK(convert<int>(number(56.001L), {.m_integerTolerance = 0}).m_error ==
                     E::FRACTIONAL);
    ILCPL_TEST_CHECK(convert<int>(number(1.0L), {.m_integerTolerance = -1}).m_error ==
                     E::INVALID_POLICY);
    ILCPL_TEST_CHECK(convert<int>(number(1.0L), {.m_integerTolerance = 0.5L}).m_error ==
                     E::INVALID_POLICY);
    ILCPL_TEST_CHECK(convert<unsigned>(number(-1.0L)).m_error == E::OUT_OF_RANGE);
    ILCPL_TEST_CHECK(convert<std::int64_t>(number(-0x1p63L)).m_value ==
                     std::numeric_limits<std::int64_t>::min());
    ILCPL_TEST_CHECK(convert<std::int64_t>(number(0x1p63L)).m_error == E::OUT_OF_RANGE);
    ILCPL_TEST_CHECK(convert<std::uint64_t>(number(0x1p64L)).m_error == E::OUT_OF_RANGE);
    ILCPL_TEST_CHECK(
        convert<std::uint64_t>(number(std::numeric_limits<std::uint64_t>::max())).m_value ==
        std::numeric_limits<std::uint64_t>::max());
    ILCPL_TEST_CHECK(
        convert<std::int64_t>(number(std::numeric_limits<std::uint64_t>::max())).m_error ==
        E::OUT_OF_RANGE);
    ILCPL_TEST_CHECK(convert<double>(number(std::numeric_limits<std::uint64_t>::max())).m_rank ==
                     R::LOSSY);
    ILCPL_TEST_CHECK(convert<double>(number(std::uint64_t{1} << 63)).m_rank == R::PREFERRED);
    ILCPL_TEST_CHECK(
        convert<double>(number(std::numeric_limits<std::uint64_t>::max()), {.m_bAllowLossy = false})
            .m_error == E::PRECISION_LOSS);
    ILCPL_TEST_CHECK(convert<float>(number(std::numeric_limits<double>::max())).m_error ==
                     E::OUT_OF_RANGE);
    ILCPL_TEST_CHECK(convert<int>(number(std::numeric_limits<long double>::infinity())).m_error ==
                     E::NONFINITE);
    ILCPL_TEST_CHECK(
        convert<double>(number(std::numeric_limits<long double>::infinity())).m_error ==
        E::NONFINITE);
    ILCPL_TEST_CHECK(convert<double>(number(std::numeric_limits<long double>::infinity()),
                                     {.m_bAllowNonfinite = true}));
    ILCPL_TEST_CHECK(convert<int>(number(std::numeric_limits<long double>::quiet_NaN())).m_error ==
                     E::NONFINITE);
    ILCPL_TEST_CHECK(convert<float>(number(0.1L)).m_rank == R::LOSSY);
    // Exercise signed/unsigned boundaries for integer transport, not just floats.
    ILCPL_TEST_CHECK(convert<unsigned>(number(std::int64_t{-1})).m_error == E::OUT_OF_RANGE);
    ILCPL_TEST_CHECK(convert<signed char>(number(std::int64_t{-128})).m_value == -128);
    ILCPL_TEST_CHECK(convert<signed char>(number(std::int64_t{-129})).m_error == E::OUT_OF_RANGE);
    ILCPL_TEST_CHECK(convert<double>(number(std::int64_t{-9007199254740992LL})).m_rank ==
                     R::PREFERRED);
    ILCPL_TEST_CHECK(convert<double>(number(std::int64_t{-9007199254740993LL})).m_rank == R::LOSSY);
    ILCPL_TEST_CHECK(convert<double>(number(std::int64_t{0})).m_value == 0.0);
    ILCPL_TEST_CHECK(convert<double>(number(std::numeric_limits<long double>::quiet_NaN()),
                                     {.m_bAllowNonfinite = true}));
    const CNumericPreference integral{NumericCategory::SIGNED_INTEGER, 32, {}};
    const CNumericPreference floating{NumericCategory::FLOATING_POINT, 64, {}};
    ILCPL_TEST_CHECK(convert<int>(number(std::int64_t{56}, integral)).m_rank <
                     convert<double>(number(std::int64_t{56}, integral)).m_rank);
    ILCPL_TEST_CHECK(convert<double>(number(56.0L, floating)).m_rank <
                     convert<int>(number(56.0L, floating)).m_rank);
    ILCPL_TEST_CHECK(convert<double>(number(56.0L, floating)).m_rank <
                     convert<float>(number(56.0L, floating)).m_rank);
    ILCPL_TEST_CHECK(
        convert<int>(number(56.0L, {NumericCategory::UNSPECIFIED, {}, type_id<int>()})).m_rank <
        convert<double>(number(56.0L, {NumericCategory::UNSPECIFIED, {}, type_id<int>()})).m_rank);
    ILCPL_TEST_CHECK(convert<int>(text(" +56. ")).m_value == 56);
    ILCPL_TEST_CHECK(convert<int>(text("56.0")).m_error == E::INVALID_TEXT);
    ILCPL_TEST_CHECK(convert<int>(text("56e0")).m_error == E::INVALID_TEXT);
    ILCPL_TEST_CHECK(convert<double>(text("5.6e1")).m_value == 56);
    ILCPL_TEST_CHECK(convert<double>(text(".25")).m_value == 0.25);
    ILCPL_TEST_CHECK(convert<int>(text("56abc")).m_error == E::INVALID_TEXT);
    ILCPL_TEST_CHECK(convert<int>(text("1,234")).m_error == E::INVALID_TEXT);
    ILCPL_TEST_CHECK(convert<double>(text("0x1p2")).m_error == E::INVALID_TEXT);
    ILCPL_TEST_CHECK(convert<double>(text("nan")).m_error == E::INVALID_TEXT);
    ILCPL_TEST_CHECK(convert<int>(text("9999999999999999999999999")).m_error == E::OUT_OF_RANGE);
    ILCPL_TEST_CHECK(convert<std::uint64_t>(text("18446744073709551615")).m_value ==
                     std::numeric_limits<std::uint64_t>::max());
    ILCPL_TEST_CHECK(convert<std::int64_t>(text("-9223372036854775808")).m_value ==
                     std::numeric_limits<std::int64_t>::min());
    ILCPL_TEST_CHECK(convert<double>(text("1e99999")).m_error == E::OUT_OF_RANGE);
    ILCPL_TEST_CHECK(convert<double>(text("1e-99999")).m_error == E::OUT_OF_RANGE);
    ILCPL_TEST_CHECK(convert<double>(text("1e+")).m_error == E::INVALID_TEXT);
    ILCPL_TEST_CHECK(convert<double>(text(".")).m_error == E::INVALID_TEXT);
    ILCPL_TEST_CHECK(convert<int>(text("-0.")).m_value == 0);
    ILCPL_TEST_CHECK(convert<int>(text("-56.")).m_value == -56);
    ILCPL_TEST_CHECK(convert<std::int64_t>(text("-9223372036854775809")).m_error ==
                     E::OUT_OF_RANGE);
    ILCPL_TEST_CHECK(convert<unsigned>(text("-1")).m_error == E::OUT_OF_RANGE);
    ILCPL_TEST_CHECK(convert<double>(text("0e-100")).m_value == 0.0);
    ILCPL_TEST_CHECK(convert<int>(text(" \t\r\n")).m_error == E::INVALID_TEXT);
    ILCPL_TEST_CHECK(convert<double>(text("+")).m_error == E::INVALID_TEXT);
    const BoundaryValue string_value = std::pmr::string("56\0x", 4);
    ILCPL_TEST_CHECK(convert<std::string_view>(string_value).m_value ==
                     std::string_view("56\0x", 4));
    ILCPL_TEST_CHECK(convert<std::string_view>(string_value).m_rank == R::PREFERRED);
    ILCPL_TEST_CHECK(convert<int>(string_value).m_error == E::INVALID_TEXT);
    ILCPL_TEST_CHECK(convert<std::nullptr_t>(BoundaryValue{CNull{}}));
    ILCPL_TEST_CHECK(!convert<std::nullptr_t>(number(std::int64_t{0})));
    ILCPL_TEST_CHECK(convert<int>(text("56")).m_rank == R::PARSED);
    ILCPL_TEST_CHECK(convert<bool>(BoundaryValue{true}).m_value == true);
    ILCPL_TEST_CHECK(convert<bool>(number(std::int64_t{1})).m_value == true);
    ILCPL_TEST_CHECK(convert<bool>(text("false")).m_value == false);
    ILCPL_TEST_CHECK(convert<bool>(text("TRUE")).m_value == true);
    ILCPL_TEST_CHECK(convert<bool>(text("False")).m_value == false);
    ILCPL_TEST_CHECK(convert<bool>(text("yes")).m_error == E::INVALID_ENUM);
    ILCPL_TEST_CHECK(convert<bool>(number(0.001L)).m_error == E::INVALID_ENUM);
    ILCPL_TEST_CHECK(convert<bool>(number(std::int64_t{0})).m_value == false);
    ILCPL_TEST_CHECK(convert<bool>(number(std::int64_t{2})).m_error == E::INVALID_ENUM);
    ILCPL_TEST_CHECK(convert<int>(BoundaryValue{true}).m_error == E::INCOMPATIBLE);
    ILCPL_TEST_CHECK(convert<int>(BoundaryValue{CNull{}}).m_error == E::INCOMPATIBLE);
    const std::array entries{CEnumMember<Behavior>{Behavior::IDLE, "IDLE", "Idle"},
                             CEnumMember<Behavior>{Behavior::HUNTING, "HUNTING", "Hunting"},
                             CEnumMember<Behavior>{Behavior::FEEDING, "FEEDING", "Feeding"}};
    const CEnumDescriptor<Behavior> behavior{entries};
    ILCPL_TEST_CHECK(behavior.valid());
    ILCPL_TEST_CHECK(behavior.convert(text("Feeding")).m_value == Behavior::FEEDING);
    ILCPL_TEST_CHECK(behavior.convert(text("FEEDING")).m_value == Behavior::FEEDING);
    ILCPL_TEST_CHECK(behavior.convert(number(std::uint64_t{16})).m_value == Behavior::FEEDING);
    ILCPL_TEST_CHECK(behavior.convert(number(std::uint64_t{2})).m_error == E::INVALID_ENUM);
    ILCPL_TEST_CHECK(behavior.convert(number(15.999L)).m_error == E::INVALID_ENUM);
    ILCPL_TEST_CHECK(
        behavior.convert(CEnumerationValue{type_id<Other>(), std::uint64_t{16}}).m_error ==
        E::INCOMPATIBLE);
    ILCPL_TEST_CHECK(
        behavior.convert(CEnumerationValue{type_id<Behavior>(), std::uint64_t{16}}).m_rank ==
        R::PREFERRED);
    ILCPL_TEST_CHECK(behavior.name(Behavior::FEEDING) == "Feeding");
    ILCPL_TEST_CHECK(!behavior.name(static_cast<Behavior>(2)));
    ILCPL_TEST_CHECK(behavior.convert(BoundaryValue{CNull{}}).m_error == E::INCOMPATIBLE);
    ILCPL_TEST_CHECK(behavior.convert(text("Unknown")).m_error == E::INVALID_ENUM);
    ILCPL_TEST_CHECK(behavior.convert(text("Feeding"), {.m_integerTolerance = -1}).m_error ==
                     E::INVALID_POLICY);
    const std::array aliases{CEnumMember<Behavior>{Behavior::IDLE, "IDLE", ""},
                             CEnumMember<Behavior>{Behavior::IDLE, "RESTING", "Resting"}};
    const CEnumDescriptor<Behavior> alias_descriptor{aliases};
    ILCPL_TEST_CHECK(alias_descriptor.valid());
    ILCPL_TEST_CHECK(alias_descriptor.name(Behavior::IDLE) == "IDLE");
    ILCPL_TEST_CHECK(alias_descriptor.convert(text("Resting")).m_value == Behavior::IDLE);
    const std::array unnamed{CEnumMember<Behavior>{Behavior::IDLE, "", ""}};
    ILCPL_TEST_CHECK(!CEnumDescriptor<Behavior>{unnamed}.valid());
    const std::array conflicts{CEnumMember<Behavior>{Behavior::IDLE, "SAME", "Idle"},
                               CEnumMember<Behavior>{Behavior::FEEDING, "FEEDING", "SAME"}};
    ILCPL_TEST_CHECK(!CEnumDescriptor<Behavior>{conflicts}.valid());
    ILCPL_TEST_CHECK(CEnumDescriptor<Behavior>{conflicts}.convert(text("SAME")).m_error ==
                     E::INVALID_ENUM);
    // Test the failure paths of existing conversions, including underflow to zero.
    const auto tiny = static_cast<long double>(std::numeric_limits<double>::min());
    if (tiny < static_cast<long double>(std::numeric_limits<float>::denorm_min()) / 2)
        ILCPL_TEST_CHECK(convert<float>(number(tiny)).m_error == E::OUT_OF_RANGE);
    ILCPL_TEST_CHECK(convert<float>(number(0.1L), {.m_bAllowLossy = false}).m_error ==
                     E::PRECISION_LOSS);
    ILCPL_TEST_CHECK(convert<double>(text("-0.5e+1")).m_value == -5);
    ILCPL_TEST_CHECK(convert<double>(text("0e+2")).m_value == 0);
    ILCPL_TEST_CHECK(convert<double>(text("1e")).m_error == E::INVALID_TEXT);
    ILCPL_TEST_CHECK(convert<double>(text("  ")).m_error == E::INVALID_TEXT);
    ILCPL_TEST_CHECK(convert<unsigned>(text("-0")).m_value == 0);
    ILCPL_TEST_CHECK(convert<unsigned char>(text("256")).m_error == E::OUT_OF_RANGE);
    for (const char* spelling : {"true", "TRUE", "True"})
        ILCPL_TEST_CHECK(convert<bool>(text(spelling)).m_value == true);
    for (const char* spelling : {"false", "FALSE", "False"})
        ILCPL_TEST_CHECK(convert<bool>(text(spelling)).m_value == false);
    for (const char* spelling : {"", "1", "tRuE", " true "})
        ILCPL_TEST_CHECK(convert<bool>(text(spelling)).m_error == E::INVALID_ENUM);
    ILCPL_TEST_CHECK(convert<bool>(number(std::uint64_t{1})).m_value == true);
    ILCPL_TEST_CHECK(convert<bool>(number(-1.0L)).m_error == E::INVALID_ENUM);
    ILCPL_TEST_CHECK(convert<bool>(number(0.0L)).m_value == false);
    ILCPL_TEST_CHECK(convert<bool>(BoundaryValue{CNull{}}).m_error == E::INCOMPATIBLE);
    ILCPL_TEST_CHECK(!convert<std::string_view>(BoundaryValue{CNull{}}));
    ILCPL_TEST_CHECK(behavior.convert(text("")).m_error == E::INVALID_ENUM);
    ILCPL_TEST_CHECK(!CEnumDescriptor<Behavior>{conflicts}.name(Behavior::IDLE));
    ILCPL_TEST_CHECK(behavior.convert(CEnumerationValue{type_id<Behavior>(), std::int64_t{-1}})
                         .m_error == E::INVALID_ENUM);
    return 0;
}
