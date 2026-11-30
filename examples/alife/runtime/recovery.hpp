/** @file
 * @brief Inspection-only recovery command; never simulates unresolved objects.
 */
#pragma once
#include "support.hpp"
namespace alife {
void recover_game(const fs::path& input, const fs::path& output);
} // namespace alife
