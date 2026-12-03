#include <lo6rs/memory/any.hpp>
#include <any>
#include <concepts>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

namespace mem = lo6rs::memory;
static_assert(std::same_as<mem::any, std::any>);
static_assert(std::same_as<mem::bad_any_cast, std::bad_any_cast>);

namespace {
void check(bool result) {
    if (!result)
        throw std::runtime_error("any alias contract failed");
}
} // namespace

int main() try {
    mem::any value;
    check(!value.has_value());
    check(mem::any_cast<int>(&value) == nullptr);
    value = 42;
    check(value.has_value() && mem::any_cast<int>(value) == 42);
    check(mem::any_cast<double>(&value) == nullptr);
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
    std::any standard = mem::make_any<std::string>(3, 'x');
    mem::any moved = std::move(standard);
    check(mem::any_cast<const std::string&>(moved) == "xxx");
    moved.emplace<int>(12);
    check(std::any_cast<int>(moved) == 12);
    moved.swap(copy);
    check(mem::any_cast<int>(moved) == 7 && mem::any_cast<int>(copy) == 12);
    moved.reset();
    check(!moved.has_value());
    check(mem::any_cast<int>(static_cast<mem::any*>(nullptr)) == nullptr);
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
