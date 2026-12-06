/** @file
 * @brief Controlled native kernel mechanics.
 */
#include "tests/contract_support.hpp"

namespace alife {
// Small controlled environments supplement the long replay acceptance tests.
// They deliberately call the kernel without a catalog to isolate its rules.
void test_mechanics() {
    auto confined = [](CLevel& level, int first, int last) {
        level.m_width = level.m_height = 8;
        level.m_ambientFood = 0;
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
                if (y != 3 || x < first || x > last)
                    place<CWall>(level, x, y);
    };
    auto spawn = [](CGame& game, bool h_bool, int x, int energy, int age = 0) {
        auto c_ptr = create(h_bool);
        c_ptr->m_id = game.m_nextId++;
        c_ptr->m_x = x;
        c_ptr->m_y = 3;
        c_ptr->m_energy = energy;
        c_ptr->m_age = age;
        game.m_creatures.push_back(c_ptr);
    };
    {
        CLevel level;
        confined(level, 3, 3);
        place<CFood>(level, 3, 3)->m_nutrition = 8;
        CGame game;
        spawn(game, false, 3, 20);
        step(game, level, grid(level));
        require(game.m_creatures.front()->m_energy == 27 && game.m_creatures.front()->m_x == 3 &&
                    game.m_creatures.front()->m_y == 3 && game.m_generation == 1,
                "food or wall behavior");
    }
    {
        CLevel level;
        confined(level, 3, 3);
        place<CHazard>(level, 3, 3)->m_damage = 9;
        CGame game;
        spawn(game, false, 3, 7);
        game.m_pTracked = game.m_creatures.front();
        step(game, level, grid(level));
        require(game.m_creatures.empty() && game.m_pTracked.expired(),
                "hazard or weak lifetime behavior");
    }
    {
        CLevel level;
        confined(level, 3, 3);
        place<CSpring>(level, 3, 3)->m_healing = 6;
        CGame game;
        spawn(game, true, 3, 20);
        step(game, level, grid(level));
        require(game.m_creatures.front()->m_energy == 25, "spring behavior");
    }
    {
        CLevel level;
        confined(level, 2, 4);
        CGame game;
        // The first hunter consumes prey but dies of age in the same turn.
        // The second must not see the prey's stale occupancy or eat it again.
        spawn(game, true, 2, 20, 84);
        spawn(game, false, 3, 20);
        spawn(game, true, 4, 20);
        step(game, level, grid(level));
        require(game.m_creatures.size() == 1 && game.m_creatures.front()->m_id == 3 &&
                    game.m_creatures.front()->m_energy == 19,
                "dead prey consumed twice");
    }
    {
        CLevel level;
        confined(level, 2, 3);
        place<CFood>(level, 3, 3);
        CGame game;
        spawn(game, true, 2, 20);
        spawn(game, false, 3, 20);
        step(game, level, grid(level));
        require(game.m_creatures.size() == 2 && game.m_creatures.front()->m_x == 2,
                "food refuge behavior");
    }
    {
        CLevel level;
        confined(level, 2, 3);
        CGame game;
        spawn(game, false, 2, 36);
        step(game, level, grid(level));
        require(game.m_creatures.size() == 2 && game.m_creatures.back()->m_age == 0 &&
                    game.m_creatures[0]->m_energy + game.m_creatures[1]->m_energy == 35 &&
                    game.m_creatures[0]->m_x != game.m_creatures[1]->m_x,
                "birth or turn ordering behavior");
    }
}
} // namespace alife
