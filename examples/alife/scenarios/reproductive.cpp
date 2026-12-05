/** @file
 * @brief Reproductive world conversion; two supported native world classes.
 */
#include "scenarios/worlds.hpp"
#include "persistence.hpp"
#include "simulation/rules.hpp"

namespace alife {
// The earlier scent ecology remains unchanged. Predators reproduce asexually.
template <typename World>
std::shared_ptr<World> reproductive_demo(std::uint32_t seed, ReproductionMode mode,
                                         int transition_rate) {
    auto base = evolving_trail_demo(seed);
    auto game = memory::make_shared<World>();
    static_cast<CTrailGame&>(*game) = *base;
    game->level->title = "Reproductive ecology";
    game->baseline.title = game->level->title;
    game->transition_per_million = transition_rate;
    game->mating_fields = {game->trails, game->trails};
    for (auto& c : game->creatures) {
        if (hunter(*c))
            continue;
        auto individual = std::dynamic_pointer_cast<CReproductiveCreature>(
            create(false, &CReproductiveCreature::staticClassInfo()));
        static_cast<CEvolvingTrailCreature&>(*individual) =
            dynamic_cast<const CEvolvingTrailCreature&>(*c);
        individual->reproduction_mode = mode;
        individual->mating_type = individual->id % 2 ? MatingType::A : MatingType::B;
        for (auto& allele : individual->mating_response)
            allele = random(game->rng, 4);
        for (auto& allele : individual->mating_emission)
            allele = random(game->rng, 4);
        c = std::move(individual);
    }
    game->tracked = game->creatures.front();
    validate(*game);
    return game;
}
// Both supported world types use the same construction algorithm.
template std::shared_ptr<CReproductiveGame>
reproductive_demo<CReproductiveGame>(std::uint32_t, ReproductionMode, int);
template std::shared_ptr<CFounderBroodGame>
reproductive_demo<CFounderBroodGame>(std::uint32_t, ReproductionMode, int);
} // namespace alife
