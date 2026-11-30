/** @file
 * @brief Explicit deterministic random sequence, independent of reflection.
 */
#pragma once
#include <cstdint>

namespace alife {
int random(std::uint32_t& state, int limit);
} // namespace alife
