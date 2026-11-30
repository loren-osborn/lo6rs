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
void init_prototypes(bool shifted) {
    auto living = [](const char* name, bool predator, int metabolism, int birth, int life) {
        living_types().append_named(name, [=] {
            auto p = std::make_unique<LivingType>();
            p->predator = predator;
            p->metabolism = metabolism;
            p->reproduction = birth;
            p->lifespan = life;
            return p;
        });
    };
    if (shifted)
        living("unused", false, 1, 32, 65);
    living("grazer", false, 1, 32, 65);
    living("hunter", true, 1, 45, 85);
    living("scout", false, 1, 35, 75);
    // Built-in entries remain stable by application convention.
    auto wall = [](const char* name, int hp, bool destructible, bool gate) {
        wall_types().append_named(name, [=] {
            auto p = std::make_unique<WallType>();
            p->max_hp = hp;
            p->destructible = destructible;
            if (gate)
                p->passable.emplace_back(living_types().find_canonical_id("scout"));
            return p;
        });
    };
    if (shifted)
        wall("unused", 100, false, false);
    wall("stone", 100, false, false);
    wall("brittle", 4, true, false);
    wall("gate", 20, false, true);
    wall_types().seal();
}
} // namespace alife
