/** @file
 * @brief Controlled native kernel mechanics.
 */
#include "tests/contract_support.hpp"

namespace alife {
// Small controlled environments supplement the long replay acceptance tests.
// They deliberately call the kernel without a catalog to isolate its rules.
void test_mechanics() {
    auto confined = [](CLevel& level, int first, int last) {
        level.width = level.height = 8;
        level.ambient_food = 0;
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
                if (y != 3 || x < first || x > last)
                    place<CWall>(level, x, y);
    };
    auto spawn = [](CGame& game, bool h, int x, int energy, int age = 0) {
        auto c = create(h);
        c->id = game.next_id++;
        c->x = x;
        c->y = 3;
        c->energy = energy;
        c->age = age;
        game.creatures.push_back(c);
    };
    {
        CLevel level;
        confined(level, 3, 3);
        place<CFood>(level, 3, 3)->nutrition = 8;
        CGame game;
        spawn(game, false, 3, 20);
        step(game, level, grid(level));
        require(game.creatures.front()->energy == 27 && game.creatures.front()->x == 3 &&
                    game.creatures.front()->y == 3 && game.generation == 1,
                "food or wall behavior");
    }
    {
        CLevel level;
        confined(level, 3, 3);
        place<CHazard>(level, 3, 3)->damage = 9;
        CGame game;
        spawn(game, false, 3, 7);
        game.tracked = game.creatures.front();
        step(game, level, grid(level));
        require(game.creatures.empty() && game.tracked.expired(),
                "hazard or weak lifetime behavior");
    }
    {
        CLevel level;
        confined(level, 3, 3);
        place<CSpring>(level, 3, 3)->healing = 6;
        CGame game;
        spawn(game, true, 3, 20);
        step(game, level, grid(level));
        require(game.creatures.front()->energy == 25, "spring behavior");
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
        require(game.creatures.size() == 1 && game.creatures.front()->id == 3 &&
                    game.creatures.front()->energy == 19,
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
        require(game.creatures.size() == 2 && game.creatures.front()->x == 2,
                "food refuge behavior");
    }
    {
        CLevel level;
        confined(level, 2, 3);
        CGame game;
        spawn(game, false, 2, 36);
        step(game, level, grid(level));
        require(game.creatures.size() == 2 && game.creatures.back()->age == 0 &&
                    game.creatures[0]->energy + game.creatures[1]->energy == 35 &&
                    game.creatures[0]->x != game.creatures[1]->x,
                "birth or turn ordering behavior");
    }
}
} // namespace alife
