/** @file
 * @brief Cooperative and genetic starting populations.
 */
#include "scenarios/worlds.hpp"
#include "persistence.hpp"
#include "simulation/rules.hpp"
#include "runtime/species.hpp"

namespace alife {
std::shared_ptr<CGame> cooperative_demo() {
    auto game_ptr = memory::make_shared<CGame>();
    game_ptr->m_pLevel = memory::make_shared<CLevel>(8, 8);
    game_ptr->m_pLevel->m_title = "Cooperative colony";
    game_ptr->m_pLevel->m_grazerStart = 2;
    game_ptr->m_pLevel->m_hunterStart = 0;
    game_ptr->m_pLevel->m_hunterLimit = 0;
    game_ptr->m_pLevel->m_ambientFood = 1;
    game_ptr->m_baseline = *game_ptr->m_pLevel;
    auto donor_ptr = memory::make_shared<CCooperativeCreature>();
    auto recipient_ptr = memory::make_shared<CCooperativeCreature>();
    for (auto& member : {donor_ptr, recipient_ptr}) {
        member->setType(living_types().findCanonicalId("grazer"));
        member->m_id = game_ptr->m_nextId++;
        member->m_x = member->m_id + 1;
        member->m_y = 3;
        member->m_status &= ~(1u << ENABLED_BIT);
        game_ptr->m_creatures.push_back(member);
    }
    donor_ptr->m_energy = 25;
    recipient_ptr->m_energy = 5;
    donor_ptr->m_allies.emplace(recipient_ptr->m_id, recipient_ptr);
    recipient_ptr->m_allies.emplace(donor_ptr->m_id, donor_ptr);
    game_ptr->m_pTracked = donor_ptr;
    validate(*game_ptr);
    return game_ptr;
}
std::shared_ptr<CGame> genome_demo() {
    auto game_ptr = memory::make_shared<CGame>();
    game_ptr->m_pLevel = memory::make_shared<CLevel>(8, 8);
    game_ptr->m_pLevel->m_title = "Genome experiment";
    game_ptr->m_pLevel->m_grazerStart = 1;
    game_ptr->m_pLevel->m_hunterStart = 0;
    game_ptr->m_pLevel->m_hunterLimit = 0;
    game_ptr->m_pLevel->m_ambientFood = 1;
    game_ptr->m_pLandmark = place<CSpring>(*game_ptr->m_pLevel, 1, 1);
    place<CFood>(*game_ptr->m_pLevel, 6, 6);
    game_ptr->m_baseline = *clone_level(*game_ptr->m_pLevel);
    auto founder_ptr = memory::make_shared<CGeneticCreature>();
    founder_ptr->setType(living_types().findCanonicalId("grazer"));
    founder_ptr->m_genome.m_preferences["affinity"].emplace_back(
        living_types().findCanonicalId("scout"));
    founder_ptr->m_id = game_ptr->m_nextId++;
    founder_ptr->m_x = founder_ptr->m_y = 3;
    founder_ptr->m_energy = 70;
    founder_ptr->m_status &= ~(1u << ENABLED_BIT);
    game_ptr->m_creatures.push_back(founder_ptr);
    game_ptr->m_pTracked = founder_ptr;
    validate(*game_ptr);
    return game_ptr;
}
#ifdef LO6RS_ALIFE_JS
std::shared_ptr<CGame> species_demo(std::string_view name) {
    require(g_pScriptSpeciesHost, "species-demo requires --species SCRIPT");
    auto game = genome_demo();
    const auto& cls = g_pScriptSpeciesHost->find(name);
    auto founder = std::dynamic_pointer_cast<CGeneticCreature>(create(false, &cls));
    require(bool(founder), "invalid genetic species factory");
    // Copy only the inherited native portion, keeping the authoritative runtime slots.
    static_cast<CGeneticCreature&>(*founder) =
        dynamic_cast<const CGeneticCreature&>(*game->m_creatures.front());
    founder->m_status |= 1u << ENABLED_BIT;
    game->m_creatures.front() = founder;
    game->m_pTracked = founder;
    validate(*game);
    return game;
}
#endif
} // namespace alife
