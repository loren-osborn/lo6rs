/** @file
 * @brief Evolution and trail trait persistence.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_evolving_trails() {
    auto world = evolving_trail_demo();
    auto& first = dynamic_cast<CEvolvingTrailCreature&>(*world->creatures.front());
    const auto original = encode(*world, format<CBinary>(), false);
    const int p = cell(*world->level, first.x, first.y);
    const int q = p == 0 ? 1 : p - 1;
    world->trails.m_pixels.m_bytes[q] = 120;
    first.trail_response = 3;
    require(trail_bias(*world, first, p, q) == 30, "inherited attraction ignored");
    first.trail_response = -3;
    require(trail_bias(*world, first, p, q) == -30, "inherited avoidance ignored");
    first.emission = 3;
    require(trail_cost(first) == 2, "strong senses and secretion have no cost");
    first.trail_response = 0;
    first.emission = 0;
    require(trail_cost(first) == 0, "neutral traits cost energy");
    {
        auto& second = dynamic_cast<CEvolvingTrailCreature&>(*world->creatures[1]);
        second.emission = 3;
        const int other = cell(*world->level, second.x, second.y);
        std::fill(world->trails.m_pixels.m_bytes.begin(), world->trails.m_pixels.m_bytes.end(),
                  std::uint8_t{0});
        record_trails(*world, *world->level);
        require(world->trails.m_pixels.m_bytes[p] == 0 &&
                    world->trails.m_pixels.m_bytes[other] == world->deposit,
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
        auto breeding = evolving_trail_demo();
        auto parent = breeding->creatures.front();
        auto& traits = dynamic_cast<CEvolvingTrailCreature&>(*parent);
        breeding->creatures = {parent};
        breeding->tracked = parent;
        parent->creature_target.reset();
        parent->energy = 90;
        parent->status &= static_cast<std::uint16_t>(~(1u << enabled_bit));
        traits.trail_response = -1;
        traits.emission = 2;
        breeding->level->mutation_rate = rate;
        alife::advance(*breeding, 1);
        require(breeding->creatures.size() == 2, "evolving parent did not reproduce");
        auto& child = dynamic_cast<CEvolvingTrailCreature&>(*breeding->creatures.back());
        const int change = std::abs(child.trail_response + 1) + std::abs(child.emission - 2);
        require(change == (rate ? 1 : 0), "offspring trait inheritance or mutation failed");
        require(traits.trail_response == -1 && traits.emission == 2, "mutation changed parent");
    }
    auto direct = evolving_trail_demo();
    alife::advance(*direct, 120);
    for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        std::istringstream input(original);
        auto restored = decode<CTrailGame>(input, format<CBinary>(), false);
        auto& individual = dynamic_cast<CEvolvingTrailCreature&>(*restored->creatures.front());
        auto saved = individual.trail_response;
        editor::CSession edit;
        edit.select(individual);
        edit.edit("trail_response", saved == 3 ? -3 : 3);
        require(edit.undo() && individual.trail_response == saved, "trait edit undo failed");
        bool rejected = false;
        try {
            edit.edit("emission", 4);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected, "invalid secretion accepted");
        alife::advance(*restored, 60);
        std::istringstream checkpoint(encode(*restored, *f, false));
        auto resumed = decode<CTrailGame>(checkpoint, *f, false);
        alife::advance(*resumed, 60);
        require(encode(*resumed, format<CBinary>(), false, true) ==
                    encode(*direct, format<CBinary>(), false, true),
                "evolving trail replay diverged");
    }
    const auto grazers = std::count_if(direct->creatures.begin(), direct->creatures.end(),
                                       [](const auto& c) { return !hunter(*c); });
    require(grazers > 0 && direct->next_id > 36, "no surviving descendants at generation 120");
    // A lean environment allows survival but does not artificially prevent extinction.
    auto lean = evolving_trail_demo(2, TrailHabitat::LEAN);
    alife::advance(*lean, 600);
    require(std::any_of(lean->creatures.begin(), lean->creatures.end(),
                        [](const auto& c) { return !hunter(*c); }) &&
                std::any_of(lean->creatures.begin(), lean->creatures.end(),
                            [](const auto& c) { return hunter(*c); }),
            "lean seed 2 lost coexistence");
    auto collapse = evolving_trail_demo(1, TrailHabitat::LEAN);
    alife::advance(*collapse, 600);
    require(collapse->creatures.empty(), "lean seed 1 did not reproduce extinction");
    std::cout << "ALife evolving trails PASS: grazers=" << grazers
              << " hunters=" << direct->creatures.size() - grazers << '\n';
}

// Separate process: title-wide dynamic vocabulary is configured before use.
} // namespace alife
