/** @file
 * @brief Habitat and color-sensitive creature acceptance.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_ecology() {
    auto game_ptr = ecology_demo();
    auto& zone = dynamic_cast<CFertilityZone&>(*game_ptr->m_pLevel->m_terrain.front());
    auto& red = dynamic_cast<CEcologicalCreature&>(*game_ptr->m_creatures[0]);
    auto& blue = dynamic_cast<CEcologicalCreature&>(*game_ptr->m_creatures[1]);
    auto& predator = dynamic_cast<CEcologicalCreature&>(*game_ptr->m_creatures[2]);
    const auto initial = encode(*game_ptr, format<CBinary>(), false, true);
    require(zone.contains({2, 2}) && zone.contains({1, 1}) && !zone.contains({8, 8}) &&
                !zone.contains({0, 0}),
            "concave polygon or boundary classification failed");
    require(red.m_pCompanion == &blue && red.m_waypoint == CPoint<int>{2, 2},
            "missing ecological traits");
    // Two independent area records may overlap without occupying a cell twice.
    auto overlap_ptr = memory::make_shared<CFertilityZone>(zone);
    overlap_ptr->m_bonus = 12;
    game_ptr->m_pLevel->m_terrain.push_back(overlap_ptr);
    (void)grid(*game_ptr->m_pLevel);
    require(fertility(*game_ptr->m_pLevel)[cell(*game_ptr->m_pLevel, 2, 2)] == 15,
            "overlapping fertility regions not added");
    game_ptr->m_pLevel->m_terrain.pop_back();
    for (auto f_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        std::istringstream tree(encode(game_ptr->m_baseline, *f_ptr, true));
        auto original_level_ptr = decode<CLevel>(tree, *f_ptr, true);
        validate(*original_level_ptr);
        auto* original_zone_ptr =
            dynamic_cast<CFertilityZone*>(original_level_ptr->m_terrain.front().get());
        require(original_zone_ptr && original_zone_ptr->m_vertices == zone.m_vertices,
                "fertility polygon lost in standalone level");
        std::istringstream in(encode(*game_ptr, *f_ptr, false));
        auto world_ptr = decode<CGame>(in, *f_ptr, false);
        validate(*world_ptr);
        auto& region = dynamic_cast<CFertilityZone&>(*world_ptr->m_pLevel->m_terrain.front());
        auto& a = dynamic_cast<CEcologicalCreature&>(*world_ptr->m_creatures[0]);
        auto& b = dynamic_cast<CEcologicalCreature&>(*world_ptr->m_creatures[1]);
        auto& h = dynamic_cast<CEcologicalCreature&>(*world_ptr->m_creatures[2]);
        require(a.m_pCompanion == &b && a.m_pCompanion != &blue && a.m_waypoint == red.m_waypoint &&
                    a.m_color == red.m_color && h.m_preferredColor == predator.m_preferredColor &&
                    h.m_senses == predator.m_senses && region.m_vertices == zone.m_vertices &&
                    region.m_bonus == zone.m_bonus,
                "ecological property round trip failed");
        require(encode(*world_ptr, format<CBinary>(), false, true) == initial,
                "ecology reconstruction changed canonical state");
        {
            editor::CSession edit;
            edit.select(region);
            edit.editPath("vertices", {0, 0}, 0);
            require(region.m_vertices.m_vertices.at(0).m_x == 0 && edit.undo() &&
                        region.m_vertices == zone.m_vertices,
                    "polygon coordinate undo failed");
            bool rejected_bool = false;
            try {
                edit.editPath("vertices", {0, 0}, 64);
            } catch (const std::exception&) {
                rejected_bool = true;
            }
            require(rejected_bool && region.m_vertices == zone.m_vertices,
                    "invalid polygon coordinate accepted");
        }
        {
            editor::CSession edit;
            edit.select(h);
            edit.editBitfield("senses", "color", false);
            choose_targets(h, *world_ptr, *world_ptr->m_pLevel);
            require(h.m_pCreatureTarget.lock().get() == &b,
                    "nearest prey not selected without color");
            h.m_pCreatureTarget.reset();
            require(edit.undo(), "sense flag undo failed");
            choose_targets(h, *world_ptr, *world_ptr->m_pLevel);
            require(h.m_pCreatureTarget.lock().get() == &a,
                    "color-sensitive predator ignored preferred prey");
            h.m_pCreatureTarget.reset();
            edit.editElement("preferred_color", 0, std::uint8_t(0));
            require(h.m_preferredColor.m_r == 0 && edit.undo() &&
                        h.m_preferredColor == predator.m_preferredColor,
                    "color component undo failed");
        }
        {
            editor::CSession edit;
            edit.select(a);
            edit.edit("waypoint", std::optional<CPoint<int>>{CPoint<int>{4, 4}});
            require(a.m_waypoint == CPoint<int>{4, 4} && edit.undo() &&
                        a.m_waypoint == red.m_waypoint,
                    "point edit/undo failed");
            edit.edit("companion", static_cast<CCreature*>(nullptr));
            require(!a.m_pCompanion && edit.undo() && a.m_pCompanion == &b,
                    "entity alias edit/undo failed");
            edit.editBitfield("senses", "waypoint", false);
            require(target_bias(a, a.m_x + 1, a.m_y) > 0, "companion did not attract creature");
            edit.editBitfield("senses", "companion", false);
            require(target_bias(a, a.m_x + 1, a.m_y) == 0,
                    "disabled companion still attracts creature");
            require(edit.undo() && edit.undo(), "packed steering flag undo failed");
            edit.editBitfield("senses", "companion", false);
            edit.edit("waypoint", std::optional<CPoint<int>>{CPoint<int>{a.m_x + 1, a.m_y}});
            require(target_bias(a, a.m_x + 1, a.m_y) > 0 && target_bias(a, a.m_x - 1, a.m_y) < 0,
                    "point did not steer creature");
            require(edit.undo() && edit.undo(), "waypoint steering undo failed");
        }
        const auto original = region.m_vertices;
        region.m_vertices = CPolygon<int>({{1, 1}, {2, 2}, {3, 3}});
        bool rejected_bool = false;
        try {
            validate(*world_ptr);
        } catch (const std::exception&) {
            rejected_bool = true;
        }
        require(rejected_bool, "degenerate habitat accepted");
        region.m_vertices = original;
        a.m_pCompanion = &blue;
        rejected_bool = false;
        try {
            validate(*world_ptr);
        } catch (const std::exception&) {
            rejected_bool = true;
        }
        require(rejected_bool, "cross-world raw alias accepted");
        // A raw edge can cause a graph to contain an extra node, but that
        // node would be freed when the temporary ObjectGraph is detached.
        // Reject such a document while the graph still owns it.
        rejected_bool = false;
        try {
            std::istringstream invalid(encode(*world_ptr, *f_ptr, false));
            (void)decode<CGame>(invalid, *f_ptr, false);
        } catch (const std::exception& error) {
            rejected_bool = std::string_view(error.what()).find("companion must belong") !=
                            std::string_view::npos;
        }
        require(rejected_bool, "raw-only external creature not rejected on reconstruction");
        a.m_pCompanion = &b;
        // Actual metabolism: the grazer inside the polygon receives extra food.
        for (auto& c : world_ptr->m_creatures)
            c->m_status &= ~(1u << ENABLED_BIT);
        const int energy_a = a.m_energy, energy_b = b.m_energy;
        advance(*world_ptr, 1);
        require(a.m_energy - energy_a == region.m_bonus && b.m_energy == energy_b,
                "polygon did not affect actual food supply");
        // Death invalidates a borrowed alias before the owner leaves the population.
        auto retained_ptr = world_ptr->m_creatures[1];
        retained_ptr->m_energy = 1;
        retained_ptr->m_age = retained_ptr->m_livingType->m_lifespan - 1;
        // Controlled step: age is deliberately accelerated for this test.
        step(*world_ptr, *world_ptr->m_pLevel, grid(*world_ptr->m_pLevel));
        require(!a.m_pCompanion && retained_ptr->m_energy == 0 &&
                    std::find(world_ptr->m_creatures.begin(), world_ptr->m_creatures.end(),
                              retained_ptr) == world_ptr->m_creatures.end(),
                "dead companion alias was not cleared");
        validate(*world_ptr);
        std::istringstream seed_input(encode(*game_ptr, *f_ptr, false));
        auto breeding_ptr = decode<CGame>(seed_input, *f_ptr, false);
        auto& parent = dynamic_cast<CEcologicalCreature&>(*breeding_ptr->m_creatures.front());
        parent.m_energy = 40;
        for (auto& c : breeding_ptr->m_creatures)
            c->m_status &= ~(1u << ENABLED_BIT);
        advance(*breeding_ptr, 1);
        require(breeding_ptr->m_creatures.size() == 4, "ecological creature did not reproduce");
        auto& child = dynamic_cast<CEcologicalCreature&>(*breeding_ptr->m_creatures.back());
        require(child.m_color == parent.m_color &&
                    child.m_preferredColor == parent.m_preferredColor &&
                    child.m_waypoint == parent.m_waypoint && child.m_senses == parent.m_senses &&
                    !child.m_pCompanion,
                "offspring lost ecological traits or inherited a live alias");
        std::istringstream next(encode(*breeding_ptr, *f_ptr, false));
        auto resumed_ptr = decode<CGame>(next, *f_ptr, false);
        advance(*breeding_ptr, 20);
        advance(*resumed_ptr, 20);
        require(encode(*breeding_ptr, format<CBinary>(), false, true) ==
                    encode(*resumed_ptr, format<CBinary>(), false, true),
                "ecological replay diverged");
    }
    require(encode(*game_ptr, format<CBinary>(), false, true) == initial,
            "ecology branch mutated original");
    std::cout << "ALife ecology properties PASS\n";
}

} // namespace alife
