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
        for (auto& field : reproductive->m_matingFields)
            diffuse_image(field, reproductive->m_kernel, reproductive->m_decay, level);
        for (auto& c : game.m_creatures)
            if (auto individual = dynamic_cast<CReproductiveCreature*>(c.get());
                individual && individual->m_cooldown)
                --individual->m_cooldown;
    }
    std::vector<CCreature*> occupied(terrain.size());
    for (auto& c : game.m_creatures)
        occupied[cell(level, c->m_x, c->m_y)] = c.get();
    auto initial = game.m_creatures.size();
    std::size_t live = initial;
    int hunters = static_cast<int>(std::count_if(game.m_creatures.begin(), game.m_creatures.end(),
                                                 [](const auto& c) { return hunter(*c); }));
    constexpr int dx[] = {0, 1, 0, -1, 0};
    constexpr int dy[] = {0, 0, 1, 0, -1};
    for (std::size_t i = 0; i < initial; ++i) {
        auto c = game.m_creatures[i]; // vector may grow
        if (c->m_energy <= 0)
            continue;
        bool h = hunter(*c);
        if (auto genetic = dynamic_cast<CGeneticCreature*>(c.get()))
            genetic->express_genome();
        choose_targets(*c, game, level);
        int old = cell(level, c->m_x, c->m_y), best = old, best_score = -10000;
        int rotation = random(game.m_rng, 5);
        bool attacked = false;
        const bool can_move =
            c->movement_enabled() && c->behavior() != Behavior::REST && c->permits_movement();
        for (int j = 0; j < 5; ++j) {
            int d = (j + rotation) % 5, x = c->m_x + dx[d], y = c->m_y + dy[d];
            if (d && !can_move)
                continue;
            if (!inside(level, x, y))
                continue;
            int p = cell(level, x, y);
            if (!open(terrain, p, &c->m_livingType)) {
                auto wall = dynamic_cast<CWall*>(terrain[p]);
                if (h && !attacked && wall && wall->m_wallType->m_bDestructible) {
                    --wall->m_hp;
                    attacked = true;
                }
                if (!open(terrain, p, &c->m_livingType))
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
            int score = effect + (prey ? 20 : 0) + random(game.m_rng, 13) - (p == old ? 2 : 0) +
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
            victim->m_energy = 0;
            occupied[best] = nullptr;
            --live;
            c->m_energy += level.m_preyReward;
        }
        occupied[old] = nullptr;
        c->m_x = best % level.m_width;
        c->m_y = best / level.m_width;
        auto t = terrain[best];
        int effect = t ? t->effect() : 0;
        if (!h && !nutrients.empty())
            effect += nutrients[best];
        if (h && dynamic_cast<const CFood*>(t))
            effect = 0;
        c->m_energy =
            std::min(100, c->m_energy + effect + (h ? 0 : level.m_ambientFood) -
                              std::max(1, c->m_livingType->m_metabolism - c->m_thrift + c->modifier()) -
                              (trails ? trail_cost(*c) : 0));
        if (auto individual = dynamic_cast<CReproductiveCreature*>(c.get());
            individual && mating_ready(*individual) && expression(individual->m_matingEmission) == 3)
            --c->m_energy;
        ++c->m_age;
        // Finite lifespan ensures turnover, including in abundant environments.
        if (c->m_age >= c->m_livingType->m_lifespan)
            c->m_energy = 0;
        if (c->m_energy <= 0) {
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
            for (const auto& entry : cooperative->m_allies) {
                auto ally = entry.second.lock();
                if (!ally || ally->m_energy <= 0 || distance(c->m_x, c->m_y, *ally) > 1)
                    continue;
                const int amount = std::min(
                    {4, c->m_energy - cooperative->m_reserve, cooperative->m_reserve - ally->m_energy});
                if (amount > 0) {
                    c->m_energy -= amount;
                    ally->m_energy += amount;
                }
            }
        }
        if (dynamic_cast<CReproductiveCreature*>(c.get()))
            continue; // handled once, after all existing creatures have moved
        if (c->m_energy < c->m_livingType->m_reproduction || live >= max_population ||
            (h && hunters >= level.m_hunterLimit))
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
    ++game.m_generation;
}
void advance(CGame& game, int count) {
    validate(game);
    require(count >= 0 && count <= max_generation - game.m_generation, "invalid generation count");
    auto& level = *game.m_pLevel;
    for (int i = 0; i < count; ++i) {
        step(game, level, grid(level));
        std::erase_if(level.m_terrain, [&](const auto& t) {
            auto wall = dynamic_cast<CWall*>(t.get());
            if (wall && !wall->solid()) {
                if (game.m_pLandmark == t)
                    game.m_pLandmark.reset();
                return true;
            }
            return false;
        });
    }
    validate(game);
}
} // namespace alife
