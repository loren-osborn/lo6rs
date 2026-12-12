#include <lo6rs/memory/any.hpp>
#include <any>
#include <concepts>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace mem = lo6rs::memory;
#if defined(LO6RS_USE_BOOST_ANY) && LO6RS_USE_BOOST_ANY
static_assert(!std::same_as<mem::any, std::any>);
#else
static_assert(std::same_as<mem::any, std::any>);
#endif
#ifdef LO6RS_TEST_ANY_NO_RTTI
static_assert(!LO6RS_HAS_RTTI);
#endif
static_assert(std::same_as<mem::bad_any_cast, std::bad_any_cast>);
static_assert(std::is_nothrow_move_constructible_v<mem::any>);
static_assert(std::is_nothrow_move_assignable_v<mem::any>);
static_assert(!std::is_constructible_v<mem::any, std::unique_ptr<int>>);

namespace {
void check(bool result_bool) {
    if (!result_bool)
        throw std::runtime_error("any backend contract failed");
}
struct CCopyOnly {
    int m_value;
    explicit CCopyOnly(int n) : m_value(n) {}
    CCopyOnly(const CCopyOnly&) = default;
    CCopyOnly(CCopyOnly&&) = delete;
};
struct CAbstract {
    virtual void run() = 0;
};
struct CThrows {
    explicit CThrows(int) {
        throw std::runtime_error("construction failed");
    }
};
} // namespace

int main() try {
    mem::any value;
    check(!value.has_value());
    check(mem::any_cast<int>(&value) == nullptr);
    value = 42;
    check(value.has_value() && mem::any_cast<int>(value) == 42);
    check(mem::any_cast<double>(&value) == nullptr);
    check(mem::any_cast<CAbstract>(&value) == nullptr);
    check(mem::any_cast<CAbstract>(static_cast<const mem::any*>(&value)) == nullptr);
    check(mem::any_cast<std::unique_ptr<int>>(&value) == nullptr);
    check(mem::any_cast<int>(static_cast<const mem::any*>(&value)) != nullptr);
    try {
        (void)mem::any_cast<double>(value);
        throw std::runtime_error("incorrect cast accepted");
    } catch (const mem::bad_any_cast&) {
        check(mem::any_cast<int>(value) == 42);
    }
    mem::any copy = value;
    mem::any_cast<int&>(copy) = 7;
    check(mem::any_cast<int>(value) == 42 && mem::any_cast<int>(copy) == 7);
    mem::any standard = mem::make_any<std::string>(3, 'x');
    mem::any moved = std::move(standard);
    check(mem::any_cast<const std::string&>(moved) == "xxx");
    check(mem::any_cast<volatile std::string>(&moved) != nullptr);
    moved.emplace<int>(12);
    check(mem::any_cast<int>(moved) == 12);
    moved.swap(copy);
    check(mem::any_cast<int>(moved) == 7 && mem::any_cast<int>(copy) == 12);
    moved.reset();
    check(!moved.has_value());
    check(mem::any_cast<int>(static_cast<mem::any*>(nullptr)) == nullptr);
#if LO6RS_HAS_RTTI
    check(moved.type() == typeid(void));
    check(copy.type() == typeid(int));
#endif
    check(mem::any_cast<const int>(&copy) != nullptr);
    check(mem::any_cast<int>(static_cast<const mem::any*>(nullptr)) == nullptr);
    mem::any in_place(std::in_place_type<std::vector<int>>, {1, 2, 3});
    check(mem::any_cast<const std::vector<int>&>(in_place).size() == 3);
    auto& replaced = in_place.emplace<std::vector<int>>({4, 5});
    check(replaced.at(1) == 5);
    auto list = mem::make_any<std::vector<int>>({6, 7});
    check(mem::any_cast<std::vector<int>>(std::move(list)).at(0) == 6);
    auto copy_only = mem::make_any<CCopyOnly>(9);
    check(mem::any_cast<const CCopyOnly&>(copy_only).m_value == 9);
    auto copied = copy_only;
    check(mem::any_cast<const CCopyOnly&>(copied).m_value == 9);
    try {
        copied.emplace<CThrows>(0);
        throw std::logic_error("throwing constructor accepted");
    } catch (const std::runtime_error&) {
        check(!copied.has_value());
    }
    mem::any owned = std::string("move me");
    check(mem::any_cast<std::string>(std::move(owned)) == "move me");
#if !defined(LO6RS_USE_BOOST_ANY) || !LO6RS_USE_BOOST_ANY
    std::any native = mem::make_any<int>(17);
    check(std::any_cast<int>(native) == 17);
#endif
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
