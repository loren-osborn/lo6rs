/** @file
 * @brief Prototype editing and retention.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_prototypes() {
    CLevel level;
    auto a = place<CWall>(level, 1, 1);
    auto b = place<CWall>(level, 2, 1);
    a->set_type(wall_types().findCanonicalId("brittle"));
    b->set_type(a->m_wallType.index());
    a->m_hp = 1;
    b->m_hp = b->m_wallType->m_maxHp;
    require(&a->m_wallType.get() == &b->m_wallType.get() && a->m_hp != b->m_hp,
            "wall prototype sharing or instance HP lost");
    auto gate = place<CWall>(level, 3, 1);
    gate->set_type(wall_types().findCanonicalId("gate"));
    gate->m_hp = gate->m_wallType->m_maxHp;
    auto c = create(false), d = create(false);
    d->set_type(living_types().findCanonicalId("scout"));
    require(!gate->permits(c->m_livingType) && gate->permits(d->m_livingType), "typed wall passage");
    auto another = create(false);
    c->m_energy = 14;
    another->m_energy = 40;
    require(&c->m_livingType.get() == &another->m_livingType.get() && c->m_energy != another->m_energy &&
                c->m_livingType->m_lifespan != d->m_livingType->m_lifespan,
            "living prototype sharing or independent state lost");
    // Exercise the actual movement kernel, not just the passage predicate.
    for (bool scout : {false, true}) {
        CLevel corridor;
        corridor.m_width = corridor.m_height = 8;
        corridor.m_ambientFood = 0;
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) {
                if (x == 2 && y == 3)
                    continue;
                auto barrier = place<CWall>(corridor, x, y);
                if (x == 3 && y == 3) {
                    barrier->set_type(wall_types().findCanonicalId("gate"));
                    barrier->m_hp = barrier->m_wallType->m_maxHp;
                }
            }
        CGame simulation;
        auto creature = create(false);
        if (scout)
            creature->set_type(living_types().findCanonicalId("scout"));
        creature->m_id = simulation.m_nextId++;
        creature->m_x = 2;
        creature->m_y = 3;
        simulation.m_creatures.push_back(creature);
        bool crossed = false;
        for (int i = 0; i < 10; ++i) {
            step(simulation, corridor, grid(corridor));
            crossed |= creature->m_x == 3;
        }
        require(crossed == scout, "selective wall traversal failed in movement kernel");
    }
    // A controlled hunter next to a one-HP wall damages it and destroys it.
    CGame game;
    game.m_pLevel = memory::make_shared<CLevel>();
    game.m_pLevel->m_title = "test";
    game.m_pLevel->m_grazerStart = game.m_pLevel->m_hunterStart = 0;
    auto wall = place<CWall>(*game.m_pLevel, 2, 1);
    wall->set_type(wall_types().findCanonicalId("brittle"));
    wall->m_hp = 1;
    game.m_pLandmark = wall;
    game.m_baseline = *clone_level(*game.m_pLevel);
    auto h = create(true);
    h->m_id = game.m_nextId++;
    h->m_x = 1;
    h->m_y = 1;
    game.m_creatures.push_back(h);
    advance(game, 1);
    require(game.m_pLevel->m_terrain.empty() && !game.m_pLandmark && game.m_baseline.m_terrain.size() == 1,
            "destroyed wall or original baseline not retained correctly");
}
// A deliberately shared target graph, independent of random ecology.
} // namespace alife
