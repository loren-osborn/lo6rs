/** @file
 * @brief Validate persistent world invariants before and after simulation.
 */
#include "simulation/rules.hpp"
#include <unordered_set>
#include <algorithm>

namespace alife {
void validate(const CGame& game) {
    require(bool(game.m_pLevel), "save has no level");
    validate_companions(game);
    validate(game.m_baseline);
    const auto& level = *game.m_pLevel;
    std::unordered_set<const CTerrain*> original_terrain;
    for (const auto& t : game.m_baseline.m_terrain)
        original_terrain.insert(t.get());
    for (const auto& t : level.m_terrain)
        require(!original_terrain.contains(t.get()), "original level aliases mutable terrain");
    require(!game.m_pLandmark || std::find(level.m_terrain.begin(), level.m_terrain.end(),
                                           game.m_pLandmark) != level.m_terrain.end(),
            "landmark not in world");
    auto terrain = grid(level);
    if (auto trails_ptr = dynamic_cast<const CTrailGame*>(&game)) {
        trails_ptr->m_trails.validate();
        require(trails_ptr->m_trails.m_format == PixelFormat::INDEXED8 &&
                    trails_ptr->m_trails.m_width == static_cast<unsigned>(level.m_width) &&
                    trails_ptr->m_trails.m_height == static_cast<unsigned>(level.m_height) &&
                    trails_ptr->m_trails.m_palette.m_bytes.size() == 1024 &&
                    trails_ptr->m_history.m_bytes.size() <= 256 &&
                    trails_ptr->m_history.m_bytes.size() <=
                        static_cast<std::size_t>(game.m_generation),
                "invalid trail world raster or history");
        for (auto p_ptr : CTrailGame::staticClassInfo().properties())
            p_ptr->type().validate(p_ptr->address(*trails_ptr));
        int weight = 0;
        for (const auto& row : trails_ptr->m_kernel)
            for (int v : row)
                weight += v;
        require(weight > 0, "empty diffusion kernel");
    }
    if (auto reproductive_ptr = dynamic_cast<const CReproductiveGame*>(&game)) {
        for (const auto& field : reproductive_ptr->m_matingFields) {
            field.validate();
            require(field.m_format == PixelFormat::INDEXED8 &&
                        field.m_width == static_cast<unsigned>(level.m_width) &&
                        field.m_height == static_cast<unsigned>(level.m_height) &&
                        field.m_palette.m_bytes.size() == 1024,
                    "invalid mating field");
        }
        for (auto p_ptr : CReproductiveGame::staticClassInfo().properties())
            p_ptr->type().validate(p_ptr->address(*reproductive_ptr));
        const auto births = static_cast<std::int64_t>(reproductive_ptr->m_clonalBirths) +
                            reproductive_ptr->m_sexualBirths;
        require(births < game.m_nextId && reproductive_ptr->m_strategyMutations <= births,
                "invalid reproductive counters");
    }
    require(game.m_rng != 0 && game.m_generation >= 0 && game.m_generation <= MAX_GENERATION &&
                game.m_nextId > 0 && game.m_creatures.size() <= MAX_POPULATION,
            "invalid game settings");
    std::unordered_set<int> ids, positions;
    auto tracked_ptr = game.m_pTracked.lock();
    bool found_bool = !tracked_ptr;
    int hunters = 0;
    std::unordered_set<const CCreature*> members;
    std::unordered_set<const CTerrain*> terrain_members;
    for (const auto& c : game.m_creatures)
        members.insert(c.get());
    for (const auto& t : level.m_terrain)
        terrain_members.insert(t.get());
    for (const auto& c : game.m_creatures) {
        require(c && c->m_livingType && c->m_id > 0 && c->m_id < game.m_nextId && c->m_energy > 0 &&
                    c->m_energy <= 100 && c->m_age >= 0 && c->m_age <= game.m_generation &&
                    c->m_thrift >= -1 && c->m_thrift <= 1 && inside(level, c->m_x, c->m_y),
                "invalid creature");
        creature_status_type()->validate(&c->m_status);
        int p = cell(level, c->m_x, c->m_y);
        require(open(terrain, p, &c->m_livingType) && ids.insert(c->m_id).second &&
                    positions.insert(p).second,
                "duplicate or blocked creature");
        if (auto target_ptr = c->m_pCreatureTarget.lock())
            require(target_ptr.get() != c.get() && members.contains(target_ptr.get()),
                    "invalid creature target");
        if (auto target_ptr = c->m_pFoodTarget.lock())
            require(terrain_members.contains(target_ptr.get()), "food target not in world");
        if (auto cooperative_ptr = dynamic_cast<const CCooperativeCreature*>(c.get())) {
            require(cooperative_ptr->m_reserve >= 1 && cooperative_ptr->m_reserve <= 100,
                    "invalid cooperative energy reserve");
            for (const auto& [id, reference] : cooperative_ptr->m_allies) {
                auto ally_ptr = reference.lock();
                require(ally_ptr && ally_ptr.get() != c.get() && id == ally_ptr->m_id &&
                            members.contains(ally_ptr.get()) && hunter(*ally_ptr) == hunter(*c),
                        "invalid cooperative ally");
            }
        }
        if (auto ecological_ptr = dynamic_cast<const CEcologicalCreature*>(c.get())) {
            ecology_senses_type()->validate(&ecological_ptr->m_senses);
            require(!ecological_ptr->m_waypoint || inside(level, ecological_ptr->m_waypoint->m_x,
                                                          ecological_ptr->m_waypoint->m_y),
                    "waypoint outside level");
        }
        if (auto evolving_ptr = dynamic_cast<const CEvolvingTrailCreature*>(c.get())) {
            require(evolving_ptr->m_trailResponse >= -3 && evolving_ptr->m_trailResponse <= 3 &&
                        evolving_ptr->m_emission >= 0 && evolving_ptr->m_emission <= 3,
                    "invalid inherited trail traits");
        }
        if (auto reproductive_ptr = dynamic_cast<const CReproductiveCreature*>(c.get())) {
            require(dynamic_cast<const CReproductiveGame*>(&game) && !hunter(*c),
                    "reproductive grazer outside reproductive world");
            for (auto property_ptr : CReproductiveCreature::staticClassInfo().properties())
                property_ptr->type().validate(property_ptr->address(*reproductive_ptr));
        }
        if (auto genetic_ptr = dynamic_cast<const CGeneticCreature*>(c.get())) {
            require(genetic_ptr->m_genome.m_loci.contains("thrift"), "missing thrift locus");
            for (auto property_ptr : CGenome::staticClassInfo().properties())
                property_ptr->type().validate(property_ptr->address(genetic_ptr->m_genome));
        }
        if (c == tracked_ptr)
            found_bool = true;
        if (hunter(*c))
            ++hunters;
    }
    require(found_bool, "tracked creature not in population");
    require(hunters <= level.m_hunterLimit, "hunter population exceeds level limit");
}
} // namespace alife
