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
    CHECK(a.m_storage == b.m_storage);
    CHECK(a.m_preference.m_category == NumericCategory::UNSPECIFIED);
    CHECK(!a.m_preference.m_widthBits);
    CHECK(b.m_preference.m_category == NumericCategory::FLOATING_POINT);
    CHECK(b.m_preference.m_widthBits == 64);
    const auto transported_integer =
        distinct.m_capabilities.describe(NumericStorage{56.0L}, NumericCategory::INTEGER, 32);
    CHECK(transported_integer.m_storage == a.m_storage);
    CHECK(transported_integer.m_preference.m_category == NumericCategory::INTEGER);
    CHECK(transported_integer.m_preference.m_widthBits == 32);
    CHECK(single.m_capabilities
              .describe(NumericStorage{std::int64_t{56}}, NumericCategory::SIGNED_INTEGER, 64)
              .m_preference.m_category == NumericCategory::UNSPECIFIED);
    const auto c = distinct.integer(std::numeric_limits<std::int64_t>::min());
    CHECK(c.m_preference.m_category == NumericCategory::SIGNED_INTEGER);
    CHECK(c.m_preference.m_widthBits == 64);
    CHECK(std::get_if<std::int64_t>(&c.m_storage));
    CHECK(*std::get_if<std::int64_t>(&c.m_storage) == std::numeric_limits<std::int64_t>::min());
    const auto u =
        distinct.m_capabilities.describe(NumericStorage{std::numeric_limits<std::uint64_t>::max()},
                                       NumericCategory::UNSIGNED_INTEGER, 64);
    CHECK(u.m_preference.m_category == NumericCategory::UNSIGNED_INTEGER);
    CHECK(*std::get_if<std::uint64_t>(&u.m_storage) == std::numeric_limits<std::uint64_t>::max());
    CNumericCapabilities no_width{true, false, false, false};
    const auto integral =
        no_width.describe(NumericStorage{std::int64_t{5}}, NumericCategory::SIGNED_INTEGER, 16);
    CHECK(integral.m_preference.m_category == NumericCategory::INTEGER);
    CHECK(!integral.m_preference.m_widthBits);
    CHECK(no_width.describe(NumericStorage{std::uint64_t{5}}, NumericCategory::UNSIGNED_INTEGER, 32)
              .m_preference.m_category == NumericCategory::INTEGER);
    CHECK(!distinct.m_capabilities.describe(NumericStorage{1.25L}, NumericCategory::FLOATING_POINT)
               .m_preference.m_widthBits);
    const auto negative_zero = single.number(-0.0);
    CHECK(std::signbit(*std::get_if<long double>(&negative_zero.m_storage)));
    const auto inf = single.number(std::numeric_limits<double>::infinity());
    CHECK(std::isinf(*std::get_if<long double>(&inf.m_storage)));
    const auto nan = single.number(std::numeric_limits<double>::quiet_NaN());
    CHECK(std::isnan(*std::get_if<long double>(&nan.m_storage)));
    CHECK(!a.m_preference.m_nativeType);
    auto typed = a;
    typed.m_preference.m_nativeType = type_id<double>();
    CHECK(typed.m_preference.m_nativeType == type_id<double>());
    CHECK(typed.m_storage == a.m_storage);
    BoundaryValue null = CNull{};
    BoundaryValue boolean = false;
    CHECK(std::holds_alternative<CNull>(null));
    CHECK(std::holds_alternative<bool>(boolean));
    CHECK(!std::holds_alternative<CNumber>(boolean));
    BoundaryValue text = std::pmr::string("a\0b", 3);
    CHECK(std::get_if<std::pmr::string>(&text)->size() == 3);
    CHECK(std::get_if<std::pmr::string>(&text)->at(1) == '\0');
    BoundaryValue number = u;
    CHECK(std::get_if<CNumber>(&number)->m_storage == u.m_storage);
    BoundaryValue enumeration = CEnumerationValue{type_id<Positioned>(), std::uint64_t{16}};
    const auto* e_ptr = std::get_if<CEnumerationValue>(&enumeration);
    CHECK(e_ptr && e_ptr->m_type == type_id<Positioned>());
    CHECK(*std::get_if<std::uint64_t>(&e_ptr->m_value) == 16);
    return 0;
}
