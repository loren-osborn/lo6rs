/** @file
 * @brief Terrain geometry, occupancy and historical level conversion.
 */
#pragma once
#include "model/level.hpp"
#include "support.hpp"
#include <type_traits>

namespace alife {
using Grid = std::vector<CTerrain*>;
int cell(const CLevel& level, int x, int y);
bool inside(const CLevel& level, int x, int y);
std::vector<int> fertility(const CLevel& level);
Grid grid(const CLevel& level);
bool open(const Grid& terrain, int index, const LivingRef* type_ptr = nullptr);
void validate(const CLevel& level);
template <class T> std::shared_ptr<T> place(CLevel& level, int x, int y) {
    auto t = memory::make_shared<T>();
    t->m_x = x;
    t->m_y = y;
    if constexpr (std::is_same_v<T, CWall>)
        t->set_type(wall_types().findCanonicalId("stone"));
    level.m_terrain.push_back(t);
    return t;
}
// Legacy schema conversion is used only by explicit migration/profile tests.
CBaseline baseline_from(const CLevel& level);
std::shared_ptr<CLevel> materialize(const CBaseline& baseline);
} // namespace alife
