/** @file
 * @brief Built-in level scenarios and their file names.
 */
#pragma once
#include "level.hpp"

namespace alife {
inline constexpr const char* FILENAMES[] = {"maze.level", "meadow.level", "volcanic.level"};
std::shared_ptr<CLevel> generate(int kind, std::uint32_t seed);
void generate_files(const fs::path& directory, std::uint32_t seed);
} // namespace alife
