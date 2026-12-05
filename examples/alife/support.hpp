/** @file
 * @brief Common application limits and error reporting.
 */
#pragma once
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <cstdint>

namespace alife {
namespace fs = std::filesystem;
inline constexpr int max_population = 140;
inline constexpr int max_generation = 1000000;
inline constexpr std::size_t max_save_bytes = 8u << 20;

inline void require(bool condition_bool, std::string_view message) {
    if (!condition_bool)
        throw std::runtime_error(std::string(message));
}
} // namespace alife
