#include <ilcpl/prepared_call.hpp>
#include <ilcpl/prepared_call.hpp>

#include <cstdio>
#include <tuple>
#include <type_traits>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif

#define ILCPL_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__)) {                                                                      \
            std::fprintf(stderr, "prepared call check failed at %d: %s\n", __LINE__,               \
                         #__VA_ARGS__);                                                            \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)

namespace {
struct CIntHolder {
    int& m_value;
    int& get() const noexcept {
        return m_value;
    }
};
struct CCounter {
    int m_value = 0;
    int& add(int& amount) noexcept {
        m_value += amount;
        ++amount;
        return m_value;
    }
    const int& current() const noexcept {
        return m_value;
    }
};
} // namespace

int main() {
    int amount = 4;
    auto arguments = std::tuple{CIntHolder{amount}};
    CCounter counter;
    auto method = &CCounter::add;
    static_assert(
        std::is_same_v<decltype(ilcpl::invoke_prepared_member(method, counter, arguments)), int&>);
    auto& result = ilcpl::invoke_prepared_member(method, counter, arguments);
    ILCPL_TEST_CHECK(&result == &counter.m_value && result == 4 && amount == 5);
    result = 8;
    const auto& const_counter = counter;
    std::tuple<> empty;
    static_assert(std::is_same_v<decltype(ilcpl::invoke_prepared_member(&CCounter::current,
                                                                        const_counter, empty)),
                                 const int&>);
    ILCPL_TEST_CHECK(&ilcpl::invoke_prepared_member(&CCounter::current, const_counter, empty) ==
                     &counter.m_value);
    auto increment = [](int& value) { ++value; };
    static_assert(std::is_void_v<decltype(ilcpl::invoke_prepared(increment, arguments))>);
    ilcpl::invoke_prepared(increment, arguments);
    ILCPL_TEST_CHECK(amount == 6);
    ILCPL_TEST_CHECK(ilcpl::invoke_prepared([] { return 17; }, empty) == 17);
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    bool caught_bool = false;
    try {
        ilcpl::invoke_prepared(
            [](int& value) {
                ++value;
                throw 23;
            },
            arguments);
    } catch (int error) {
        caught_bool = error == 23;
    }
    ILCPL_TEST_CHECK(caught_bool && amount == 7);
#endif
    return 0;
}
