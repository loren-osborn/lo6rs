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
static BoundaryValue number(NumericStorage storage, NumericPreference preference = {}) {
    return Number{storage, preference};
}
static BoundaryValue text(const char* value) {
    return std::pmr::string(value);
}
enum class Behavior : unsigned { idle = 0, hunting = 8, feeding = 16 };
enum class Other : unsigned { feeding = 16 };

int main() {
    using R = ConversionRank;
    using E = ConversionError;
    CHECK(convert<int>(number(56.0L)).value == 56);
    CHECK(convert<int>(number(56.0L)).rank == R::preferred);
    CHECK(convert<double>(number(56.0L)).rank == R::preferred);
    CHECK(convert<int>(number(56.0L + 1.0L / 256)).value == 56);
    CHECK(convert<int>(number(-56.0L - 1.0L / 256)).value == -56);
    CHECK(convert<int>(number(56.0L + 1.0L / 256)).rank == R::rounded);
    CHECK(convert<int>(number(56.004L)).error == E::fractional);
    CHECK(convert<int>(number(std::nextafter(56.0L + 1.0L / 256, 57.0L))).error == E::fractional);
    CHECK(convert<int>(number(56.001L), {.allow_lossy = false}).error == E::precision_loss);
    CHECK(convert<int>(number(1.0L),
                       {.integer_tolerance = std::numeric_limits<long double>::quiet_NaN()})
              .error == E::invalid_policy);
    CHECK(convert<signed char>(number(std::int64_t{127})).value == 127);
    CHECK(convert<signed char>(number(std::int64_t{128})).error == E::out_of_range);
    CHECK(convert<unsigned char>(number(std::uint64_t{256})).error == E::out_of_range);
    CHECK(convert<int>(number(56.001L), {.integer_tolerance = 0}).error == E::fractional);
    CHECK(convert<int>(number(1.0L), {.integer_tolerance = -1}).error == E::invalid_policy);
    CHECK(convert<int>(number(1.0L), {.integer_tolerance = 0.5L}).error == E::invalid_policy);
    CHECK(convert<unsigned>(number(-1.0L)).error == E::out_of_range);
    CHECK(convert<std::int64_t>(number(-0x1p63L)).value ==
          std::numeric_limits<std::int64_t>::min());
    CHECK(convert<std::int64_t>(number(0x1p63L)).error == E::out_of_range);
    CHECK(convert<std::uint64_t>(number(0x1p64L)).error == E::out_of_range);
    CHECK(convert<std::uint64_t>(number(std::numeric_limits<std::uint64_t>::max())).value ==
          std::numeric_limits<std::uint64_t>::max());
    CHECK(convert<std::int64_t>(number(std::numeric_limits<std::uint64_t>::max())).error ==
          E::out_of_range);
    CHECK(convert<double>(number(std::numeric_limits<std::uint64_t>::max())).rank == R::lossy);
    CHECK(convert<double>(number(std::uint64_t{1} << 63)).rank == R::preferred);
    CHECK(convert<double>(number(std::numeric_limits<std::uint64_t>::max()), {.allow_lossy = false})
              .error == E::precision_loss);
    CHECK(convert<float>(number(std::numeric_limits<double>::max())).error == E::out_of_range);
    CHECK(convert<int>(number(std::numeric_limits<long double>::infinity())).error == E::nonfinite);
    CHECK(convert<double>(number(std::numeric_limits<long double>::infinity())).error ==
          E::nonfinite);
    CHECK(convert<double>(number(std::numeric_limits<long double>::infinity()),
                          {.allow_nonfinite = true}));
    CHECK(convert<int>(number(std::numeric_limits<long double>::quiet_NaN())).error ==
          E::nonfinite);
    CHECK(convert<float>(number(0.1L)).rank == R::lossy);
    // Exercise signed/unsigned boundaries for integer transport, not just floats.
    CHECK(convert<unsigned>(number(std::int64_t{-1})).error == E::out_of_range);
    CHECK(convert<signed char>(number(std::int64_t{-128})).value == -128);
    CHECK(convert<signed char>(number(std::int64_t{-129})).error == E::out_of_range);
    CHECK(convert<double>(number(std::int64_t{-9007199254740992LL})).rank == R::preferred);
    CHECK(convert<double>(number(std::int64_t{-9007199254740993LL})).rank == R::lossy);
    CHECK(convert<double>(number(std::int64_t{0})).value == 0.0);
    CHECK(convert<double>(number(std::numeric_limits<long double>::quiet_NaN()),
                          {.allow_nonfinite = true}));
    const NumericPreference integral{NumericCategory::signed_integer, 32, {}};
    const NumericPreference floating{NumericCategory::floating_point, 64, {}};
    CHECK(convert<int>(number(std::int64_t{56}, integral)).rank <
          convert<double>(number(std::int64_t{56}, integral)).rank);
    CHECK(convert<double>(number(56.0L, floating)).rank <
          convert<int>(number(56.0L, floating)).rank);
    CHECK(convert<double>(number(56.0L, floating)).rank <
          convert<float>(number(56.0L, floating)).rank);
    CHECK(convert<int>(number(56.0L, {NumericCategory::unspecified, {}, type_id<int>()})).rank <
          convert<double>(number(56.0L, {NumericCategory::unspecified, {}, type_id<int>()})).rank);
    CHECK(convert<int>(text(" +56. ")).value == 56);
    CHECK(convert<int>(text("56.0")).error == E::invalid_text);
    CHECK(convert<int>(text("56e0")).error == E::invalid_text);
    CHECK(convert<double>(text("5.6e1")).value == 56);
    CHECK(convert<double>(text(".25")).value == 0.25);
    CHECK(convert<int>(text("56abc")).error == E::invalid_text);
    CHECK(convert<int>(text("1,234")).error == E::invalid_text);
    CHECK(convert<double>(text("0x1p2")).error == E::invalid_text);
    CHECK(convert<double>(text("nan")).error == E::invalid_text);
    CHECK(convert<int>(text("9999999999999999999999999")).error == E::out_of_range);
    CHECK(convert<std::uint64_t>(text("18446744073709551615")).value ==
          std::numeric_limits<std::uint64_t>::max());
    CHECK(convert<std::int64_t>(text("-9223372036854775808")).value ==
          std::numeric_limits<std::int64_t>::min());
    CHECK(convert<double>(text("1e99999")).error == E::out_of_range);
    CHECK(convert<double>(text("1e-99999")).error == E::out_of_range);
    CHECK(convert<double>(text("1e+")).error == E::invalid_text);
    CHECK(convert<double>(text(".")).error == E::invalid_text);
    CHECK(convert<int>(text("-0.")).value == 0);
    CHECK(convert<int>(text("-56.")).value == -56);
    CHECK(convert<std::int64_t>(text("-9223372036854775809")).error == E::out_of_range);
    CHECK(convert<unsigned>(text("-1")).error == E::out_of_range);
    CHECK(convert<double>(text("0e-100")).value == 0.0);
    CHECK(convert<int>(text(" \t\r\n")).error == E::invalid_text);
    CHECK(convert<double>(text("+")).error == E::invalid_text);
    const BoundaryValue string_value = std::pmr::string("56\0x", 4);
    CHECK(convert<std::string_view>(string_value).value == std::string_view("56\0x", 4));
    CHECK(convert<std::string_view>(string_value).rank == R::preferred);
    CHECK(convert<int>(string_value).error == E::invalid_text);
    CHECK(convert<std::nullptr_t>(BoundaryValue{Null{}}));
    CHECK(!convert<std::nullptr_t>(number(std::int64_t{0})));
    CHECK(convert<int>(text("56")).rank == R::parsed);
    CHECK(convert<bool>(BoundaryValue{true}).value == true);
    CHECK(convert<bool>(number(std::int64_t{1})).value == true);
    CHECK(convert<bool>(text("false")).value == false);
    CHECK(convert<bool>(text("TRUE")).value == true);
    CHECK(convert<bool>(text("False")).value == false);
    CHECK(convert<bool>(text("yes")).error == E::invalid_enum);
    CHECK(convert<bool>(number(0.001L)).error == E::invalid_enum);
    CHECK(convert<bool>(number(std::int64_t{0})).value == false);
    CHECK(convert<bool>(number(std::int64_t{2})).error == E::invalid_enum);
    CHECK(convert<int>(BoundaryValue{true}).error == E::incompatible);
    CHECK(convert<int>(BoundaryValue{Null{}}).error == E::incompatible);
    const std::array entries{EnumMember<Behavior>{Behavior::idle, "IDLE", "Idle"},
                             EnumMember<Behavior>{Behavior::hunting, "HUNTING", "Hunting"},
                             EnumMember<Behavior>{Behavior::feeding, "FEEDING", "Feeding"}};
    const EnumDescriptor<Behavior> behavior{entries};
    CHECK(behavior.valid());
    CHECK(behavior.convert(text("Feeding")).value == Behavior::feeding);
    CHECK(behavior.convert(text("FEEDING")).value == Behavior::feeding);
    CHECK(behavior.convert(number(std::uint64_t{16})).value == Behavior::feeding);
    CHECK(behavior.convert(number(std::uint64_t{2})).error == E::invalid_enum);
    CHECK(behavior.convert(number(15.999L)).error == E::invalid_enum);
    CHECK(behavior.convert(EnumerationValue{type_id<Other>(), std::uint64_t{16}}).error ==
          E::incompatible);
    CHECK(behavior.convert(EnumerationValue{type_id<Behavior>(), std::uint64_t{16}}).rank ==
          R::preferred);
    CHECK(behavior.name(Behavior::feeding) == "Feeding");
    CHECK(!behavior.name(static_cast<Behavior>(2)));
    CHECK(behavior.convert(BoundaryValue{Null{}}).error == E::incompatible);
    CHECK(behavior.convert(text("Unknown")).error == E::invalid_enum);
    CHECK(behavior.convert(text("Feeding"), {.integer_tolerance = -1}).error == E::invalid_policy);
    const std::array aliases{EnumMember<Behavior>{Behavior::idle, "IDLE", ""},
                             EnumMember<Behavior>{Behavior::idle, "RESTING", "Resting"}};
    const EnumDescriptor<Behavior> alias_descriptor{aliases};
    CHECK(alias_descriptor.valid());
    CHECK(alias_descriptor.name(Behavior::idle) == "IDLE");
    CHECK(alias_descriptor.convert(text("Resting")).value == Behavior::idle);
    const std::array unnamed{EnumMember<Behavior>{Behavior::idle, "", ""}};
    CHECK(!EnumDescriptor<Behavior>{unnamed}.valid());
    const std::array conflicts{EnumMember<Behavior>{Behavior::idle, "SAME", "Idle"},
                               EnumMember<Behavior>{Behavior::feeding, "FEEDING", "SAME"}};
    CHECK(!EnumDescriptor<Behavior>{conflicts}.valid());
    CHECK(EnumDescriptor<Behavior>{conflicts}.convert(text("SAME")).error == E::invalid_enum);
    return 0;
}
