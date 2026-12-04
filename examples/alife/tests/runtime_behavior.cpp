/** @file
 * @brief Engine-neutral runtime declarations, dispatch and turnover.
 */
#include "tests/contract_support.hpp"
#include "runtime/behavior.hpp"

namespace alife {
void test_runtime_behavior() {
    require(behavior_host, "behavior-test requires runtime provider");
    auto& grazer = behavior_host->ensure(behavior_definitions[0]);
    auto& hunter = behavior_host->ensure(behavior_definitions[1]);
    auto active_context = context();
    require(active_context.load_graph_class && active_context.allow_graph_class(grazer) &&
                active_context.allow_graph_class(hunter) &&
                active_context.allow_graph_class(Game::static_class_info()) &&
                !active_context.allow_graph_class(ArchiveAliasProbe::static_class_info()),
            "runtime document authorization changed");
    require(behavior_definition("Cautious grazer", true) == &behavior_definitions[0] &&
                behavior_definition("ALifePatientHunter", false) == &behavior_definitions[1] &&
                !behavior_definition("untrusted script.js", true),
            "runtime class lookup changed");
    auto a = create(false, &grazer), b = create(true, &hunter);
    const Creature& native_a = *a;
    const Creature& native_b = *b;
    require(typeid(native_a) == typeid(native_b) && &a->class_info() != &b->class_info(),
            "runtime layouts must share one compiled bridge");
    a->energy = b->energy = 25;
    require(a->permits_movement() && !b->permits_movement(), "runtime dispatch mismatch");
    require(lo6rs::memory::any_cast<std::string>(grazer.metadata("behavior_family").value) ==
                    "graze" &&
                lo6rs::memory::any_cast<std::string>(
                    grazer.property("threshold").metadata("units").value) == "energy",
            "runtime metadata missing");
    editor::Session editor;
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
    b->energy = 100;
    require(!b->permits_movement(), "second runtime layout did not affect behavior");
    // An edited high threshold prevents movement; birth still uses the same
    // logical class with fresh defaults. Test the actual simulation kernel.
    Game game;
    Level level;
    level.width = level.height = 8;
    level.ambient_food = 0;
    a->id = game.next_id++;
    a->x = a->y = 3;
    a->energy = 40;
    grazer.property("threshold").set(*a, 100);
    game.creatures.push_back(a);
    step(game, level, grid(level));
    require(a->x == 3 && a->y == 3 && game.creatures.size() == 2,
            "runtime movement or reproduction failed");
    const auto& child = *game.creatures.back();
    require(&child.class_info() == &grazer && child.age == 0 &&
                grazer.property("threshold").get<int>(child) == 24,
            "newborn runtime class or default lost");
    // A UI or script may retain a shared owner of a dead creature. Its weak
    // world references must still be cleared, even before the owner releases it.
    game.tracked = a;
    a->energy = 0;
    step(game, level, grid(level));
    require(game.tracked.lock() != a, "tracked creature remained after death");
    require(std::find(game.creatures.begin(), game.creatures.end(), a) == game.creatures.end(),
            "dead runtime creature remained in population");
    // Force repeated actual kernel turnover with both logical runtime classes.
    // Holding external owners deliberately tests removal independently of death.
    Game turnover;
    Level arena;
    arena.width = arena.height = 8;
    arena.ambient_food = 10;
    const auto grazer_id = living_types().find_canonical_id("grazer");
    const auto hunter_id = living_types().find_canonical_id("hunter");
    const auto grazer_count = living_types().count(grazer_id);
    const auto hunter_count = living_types().count(hunter_id);
    const auto terrain = grid(arena);
    for (int wave = 0; wave < 128; ++wave) {
        auto parent = create(false, &grazer);
        auto predator = create(true, &hunter);
        parent->id = turnover.next_id++;
        predator->id = turnover.next_id++;
        parent->x = parent->y = 2;
        predator->x = predator->y = 6;
        parent->energy = 80;
        predator->energy = 25;
        grazer.property("threshold").set(*parent, 100);
        turnover.creatures = {parent, predator};
        turnover.tracked = parent;
        step(turnover, arena, terrain);
        require(turnover.creatures.size() >= 3, "runtime turnover did not reproduce");
        std::vector<std::weak_ptr<Creature>> observed;
        for (const auto& member : turnover.creatures) {
            observed.push_back(member);
            if (member != parent && member != predator)
                require(&member->class_info() == &grazer &&
                            grazer.property("threshold").get<int>(*member) == 24,
                        "runtime turnover lost newborn class/defaults");
            member->energy = 0;
        }
        step(turnover, arena, terrain);
        require(turnover.creatures.empty() && turnover.tracked.expired(),
                "runtime turnover left dead world members");
        parent.reset();
        predator.reset();
        for (const auto& observer : observed)
            require(observer.expired(), "runtime turnover leaked a creature");
        require(living_types().count(grazer_id) == grazer_count &&
                    living_types().count(hunter_id) == hunter_count,
                "runtime turnover leaked prototype retention");
    }
    require(turnover.generation == 256 && turnover.next_id >= 385,
            "runtime turnover did not exercise the planned population");
    std::cout << "ALife runtime behavior: PASS\n";
}
} // namespace alife
