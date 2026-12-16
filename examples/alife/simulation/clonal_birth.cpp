/** @file
 * @brief Ordinary offspring placement and inheritance.
 */
#include "simulation/rules.hpp"
#include <limits>

namespace alife {
// The scheduler checks population limits and energy before requesting a birth.
bool clonal_birth(CGame& game, const CLevel& level, const Grid& terrain,
                  std::vector<CCreature*>& occupied, CCreature& parent, bool h_bool) {
    constexpr int DX[] = {0, 1, 0, -1, 0};
    constexpr int DY[] = {0, 0, 1, 0, -1};
    int start = random(game.m_rng, 4);
    for (int j = 0; j < 4; ++j) {
        int d = 1 + (j + start) % 4, x = parent.m_x + DX[d], y = parent.m_y + DY[d];
        if (!inside(level, x, y))
            continue;
        int p = cell(level, x, y);
        if (!open(terrain, p, &parent.m_livingType) || occupied[p])
            continue;
        // Offspring retain the logical class; new runtime slots start at
        // their semantic defaults, just like the native status field.
        const auto& child_class = parent.GetClassInfo();
        auto child_ptr = create(
            h_bool, &child_class == &CCreature::GetStaticClassInfo() ? nullptr : &child_class);
        child_ptr->setType(parent.m_livingType.index());
        require(game.m_nextId < std::numeric_limits<int>::max(), "creature ID exhausted");
        child_ptr->m_id = game.m_nextId++;
        child_ptr->m_x = x;
        child_ptr->m_y = y;
        child_ptr->m_energy = parent.m_energy / 2;
        parent.m_energy -= child_ptr->m_energy;
        child_ptr->m_thrift = parent.m_thrift;
        if (auto ecological_ptr = dynamic_cast<CEcologicalCreature*>(&parent)) {
            auto& offspring = dynamic_cast<CEcologicalCreature&>(*child_ptr);
            offspring.m_color = ecological_ptr->m_color;
            offspring.m_preferredColor = ecological_ptr->m_preferredColor;
            offspring.m_waypoint = ecological_ptr->m_waypoint;
            offspring.m_senses = ecological_ptr->m_senses;
            // An individual relationship is not a heritable trait.
        }
        if (auto evolving_ptr = dynamic_cast<CEvolvingTrailCreature*>(&parent)) {
            auto& offspring = dynamic_cast<CEvolvingTrailCreature&>(*child_ptr);
            offspring.m_trailResponse = evolving_ptr->m_trailResponse;
            offspring.m_emission = evolving_ptr->m_emission;
            if (random(game.m_rng, 100) < level.m_mutationRate) {
                if (h_bool || random(game.m_rng, 2))
                    offspring.m_trailResponse =
                        mutate_trail_trait(offspring.m_trailResponse, -3, 3, game.m_rng);
                else
                    offspring.m_emission =
                        mutate_trail_trait(offspring.m_emission, 0, 3, game.m_rng);
            }
        }
        if (auto genetic_ptr = dynamic_cast<CGeneticCreature*>(&parent)) {
            auto& offspring = dynamic_cast<CGeneticCreature&>(*child_ptr);
            auto& inherited = offspring.m_genome;
            inherited = genetic_ptr->m_genome;
            if (random(game.m_rng, 100) < level.m_mutationRate) {
                auto& alleles = inherited.m_loci.at("thrift");
                auto& allele = alleles[random(game.m_rng, 2)];
                // Force a different valid allele when mutation occurs.
                allele = ((allele + 2 + random(game.m_rng, 2)) % 3) - 1;
            }
            offspring.expressGenome();
        } else if (random(game.m_rng, 100) < level.m_mutationRate)
            child_ptr->m_thrift = random(game.m_rng, 3) - 1;
        game.m_creatures.push_back(child_ptr);
        occupied[p] = child_ptr.get();
        return true;
    }
    return false;
}
} // namespace alife
