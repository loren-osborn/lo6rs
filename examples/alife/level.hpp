/** @file
 * @brief Terrain geometry, occupancy and historical level conversion.
 */
#pragma once
#include "model/level.hpp"
#include "support.hpp"
#include <type_traits>

namespace alife {
using Grid = std::vector<Terrain*>;
int cell(const Level& level, int x, int y);
bool inside(const Level& level, int x, int y);
std::vector<int> fertility(const Level& level);
Grid grid(const Level& level);
bool open(const Grid& terrain, int index, const LivingRef* type = nullptr);
void validate(const Level& level);
template <class T> std::shared_ptr<T> place(Level& level, int x, int y) {
    auto t = memory::make_shared<T>();
    t->x = x;
    t->y = y;
    if constexpr (std::is_same_v<T, Wall>)
        t->set_type(wall_types().find_canonical_id("stone"));
    level.terrain.push_back(t);
    return t;
}
// Legacy schema conversion is used only by explicit migration/profile tests.
Baseline baseline_from(const Level& level);
std::shared_ptr<Level> materialize(const Baseline& baseline);
} // namespace alife
