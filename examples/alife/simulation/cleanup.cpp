/** @file
 * @brief Remove dead population members and clear their non-owning relationships.
 */
#include "simulation/rules.hpp"

namespace alife {
void remove_dead(CGame& game) {
    const auto* reproductive = dynamic_cast<const CReproductiveGame*>(&game);
    // Clear dead targets even when a temporary external shared owner exists.
    for (auto& c : game.creatures) {
        if (auto target = c->creature_target.lock(); target && target->energy <= 0)
            c->creature_target.reset();
        if (auto ecological = dynamic_cast<CEcologicalCreature*>(c.get());
            ecological && ecological->companion &&
            (c->energy <= 0 || ecological->companion->energy <= 0))
            ecological->companion = nullptr;
        if (auto cooperative = dynamic_cast<CCooperativeCreature*>(c.get())) {
            std::erase_if(cooperative->allies, [](const auto& entry) {
                auto ally = entry.second.lock();
                return !ally || ally->energy <= 0;
            });
        }
    }
    if (reproductive)
        for (auto& c : game.creatures)
            if (auto individual = dynamic_cast<CReproductiveCreature*>(c.get()))
                for (auto& parent : individual->parents)
                    if (auto p = parent.lock(); p && p->energy <= 0)
                        parent.reset();
    std::erase_if(game.creatures, [](const auto& c) { return c->energy <= 0; });
    // Tracking is a world-membership relation, not merely a weak lifetime
    // relation: an editor or script may still own a dead creature.
    if (auto tracked = game.tracked.lock(); !tracked || tracked->energy <= 0) {
        game.tracked.reset();
        if (!game.creatures.empty())
            game.tracked = game.creatures.front();
    }
}
} // namespace alife
