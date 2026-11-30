/** @file
 * @brief Retention, dynamic values and packed status.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_prototype_retention() {
    auto gate = wall_types().find_canonical_id("gate");
    auto scout = living_types().find_canonical_id("scout");
    require(!wall_types().resident(gate) && !living_types().resident(scout),
            "prototypes initially resident");
    {
        WallRef ref(gate);
        require(wall_types().count(gate) == 1 && !wall_types().resident(gate),
                "prototype retention loaded payload");
        require(ref->passable.front().index() == scout && wall_types().resident(gate),
                "lazy wall prototype load failed");
        require(living_types().count(scout) == 1 && !living_types().resident(scout),
                "prototype dependency was not retained lazily");
        require(wall_types().purge() == 0, "retained prototype purged");
    }
    require(wall_types().purge() == 1 && !wall_types().resident(gate) &&
                living_types().count(scout) == 0,
            "prototype purge failed to release typed dependency");
}
// A separate process enables the title-wide property vocabulary. Ordinary
// ALife files and gameplay continue to use the disabled mode.
void test_dynamic_properties() {
    configure_dynamic_properties({{"wall", resource_index_type<WallRef>()},
                                  {"label", string_type()},
                                  {"priority", integer_type<int>(0, 10)}});
    auto gate = wall_types().find_canonical_id("gate");
    auto count = wall_types().count(gate);
    {
        Bookmark bookmark;
        bookmark.position = {7, 12};
        bookmark.add_dynamic_property("Suggested wall", "wall", WallRef(gate));
        bookmark.add_dynamic_property("Label", "label", std::string("North"));
        require(wall_types().count(gate) == count + 1 && !wall_types().resident(gate),
                "dynamic property must retain without loading");
        std::size_t edges = 0;
        visit_owned_resource_references(bookmark, [&](const CListBase& list, int id) {
            require(&list == &wall_types() && id == gate, "wrong dynamic resource edge");
            ++edges;
        });
        require(edges == 1, "missing dynamic resource edge");
        for (auto f : formats()) {
            std::stringstream out;
            write_object(out, bookmark, *f, context());
            Bookmark restored;
            read_object(out, restored, *f, context());
            require(restored.position.x == 7 && restored.position.y == 12 &&
                        restored.dynamic_property("Suggested wall").value.get<WallRef>().index() ==
                            gate &&
                        restored.dynamic_property("Label").value.get<std::string>() == "North" &&
                        !restored.generic_data() && wall_types().count(gate) == count + 2 &&
                        !wall_types().resident(gate),
                    "dynamic property persistence or retention");
            editor::Session edit;
            edit.select(restored);
            edit.add_dynamic("Priority", "priority", 2);
            edit.edit("Priority", 7);
            require(restored.dynamic_property("Priority").value.get<int>() == 7 && edit.undo() &&
                        restored.dynamic_property("Priority").value.get<int>() == 2,
                    "ordinary dynamic editor undo");
            edit.erase_dynamic("Suggested wall");
            require(edit.undo() &&
                        restored.dynamic_property("Suggested wall").value.get<WallRef>().index() ==
                            gate,
                    "dynamic erase/undo");
        }
        require(wall_types().count(gate) == count + 1, "dynamic editor retention leaked");
        Bookmark copy = bookmark;
        require(wall_types().count(gate) == count + 2, "dynamic copy retention");
        copy.erase_dynamic_property("Suggested wall");
        require(wall_types().count(gate) == count + 1, "dynamic erase retention");
    }
    require(wall_types().count(gate) == count && !wall_types().resident(gate),
            "dynamic object lifetime leaked resource retention");
}
void test_packed_status() {
    Level level;
    level.width = level.height = 8;
    level.ambient_food = 0;
    Game game;
    auto c = create(false);
    c->x = 3;
    c->y = 3;
    c->energy = 20;
    c->id = game.next_id++;
    game.creatures.push_back(c);
    editor::Session edit;
    edit.select(*c);
    edit.edit_bitfield_text("status", "behavior", "\"Rest\"");
    edit.edit_bitfield_text("status", "modifier", "2");
    auto before = c->energy;
    step(game, level, grid(level));
    require(c->x == 3 && c->y == 3 && c->energy == before - 3,
            "packed rest or metabolism did not affect gameplay");
    edit.reset("status");
    require(c->behavior() == Behavior::normal && c->modifier() == 0,
            "packed reset did not restore gameplay defaults");
}
} // namespace alife
