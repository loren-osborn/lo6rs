/** @file
 * @brief Evolution and trail trait persistence.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_evolving_trails() {
    auto world_ptr = evolving_trail_demo();
    auto& first = dynamic_cast<CEvolvingTrailCreature&>(*world_ptr->m_creatures.front());
    const auto original = encode(*world_ptr, format<CBinary>(), false);
    const int p = cell(*world_ptr->m_pLevel, first.m_x, first.m_y);
    const int q = p == 0 ? 1 : p - 1;
    world_ptr->m_trails.m_pixels.m_bytes[q] = 120;
    first.m_trailResponse = 3;
    require(trail_bias(*world_ptr, first, p, q) == 30, "inherited attraction ignored");
    first.m_trailResponse = -3;
    require(trail_bias(*world_ptr, first, p, q) == -30, "inherited avoidance ignored");
    first.m_emission = 3;
    require(trail_cost(first) == 2, "strong senses and secretion have no cost");
    first.m_trailResponse = 0;
    first.m_emission = 0;
    require(trail_cost(first) == 0, "neutral traits cost energy");
    {
        auto& second = dynamic_cast<CEvolvingTrailCreature&>(*world_ptr->m_creatures[1]);
        second.m_emission = 3;
        const int other = cell(*world_ptr->m_pLevel, second.m_x, second.m_y);
        std::fill(world_ptr->m_trails.m_pixels.m_bytes.begin(),
                  world_ptr->m_trails.m_pixels.m_bytes.end(), std::uint8_t{0});
        record_trails(*world_ptr, *world_ptr->m_pLevel);
        require(world_ptr->m_trails.m_pixels.m_bytes[p] == 0 &&
                    world_ptr->m_trails.m_pixels.m_bytes[other] == world_ptr->m_deposit,
                "individual emission not reflected in image");
    }
    std::uint32_t rng = 1;
    for (int i = 0; i < 20; ++i) {
        require(mutate_trail_trait(-3, -3, 3, rng) == -2 &&
                    mutate_trail_trait(3, -3, 3, rng) == 2 &&
                    mutate_trail_trait(0, 0, 3, rng) == 1 && mutate_trail_trait(3, 0, 3, rng) == 2,
                "mutation crossed trait boundary");
    }
    for (int rate : {0, 100}) {
        auto breeding_ptr = evolving_trail_demo();
        auto parent_ptr = breeding_ptr->m_creatures.front();
        auto& traits = dynamic_cast<CEvolvingTrailCreature&>(*parent_ptr);
        breeding_ptr->m_creatures = {parent_ptr};
        breeding_ptr->m_pTracked = parent_ptr;
        parent_ptr->m_pCreatureTarget.reset();
        parent_ptr->m_energy = 90;
        parent_ptr->m_status &= static_cast<std::uint16_t>(~(1u << ENABLED_BIT));
        traits.m_trailResponse = -1;
        traits.m_emission = 2;
        breeding_ptr->m_pLevel->m_mutationRate = rate;
        alife::advance(*breeding_ptr, 1);
        require(breeding_ptr->m_creatures.size() == 2, "evolving parent did not reproduce");
        auto& child = dynamic_cast<CEvolvingTrailCreature&>(*breeding_ptr->m_creatures.back());
        const int change = std::abs(child.m_trailResponse + 1) + std::abs(child.m_emission - 2);
        require(change == (rate ? 1 : 0), "offspring trait inheritance or mutation failed");
        require(traits.m_trailResponse == -1 && traits.m_emission == 2, "mutation changed parent");
    }
    auto direct_ptr = evolving_trail_demo();
    alife::advance(*direct_ptr, 120);
    for (auto f_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        std::istringstream input(original);
        auto restored_ptr = decode<CTrailGame>(input, format<CBinary>(), false);
        auto& individual =
            dynamic_cast<CEvolvingTrailCreature&>(*restored_ptr->m_creatures.front());
        auto saved = individual.m_trailResponse;
        editor::CSession edit;
        edit.select(individual);
        edit.edit("trail_response", saved == 3 ? -3 : 3);
        require(edit.undo() && individual.m_trailResponse == saved, "trait edit undo failed");
        bool rejected_bool = false;
        try {
            edit.edit("emission", 4);
        } catch (const std::exception&) {
            rejected_bool = true;
        }
        require(rejected_bool, "invalid secretion accepted");
        alife::advance(*restored_ptr, 60);
        std::istringstream checkpoint(encode(*restored_ptr, *f_ptr, false));
        auto resumed_ptr = decode<CTrailGame>(checkpoint, *f_ptr, false);
        alife::advance(*resumed_ptr, 60);
        require(encode(*resumed_ptr, format<CBinary>(), false, true) ==
                    encode(*direct_ptr, format<CBinary>(), false, true),
                "evolving trail replay diverged");
    }
    const auto grazers =
        std::count_if(direct_ptr->m_creatures.begin(), direct_ptr->m_creatures.end(),
                      [](const auto& c) { return !hunter(*c); });
    require(grazers > 0 && direct_ptr->m_nextId > 36, "no surviving descendants at generation 120");
    // A lean environment allows survival but does not artificially prevent extinction.
    auto lean_ptr = evolving_trail_demo(2, TrailHabitat::LEAN);
    alife::advance(*lean_ptr, 600);
    require(std::any_of(lean_ptr->m_creatures.begin(), lean_ptr->m_creatures.end(),
                        [](const auto& c) { return !hunter(*c); }) &&
                std::any_of(lean_ptr->m_creatures.begin(), lean_ptr->m_creatures.end(),
                            [](const auto& c) { return hunter(*c); }),
            "lean seed 2 lost coexistence");
    auto collapse_ptr = evolving_trail_demo(1, TrailHabitat::LEAN);
    alife::advance(*collapse_ptr, 600);
    require(collapse_ptr->m_creatures.empty(), "lean seed 1 did not reproduce extinction");
    std::cout << "ALife evolving trails PASS: grazers=" << grazers
              << " hunters=" << direct_ptr->m_creatures.size() - grazers << '\n';
}

// Separate process: title-wide dynamic vocabulary is configured before use.
} // namespace alife
