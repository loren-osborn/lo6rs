/** @file
 * @brief Prototype editing and retention.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_prototypes() {
    Level level;
    auto a = place<Wall>(level, 1, 1);
    auto b = place<Wall>(level, 2, 1);
    a->set_type(wall_types().find_canonical_id("brittle"));
    b->set_type(a->wall_type.index());
    a->hp = 1;
    b->hp = b->wall_type->max_hp;
    require(&a->wall_type.get() == &b->wall_type.get() && a->hp != b->hp,
            "wall prototype sharing or instance HP lost");
    auto gate = place<Wall>(level, 3, 1);
    gate->set_type(wall_types().find_canonical_id("gate"));
    gate->hp = gate->wall_type->max_hp;
    auto c = create(false), d = create(false);
    d->set_type(living_types().find_canonical_id("scout"));
    require(!gate->permits(c->living_type) && gate->permits(d->living_type), "typed wall passage");
    auto another = create(false);
    c->energy = 14;
    another->energy = 40;
    require(&c->living_type.get() == &another->living_type.get() && c->energy != another->energy &&
                c->living_type->lifespan != d->living_type->lifespan,
            "living prototype sharing or independent state lost");
    // Exercise the actual movement kernel, not just the passage predicate.
    for (bool scout : {false, true}) {
        Level corridor;
        corridor.width = corridor.height = 8;
        corridor.ambient_food = 0;
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) {
                if (x == 2 && y == 3)
                    continue;
                auto barrier = place<Wall>(corridor, x, y);
                if (x == 3 && y == 3) {
                    barrier->set_type(wall_types().find_canonical_id("gate"));
                    barrier->hp = barrier->wall_type->max_hp;
                }
            }
        Game simulation;
        auto creature = create(false);
        if (scout)
            creature->set_type(living_types().find_canonical_id("scout"));
        creature->id = simulation.next_id++;
        creature->x = 2;
        creature->y = 3;
        simulation.creatures.push_back(creature);
        bool crossed = false;
        for (int i = 0; i < 10; ++i) {
            step(simulation, corridor, grid(corridor));
            crossed |= creature->x == 3;
        }
        require(crossed == scout, "selective wall traversal failed in movement kernel");
    }
    // A controlled hunter next to a one-HP wall damages it and destroys it.
    Game game;
    game.level = memory::make_shared<Level>();
    game.level->title = "test";
    game.level->grazer_start = game.level->hunter_start = 0;
    auto wall = place<Wall>(*game.level, 2, 1);
    wall->set_type(wall_types().find_canonical_id("brittle"));
    wall->hp = 1;
    game.landmark = wall;
    game.baseline = *clone_level(*game.level);
    auto h = create(true);
    h->id = game.next_id++;
    h->x = 1;
    h->y = 1;
    game.creatures.push_back(h);
    advance(game, 1);
    require(game.level->terrain.empty() && !game.landmark && game.baseline.terrain.size() == 1,
            "destroyed wall or original baseline not retained correctly");
}
// A deliberately shared target graph, independent of random ecology.
} // namespace alife
