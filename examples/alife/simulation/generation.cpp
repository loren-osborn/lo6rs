/** @file
 * @brief Schedule deterministic turns, births, cleanup and bounded advancement.
 */
#include "simulation/rules.hpp"

namespace alife {
// Sequential turns with a deterministic randomized direction tie-break.
// Newborns act next generation; dead creatures are removed after this turn.
void step(CGame& game, const CLevel& level, const Grid& terrain) {
    const auto nutrients = fertility(level);
    auto trails_ptr = dynamic_cast<CTrailGame*>(&game);
    if (trails_ptr)
        diffuse(*trails_ptr, level);
    auto reproductive_ptr = dynamic_cast<CReproductiveGame*>(&game);
    if (reproductive_ptr) {
        for (auto& field : reproductive_ptr->m_matingFields)
            diffuse_image(field, reproductive_ptr->m_kernel, reproductive_ptr->m_decay, level);
        for (auto& c : game.m_creatures)
            if (auto individual_ptr = dynamic_cast<CReproductiveCreature*>(c.get());
                individual_ptr && individual_ptr->m_cooldown)
                --individual_ptr->m_cooldown;
    }
    std::vector<CCreature*> occupied(terrain.size());
    for (auto& c : game.m_creatures)
        occupied[cell(level, c->m_x, c->m_y)] = c.get();
    auto initial = game.m_creatures.size();
    std::size_t live = initial;
    int hunters = static_cast<int>(std::count_if(game.m_creatures.begin(), game.m_creatures.end(),
                                                 [](const auto& c) { return hunter(*c); }));
    constexpr int DX[] = {0, 1, 0, -1, 0};
    constexpr int DY[] = {0, 0, 1, 0, -1};
    for (std::size_t i = 0; i < initial; ++i) {
        auto c_ptr = game.m_creatures[i]; // vector may grow
        if (c_ptr->m_energy <= 0)
            continue;
        bool h_bool = hunter(*c_ptr);
        if (auto genetic_ptr = dynamic_cast<CGeneticCreature*>(c_ptr.get()))
            genetic_ptr->expressGenome();
        choose_targets(*c_ptr, game, level);
        int old = cell(level, c_ptr->m_x, c_ptr->m_y), best = old, best_score = -10000;
        int rotation = random(game.m_rng, 5);
        bool attacked_bool = false;
        const bool can_move_bool = c_ptr->movementEnabled() &&
                                   c_ptr->behavior() != Behavior::REST && c_ptr->permitsMovement();
        for (int j = 0; j < 5; ++j) {
            int d = (j + rotation) % 5, x = c_ptr->m_x + DX[d], y = c_ptr->m_y + DY[d];
            if (d && !can_move_bool)
                continue;
            if (!inside(level, x, y))
                continue;
            int p = cell(level, x, y);
            if (!open(terrain, p, &c_ptr->m_livingType)) {
                auto wall_ptr = dynamic_cast<CWall*>(terrain[p]);
                if (h_bool && !attacked_bool && wall_ptr && wall_ptr->m_wallType->m_bDestructible) {
                    --wall_ptr->m_hp;
                    attacked_bool = true;
                }
                if (!open(terrain, p, &c_ptr->m_livingType))
                    continue;
            }
            auto other_ptr = occupied[p];
            // Food patches shelter grazers from predation. Hunters may
            // cross an unoccupied patch but cannot attack a grazer there.
            bool prey_bool = other_ptr && other_ptr != c_ptr.get() && h_bool &&
                             !hunter(*other_ptr) && !dynamic_cast<const CFood*>(terrain[p]);
            if (other_ptr && other_ptr != c_ptr.get() && !prey_bool)
                continue;
            int effect = terrain[p] ? terrain[p]->effect() : 0;
            if (!h_bool && !nutrients.empty())
                effect += nutrients[p];
            if (h_bool && dynamic_cast<const CFood*>(terrain[p]))
                effect = 0;
            // Small exploration term avoids completely stationary agents.
            int score = effect + (prey_bool ? 20 : 0) + random(game.m_rng, 13) -
                        (p == old ? 2 : 0) + target_bias(*c_ptr, x, y);
            if (trails_ptr)
                score += trail_bias(*trails_ptr, *c_ptr, old, p);
            if (reproductive_ptr)
                score += mating_bias(*reproductive_ptr, *c_ptr, old, p);
            if (score > best_score) {
                best = p;
                best_score = score;
            }
        }
        auto victim_ptr = occupied[best];
        if (victim_ptr && victim_ptr != c_ptr.get()) {
            victim_ptr->m_energy = 0;
            occupied[best] = nullptr;
            --live;
            c_ptr->m_energy += level.m_preyReward;
        }
        occupied[old] = nullptr;
        c_ptr->m_x = best % level.m_width;
        c_ptr->m_y = best / level.m_width;
        auto t_ptr = terrain[best];
        int effect = t_ptr ? t_ptr->effect() : 0;
        if (!h_bool && !nutrients.empty())
            effect += nutrients[best];
        if (h_bool && dynamic_cast<const CFood*>(t_ptr))
            effect = 0;
        c_ptr->m_energy =
            std::min(100, c_ptr->m_energy + effect + (h_bool ? 0 : level.m_ambientFood) -
                              std::max(1, c_ptr->m_livingType->m_metabolism - c_ptr->m_thrift +
                                              c_ptr->modifier()) -
                              (trails_ptr ? trail_cost(*c_ptr) : 0));
        if (auto individual_ptr = dynamic_cast<CReproductiveCreature*>(c_ptr.get());
            individual_ptr && mating_ready(*individual_ptr) &&
            expression(individual_ptr->m_matingEmission) == 3)
            --c_ptr->m_energy;
        ++c_ptr->m_age;
        // Finite lifespan ensures turnover, including in abundant environments.
        if (c_ptr->m_age >= c_ptr->m_livingType->m_lifespan)
            c_ptr->m_energy = 0;
        if (c_ptr->m_energy <= 0) {
            --live;
            if (h_bool)
                --hunters;
            continue;
        }
        occupied[best] = c_ptr.get();
        if (trails_ptr) {
            // Learning is local to this living creature. Newborns deliberately
            // do not inherit acquired preferences (their dynamic bag is empty).
            for (const auto& entry : c_ptr->dynamicProperties()) {
                if (entry.m_key != "Trail response" || entry.m_tag != "trail-response")
                    continue;
                int previous = entry.m_value.get<int>();
                int learned = std::clamp(previous + (effect > 0) - (effect < 0), -2, 2);
                if (learned != previous)
                    c_ptr->setDynamicProperty("Trail response", learned);
                break; // the bag may have been replaced
            }
        }
        // Stable map order makes multiple donations reproducible. Share only
        // surplus, with adjacent living allies below this creature's reserve.
        if (auto cooperative_ptr = dynamic_cast<CCooperativeCreature*>(c_ptr.get())) {
            for (const auto& entry : cooperative_ptr->m_allies) {
                auto ally_ptr = entry.second.lock();
                if (!ally_ptr || ally_ptr->m_energy <= 0 ||
                    distance(c_ptr->m_x, c_ptr->m_y, *ally_ptr) > 1)
                    continue;
                const int amount = std::min({4, c_ptr->m_energy - cooperative_ptr->m_reserve,
                                             cooperative_ptr->m_reserve - ally_ptr->m_energy});
                if (amount > 0) {
                    c_ptr->m_energy -= amount;
                    ally_ptr->m_energy += amount;
                }
            }
        }
        if (dynamic_cast<CReproductiveCreature*>(c_ptr.get()))
            continue; // handled once, after all existing creatures have moved
        if (c_ptr->m_energy < c_ptr->m_livingType->m_reproduction || live >= MAX_POPULATION ||
            (h_bool && hunters >= level.m_hunterLimit))
            continue;
        if (clonal_birth(game, level, terrain, occupied, *c_ptr, h_bool)) {
            ++live;
            if (h_bool)
                ++hunters;
        }
    }
    if (reproductive_ptr)
        reproduce(*reproductive_ptr, level, terrain, occupied, initial, live);
    remove_dead(game);
    if (trails_ptr)
        record_trails(*trails_ptr, level);
    if (reproductive_ptr)
        record_mating_fields(*reproductive_ptr, level);
    ++game.m_generation;
}
void advance(CGame& game, int count) {
    validate(game);
    require(count >= 0 && count <= MAX_GENERATION - game.m_generation, "invalid generation count");
    auto& level = *game.m_pLevel;
    for (int i = 0; i < count; ++i) {
        step(game, level, grid(level));
        std::erase_if(level.m_terrain, [&](const auto& t) {
            auto wall_ptr = dynamic_cast<CWall*>(t.get());
            if (wall_ptr && !wall_ptr->solid()) {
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
