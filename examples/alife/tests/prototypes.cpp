/** @file
 * @brief Prototype editing and retention.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_prototypes() {
    CLevel level;
    auto a_ptr = place<CWall>(level, 1, 1);
    auto b_ptr = place<CWall>(level, 2, 1);
    a_ptr->setType(wall_types().findCanonicalId("brittle"));
    b_ptr->setType(a_ptr->m_wallType.index());
    a_ptr->m_hp = 1;
    b_ptr->m_hp = b_ptr->m_wallType->m_maxHp;
    require(&a_ptr->m_wallType.get() == &b_ptr->m_wallType.get() && a_ptr->m_hp != b_ptr->m_hp,
            "wall prototype sharing or instance HP lost");
    auto gate_ptr = place<CWall>(level, 3, 1);
    gate_ptr->setType(wall_types().findCanonicalId("gate"));
    gate_ptr->m_hp = gate_ptr->m_wallType->m_maxHp;
    auto c_ptr = create(false), d_ptr = create(false);
    d_ptr->setType(living_types().findCanonicalId("scout"));
    require(!gate_ptr->permits(c_ptr->m_livingType) && gate_ptr->permits(d_ptr->m_livingType),
            "typed wall passage");
    auto another_ptr = create(false);
    c_ptr->m_energy = 14;
    another_ptr->m_energy = 40;
    require(&c_ptr->m_livingType.get() == &another_ptr->m_livingType.get() &&
                c_ptr->m_energy != another_ptr->m_energy &&
                c_ptr->m_livingType->m_lifespan != d_ptr->m_livingType->m_lifespan,
            "living prototype sharing or independent state lost");
    // Exercise the actual movement kernel, not just the passage predicate.
    for (bool scout_bool : {false, true}) {
        CLevel corridor;
        corridor.m_width = corridor.m_height = 8;
        corridor.m_ambientFood = 0;
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) {
                if (x == 2 && y == 3)
                    continue;
                auto barrier_ptr = place<CWall>(corridor, x, y);
                if (x == 3 && y == 3) {
                    barrier_ptr->setType(wall_types().findCanonicalId("gate"));
                    barrier_ptr->m_hp = barrier_ptr->m_wallType->m_maxHp;
                }
            }
        CGame simulation;
        auto creature_ptr = create(false);
        if (scout_bool)
            creature_ptr->setType(living_types().findCanonicalId("scout"));
        creature_ptr->m_id = simulation.m_nextId++;
        creature_ptr->m_x = 2;
        creature_ptr->m_y = 3;
        simulation.m_creatures.push_back(creature_ptr);
        bool crossed_bool = false;
        for (int i = 0; i < 10; ++i) {
            step(simulation, corridor, grid(corridor));
            crossed_bool |= creature_ptr->m_x == 3;
        }
        require(crossed_bool == scout_bool, "selective wall traversal failed in movement kernel");
    }
    // A controlled hunter next to a one-HP wall damages it and destroys it.
    CGame game;
    game.m_pLevel = memory::make_shared<CLevel>();
    game.m_pLevel->m_title = "test";
    game.m_pLevel->m_grazerStart = game.m_pLevel->m_hunterStart = 0;
    auto wall_ptr = place<CWall>(*game.m_pLevel, 2, 1);
    wall_ptr->setType(wall_types().findCanonicalId("brittle"));
    wall_ptr->m_hp = 1;
    game.m_pLandmark = wall_ptr;
    game.m_baseline = *clone_level(*game.m_pLevel);
    auto h_ptr = create(true);
    h_ptr->m_id = game.m_nextId++;
    h_ptr->m_x = 1;
    h_ptr->m_y = 1;
    game.m_creatures.push_back(h_ptr);
    advance(game, 1);
    require(game.m_pLevel->m_terrain.empty() && !game.m_pLandmark &&
                game.m_baseline.m_terrain.size() == 1,
            "destroyed wall or original baseline not retained correctly");
}
// A deliberately shared target graph, independent of random ecology.
} // namespace alife
