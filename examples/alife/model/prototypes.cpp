/** @file
 * @brief Catalog accessors and built-in lazy prototype registration.
 */
#include "prototypes.hpp"
#include "level.hpp"

namespace alife {
LivingTypes& living_types() {
    static LivingTypes catalog({"alife.living-types", "Living types"});
    return catalog;
}
WallTypes& wall_types() {
    static WallTypes catalog({"alife.wall-types", "Wall types"});
    return catalog;
}
Levels& levels() {
    static Levels catalog({"alife.levels", "ALife levels"});
    return catalog;
}
void init_prototypes(bool shifted_bool) {
    auto living = [](const char* name_ptr, bool predator_bool, int metabolism, int birth,
                     int life) {
        living_types().appendNamed(name_ptr, [=] {
            auto prototype_ptr = std::make_unique<CLivingType>();
            prototype_ptr->m_bPredator = predator_bool;
            prototype_ptr->m_metabolism = metabolism;
            prototype_ptr->m_reproduction = birth;
            prototype_ptr->m_lifespan = life;
            return prototype_ptr;
        });
    };
    if (shifted_bool)
        living("unused", false, 1, 32, 65);
    living("grazer", false, 1, 32, 65);
    living("hunter", true, 1, 45, 85);
    living("scout", false, 1, 35, 75);
    // Built-in entries remain stable by application convention.
    auto wall = [](const char* name_ptr, int hp, bool destructible_bool, bool gate_bool) {
        wall_types().appendNamed(name_ptr, [=] {
            auto prototype_ptr = std::make_unique<CWallType>();
            prototype_ptr->m_maxHp = hp;
            prototype_ptr->m_bDestructible = destructible_bool;
            if (gate_bool)
                prototype_ptr->m_passable.emplace_back(living_types().findCanonicalId("scout"));
            return prototype_ptr;
        });
    };
    if (shifted_bool)
        wall("unused", 100, false, false);
    wall("stone", 100, false, false);
    wall("brittle", 4, true, false);
    wall("gate", 20, false, true);
    wall_types().seal();
}
} // namespace alife
