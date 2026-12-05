/** @file
 * @brief Engine-neutral runtime declarations, dispatch and turnover.
 */
#include "tests/contract_support.hpp"
#include "runtime/behavior.hpp"

namespace alife {
void test_runtime_behavior() {
    require(g_pBehaviorHost, "behavior-test requires runtime provider");
    auto& grazer = g_pBehaviorHost->ensure(behavior_definitions[0]);
    auto& hunter = g_pBehaviorHost->ensure(behavior_definitions[1]);
    auto active_context = context();
    require(active_context.m_loadGraphClass && active_context.m_allowGraphClass(grazer) &&
                active_context.m_allowGraphClass(hunter) &&
                active_context.m_allowGraphClass(CGame::staticClassInfo()) &&
                !active_context.m_allowGraphClass(CArchiveAliasProbe::staticClassInfo()),
            "runtime document authorization changed");
    require(behavior_definition("Cautious grazer", true) == &behavior_definitions[0] &&
                behavior_definition("ALifePatientHunter", false) == &behavior_definitions[1] &&
                !behavior_definition("untrusted script.js", true),
            "runtime class lookup changed");
    auto a = create(false, &grazer), b = create(true, &hunter);
    const CCreature& native_a = *a;
    const CCreature& native_b = *b;
    require(typeid(native_a) == typeid(native_b) && &a->classInfo() != &b->classInfo(),
            "runtime layouts must share one compiled bridge");
    a->m_energy = b->m_energy = 25;
    require(a->permits_movement() && !b->permits_movement(), "runtime dispatch mismatch");
    require(lo6rs::memory::any_cast<std::string>(grazer.metadata("behavior_family").m_value) ==
                    "graze" &&
                lo6rs::memory::any_cast<std::string>(
                    grazer.property("threshold").metadata("units").m_value) == "energy",
            "runtime metadata missing");
    editor::CSession editor;
    editor.select(*a);
    editor.edit("threshold", 50);
    require(!a->permits_movement(), "runtime edit did not affect virtual behavior");
    require(editor.undo() && a->permits_movement(), "runtime edit undo failed");
    require(editor.redo() && !a->permits_movement(), "runtime edit redo failed");
    editor.reset("threshold");
    require(a->permits_movement(), "runtime reset failed");
    bool rejected = false;
    try {
        editor.edit("threshold", 101);
    } catch (const std::exception&) {
        rejected = true;
    }
    require(rejected && grazer.property("threshold").get<int>(*a) == 24 && a->permits_movement(),
            "invalid runtime edit changed behavior");
    hunter.property("patient").set(*b, false);
    b->m_energy = 100;
    require(!b->permits_movement(), "second runtime layout did not affect behavior");
    // An edited high threshold prevents movement; birth still uses the same
    // logical class with fresh defaults. Test the actual simulation kernel.
    CGame game;
    CLevel level;
    level.m_width = level.m_height = 8;
    level.m_ambientFood = 0;
    a->m_id = game.m_nextId++;
    a->m_x = a->m_y = 3;
    a->m_energy = 40;
    grazer.property("threshold").set(*a, 100);
    game.m_creatures.push_back(a);
    step(game, level, grid(level));
    require(a->m_x == 3 && a->m_y == 3 && game.m_creatures.size() == 2,
            "runtime movement or reproduction failed");
    const auto& child = *game.m_creatures.back();
    require(&child.classInfo() == &grazer && child.m_age == 0 &&
                grazer.property("threshold").get<int>(child) == 24,
            "newborn runtime class or default lost");
    // A UI or script may retain a shared owner of a dead creature. Its weak
    // world references must still be cleared, even before the owner releases it.
    game.m_pTracked = a;
    a->m_energy = 0;
    step(game, level, grid(level));
    require(game.m_pTracked.lock() != a, "tracked creature remained after death");
    require(std::find(game.m_creatures.begin(), game.m_creatures.end(), a) == game.m_creatures.end(),
            "dead runtime creature remained in population");
    // Force repeated actual kernel turnover with both logical runtime classes.
    // Holding external owners deliberately tests removal independently of death.
    CGame turnover;
    CLevel arena;
    arena.m_width = arena.m_height = 8;
    arena.m_ambientFood = 10;
    const auto grazer_id = living_types().findCanonicalId("grazer");
    const auto hunter_id = living_types().findCanonicalId("hunter");
    const auto grazer_count = living_types().count(grazer_id);
    const auto hunter_count = living_types().count(hunter_id);
    const auto terrain = grid(arena);
    for (int wave = 0; wave < 128; ++wave) {
        auto parent = create(false, &grazer);
        auto predator = create(true, &hunter);
        parent->m_id = turnover.m_nextId++;
        predator->m_id = turnover.m_nextId++;
        parent->m_x = parent->m_y = 2;
        predator->m_x = predator->m_y = 6;
        parent->m_energy = 80;
        predator->m_energy = 25;
        grazer.property("threshold").set(*parent, 100);
        turnover.m_creatures = {parent, predator};
        turnover.m_pTracked = parent;
        step(turnover, arena, terrain);
        require(turnover.m_creatures.size() >= 3, "runtime turnover did not reproduce");
        std::vector<std::weak_ptr<CCreature>> observed;
        for (const auto& member : turnover.m_creatures) {
            observed.push_back(member);
            if (member != parent && member != predator)
                require(&member->classInfo() == &grazer &&
                            grazer.property("threshold").get<int>(*member) == 24,
                        "runtime turnover lost newborn class/defaults");
            member->m_energy = 0;
        }
        step(turnover, arena, terrain);
        require(turnover.m_creatures.empty() && turnover.m_pTracked.expired(),
                "runtime turnover left dead world members");
        parent.reset();
        predator.reset();
        for (const auto& observer : observed)
            require(observer.expired(), "runtime turnover leaked a creature");
        require(living_types().count(grazer_id) == grazer_count &&
                    living_types().count(hunter_id) == hunter_count,
                "runtime turnover leaked prototype retention");
    }
    require(turnover.m_generation == 256 && turnover.m_nextId >= 385,
            "runtime turnover did not exercise the planned population");
    std::cout << "ALife runtime behavior: PASS\n";
}
} // namespace alife
