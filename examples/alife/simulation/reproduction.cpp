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
    return c.age >= 4 && c.cooldown == 0 && c.energy >= c.living_type->reproduction;
}
bool mating_ready(const CReproductiveCreature& c) {
    return c.reproduction_mode != ReproductionMode::CLONAL && reproductive_ready(c);
}
bool compatible(const CReproductiveCreature& a, const CReproductiveCreature& b) {
    return &a != &b && mating_ready(a) && mating_ready(b) && a.mating_type != b.mating_type &&
           a.living_type.index() == b.living_type.index() && &a.classInfo() == &b.classInfo();
}
// Separate phase: both mates have finished moving and aging. Newborns cannot
// mate in this phase, and cooldown prevents either parent from being reused.
void reproduce(CReproductiveGame& game, const CLevel& level, const Grid& terrain,
               std::vector<CCreature*>& occupied, std::size_t initial, std::size_t& live) {
    constexpr int dx[] = {1, 0, -1, 0}, dy[] = {0, 1, 0, -1};
    for (std::size_t i = 0; i < initial && live < max_population; ++i) {
        auto a = std::dynamic_pointer_cast<CReproductiveCreature>(game.creatures[i]);
        if (!a || !reproductive_ready(*a))
            continue;
        std::shared_ptr<CReproductiveCreature> b;
        if (mating_ready(*a)) {
            for (std::size_t j = 0; j < initial; ++j) {
                auto candidate = std::dynamic_pointer_cast<CReproductiveCreature>(game.creatures[j]);
                if (candidate && compatible(*a, *candidate) &&
                    distance(a->x, a->y, *candidate) == 1) {
                    b = std::move(candidate);
                    break;
                }
            }
        }
        if (!b && a->reproduction_mode == ReproductionMode::SEXUAL)
            continue;
        const bool brood_transition = dynamic_cast<CFounderBroodGame*>(&game) &&
                                      a->reproduction_mode == ReproductionMode::CLONAL;
        if (brood_transition && random(game.rng, 1000000) < game.transition_per_million &&
            founder_brood(game, level, terrain, occupied, a, live))
            continue;
        int position = -1;
        const int start = random(game.rng, 4);
        for (int j = 0; j < 4; ++j) {
            int d = (start + j) % 4, x = a->x + dx[d], y = a->y + dy[d];
            if (!inside(level, x, y))
                continue;
            int p = cell(level, x, y);
            if (!occupied[p] && open(terrain, p, &a->living_type)) {
                position = p;
                break;
            }
        }
        if (position < 0)
            continue;
        require(game.next_id < std::numeric_limits<int>::max(), "creature ID exhausted");
        auto child =
            std::dynamic_pointer_cast<CReproductiveCreature>(create(false, &a->classInfo()));
        require(bool(child), "invalid reproductive creature factory");
        child->set_type(a->living_type.index());
        child->id = game.next_id++;
        child->x = position % level.width;
        child->y = position / level.width;
        const int contribution_a = a->energy / (b ? 4 : 2);
        const int contribution_b = b ? b->energy / 4 : 0;
        child->energy = contribution_a + contribution_b;
        a->energy -= contribution_a;
        a->cooldown = 4;
        if (b) {
            b->energy -= contribution_b;
            b->cooldown = 4;
        }
        child->parent_ids = {a->id, b ? b->id : 0};
        child->parents = {a, b};
        auto choose = [&]() -> const CReproductiveCreature& {
            return b && random(game.rng, 2) ? *b : *a;
        };
        child->thrift = choose().thrift;
        child->trail_response = choose().trail_response;
        child->emission = choose().emission;
        child->color = choose().color;
        child->preferred_color = choose().preferred_color;
        child->senses = choose().senses;
        child->reproduction_mode = choose().reproduction_mode;
        child->mating_type = choose().mating_type;
        auto inherit = [&](const MatingAlleles& x, const MatingAlleles& y) {
            return b ? MatingAlleles{x[random(game.rng, 2)], y[random(game.rng, 2)]} : x;
        };
        child->mating_emission =
            inherit(a->mating_emission, b ? b->mating_emission : a->mating_emission);
        child->mating_response =
            inherit(a->mating_response, b ? b->mating_response : a->mating_response);
        if (random(game.rng, 100) < level.mutation_rate) {
            auto& locus = random(game.rng, 2) ? child->mating_emission : child->mating_response;
            auto& allele = locus[random(game.rng, 2)];
            allele = mutate_trail_trait(allele, 0, 3, game.rng);
            // A facultative clonal lineage can eventually produce a compatible mate.
            if (random(game.rng, 4) == 0)
                child->mating_type =
                    child->mating_type == MatingType::A ? MatingType::B : MatingType::A;
            child->trail_response = mutate_trail_trait(child->trail_response, -3, 3, game.rng);
            child->emission = mutate_trail_trait(child->emission, 0, 3, game.rng);
            child->thrift = random(game.rng, 3) - 1;
        }
        // Explicit stepwise model; not a claim about real evolutionary mechanisms.
        if (!brood_transition && child->reproduction_mode != ReproductionMode::SEXUAL &&
            random(game.rng, 1000000) < game.transition_per_million) {
            child->reproduction_mode = child->reproduction_mode == ReproductionMode::CLONAL
                                           ? ReproductionMode::FACULTATIVE
                                           : ReproductionMode::SEXUAL;
            ++game.strategy_mutations;
        }
        if (b)
            ++game.sexual_births;
        else
            ++game.clonal_births;
        occupied[position] = child.get();
        game.creatures.push_back(std::move(child));
        ++live;
    }
}
} // namespace alife
