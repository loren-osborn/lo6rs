/** @file
 * @brief Remove dead population members and clear their non-owning relationships.
 */
#include "simulation/rules.hpp"

namespace alife {
void remove_dead(CGame& game) {
    const auto* reproductive_ptr = dynamic_cast<const CReproductiveGame*>(&game);
    // Clear dead targets even when a temporary external shared owner exists.
    for (auto& c : game.m_creatures) {
        if (auto target_ptr = c->m_pCreatureTarget.lock(); target_ptr && target_ptr->m_energy <= 0)
            c->m_pCreatureTarget.reset();
        if (auto ecological_ptr = dynamic_cast<CEcologicalCreature*>(c.get());
            ecological_ptr && ecological_ptr->m_pCompanion &&
            (c->m_energy <= 0 || ecological_ptr->m_pCompanion->m_energy <= 0))
            ecological_ptr->m_pCompanion = nullptr;
        if (auto cooperative_ptr = dynamic_cast<CCooperativeCreature*>(c.get())) {
            std::erase_if(cooperative_ptr->m_allies, [](const auto& entry) {
                auto ally = entry.second.lock();
                return !ally || ally->m_energy <= 0;
            });
        }
    }
    if (reproductive_ptr)
        for (auto& c : game.m_creatures)
            if (auto individual_ptr = dynamic_cast<CReproductiveCreature*>(c.get()))
                for (auto& parent : individual_ptr->m_parents)
                    if (auto parent_ptr = parent.lock(); parent_ptr && parent_ptr->m_energy <= 0)
                        parent.reset();
    std::erase_if(game.m_creatures, [](const auto& c) { return c->m_energy <= 0; });
    // Tracking is a world-membership relation, not merely a weak lifetime
    // relation: an editor or script may still own a dead creature.
    if (auto tracked_ptr = game.m_pTracked.lock(); !tracked_ptr || tracked_ptr->m_energy <= 0) {
        game.m_pTracked.reset();
        if (!game.m_creatures.empty())
            game.m_pTracked = game.m_creatures.front();
    }
}
} // namespace alife
