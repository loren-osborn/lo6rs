/** @file
 * @brief Mating readiness, offspring inheritance and scheduled reproduction.
 */
#include "simulation/rules.hpp"
#include <limits>

namespace alife {
int expression(const MatingAlleles& alleles) {
    return (alleles[0] + alleles[1] + 1) / 2;
}
std::size_t mating_index(MatingType type) {
    return type == MatingType::A ? 0 : 1;
}
bool reproductive_ready(const CReproductiveCreature& c) {
    return c.m_age >= 4 && c.m_cooldown == 0 && c.m_energy >= c.m_livingType->m_reproduction;
}
bool mating_ready(const CReproductiveCreature& c) {
    return c.m_reproductionMode != ReproductionMode::CLONAL && reproductive_ready(c);
}
bool compatible(const CReproductiveCreature& a, const CReproductiveCreature& b) {
    return &a != &b && mating_ready(a) && mating_ready(b) && a.m_matingType != b.m_matingType &&
           a.m_livingType.index() == b.m_livingType.index() && &a.classInfo() == &b.classInfo();
}
// Separate phase: both mates have finished moving and aging. Newborns cannot
// mate in this phase, and cooldown prevents either parent from being reused.
void reproduce(CReproductiveGame& game, const CLevel& level, const Grid& terrain,
               std::vector<CCreature*>& occupied, std::size_t initial, std::size_t& live) {
    constexpr int dx[] = {1, 0, -1, 0}, dy[] = {0, 1, 0, -1};
    for (std::size_t i = 0; i < initial && live < max_population; ++i) {
        auto a = std::dynamic_pointer_cast<CReproductiveCreature>(game.m_creatures[i]);
        if (!a || !reproductive_ready(*a))
            continue;
        std::shared_ptr<CReproductiveCreature> b;
        if (mating_ready(*a)) {
            for (std::size_t j = 0; j < initial; ++j) {
                auto candidate = std::dynamic_pointer_cast<CReproductiveCreature>(game.m_creatures[j]);
                if (candidate && compatible(*a, *candidate) &&
                    distance(a->m_x, a->m_y, *candidate) == 1) {
                    b = std::move(candidate);
                    break;
                }
            }
        }
        if (!b && a->m_reproductionMode == ReproductionMode::SEXUAL)
            continue;
        const bool brood_transition_bool = dynamic_cast<CFounderBroodGame*>(&game) &&
                                      a->m_reproductionMode == ReproductionMode::CLONAL;
        if (brood_transition_bool && random(game.m_rng, 1000000) < game.m_transitionPerMillion &&
            founder_brood(game, level, terrain, occupied, a, live))
            continue;
        int position = -1;
        const int start = random(game.m_rng, 4);
        for (int j = 0; j < 4; ++j) {
            int d = (start + j) % 4, x = a->m_x + dx[d], y = a->m_y + dy[d];
            if (!inside(level, x, y))
                continue;
            int p = cell(level, x, y);
            if (!occupied[p] && open(terrain, p, &a->m_livingType)) {
                position = p;
                break;
            }
        }
        if (position < 0)
            continue;
        require(game.m_nextId < std::numeric_limits<int>::max(), "creature ID exhausted");
        auto child =
            std::dynamic_pointer_cast<CReproductiveCreature>(create(false, &a->classInfo()));
        require(bool(child), "invalid reproductive creature factory");
        child->set_type(a->m_livingType.index());
        child->m_id = game.m_nextId++;
        child->m_x = position % level.m_width;
        child->m_y = position / level.m_width;
        const int contribution_a = a->m_energy / (b ? 4 : 2);
        const int contribution_b = b ? b->m_energy / 4 : 0;
        child->m_energy = contribution_a + contribution_b;
        a->m_energy -= contribution_a;
        a->m_cooldown = 4;
        if (b) {
            b->m_energy -= contribution_b;
            b->m_cooldown = 4;
        }
        child->m_parentIds = {a->m_id, b ? b->m_id : 0};
        child->m_parents = {a, b};
        auto choose = [&]() -> const CReproductiveCreature& {
            return b && random(game.m_rng, 2) ? *b : *a;
        };
        child->m_thrift = choose().m_thrift;
        child->m_trailResponse = choose().m_trailResponse;
        child->m_emission = choose().m_emission;
        child->m_color = choose().m_color;
        child->m_preferredColor = choose().m_preferredColor;
        child->m_senses = choose().m_senses;
        child->m_reproductionMode = choose().m_reproductionMode;
        child->m_matingType = choose().m_matingType;
        auto inherit = [&](const MatingAlleles& x, const MatingAlleles& y) {
            return b ? MatingAlleles{x[random(game.m_rng, 2)], y[random(game.m_rng, 2)]} : x;
        };
        child->m_matingEmission =
            inherit(a->m_matingEmission, b ? b->m_matingEmission : a->m_matingEmission);
        child->m_matingResponse =
            inherit(a->m_matingResponse, b ? b->m_matingResponse : a->m_matingResponse);
        if (random(game.m_rng, 100) < level.m_mutationRate) {
            auto& locus = random(game.m_rng, 2) ? child->m_matingEmission : child->m_matingResponse;
            auto& allele = locus[random(game.m_rng, 2)];
            allele = mutate_trail_trait(allele, 0, 3, game.m_rng);
            // A facultative clonal lineage can eventually produce a compatible mate.
            if (random(game.m_rng, 4) == 0)
                child->m_matingType =
                    child->m_matingType == MatingType::A ? MatingType::B : MatingType::A;
            child->m_trailResponse = mutate_trail_trait(child->m_trailResponse, -3, 3, game.m_rng);
            child->m_emission = mutate_trail_trait(child->m_emission, 0, 3, game.m_rng);
            child->m_thrift = random(game.m_rng, 3) - 1;
        }
        // Explicit stepwise model; not a claim about real evolutionary mechanisms.
        if (!brood_transition_bool && child->m_reproductionMode != ReproductionMode::SEXUAL &&
            random(game.m_rng, 1000000) < game.m_transitionPerMillion) {
            child->m_reproductionMode = child->m_reproductionMode == ReproductionMode::CLONAL
                                           ? ReproductionMode::FACULTATIVE
                                           : ReproductionMode::SEXUAL;
            ++game.m_strategyMutations;
        }
        if (b)
            ++game.m_sexualBirths;
        else
            ++game.m_clonalBirths;
        occupied[position] = child.get();
        game.m_creatures.push_back(std::move(child));
        ++live;
    }
}
} // namespace alife
