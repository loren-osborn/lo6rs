#include <ilcpl/boundary_value.hpp>

#include <cmath>
#include <cstdio>
#include <limits>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif

#define ILCPL_TEST_CHECK(condition)                                                                \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "boundary value check failed: %s\n", #condition);                 \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

// Simulate two bindings without introducing language-specific core code.
struct CSingleCategoryBinding {
    ilcpl::CNumericCapabilities m_capabilities{};
    ilcpl::CNumber number(double value) const {
        return m_capabilities.describe(ilcpl::NumericStorage{static_cast<long double>(value)},
                                       ilcpl::NumericCategory::UNSPECIFIED, 64);
    }
};

struct CDistinctCategoryBinding {
    ilcpl::CNumericCapabilities m_capabilities{true, true, true, true};
    ilcpl::CNumber number(double value) const {
        return m_capabilities.describe(ilcpl::NumericStorage{static_cast<long double>(value)},
                                       ilcpl::NumericCategory::FLOATING_POINT, 64);
    }
    ilcpl::CNumber integer(std::int64_t value) const {
        return m_capabilities.describe(ilcpl::NumericStorage{value},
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
    ILCPL_TEST_CHECK(a.m_storage == b.m_storage);
    ILCPL_TEST_CHECK(a.m_preference.m_category == NumericCategory::UNSPECIFIED);
    ILCPL_TEST_CHECK(!a.m_preference.m_widthBits);
    ILCPL_TEST_CHECK(b.m_preference.m_category == NumericCategory::FLOATING_POINT);
    ILCPL_TEST_CHECK(b.m_preference.m_widthBits == 64);
    const auto transported_integer =
        distinct.m_capabilities.describe(NumericStorage{56.0L}, NumericCategory::INTEGER, 32);
    ILCPL_TEST_CHECK(transported_integer.m_storage == a.m_storage);
    ILCPL_TEST_CHECK(transported_integer.m_preference.m_category == NumericCategory::INTEGER);
    ILCPL_TEST_CHECK(transported_integer.m_preference.m_widthBits == 32);
    ILCPL_TEST_CHECK(
        single.m_capabilities
            .describe(NumericStorage{std::int64_t{56}}, NumericCategory::SIGNED_INTEGER, 64)
            .m_preference.m_category == NumericCategory::UNSPECIFIED);
    const auto c = distinct.integer(std::numeric_limits<std::int64_t>::min());
    ILCPL_TEST_CHECK(c.m_preference.m_category == NumericCategory::SIGNED_INTEGER);
    ILCPL_TEST_CHECK(c.m_preference.m_widthBits == 64);
    ILCPL_TEST_CHECK(std::get_if<std::int64_t>(&c.m_storage));
    ILCPL_TEST_CHECK(*std::get_if<std::int64_t>(&c.m_storage) ==
                     std::numeric_limits<std::int64_t>::min());
    const auto u =
        distinct.m_capabilities.describe(NumericStorage{std::numeric_limits<std::uint64_t>::max()},
                                         NumericCategory::UNSIGNED_INTEGER, 64);
    ILCPL_TEST_CHECK(u.m_preference.m_category == NumericCategory::UNSIGNED_INTEGER);
    ILCPL_TEST_CHECK(*std::get_if<std::uint64_t>(&u.m_storage) ==
                     std::numeric_limits<std::uint64_t>::max());
    CNumericCapabilities no_width{true, false, false, false};
    const auto integral =
        no_width.describe(NumericStorage{std::int64_t{5}}, NumericCategory::SIGNED_INTEGER, 16);
    ILCPL_TEST_CHECK(integral.m_preference.m_category == NumericCategory::INTEGER);
    ILCPL_TEST_CHECK(!integral.m_preference.m_widthBits);
    ILCPL_TEST_CHECK(
        no_width.describe(NumericStorage{std::uint64_t{5}}, NumericCategory::UNSIGNED_INTEGER, 32)
            .m_preference.m_category == NumericCategory::INTEGER);
    ILCPL_TEST_CHECK(
        !distinct.m_capabilities.describe(NumericStorage{1.25L}, NumericCategory::FLOATING_POINT)
             .m_preference.m_widthBits);
    const auto negative_zero = single.number(-0.0);
    ILCPL_TEST_CHECK(std::signbit(*std::get_if<long double>(&negative_zero.m_storage)));
    const auto inf = single.number(std::numeric_limits<double>::infinity());
    ILCPL_TEST_CHECK(std::isinf(*std::get_if<long double>(&inf.m_storage)));
    const auto nan = single.number(std::numeric_limits<double>::quiet_NaN());
    ILCPL_TEST_CHECK(std::isnan(*std::get_if<long double>(&nan.m_storage)));
    ILCPL_TEST_CHECK(!a.m_preference.m_nativeType);
    auto typed = a;
    typed.m_preference.m_nativeType = type_id<double>();
    ILCPL_TEST_CHECK(typed.m_preference.m_nativeType == type_id<double>());
    ILCPL_TEST_CHECK(typed.m_storage == a.m_storage);
    BoundaryValue null = CNull{};
    BoundaryValue boolean = false;
    ILCPL_TEST_CHECK(std::holds_alternative<CNull>(null));
    ILCPL_TEST_CHECK(std::holds_alternative<bool>(boolean));
    ILCPL_TEST_CHECK(!std::holds_alternative<CNumber>(boolean));
    BoundaryValue text = std::pmr::string("a\0b", 3);
    ILCPL_TEST_CHECK(std::get_if<std::pmr::string>(&text)->size() == 3);
    ILCPL_TEST_CHECK(std::get_if<std::pmr::string>(&text)->at(1) == '\0');
    BoundaryValue number = u;
    ILCPL_TEST_CHECK(std::get_if<CNumber>(&number)->m_storage == u.m_storage);
    BoundaryValue enumeration = CEnumerationValue{type_id<Positioned>(), std::uint64_t{16}};
    const auto* e_ptr = std::get_if<CEnumerationValue>(&enumeration);
    ILCPL_TEST_CHECK(e_ptr && e_ptr->m_type == type_id<Positioned>());
    ILCPL_TEST_CHECK(*std::get_if<std::uint64_t>(&e_ptr->m_value) == 16);
    return 0;
}
