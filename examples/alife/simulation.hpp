/** @file
 * @brief Simulation entry points shared with terminal presentation.
 */
#pragma once
#include "model/world.hpp"

namespace alife {
bool hunter(const Creature& creature);
void validate(const Game& game);
void advance(Game& game, int count);
} // namespace alife
