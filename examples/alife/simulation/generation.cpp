/** @file
 * @brief Schedule deterministic turns, births, cleanup and bounded advancement.
 */
#include "simulation/rules.hpp"

namespace alife {
// Sequential turns with a deterministic randomized direction tie-break.
// Newborns act next generation; dead creatures are removed after this turn.
void step(CGame& game, const CLevel& level, const Grid& terrain) {
    const auto nutrients = fertility(level);
    auto trails = dynamic_cast<CTrailGame*>(&game);
    if (trails)
        diffuse(*trails, level);
    auto reproductive = dynamic_cast<CReproductiveGame*>(&game);
    if (reproductive) {
        for (auto& field : reproductive->mating_fields)
            diffuse_image(field, reproductive->kernel, reproductive->decay, level);
        for (auto& c : game.creatures)
            if (auto individual = dynamic_cast<CReproductiveCreature*>(c.get());
                individual && individual->cooldown)
                --individual->cooldown;
    }
    std::vector<CCreature*> occupied(terrain.size());
    for (auto& c : game.creatures)
        occupied[cell(level, c->x, c->y)] = c.get();
    auto initial = game.creatures.size();
    std::size_t live = initial;
    int hunters = static_cast<int>(std::count_if(game.creatures.begin(), game.creatures.end(),
                                                 [](const auto& c) { return hunter(*c); }));
    constexpr int dx[] = {0, 1, 0, -1, 0};
    constexpr int dy[] = {0, 0, 1, 0, -1};
    for (std::size_t i = 0; i < initial; ++i) {
        auto c = game.creatures[i]; // vector may grow
        if (c->energy <= 0)
            continue;
        bool h = hunter(*c);
        if (auto genetic = dynamic_cast<CGeneticCreature*>(c.get()))
            genetic->express_genome();
        choose_targets(*c, game, level);
        int old = cell(level, c->x, c->y), best = old, best_score = -10000;
        int rotation = random(game.rng, 5);
        bool attacked = false;
        const bool can_move =
            c->movement_enabled() && c->behavior() != Behavior::REST && c->permits_movement();
        for (int j = 0; j < 5; ++j) {
            int d = (j + rotation) % 5, x = c->x + dx[d], y = c->y + dy[d];
            if (d && !can_move)
                continue;
            if (!inside(level, x, y))
                continue;
            int p = cell(level, x, y);
            if (!open(terrain, p, &c->living_type)) {
                auto wall = dynamic_cast<CWall*>(terrain[p]);
                if (h && !attacked && wall && wall->wall_type->destructible) {
                    --wall->hp;
                    attacked = true;
                }
                if (!open(terrain, p, &c->living_type))
                    continue;
            }
            auto other = occupied[p];
            // Food patches shelter grazers from predation. Hunters may
            // cross an unoccupied patch but cannot attack a grazer there.
            bool prey = other && other != c.get() && h && !hunter(*other) &&
                        !dynamic_cast<const CFood*>(terrain[p]);
            if (other && other != c.get() && !prey)
                continue;
            int effect = terrain[p] ? terrain[p]->effect() : 0;
            if (!h && !nutrients.empty())
                effect += nutrients[p];
            if (h && dynamic_cast<const CFood*>(terrain[p]))
                effect = 0;
            // Small exploration term avoids completely stationary agents.
            int score = effect + (prey ? 20 : 0) + random(game.rng, 13) - (p == old ? 2 : 0) +
                        target_bias(*c, x, y);
            if (trails)
                score += trail_bias(*trails, *c, old, p);
            if (reproductive)
                score += mating_bias(*reproductive, *c, old, p);
            if (score > best_score) {
                best = p;
                best_score = score;
            }
        }
        auto victim = occupied[best];
        if (victim && victim != c.get()) {
            victim->energy = 0;
            occupied[best] = nullptr;
            --live;
            c->energy += level.prey_reward;
        }
        occupied[old] = nullptr;
        c->x = best % level.width;
        c->y = best / level.width;
        auto t = terrain[best];
        int effect = t ? t->effect() : 0;
        if (!h && !nutrients.empty())
            effect += nutrients[best];
        if (h && dynamic_cast<const CFood*>(t))
            effect = 0;
        c->energy =
            std::min(100, c->energy + effect + (h ? 0 : level.ambient_food) -
                              std::max(1, c->living_type->metabolism - c->thrift + c->modifier()) -
                              (trails ? trail_cost(*c) : 0));
        if (auto individual = dynamic_cast<CReproductiveCreature*>(c.get());
            individual && mating_ready(*individual) && expression(individual->mating_emission) == 3)
            --c->energy;
        ++c->age;
        // Finite lifespan ensures turnover, including in abundant environments.
        if (c->age >= c->living_type->lifespan)
            c->energy = 0;
        if (c->energy <= 0) {
            --live;
            if (h)
                --hunters;
            continue;
        }
        occupied[best] = c.get();
        if (trails) {
            // Learning is local to this living creature. Newborns deliberately
            // do not inherit acquired preferences (their dynamic bag is empty).
            for (const auto& entry : c->dynamicProperties()) {
                if (entry.m_key != "Trail response" || entry.m_tag != "trail-response")
                    continue;
                int previous = entry.m_value.get<int>();
                int learned = std::clamp(previous + (effect > 0) - (effect < 0), -2, 2);
                if (learned != previous)
                    c->setDynamicProperty("Trail response", learned);
                break; // the bag may have been replaced
            }
        }
        // Stable map order makes multiple donations reproducible. Share only
        // surplus, with adjacent living allies below this creature's reserve.
        if (auto cooperative = dynamic_cast<CCooperativeCreature*>(c.get())) {
            for (const auto& entry : cooperative->allies) {
                auto ally = entry.second.lock();
                if (!ally || ally->energy <= 0 || distance(c->x, c->y, *ally) > 1)
                    continue;
                const int amount = std::min(
                    {4, c->energy - cooperative->reserve, cooperative->reserve - ally->energy});
                if (amount > 0) {
                    c->energy -= amount;
                    ally->energy += amount;
                }
            }
        }
        if (dynamic_cast<CReproductiveCreature*>(c.get()))
            continue; // handled once, after all existing creatures have moved
        if (c->energy < c->living_type->reproduction || live >= max_population ||
            (h && hunters >= level.hunter_limit))
            continue;
        if (clonal_birth(game, level, terrain, occupied, *c, h)) {
            ++live;
            if (h)
                ++hunters;
        }
    }
    if (reproductive)
        reproduce(*reproductive, level, terrain, occupied, initial, live);
    remove_dead(game);
    if (trails)
        record_trails(*trails, level);
    if (reproductive)
        record_mating_fields(*reproductive, level);
    ++game.generation;
}
void advance(CGame& game, int count) {
    validate(game);
    require(count >= 0 && count <= max_generation - game.generation, "invalid generation count");
    auto& level = *game.level;
    for (int i = 0; i < count; ++i) {
        step(game, level, grid(level));
        std::erase_if(level.terrain, [&](const auto& t) {
            auto wall = dynamic_cast<CWall*>(t.get());
            if (wall && !wall->solid()) {
                if (game.landmark == t)
                    game.landmark.reset();
                return true;
            }
            return false;
        });
    }
    validate(game);
}
} // namespace alife
