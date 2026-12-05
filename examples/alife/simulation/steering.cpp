/** @file
 * @brief Persistent target selection and local movement scoring.
 */
#include "simulation/rules.hpp"
#include <limits>

namespace alife {
// Retain an intention until its target disappears or changes role.
// Stable traversal order breaks equal-distance ties.
void choose_targets(CCreature& c, const CGame& game, const CLevel& level) {
    const bool h = hunter(c);
    auto target = c.creature_target.lock();
    if (!target || target.get() == &c || target->energy <= 0 || hunter(*target) == h) {
        c.creature_target.reset();
        int best = std::numeric_limits<int>::max();
        for (const auto& other : game.creatures) {
            if (other.get() == &c || other->energy <= 0 || hunter(*other) == h)
                continue;
            int d = distance(c.x, c.y, *other);
            if (auto observer = dynamic_cast<const CEcologicalCreature*>(&c);
                h && observer && observer->senses_enabled(color_bit)) {
                if (auto prey = dynamic_cast<const CEcologicalCreature*>(other.get())) {
                    const auto& desired = observer->preferred_color;
                    const auto& actual = prey->color;
                    d += (std::abs(int(desired.m_r) - int(actual.m_r)) +
                          std::abs(int(desired.m_g) - int(actual.m_g)) +
                          std::abs(int(desired.m_b) - int(actual.m_b))) /
                         32;
                } else
                    d += 24; // no known coloration
            }
            if (d < best) {
                best = d;
                c.creature_target = other;
            }
        }
    }
    if (h)
        c.food_target.reset();
    else if (c.food_target.expired()) {
        int best = std::numeric_limits<int>::max();
        for (const auto& terrain : level.terrain) {
            auto food = std::dynamic_pointer_cast<CFood>(terrain);
            if (!food)
                continue;
            int d = distance(c.x, c.y, *food);
            if (d < best) {
                best = d;
                c.food_target = food;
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
    if (auto target = c.creature_target.lock(); target && target->energy > 0) {
        int progress = distance(c.x, c.y, *target) - distance(x, y, *target);
        bias += hunter(c) ? c.drive() * progress : -c.drive() * progress;
    }
    if (auto food = c.food_target.lock())
        bias += c.drive() * (distance(c.x, c.y, *food) - distance(x, y, *food));
    if (auto ecological = dynamic_cast<const CEcologicalCreature*>(&c)) {
        if (ecological->senses_enabled(waypoint_bit) && ecological->waypoint)
            bias += 2 * (distance(c.x, c.y, *ecological->waypoint) -
                         distance(x, y, *ecological->waypoint));
        if (ecological->senses_enabled(companion_bit) && ecological->companion &&
            ecological->companion->energy > 0)
            bias += 2 * (distance(c.x, c.y, *ecological->companion) -
                         distance(x, y, *ecological->companion));
    }
    return bias;
}
} // namespace alife
