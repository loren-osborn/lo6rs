/** @file
 * @brief Ordinary offspring placement and inheritance.
 */
#include "simulation/rules.hpp"
#include <limits>

namespace alife {
// The scheduler checks population limits and energy before requesting a birth.
bool clonal_birth(CGame& game, const CLevel& level, const Grid& terrain,
                  std::vector<CCreature*>& occupied, CCreature& parent, bool h) {
    constexpr int dx[] = {0, 1, 0, -1, 0};
    constexpr int dy[] = {0, 0, 1, 0, -1};
    int start = random(game.m_rng, 4);
    for (int j = 0; j < 4; ++j) {
        int d = 1 + (j + start) % 4, x = parent.m_x + dx[d], y = parent.m_y + dy[d];
        if (!inside(level, x, y))
            continue;
        int p = cell(level, x, y);
        if (!open(terrain, p, &parent.m_livingType) || occupied[p])
            continue;
        // Offspring retain the logical class; new runtime slots start at
        // their semantic defaults, just like the native status field.
        const auto& child_class = parent.classInfo();
        auto child =
            create(h, &child_class == &CCreature::staticClassInfo() ? nullptr : &child_class);
        child->set_type(parent.m_livingType.index());
        require(game.m_nextId < std::numeric_limits<int>::max(), "creature ID exhausted");
        child->m_id = game.m_nextId++;
        child->m_x = x;
        child->m_y = y;
        child->m_energy = parent.m_energy / 2;
        parent.m_energy -= child->m_energy;
        child->m_thrift = parent.m_thrift;
        if (auto ecological = dynamic_cast<CEcologicalCreature*>(&parent)) {
            auto& offspring = dynamic_cast<CEcologicalCreature&>(*child);
            offspring.m_color = ecological->m_color;
            offspring.m_preferredColor = ecological->m_preferredColor;
            offspring.m_waypoint = ecological->m_waypoint;
            offspring.m_senses = ecological->m_senses;
            // An individual relationship is not a heritable trait.
        }
        if (auto evolving = dynamic_cast<CEvolvingTrailCreature*>(&parent)) {
            auto& offspring = dynamic_cast<CEvolvingTrailCreature&>(*child);
            offspring.m_trailResponse = evolving->m_trailResponse;
            offspring.m_emission = evolving->m_emission;
            if (random(game.m_rng, 100) < level.m_mutationRate) {
                if (h || random(game.m_rng, 2))
                    offspring.m_trailResponse =
                        mutate_trail_trait(offspring.m_trailResponse, -3, 3, game.m_rng);
                else
                    offspring.m_emission = mutate_trail_trait(offspring.m_emission, 0, 3, game.m_rng);
            }
        }
        if (auto genetic = dynamic_cast<CGeneticCreature*>(&parent)) {
            auto& offspring = dynamic_cast<CGeneticCreature&>(*child);
            auto& inherited = offspring.m_genome;
            inherited = genetic->m_genome;
            if (random(game.m_rng, 100) < level.m_mutationRate) {
                auto& alleles = inherited.m_loci.at("thrift");
                auto& allele = alleles[random(game.m_rng, 2)];
                // Force a different valid allele when mutation occurs.
                allele = ((allele + 2 + random(game.m_rng, 2)) % 3) - 1;
            }
            offspring.express_genome();
        } else if (random(game.m_rng, 100) < level.m_mutationRate)
            child->m_thrift = random(game.m_rng, 3) - 1;
        game.m_creatures.push_back(child);
        occupied[p] = child.get();
        return true;
    }
    return false;
}
} // namespace alife
