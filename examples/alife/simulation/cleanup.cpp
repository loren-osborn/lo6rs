/** @file
 * @brief Remove dead population members and clear their non-owning relationships.
 */
#include "simulation/rules.hpp"

namespace alife {
void remove_dead(CGame& game) {
    const auto* reproductive = dynamic_cast<const CReproductiveGame*>(&game);
    // Clear dead targets even when a temporary external shared owner exists.
    for (auto& c : game.m_creatures) {
        if (auto target = c->m_pCreatureTarget.lock(); target && target->m_energy <= 0)
            c->m_pCreatureTarget.reset();
        if (auto ecological = dynamic_cast<CEcologicalCreature*>(c.get());
            ecological && ecological->m_pCompanion &&
            (c->m_energy <= 0 || ecological->m_pCompanion->m_energy <= 0))
            ecological->m_pCompanion = nullptr;
        if (auto cooperative = dynamic_cast<CCooperativeCreature*>(c.get())) {
            std::erase_if(cooperative->m_allies, [](const auto& entry) {
                auto ally = entry.second.lock();
                return !ally || ally->m_energy <= 0;
            });
        }
    }
    if (reproductive)
        for (auto& c : game.m_creatures)
            if (auto individual = dynamic_cast<CReproductiveCreature*>(c.get()))
                for (auto& parent : individual->m_parents)
                    if (auto p = parent.lock(); p && p->m_energy <= 0)
                        parent.reset();
    std::erase_if(game.m_creatures, [](const auto& c) { return c->m_energy <= 0; });
    // Tracking is a world-membership relation, not merely a weak lifetime
    // relation: an editor or script may still own a dead creature.
    if (auto tracked = game.m_pTracked.lock(); !tracked || tracked->m_energy <= 0) {
        game.m_pTracked.reset();
        if (!game.m_creatures.empty())
            game.m_pTracked = game.m_creatures.front();
    }
}
} // namespace alife
