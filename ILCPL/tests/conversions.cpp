#include <ilcpl/conversions.hpp>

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
            std::fprintf(stderr, "conversion check failed at %d: %s\n", __LINE__, #__VA_ARGS__);   \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

using namespace ilcpl;
static BoundaryValue number(NumericStorage storage, CNumericPreference preference = {}) {
    return CNumber{storage, preference};
}
static BoundaryValue text(const char* value) {
    return std::pmr::string(value);
}
enum class Behavior : unsigned { IDLE = 0, HUNTING = 8, FEEDING = 16 };
enum class Other : unsigned { FEEDING = 16 };

int main() {
    using R = ConversionRank;
    using E = ConversionError;
    CHECK(convert<int>(number(56.0L)).value == 56);
    CHECK(convert<int>(number(56.0L)).rank == R::PREFERRED);
    CHECK(convert<double>(number(56.0L)).rank == R::PREFERRED);
    CHECK(convert<int>(number(56.0L + 1.0L / 256)).value == 56);
    CHECK(convert<int>(number(-56.0L - 1.0L / 256)).value == -56);
    CHECK(convert<int>(number(56.0L + 1.0L / 256)).rank == R::ROUNDED);
    CHECK(convert<int>(number(56.004L)).error == E::FRACTIONAL);
    CHECK(convert<int>(number(std::nextafter(56.0L + 1.0L / 256, 57.0L))).error == E::FRACTIONAL);
    CHECK(convert<int>(number(56.001L), {.allow_lossy = false}).error == E::PRECISION_LOSS);
    CHECK(convert<int>(number(1.0L),
                       {.integer_tolerance = std::numeric_limits<long double>::quiet_NaN()})
              .error == E::INVALID_POLICY);
    CHECK(convert<signed char>(number(std::int64_t{127})).value == 127);
    CHECK(convert<signed char>(number(std::int64_t{128})).error == E::OUT_OF_RANGE);
    CHECK(convert<unsigned char>(number(std::uint64_t{256})).error == E::OUT_OF_RANGE);
    CHECK(convert<int>(number(56.001L), {.integer_tolerance = 0}).error == E::FRACTIONAL);
    CHECK(convert<int>(number(1.0L), {.integer_tolerance = -1}).error == E::INVALID_POLICY);
    CHECK(convert<int>(number(1.0L), {.integer_tolerance = 0.5L}).error == E::INVALID_POLICY);
    CHECK(convert<unsigned>(number(-1.0L)).error == E::OUT_OF_RANGE);
    CHECK(convert<std::int64_t>(number(-0x1p63L)).value ==
          std::numeric_limits<std::int64_t>::min());
    CHECK(convert<std::int64_t>(number(0x1p63L)).error == E::OUT_OF_RANGE);
    CHECK(convert<std::uint64_t>(number(0x1p64L)).error == E::OUT_OF_RANGE);
    CHECK(convert<std::uint64_t>(number(std::numeric_limits<std::uint64_t>::max())).value ==
          std::numeric_limits<std::uint64_t>::max());
    CHECK(convert<std::int64_t>(number(std::numeric_limits<std::uint64_t>::max())).error ==
          E::OUT_OF_RANGE);
    CHECK(convert<double>(number(std::numeric_limits<std::uint64_t>::max())).rank == R::LOSSY);
    CHECK(convert<double>(number(std::uint64_t{1} << 63)).rank == R::PREFERRED);
    CHECK(convert<double>(number(std::numeric_limits<std::uint64_t>::max()), {.allow_lossy = false})
              .error == E::PRECISION_LOSS);
    CHECK(convert<float>(number(std::numeric_limits<double>::max())).error == E::OUT_OF_RANGE);
    CHECK(convert<int>(number(std::numeric_limits<long double>::infinity())).error == E::NONFINITE);
    CHECK(convert<double>(number(std::numeric_limits<long double>::infinity())).error ==
          E::NONFINITE);
    CHECK(convert<double>(number(std::numeric_limits<long double>::infinity()),
                          {.allow_nonfinite = true}));
    CHECK(convert<int>(number(std::numeric_limits<long double>::quiet_NaN())).error ==
          E::NONFINITE);
    CHECK(convert<float>(number(0.1L)).rank == R::LOSSY);
    // Exercise signed/unsigned boundaries for integer transport, not just floats.
    CHECK(convert<unsigned>(number(std::int64_t{-1})).error == E::OUT_OF_RANGE);
    CHECK(convert<signed char>(number(std::int64_t{-128})).value == -128);
    CHECK(convert<signed char>(number(std::int64_t{-129})).error == E::OUT_OF_RANGE);
    CHECK(convert<double>(number(std::int64_t{-9007199254740992LL})).rank == R::PREFERRED);
    CHECK(convert<double>(number(std::int64_t{-9007199254740993LL})).rank == R::LOSSY);
    CHECK(convert<double>(number(std::int64_t{0})).value == 0.0);
    CHECK(convert<double>(number(std::numeric_limits<long double>::quiet_NaN()),
                          {.allow_nonfinite = true}));
    const CNumericPreference integral{NumericCategory::SIGNED_INTEGER, 32, {}};
    const CNumericPreference floating{NumericCategory::FLOATING_POINT, 64, {}};
    CHECK(convert<int>(number(std::int64_t{56}, integral)).rank <
          convert<double>(number(std::int64_t{56}, integral)).rank);
    CHECK(convert<double>(number(56.0L, floating)).rank <
          convert<int>(number(56.0L, floating)).rank);
    CHECK(convert<double>(number(56.0L, floating)).rank <
          convert<float>(number(56.0L, floating)).rank);
    CHECK(convert<int>(number(56.0L, {NumericCategory::UNSPECIFIED, {}, type_id<int>()})).rank <
          convert<double>(number(56.0L, {NumericCategory::UNSPECIFIED, {}, type_id<int>()})).rank);
    CHECK(convert<int>(text(" +56. ")).value == 56);
    CHECK(convert<int>(text("56.0")).error == E::INVALID_TEXT);
    CHECK(convert<int>(text("56e0")).error == E::INVALID_TEXT);
    CHECK(convert<double>(text("5.6e1")).value == 56);
    CHECK(convert<double>(text(".25")).value == 0.25);
    CHECK(convert<int>(text("56abc")).error == E::INVALID_TEXT);
    CHECK(convert<int>(text("1,234")).error == E::INVALID_TEXT);
    CHECK(convert<double>(text("0x1p2")).error == E::INVALID_TEXT);
    CHECK(convert<double>(text("nan")).error == E::INVALID_TEXT);
    CHECK(convert<int>(text("9999999999999999999999999")).error == E::OUT_OF_RANGE);
    CHECK(convert<std::uint64_t>(text("18446744073709551615")).value ==
          std::numeric_limits<std::uint64_t>::max());
    CHECK(convert<std::int64_t>(text("-9223372036854775808")).value ==
          std::numeric_limits<std::int64_t>::min());
    CHECK(convert<double>(text("1e99999")).error == E::OUT_OF_RANGE);
    CHECK(convert<double>(text("1e-99999")).error == E::OUT_OF_RANGE);
    CHECK(convert<double>(text("1e+")).error == E::INVALID_TEXT);
    CHECK(convert<double>(text(".")).error == E::INVALID_TEXT);
    CHECK(convert<int>(text("-0.")).value == 0);
    CHECK(convert<int>(text("-56.")).value == -56);
    CHECK(convert<std::int64_t>(text("-9223372036854775809")).error == E::OUT_OF_RANGE);
    CHECK(convert<unsigned>(text("-1")).error == E::OUT_OF_RANGE);
    CHECK(convert<double>(text("0e-100")).value == 0.0);
    CHECK(convert<int>(text(" \t\r\n")).error == E::INVALID_TEXT);
    CHECK(convert<double>(text("+")).error == E::INVALID_TEXT);
    const BoundaryValue string_value = std::pmr::string("56\0x", 4);
    CHECK(convert<std::string_view>(string_value).value == std::string_view("56\0x", 4));
    CHECK(convert<std::string_view>(string_value).rank == R::PREFERRED);
    CHECK(convert<int>(string_value).error == E::INVALID_TEXT);
    CHECK(convert<std::nullptr_t>(BoundaryValue{CNull{}}));
    CHECK(!convert<std::nullptr_t>(number(std::int64_t{0})));
    CHECK(convert<int>(text("56")).rank == R::PARSED);
    CHECK(convert<bool>(BoundaryValue{true}).value == true);
    CHECK(convert<bool>(number(std::int64_t{1})).value == true);
    CHECK(convert<bool>(text("false")).value == false);
    CHECK(convert<bool>(text("TRUE")).value == true);
    CHECK(convert<bool>(text("False")).value == false);
    CHECK(convert<bool>(text("yes")).error == E::INVALID_ENUM);
    CHECK(convert<bool>(number(0.001L)).error == E::INVALID_ENUM);
    CHECK(convert<bool>(number(std::int64_t{0})).value == false);
    CHECK(convert<bool>(number(std::int64_t{2})).error == E::INVALID_ENUM);
    CHECK(convert<int>(BoundaryValue{true}).error == E::INCOMPATIBLE);
    CHECK(convert<int>(BoundaryValue{CNull{}}).error == E::INCOMPATIBLE);
    const std::array entries{CEnumMember<Behavior>{Behavior::IDLE, "IDLE", "Idle"},
                             CEnumMember<Behavior>{Behavior::HUNTING, "HUNTING", "Hunting"},
                             CEnumMember<Behavior>{Behavior::FEEDING, "FEEDING", "Feeding"}};
    const CEnumDescriptor<Behavior> behavior{entries};
    CHECK(behavior.valid());
    CHECK(behavior.convert(text("Feeding")).value == Behavior::FEEDING);
    CHECK(behavior.convert(text("FEEDING")).value == Behavior::FEEDING);
    CHECK(behavior.convert(number(std::uint64_t{16})).value == Behavior::FEEDING);
    CHECK(behavior.convert(number(std::uint64_t{2})).error == E::INVALID_ENUM);
    CHECK(behavior.convert(number(15.999L)).error == E::INVALID_ENUM);
    CHECK(behavior.convert(CEnumerationValue{type_id<Other>(), std::uint64_t{16}}).error ==
          E::INCOMPATIBLE);
    CHECK(behavior.convert(CEnumerationValue{type_id<Behavior>(), std::uint64_t{16}}).rank ==
          R::PREFERRED);
    CHECK(behavior.name(Behavior::FEEDING) == "Feeding");
    CHECK(!behavior.name(static_cast<Behavior>(2)));
    CHECK(behavior.convert(BoundaryValue{CNull{}}).error == E::INCOMPATIBLE);
    CHECK(behavior.convert(text("Unknown")).error == E::INVALID_ENUM);
    CHECK(behavior.convert(text("Feeding"), {.integer_tolerance = -1}).error == E::INVALID_POLICY);
    const std::array aliases{CEnumMember<Behavior>{Behavior::IDLE, "IDLE", ""},
                             CEnumMember<Behavior>{Behavior::IDLE, "RESTING", "Resting"}};
    const CEnumDescriptor<Behavior> alias_descriptor{aliases};
    CHECK(alias_descriptor.valid());
    CHECK(alias_descriptor.name(Behavior::IDLE) == "IDLE");
    CHECK(alias_descriptor.convert(text("Resting")).value == Behavior::IDLE);
    const std::array unnamed{CEnumMember<Behavior>{Behavior::IDLE, "", ""}};
    CHECK(!CEnumDescriptor<Behavior>{unnamed}.valid());
    const std::array conflicts{CEnumMember<Behavior>{Behavior::IDLE, "SAME", "Idle"},
                               CEnumMember<Behavior>{Behavior::FEEDING, "FEEDING", "SAME"}};
    CHECK(!CEnumDescriptor<Behavior>{conflicts}.valid());
    CHECK(CEnumDescriptor<Behavior>{conflicts}.convert(text("SAME")).error == E::INVALID_ENUM);
    return 0;
}
