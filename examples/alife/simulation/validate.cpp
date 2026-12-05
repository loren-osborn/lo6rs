/** @file
 * @brief Validate persistent world invariants before and after simulation.
 */
#include "simulation/rules.hpp"
#include <unordered_set>
#include <algorithm>

namespace alife {
void validate(const CGame& game) {
    require(bool(game.level), "save has no level");
    validate_companions(game);
    validate(game.baseline);
    const auto& level = *game.level;
    std::unordered_set<const CTerrain*> original_terrain;
    for (const auto& t : game.baseline.terrain)
        original_terrain.insert(t.get());
    for (const auto& t : level.terrain)
        require(!original_terrain.contains(t.get()), "original level aliases mutable terrain");
    require(!game.landmark || std::find(level.terrain.begin(), level.terrain.end(),
                                        game.landmark) != level.terrain.end(),
            "landmark not in world");
    auto terrain = grid(level);
    if (auto trails = dynamic_cast<const CTrailGame*>(&game)) {
        trails->trails.validate();
        require(trails->trails.m_format == PixelFormat::INDEXED8 &&
                    trails->trails.m_width == static_cast<unsigned>(level.width) &&
                    trails->trails.m_height == static_cast<unsigned>(level.height) &&
                    trails->trails.m_palette.m_bytes.size() == 1024 &&
                    trails->history.m_bytes.size() <= 256 &&
                    trails->history.m_bytes.size() <= static_cast<std::size_t>(game.generation),
                "invalid trail world raster or history");
        for (auto p : CTrailGame::staticClassInfo().properties())
            p->type().validate(p->address(*trails));
        int weight = 0;
        for (const auto& row : trails->kernel)
            for (int v : row)
                weight += v;
        require(weight > 0, "empty diffusion kernel");
    }
    if (auto reproductive = dynamic_cast<const CReproductiveGame*>(&game)) {
        for (const auto& field : reproductive->mating_fields) {
            field.validate();
            require(field.m_format == PixelFormat::INDEXED8 &&
                        field.m_width == static_cast<unsigned>(level.width) &&
                        field.m_height == static_cast<unsigned>(level.height) &&
                        field.m_palette.m_bytes.size() == 1024,
                    "invalid mating field");
        }
        for (auto p : CReproductiveGame::staticClassInfo().properties())
            p->type().validate(p->address(*reproductive));
        const auto births =
            static_cast<std::int64_t>(reproductive->clonal_births) + reproductive->sexual_births;
        require(births < game.next_id && reproductive->strategy_mutations <= births,
                "invalid reproductive counters");
    }
    require(game.rng != 0 && game.generation >= 0 && game.generation <= max_generation &&
                game.next_id > 0 && game.creatures.size() <= max_population,
            "invalid game settings");
    std::unordered_set<int> ids, positions;
    auto tracked = game.tracked.lock();
    bool found = !tracked;
    int hunters = 0;
    std::unordered_set<const CCreature*> members;
    std::unordered_set<const CTerrain*> terrain_members;
    for (const auto& c : game.creatures)
        members.insert(c.get());
    for (const auto& t : level.terrain)
        terrain_members.insert(t.get());
    for (const auto& c : game.creatures) {
        require(c && c->living_type && c->id > 0 && c->id < game.next_id && c->energy > 0 &&
                    c->energy <= 100 && c->age >= 0 && c->age <= game.generation &&
                    c->thrift >= -1 && c->thrift <= 1 && inside(level, c->x, c->y),
                "invalid creature");
        creature_status_type()->validate(&c->status);
        int p = cell(level, c->x, c->y);
        require(open(terrain, p, &c->living_type) && ids.insert(c->id).second &&
                    positions.insert(p).second,
                "duplicate or blocked creature");
        if (auto target = c->creature_target.lock())
            require(target.get() != c.get() && members.contains(target.get()),
                    "invalid creature target");
        if (auto target = c->food_target.lock())
            require(terrain_members.contains(target.get()), "food target not in world");
        if (auto cooperative = dynamic_cast<const CCooperativeCreature*>(c.get())) {
            require(cooperative->reserve >= 1 && cooperative->reserve <= 100,
                    "invalid cooperative energy reserve");
            for (const auto& [id, reference] : cooperative->allies) {
                auto ally = reference.lock();
                require(ally && ally.get() != c.get() && id == ally->id &&
                            members.contains(ally.get()) && hunter(*ally) == hunter(*c),
                        "invalid cooperative ally");
            }
        }
        if (auto ecological = dynamic_cast<const CEcologicalCreature*>(c.get())) {
            ecology_senses_type()->validate(&ecological->senses);
            require(!ecological->waypoint ||
                        inside(level, ecological->waypoint->m_x, ecological->waypoint->m_y),
                    "waypoint outside level");
        }
        if (auto evolving = dynamic_cast<const CEvolvingTrailCreature*>(c.get())) {
            require(evolving->trail_response >= -3 && evolving->trail_response <= 3 &&
                        evolving->emission >= 0 && evolving->emission <= 3,
                    "invalid inherited trail traits");
        }
        if (auto reproductive = dynamic_cast<const CReproductiveCreature*>(c.get())) {
            require(dynamic_cast<const CReproductiveGame*>(&game) && !hunter(*c),
                    "reproductive grazer outside reproductive world");
            for (auto property : CReproductiveCreature::staticClassInfo().properties())
                property->type().validate(property->address(*reproductive));
        }
        if (auto genetic = dynamic_cast<const CGeneticCreature*>(c.get())) {
            require(genetic->genome.loci.contains("thrift"), "missing thrift locus");
            for (auto property : CGenome::staticClassInfo().properties())
                property->type().validate(property->address(genetic->genome));
        }
        if (c == tracked)
            found = true;
        if (hunter(*c))
            ++hunters;
    }
    require(found, "tracked creature not in population");
    require(hunters <= level.hunter_limit, "hunter population exceeds level limit");
}
} // namespace alife
