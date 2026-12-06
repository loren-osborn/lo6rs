/** @file
 * @brief Persistent target selection and local movement scoring.
 */
#include "simulation/rules.hpp"
#include <limits>

namespace alife {
// Retain an intention until its target disappears or changes role.
// Stable traversal order breaks equal-distance ties.
void choose_targets(CCreature& c, const CGame& game, const CLevel& level) {
    const bool h_bool = hunter(c);
    auto target_ptr = c.m_pCreatureTarget.lock();
    if (!target_ptr || target_ptr.get() == &c || target_ptr->m_energy <= 0 ||
        hunter(*target_ptr) == h_bool) {
        c.m_pCreatureTarget.reset();
        int best = std::numeric_limits<int>::max();
        for (const auto& other : game.m_creatures) {
            if (other.get() == &c || other->m_energy <= 0 || hunter(*other) == h_bool)
                continue;
            int d = distance(c.m_x, c.m_y, *other);
            if (auto observer_ptr = dynamic_cast<const CEcologicalCreature*>(&c);
                h_bool && observer_ptr && observer_ptr->sensesEnabled(COLOR_BIT)) {
                if (auto prey_ptr = dynamic_cast<const CEcologicalCreature*>(other.get())) {
                    const auto& desired = observer_ptr->m_preferredColor;
                    const auto& actual = prey_ptr->m_color;
                    d += (std::abs(int(desired.m_r) - int(actual.m_r)) +
                          std::abs(int(desired.m_g) - int(actual.m_g)) +
                          std::abs(int(desired.m_b) - int(actual.m_b))) /
                         32;
                } else
                    d += 24; // no known coloration
            }
            if (d < best) {
                best = d;
                c.m_pCreatureTarget = other;
            }
        }
    }
    if (h_bool)
        c.m_pFoodTarget.reset();
    else if (c.m_pFoodTarget.expired()) {
        int best = std::numeric_limits<int>::max();
        for (const auto& terrain : level.m_terrain) {
            auto food_ptr = std::dynamic_pointer_cast<CFood>(terrain);
            if (!food_ptr)
                continue;
            int d = distance(c.m_x, c.m_y, *food_ptr);
            if (d < best) {
                best = d;
                c.m_pFoodTarget = food_ptr;
            }
        }
    }
}
// Local steering rather than global pathfinding. Saved intentions influence
// the next move even when other targets are nearer.
int target_bias(const CCreature& c, int x, int y) {
    if (c.behavior() == Behavior::WANDER)
        return 0;
    int bias = 0;
    if (auto target_ptr = c.m_pCreatureTarget.lock(); target_ptr && target_ptr->m_energy > 0) {
        int progress = distance(c.m_x, c.m_y, *target_ptr) - distance(x, y, *target_ptr);
        bias += hunter(c) ? c.drive() * progress : -c.drive() * progress;
    }
    if (auto food_ptr = c.m_pFoodTarget.lock())
        bias += c.drive() * (distance(c.m_x, c.m_y, *food_ptr) - distance(x, y, *food_ptr));
    if (auto ecological_ptr = dynamic_cast<const CEcologicalCreature*>(&c)) {
        if (ecological_ptr->sensesEnabled(WAYPOINT_BIT) && ecological_ptr->m_waypoint)
            bias += 2 * (distance(c.m_x, c.m_y, *ecological_ptr->m_waypoint) -
                         distance(x, y, *ecological_ptr->m_waypoint));
        if (ecological_ptr->sensesEnabled(COMPANION_BIT) && ecological_ptr->m_pCompanion &&
            ecological_ptr->m_pCompanion->m_energy > 0)
            bias += 2 * (distance(c.m_x, c.m_y, *ecological_ptr->m_pCompanion) -
                         distance(x, y, *ecological_ptr->m_pCompanion));
    }
    return bias;
}
} // namespace alife
