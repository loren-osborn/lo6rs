#include <ilcpl/boundary_value.hpp>

#include <cmath>
#include <cstdio>
#include <limits>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "boundary value check failed: %s\n", #condition);                 \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

// Simulate two bindings without introducing language-specific core code.
struct CSingleCategoryBinding {
    ilcpl::CNumericCapabilities capabilities{};
    ilcpl::CNumber number(double value) const {
        return capabilities.describe(ilcpl::NumericStorage{static_cast<long double>(value)},
                                     ilcpl::NumericCategory::UNSPECIFIED, 64);
    }
};

struct CDistinctCategoryBinding {
    ilcpl::CNumericCapabilities capabilities{true, true, true, true};
    ilcpl::CNumber number(double value) const {
        return capabilities.describe(ilcpl::NumericStorage{static_cast<long double>(value)},
                                     ilcpl::NumericCategory::FLOATING_POINT, 64);
    }
    ilcpl::CNumber integer(std::int64_t value) const {
        return capabilities.describe(ilcpl::NumericStorage{value},
                                     ilcpl::NumericCategory::SIGNED_INTEGER, 64);
    }
};

enum class Positioned : unsigned { FEEDING = 16 };

int main() {
    using namespace ilcpl;
    CSingleCategoryBinding single;
    CDistinctCategoryBinding distinct;
    const auto a = single.number(56.0);
    const auto b = distinct.number(56.0);
    CHECK(a.storage == b.storage);
    CHECK(a.preference.category == NumericCategory::UNSPECIFIED);
    CHECK(!a.preference.width_bits);
    CHECK(b.preference.category == NumericCategory::FLOATING_POINT);
    CHECK(b.preference.width_bits == 64);
    const auto transported_integer =
        distinct.capabilities.describe(NumericStorage{56.0L}, NumericCategory::INTEGER, 32);
    CHECK(transported_integer.storage == a.storage);
    CHECK(transported_integer.preference.category == NumericCategory::INTEGER);
    CHECK(transported_integer.preference.width_bits == 32);
    CHECK(single.capabilities
              .describe(NumericStorage{std::int64_t{56}}, NumericCategory::SIGNED_INTEGER, 64)
              .preference.category == NumericCategory::UNSPECIFIED);
    const auto c = distinct.integer(std::numeric_limits<std::int64_t>::min());
    CHECK(c.preference.category == NumericCategory::SIGNED_INTEGER);
    CHECK(c.preference.width_bits == 64);
    CHECK(std::get_if<std::int64_t>(&c.storage));
    CHECK(*std::get_if<std::int64_t>(&c.storage) == std::numeric_limits<std::int64_t>::min());
    const auto u =
        distinct.capabilities.describe(NumericStorage{std::numeric_limits<std::uint64_t>::max()},
                                       NumericCategory::UNSIGNED_INTEGER, 64);
    CHECK(u.preference.category == NumericCategory::UNSIGNED_INTEGER);
    CHECK(*std::get_if<std::uint64_t>(&u.storage) == std::numeric_limits<std::uint64_t>::max());
    CNumericCapabilities no_width{true, false, false, false};
    const auto integral =
        no_width.describe(NumericStorage{std::int64_t{5}}, NumericCategory::SIGNED_INTEGER, 16);
    CHECK(integral.preference.category == NumericCategory::INTEGER);
    CHECK(!integral.preference.width_bits);
    CHECK(no_width.describe(NumericStorage{std::uint64_t{5}}, NumericCategory::UNSIGNED_INTEGER, 32)
              .preference.category == NumericCategory::INTEGER);
    CHECK(!distinct.capabilities.describe(NumericStorage{1.25L}, NumericCategory::FLOATING_POINT)
               .preference.width_bits);
    const auto negative_zero = single.number(-0.0);
    CHECK(std::signbit(*std::get_if<long double>(&negative_zero.storage)));
    const auto inf = single.number(std::numeric_limits<double>::infinity());
    CHECK(std::isinf(*std::get_if<long double>(&inf.storage)));
    const auto nan = single.number(std::numeric_limits<double>::quiet_NaN());
    CHECK(std::isnan(*std::get_if<long double>(&nan.storage)));
    CHECK(!a.preference.native_type);
    auto typed = a;
    typed.preference.native_type = type_id<double>();
    CHECK(typed.preference.native_type == type_id<double>());
    CHECK(typed.storage == a.storage);
    BoundaryValue null = CNull{};
    BoundaryValue boolean = false;
    CHECK(std::holds_alternative<CNull>(null));
    CHECK(std::holds_alternative<bool>(boolean));
    CHECK(!std::holds_alternative<CNumber>(boolean));
    BoundaryValue text = std::pmr::string("a\0b", 3);
    CHECK(std::get_if<std::pmr::string>(&text)->size() == 3);
    CHECK(std::get_if<std::pmr::string>(&text)->at(1) == '\0');
    BoundaryValue number = u;
    CHECK(std::get_if<CNumber>(&number)->storage == u.storage);
    BoundaryValue enumeration = CEnumerationValue{type_id<Positioned>(), std::uint64_t{16}};
    const auto* e = std::get_if<CEnumerationValue>(&enumeration);
    CHECK(e && e->type == type_id<Positioned>());
    CHECK(*std::get_if<std::uint64_t>(&e->value) == 16);
    return 0;
}
