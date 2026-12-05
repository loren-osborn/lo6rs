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
    int start = random(game.rng, 4);
    for (int j = 0; j < 4; ++j) {
        int d = 1 + (j + start) % 4, x = parent.x + dx[d], y = parent.y + dy[d];
        if (!inside(level, x, y))
            continue;
        int p = cell(level, x, y);
        if (!open(terrain, p, &parent.living_type) || occupied[p])
            continue;
        // Offspring retain the logical class; new runtime slots start at
        // their semantic defaults, just like the native status field.
        const auto& child_class = parent.classInfo();
        auto child =
            create(h, &child_class == &CCreature::staticClassInfo() ? nullptr : &child_class);
        child->set_type(parent.living_type.index());
        require(game.next_id < std::numeric_limits<int>::max(), "creature ID exhausted");
        child->id = game.next_id++;
        child->x = x;
        child->y = y;
        child->energy = parent.energy / 2;
        parent.energy -= child->energy;
        child->thrift = parent.thrift;
        if (auto ecological = dynamic_cast<CEcologicalCreature*>(&parent)) {
            auto& offspring = dynamic_cast<CEcologicalCreature&>(*child);
            offspring.color = ecological->color;
            offspring.preferred_color = ecological->preferred_color;
            offspring.waypoint = ecological->waypoint;
            offspring.senses = ecological->senses;
            // An individual relationship is not a heritable trait.
        }
        if (auto evolving = dynamic_cast<CEvolvingTrailCreature*>(&parent)) {
            auto& offspring = dynamic_cast<CEvolvingTrailCreature&>(*child);
            offspring.trail_response = evolving->trail_response;
            offspring.emission = evolving->emission;
            if (random(game.rng, 100) < level.mutation_rate) {
                if (h || random(game.rng, 2))
                    offspring.trail_response =
                        mutate_trail_trait(offspring.trail_response, -3, 3, game.rng);
                else
                    offspring.emission = mutate_trail_trait(offspring.emission, 0, 3, game.rng);
            }
        }
        if (auto genetic = dynamic_cast<CGeneticCreature*>(&parent)) {
            auto& offspring = dynamic_cast<CGeneticCreature&>(*child);
            auto& inherited = offspring.genome;
            inherited = genetic->genome;
            if (random(game.rng, 100) < level.mutation_rate) {
                auto& alleles = inherited.loci.at("thrift");
                auto& allele = alleles[random(game.rng, 2)];
                // Force a different valid allele when mutation occurs.
                allele = ((allele + 2 + random(game.rng, 2)) % 3) - 1;
            }
            offspring.express_genome();
        } else if (random(game.rng, 100) < level.mutation_rate)
            child->thrift = random(game.rng, 3) - 1;
        game.creatures.push_back(child);
        occupied[p] = child.get();
        return true;
    }
    return false;
}
} // namespace alife
