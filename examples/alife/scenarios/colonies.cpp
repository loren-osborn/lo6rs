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
    game->level = memory::make_shared<CLevel>(8, 8);
    game->level->title = "Cooperative colony";
    game->level->grazer_start = 2;
    game->level->hunter_start = 0;
    game->level->hunter_limit = 0;
    game->level->ambient_food = 1;
    game->baseline = *game->level;
    auto donor = memory::make_shared<CCooperativeCreature>();
    auto recipient = memory::make_shared<CCooperativeCreature>();
    for (auto& member : {donor, recipient}) {
        member->set_type(living_types().findCanonicalId("grazer"));
        member->id = game->next_id++;
        member->x = member->id + 1;
        member->y = 3;
        member->status &= ~(1u << enabled_bit);
        game->creatures.push_back(member);
    }
    donor->energy = 25;
    recipient->energy = 5;
    donor->allies.emplace(recipient->id, recipient);
    recipient->allies.emplace(donor->id, donor);
    game->tracked = donor;
    validate(*game);
    return game;
}
std::shared_ptr<CGame> genome_demo() {
    auto game = memory::make_shared<CGame>();
    game->level = memory::make_shared<CLevel>(8, 8);
    game->level->title = "Genome experiment";
    game->level->grazer_start = 1;
    game->level->hunter_start = 0;
    game->level->hunter_limit = 0;
    game->level->ambient_food = 1;
    game->landmark = place<CSpring>(*game->level, 1, 1);
    place<CFood>(*game->level, 6, 6);
    game->baseline = *clone_level(*game->level);
    auto founder = memory::make_shared<CGeneticCreature>();
    founder->set_type(living_types().findCanonicalId("grazer"));
    founder->genome.preferences["affinity"].emplace_back(living_types().findCanonicalId("scout"));
    founder->id = game->next_id++;
    founder->x = founder->y = 3;
    founder->energy = 70;
    founder->status &= ~(1u << enabled_bit);
    game->creatures.push_back(founder);
    game->tracked = founder;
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
        dynamic_cast<const CGeneticCreature&>(*game->creatures.front());
    founder->status |= 1u << enabled_bit;
    game->creatures.front() = founder;
    game->tracked = founder;
    validate(*game);
    return game;
}
#endif
} // namespace alife
