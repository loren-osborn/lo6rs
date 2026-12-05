/** @file
 * @brief Founder strategy transition and staged brood placement.
 */
#include "simulation/rules.hpp"
#include <limits>

namespace alife {
// A founder brood is a single strategy transition, not six independent
// mutation events. Require room for the entire drawn brood; otherwise defer
// the transition and use ordinary clonal reproduction. No extra energy is created.
bool founder_brood(CReproductiveGame& game, const CLevel& level, const Grid& terrain,
                   std::vector<CCreature*>& occupied,
                   const std::shared_ptr<CReproductiveCreature>& parent, std::size_t& live) {
    const int count = 2 + random(game.rng, 5);
    const int budget = parent->energy / 2;
    if (live + count > max_population || budget < count)
        return false;
    std::vector<int> positions;
    // Expand through available cells to distance two, never through a wall
    // or another creature. This permits a six-child brood on a square grid.
    std::vector<int> frontier{cell(level, parent->x, parent->y)};
    constexpr int dx[] = {1, 0, -1, 0}, dy[] = {0, 1, 0, -1};
    for (int depth = 0; depth < 2; ++depth) {
        std::vector<int> next;
        for (int origin : frontier) {
            for (int d = 0; d < 4; ++d) {
                const int x = origin % level.width + dx[d], y = origin / level.width + dy[d];
                if (!inside(level, x, y))
                    continue;
                const int p = cell(level, x, y);
                if (!occupied[p] && open(terrain, p, &parent->living_type) &&
                    std::find(positions.begin(), positions.end(), p) == positions.end()) {
                    positions.push_back(p);
                    next.push_back(p);
                }
            }
        }
        frontier = std::move(next);
    }
    if (positions.size() < static_cast<std::size_t>(count))
        return false;
    require(game.next_id <= std::numeric_limits<int>::max() - count, "creature ID exhausted");
    std::vector<std::shared_ptr<CReproductiveCreature>> children;
    children.reserve(count);
    const int first_type = random(game.rng, 2);
    for (int i = 0; i < count; ++i) {
        const auto j = i + random(game.rng, static_cast<int>(positions.size()) - i);
        std::swap(positions[i], positions[j]);
        auto child =
            std::dynamic_pointer_cast<CReproductiveCreature>(create(false, &parent->classInfo()));
        require(bool(child), "invalid reproductive creature factory");
        child->set_type(parent->living_type.index());
        child->id = game.next_id + i;
        child->x = positions[i] % level.width;
        child->y = positions[i] / level.width;
        child->energy = budget / count + (i < budget % count ? 1 : 0);
        child->parent_ids = {parent->id, 0};
        child->parents = {parent, {}};
        child->reproduction_mode = ReproductionMode::SEXUAL;
        // Guarantee complementary types, then independently choose the rest.
        child->mating_type =
            (i < 2 ? (first_type + i) % 2 : random(game.rng, 2)) ? MatingType::B : MatingType::A;
        for (auto& allele : child->mating_emission)
            allele = random(game.rng, 4);
        for (auto& allele : child->mating_response)
            allele = random(game.rng, 4);
        child->thrift = random(game.rng, 3) - 1;
        child->trail_response = random(game.rng, 7) - 3;
        child->emission = random(game.rng, 4);
        // These presentation and control values are not genetic loci.
        child->color = parent->color;
        child->preferred_color = parent->preferred_color;
        child->senses = parent->senses;
        children.push_back(std::move(child));
    }
    game.creatures.reserve(game.creatures.size() + children.size());
    parent->energy -= budget;
    parent->cooldown = 4;
    game.next_id += count;
    game.clonal_births += count; // one biological parent per child
    ++game.strategy_mutations;   // one founder event per brood
    for (auto& child : children) {
        occupied[cell(level, child->x, child->y)] = child.get();
        game.creatures.push_back(std::move(child));
    }
    live += count;
    return true;
}
} // namespace alife
