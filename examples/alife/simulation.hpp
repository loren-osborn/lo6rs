/** @file
 * @brief Simulation entry points shared with terminal presentation.
 */
#pragma once
#include "model/world.hpp"

namespace alife {
bool hunter(const CCreature& creature);
void validate(const CGame& game);
void advance(CGame& game, int count);
} // namespace alife
