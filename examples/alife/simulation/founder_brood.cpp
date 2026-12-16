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
    const int count = 2 + random(game.m_rng, 5);
    const int budget = parent->m_energy / 2;
    if (live + count > MAX_POPULATION || budget < count)
        return false;
    std::vector<int> positions;
    // Expand through available cells to distance two, never through a wall
    // or another creature. This permits a six-child brood on a square grid.
    std::vector<int> frontier{cell(level, parent->m_x, parent->m_y)};
    constexpr int DX[] = {1, 0, -1, 0}, DY[] = {0, 1, 0, -1};
    for (int depth = 0; depth < 2; ++depth) {
        std::vector<int> next;
        for (int origin : frontier) {
            for (int d = 0; d < 4; ++d) {
                const int x = origin % level.m_width + DX[d], y = origin / level.m_width + DY[d];
                if (!inside(level, x, y))
                    continue;
                const int p = cell(level, x, y);
                if (!occupied[p] && open(terrain, p, &parent->m_livingType) &&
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
    require(game.m_nextId <= std::numeric_limits<int>::max() - count, "creature ID exhausted");
    std::vector<std::shared_ptr<CReproductiveCreature>> children;
    children.reserve(count);
    const int first_type = random(game.m_rng, 2);
    for (int i = 0; i < count; ++i) {
        const auto j = i + random(game.m_rng, static_cast<int>(positions.size()) - i);
        std::swap(positions[i], positions[j]);
        auto child_ptr = std::dynamic_pointer_cast<CReproductiveCreature>(
            create(false, &parent->GetClassInfo()));
        require(bool(child_ptr), "invalid reproductive creature factory");
        child_ptr->setType(parent->m_livingType.index());
        child_ptr->m_id = game.m_nextId + i;
        child_ptr->m_x = positions[i] % level.m_width;
        child_ptr->m_y = positions[i] / level.m_width;
        child_ptr->m_energy = budget / count + (i < budget % count ? 1 : 0);
        child_ptr->m_parentIds = {parent->m_id, 0};
        child_ptr->m_parents = {parent, {}};
        child_ptr->m_reproductionMode = ReproductionMode::SEXUAL;
        // Guarantee complementary types, then independently choose the rest.
        child_ptr->m_matingType =
            (i < 2 ? (first_type + i) % 2 : random(game.m_rng, 2)) ? MatingType::B : MatingType::A;
        for (auto& allele : child_ptr->m_matingEmission)
            allele = random(game.m_rng, 4);
        for (auto& allele : child_ptr->m_matingResponse)
            allele = random(game.m_rng, 4);
        child_ptr->m_thrift = random(game.m_rng, 3) - 1;
        child_ptr->m_trailResponse = random(game.m_rng, 7) - 3;
        child_ptr->m_emission = random(game.m_rng, 4);
        // These presentation and control values are not genetic loci.
        child_ptr->m_color = parent->m_color;
        child_ptr->m_preferredColor = parent->m_preferredColor;
        child_ptr->m_senses = parent->m_senses;
        children.push_back(std::move(child_ptr));
    }
    game.m_creatures.reserve(game.m_creatures.size() + children.size());
    parent->m_energy -= budget;
    parent->m_cooldown = 4;
    game.m_nextId += count;
    game.m_clonalBirths += count; // one biological parent per child
    ++game.m_strategyMutations;   // one founder event per brood
    for (auto& child : children) {
        occupied[cell(level, child->m_x, child->m_y)] = child.get();
        game.m_creatures.push_back(std::move(child));
    }
    live += count;
    return true;
}
} // namespace alife
