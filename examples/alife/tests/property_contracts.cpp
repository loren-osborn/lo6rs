/** @file
 * @brief Retention, dynamic values and packed status.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_prototype_retention() {
    auto gate = wall_types().findCanonicalId("gate");
    auto scout = living_types().findCanonicalId("scout");
    require(!wall_types().resident(gate) && !living_types().resident(scout),
            "prototypes initially resident");
    {
        WallRef ref(gate);
        require(wall_types().count(gate) == 1 && !wall_types().resident(gate),
                "prototype retention loaded payload");
        require(ref->m_passable.front().index() == scout && wall_types().resident(gate),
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
    auto gate = wall_types().findCanonicalId("gate");
    auto count = wall_types().count(gate);
    {
        CBookmark bookmark;
        bookmark.m_position = {7, 12};
        bookmark.addDynamicProperty("Suggested wall", "wall", WallRef(gate));
        bookmark.addDynamicProperty("Label", "label", std::string("North"));
        require(wall_types().count(gate) == count + 1 && !wall_types().resident(gate),
                "dynamic property must retain without loading");
        std::size_t edges = 0;
        visit_owned_resource_references(bookmark, [&](const CListBase& list, int id) {
            require(&list == &wall_types() && id == gate, "wrong dynamic resource edge");
            ++edges;
        });
        require(edges == 1, "missing dynamic resource edge");
        for (auto f_ptr : formats()) {
            std::stringstream out;
            write_object(out, bookmark, *f_ptr, context());
            CBookmark restored;
            read_object(out, restored, *f_ptr, context());
            require(restored.m_position.m_x == 7 && restored.m_position.m_y == 12 &&
                        restored.dynamicProperty("Suggested wall").m_value.get<WallRef>().index() ==
                            gate &&
                        restored.dynamicProperty("Label").m_value.get<std::string>() == "North" &&
                        !restored.genericData() && wall_types().count(gate) == count + 2 &&
                        !wall_types().resident(gate),
                    "dynamic property persistence or retention");
            editor::CSession edit;
            edit.select(restored);
            edit.addDynamic("Priority", "priority", 2);
            edit.edit("Priority", 7);
            require(restored.dynamicProperty("Priority").m_value.get<int>() == 7 && edit.undo() &&
                        restored.dynamicProperty("Priority").m_value.get<int>() == 2,
                    "ordinary dynamic editor undo");
            edit.eraseDynamic("Suggested wall");
            require(edit.undo() &&
                        restored.dynamicProperty("Suggested wall").m_value.get<WallRef>().index() ==
                            gate,
                    "dynamic erase/undo");
        }
        require(wall_types().count(gate) == count + 1, "dynamic editor retention leaked");
        CBookmark copy = bookmark;
        require(wall_types().count(gate) == count + 2, "dynamic copy retention");
        copy.eraseDynamicProperty("Suggested wall");
        require(wall_types().count(gate) == count + 1, "dynamic erase retention");
    }
    require(wall_types().count(gate) == count && !wall_types().resident(gate),
            "dynamic object lifetime leaked resource retention");
}
void test_packed_status() {
    CLevel level;
    level.m_width = level.m_height = 8;
    level.m_ambientFood = 0;
    CGame game;
    auto c_ptr = create(false);
    c_ptr->m_x = 3;
    c_ptr->m_y = 3;
    c_ptr->m_energy = 20;
    c_ptr->m_id = game.m_nextId++;
    game.m_creatures.push_back(c_ptr);
    editor::CSession edit;
    edit.select(*c_ptr);
    edit.editBitfieldText("status", "behavior", "\"Rest\"");
    edit.editBitfieldText("status", "modifier", "2");
    auto before = c_ptr->m_energy;
    step(game, level, grid(level));
    require(c_ptr->m_x == 3 && c_ptr->m_y == 3 && c_ptr->m_energy == before - 3,
            "packed rest or metabolism did not affect gameplay");
    edit.reset("status");
    require(c_ptr->behavior() == Behavior::NORMAL && c_ptr->modifier() == 0,
            "packed reset did not restore gameplay defaults");
}
} // namespace alife
