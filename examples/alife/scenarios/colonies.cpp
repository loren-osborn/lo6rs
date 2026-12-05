/** @file
 * @brief Cooperative and genetic starting populations.
 */
#include "scenarios/worlds.hpp"
#include "persistence.hpp"
#include "simulation/rules.hpp"
#include "runtime/species.hpp"

namespace alife {
std::shared_ptr<CGame> cooperative_demo() {
    auto game = memory::make_shared<CGame>();
    game->m_pLevel = memory::make_shared<CLevel>(8, 8);
    game->m_pLevel->m_title = "Cooperative colony";
    game->m_pLevel->m_grazerStart = 2;
    game->m_pLevel->m_hunterStart = 0;
    game->m_pLevel->m_hunterLimit = 0;
    game->m_pLevel->m_ambientFood = 1;
    game->m_baseline = *game->m_pLevel;
    auto donor = memory::make_shared<CCooperativeCreature>();
    auto recipient = memory::make_shared<CCooperativeCreature>();
    for (auto& member : {donor, recipient}) {
        member->set_type(living_types().findCanonicalId("grazer"));
        member->m_id = game->m_nextId++;
        member->m_x = member->m_id + 1;
        member->m_y = 3;
        member->m_status &= ~(1u << enabled_bit);
        game->m_creatures.push_back(member);
    }
    donor->m_energy = 25;
    recipient->m_energy = 5;
    donor->m_allies.emplace(recipient->m_id, recipient);
    recipient->m_allies.emplace(donor->m_id, donor);
    game->m_pTracked = donor;
    validate(*game);
    return game;
}
std::shared_ptr<CGame> genome_demo() {
    auto game = memory::make_shared<CGame>();
    game->m_pLevel = memory::make_shared<CLevel>(8, 8);
    game->m_pLevel->m_title = "Genome experiment";
    game->m_pLevel->m_grazerStart = 1;
    game->m_pLevel->m_hunterStart = 0;
    game->m_pLevel->m_hunterLimit = 0;
    game->m_pLevel->m_ambientFood = 1;
    game->m_pLandmark = place<CSpring>(*game->m_pLevel, 1, 1);
    place<CFood>(*game->m_pLevel, 6, 6);
    game->m_baseline = *clone_level(*game->m_pLevel);
    auto founder = memory::make_shared<CGeneticCreature>();
    founder->set_type(living_types().findCanonicalId("grazer"));
    founder->m_genome.m_preferences["affinity"].emplace_back(living_types().findCanonicalId("scout"));
    founder->m_id = game->m_nextId++;
    founder->m_x = founder->m_y = 3;
    founder->m_energy = 70;
    founder->m_status &= ~(1u << enabled_bit);
    game->m_creatures.push_back(founder);
    game->m_pTracked = founder;
    validate(*game);
    return game;
}
#ifdef LO6RS_ALIFE_JS
std::shared_ptr<CGame> species_demo(std::string_view name) {
    require(script_species_host, "species-demo requires --species SCRIPT");
    auto game = genome_demo();
    const auto& cls = script_species_host->find(name);
    auto founder = std::dynamic_pointer_cast<CGeneticCreature>(create(false, &cls));
    require(bool(founder), "invalid genetic species factory");
    // Copy only the inherited native portion, keeping the authoritative runtime slots.
    static_cast<CGeneticCreature&>(*founder) =
        dynamic_cast<const CGeneticCreature&>(*game->m_creatures.front());
    founder->m_status |= 1u << enabled_bit;
    game->m_creatures.front() = founder;
    game->m_pTracked = founder;
    validate(*game);
    return game;
}
#endif
} // namespace alife
