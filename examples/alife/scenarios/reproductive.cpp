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
    game->m_pLevel->m_title = "Reproductive ecology";
    game->m_baseline.m_title = game->m_pLevel->m_title;
    game->m_transitionPerMillion = transition_rate;
    game->m_matingFields = {game->m_trails, game->m_trails};
    for (auto& c : game->m_creatures) {
        if (hunter(*c))
            continue;
        auto individual = std::dynamic_pointer_cast<CReproductiveCreature>(
            create(false, &CReproductiveCreature::staticClassInfo()));
        static_cast<CEvolvingTrailCreature&>(*individual) =
            dynamic_cast<const CEvolvingTrailCreature&>(*c);
        individual->m_reproductionMode = mode;
        individual->m_matingType = individual->m_id % 2 ? MatingType::A : MatingType::B;
        for (auto& allele : individual->m_matingResponse)
            allele = random(game->m_rng, 4);
        for (auto& allele : individual->m_matingEmission)
            allele = random(game->m_rng, 4);
        c = std::move(individual);
    }
    game->m_pTracked = game->m_creatures.front();
    validate(*game);
    return game;
}
// Both supported world types use the same construction algorithm.
template std::shared_ptr<CReproductiveGame>
reproductive_demo<CReproductiveGame>(std::uint32_t, ReproductionMode, int);
template std::shared_ptr<CFounderBroodGame>
reproductive_demo<CFounderBroodGame>(std::uint32_t, ReproductionMode, int);
} // namespace alife
