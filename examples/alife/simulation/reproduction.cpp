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
           a.m_livingType.index() == b.m_livingType.index() &&
           &a.GetClassInfo() == &b.GetClassInfo();
}
// Separate phase: both mates have finished moving and aging. Newborns cannot
// mate in this phase, and cooldown prevents either parent from being reused.
void reproduce(CReproductiveGame& game, const CLevel& level, const Grid& terrain,
               std::vector<CCreature*>& occupied, std::size_t initial, std::size_t& live) {
    constexpr int DX[] = {1, 0, -1, 0}, DY[] = {0, 1, 0, -1};
    for (std::size_t i = 0; i < initial && live < MAX_POPULATION; ++i) {
        auto a_ptr = std::dynamic_pointer_cast<CReproductiveCreature>(game.m_creatures[i]);
        if (!a_ptr || !reproductive_ready(*a_ptr))
            continue;
        std::shared_ptr<CReproductiveCreature> b_ptr;
        if (mating_ready(*a_ptr)) {
            for (std::size_t j = 0; j < initial; ++j) {
                auto candidate_ptr =
                    std::dynamic_pointer_cast<CReproductiveCreature>(game.m_creatures[j]);
                if (candidate_ptr && compatible(*a_ptr, *candidate_ptr) &&
                    distance(a_ptr->m_x, a_ptr->m_y, *candidate_ptr) == 1) {
                    b_ptr = std::move(candidate_ptr);
                    break;
                }
            }
        }
        if (!b_ptr && a_ptr->m_reproductionMode == ReproductionMode::SEXUAL)
            continue;
        const bool brood_transition_bool = dynamic_cast<CFounderBroodGame*>(&game) &&
                                           a_ptr->m_reproductionMode == ReproductionMode::CLONAL;
        if (brood_transition_bool && random(game.m_rng, 1000000) < game.m_transitionPerMillion &&
            founder_brood(game, level, terrain, occupied, a_ptr, live))
            continue;
        int position = -1;
        const int start = random(game.m_rng, 4);
        for (int j = 0; j < 4; ++j) {
            int d = (start + j) % 4, x = a_ptr->m_x + DX[d], y = a_ptr->m_y + DY[d];
            if (!inside(level, x, y))
                continue;
            int p = cell(level, x, y);
            if (!occupied[p] && open(terrain, p, &a_ptr->m_livingType)) {
                position = p;
                break;
            }
        }
        if (position < 0)
            continue;
        require(game.m_nextId < std::numeric_limits<int>::max(), "creature ID exhausted");
        auto child_ptr =
            std::dynamic_pointer_cast<CReproductiveCreature>(create(false, &a_ptr->GetClassInfo()));
        require(bool(child_ptr), "invalid reproductive creature factory");
        child_ptr->setType(a_ptr->m_livingType.index());
        child_ptr->m_id = game.m_nextId++;
        child_ptr->m_x = position % level.m_width;
        child_ptr->m_y = position / level.m_width;
        const int contribution_a = a_ptr->m_energy / (b_ptr ? 4 : 2);
        const int contribution_b = b_ptr ? b_ptr->m_energy / 4 : 0;
        child_ptr->m_energy = contribution_a + contribution_b;
        a_ptr->m_energy -= contribution_a;
        a_ptr->m_cooldown = 4;
        if (b_ptr) {
            b_ptr->m_energy -= contribution_b;
            b_ptr->m_cooldown = 4;
        }
        child_ptr->m_parentIds = {a_ptr->m_id, b_ptr ? b_ptr->m_id : 0};
        child_ptr->m_parents = {a_ptr, b_ptr};
        auto choose = [&]() -> const CReproductiveCreature& {
            return b_ptr && random(game.m_rng, 2) ? *b_ptr : *a_ptr;
        };
        child_ptr->m_thrift = choose().m_thrift;
        child_ptr->m_trailResponse = choose().m_trailResponse;
        child_ptr->m_emission = choose().m_emission;
        child_ptr->m_color = choose().m_color;
        child_ptr->m_preferredColor = choose().m_preferredColor;
        child_ptr->m_senses = choose().m_senses;
        child_ptr->m_reproductionMode = choose().m_reproductionMode;
        child_ptr->m_matingType = choose().m_matingType;
        auto inherit = [&](const MatingAlleles& x, const MatingAlleles& y) {
            return b_ptr ? MatingAlleles{x[random(game.m_rng, 2)], y[random(game.m_rng, 2)]} : x;
        };
        child_ptr->m_matingEmission = inherit(
            a_ptr->m_matingEmission, b_ptr ? b_ptr->m_matingEmission : a_ptr->m_matingEmission);
        child_ptr->m_matingResponse = inherit(
            a_ptr->m_matingResponse, b_ptr ? b_ptr->m_matingResponse : a_ptr->m_matingResponse);
        if (random(game.m_rng, 100) < level.m_mutationRate) {
            auto& locus =
                random(game.m_rng, 2) ? child_ptr->m_matingEmission : child_ptr->m_matingResponse;
            auto& allele = locus[random(game.m_rng, 2)];
            allele = mutate_trail_trait(allele, 0, 3, game.m_rng);
            // A facultative clonal lineage can eventually produce a compatible mate.
            if (random(game.m_rng, 4) == 0)
                child_ptr->m_matingType =
                    child_ptr->m_matingType == MatingType::A ? MatingType::B : MatingType::A;
            child_ptr->m_trailResponse =
                mutate_trail_trait(child_ptr->m_trailResponse, -3, 3, game.m_rng);
            child_ptr->m_emission = mutate_trail_trait(child_ptr->m_emission, 0, 3, game.m_rng);
            child_ptr->m_thrift = random(game.m_rng, 3) - 1;
        }
        // Explicit stepwise model; not a claim about real evolutionary mechanisms.
        if (!brood_transition_bool && child_ptr->m_reproductionMode != ReproductionMode::SEXUAL &&
            random(game.m_rng, 1000000) < game.m_transitionPerMillion) {
            child_ptr->m_reproductionMode =
                child_ptr->m_reproductionMode == ReproductionMode::CLONAL
                    ? ReproductionMode::FACULTATIVE
                    : ReproductionMode::SEXUAL;
            ++game.m_strategyMutations;
        }
        if (b_ptr)
            ++game.m_sexualBirths;
        else
            ++game.m_clonalBirths;
        occupied[position] = child_ptr.get();
        game.m_creatures.push_back(std::move(child_ptr));
        ++live;
    }
}
} // namespace alife
