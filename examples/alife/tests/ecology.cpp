/** @file
 * @brief Habitat and color-sensitive creature acceptance.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_ecology() {
    auto game = ecology_demo();
    auto& zone = dynamic_cast<CFertilityZone&>(*game->level->terrain.front());
    auto& red = dynamic_cast<CEcologicalCreature&>(*game->creatures[0]);
    auto& blue = dynamic_cast<CEcologicalCreature&>(*game->creatures[1]);
    auto& predator = dynamic_cast<CEcologicalCreature&>(*game->creatures[2]);
    const auto initial = encode(*game, format<CBinary>(), false, true);
    require(zone.contains({2, 2}) && zone.contains({1, 1}) && !zone.contains({8, 8}) &&
                !zone.contains({0, 0}),
            "concave polygon or boundary classification failed");
    require(red.companion == &blue && red.waypoint == CPoint2<int>{2, 2},
            "missing ecological traits");
    // Two independent area records may overlap without occupying a cell twice.
    auto overlap = memory::make_shared<CFertilityZone>(zone);
    overlap->bonus = 12;
    game->level->terrain.push_back(overlap);
    (void)grid(*game->level);
    require(fertility(*game->level)[cell(*game->level, 2, 2)] == 15,
            "overlapping fertility regions not added");
    game->level->terrain.pop_back();
    for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        std::istringstream tree(encode(game->baseline, *f, true));
        auto original_level = decode<CLevel>(tree, *f, true);
        validate(*original_level);
        auto* original_zone = dynamic_cast<CFertilityZone*>(original_level->terrain.front().get());
        require(original_zone && original_zone->vertices == zone.vertices,
                "fertility polygon lost in standalone level");
        std::istringstream in(encode(*game, *f, false));
        auto world = decode<CGame>(in, *f, false);
        validate(*world);
        auto& region = dynamic_cast<CFertilityZone&>(*world->level->terrain.front());
        auto& a = dynamic_cast<CEcologicalCreature&>(*world->creatures[0]);
        auto& b = dynamic_cast<CEcologicalCreature&>(*world->creatures[1]);
        auto& h = dynamic_cast<CEcologicalCreature&>(*world->creatures[2]);
        require(a.companion == &b && a.companion != &blue && a.waypoint == red.waypoint &&
                    a.color == red.color && h.preferred_color == predator.preferred_color &&
                    h.senses == predator.senses && region.vertices == zone.vertices &&
                    region.bonus == zone.bonus,
                "ecological property round trip failed");
        require(encode(*world, format<CBinary>(), false, true) == initial,
                "ecology reconstruction changed canonical state");
        {
            editor::CSession edit;
            edit.select(region);
            edit.editPath("vertices", {0, 0}, 0);
            require(region.vertices[0].m_x == 0 && edit.undo() && region.vertices == zone.vertices,
                    "polygon coordinate undo failed");
            bool rejected = false;
            try {
                edit.editPath("vertices", {0, 0}, 64);
            } catch (const std::exception&) {
                rejected = true;
            }
            require(rejected && region.vertices == zone.vertices,
                    "invalid polygon coordinate accepted");
        }
        {
            editor::CSession edit;
            edit.select(h);
            edit.editBitfield("senses", "color", false);
            choose_targets(h, *world, *world->level);
            require(h.creature_target.lock().get() == &b,
                    "nearest prey not selected without color");
            h.creature_target.reset();
            require(edit.undo(), "sense flag undo failed");
            choose_targets(h, *world, *world->level);
            require(h.creature_target.lock().get() == &a,
                    "color-sensitive predator ignored preferred prey");
            h.creature_target.reset();
            edit.editElement("preferred_color", 0, std::uint8_t(0));
            require(h.preferred_color.m_r == 0 && edit.undo() &&
                        h.preferred_color == predator.preferred_color,
                    "color component undo failed");
        }
        {
            editor::CSession edit;
            edit.select(a);
            edit.edit("waypoint", std::optional<CPoint2<int>>{CPoint2<int>{4, 4}});
            require(a.waypoint == CPoint2<int>{4, 4} && edit.undo() && a.waypoint == red.waypoint,
                    "point edit/undo failed");
            edit.edit("companion", static_cast<CCreature*>(nullptr));
            require(!a.companion && edit.undo() && a.companion == &b,
                    "entity alias edit/undo failed");
            edit.editBitfield("senses", "waypoint", false);
            require(target_bias(a, a.x + 1, a.y) > 0, "companion did not attract creature");
            edit.editBitfield("senses", "companion", false);
            require(target_bias(a, a.x + 1, a.y) == 0,
                    "disabled companion still attracts creature");
            require(edit.undo() && edit.undo(), "packed steering flag undo failed");
            edit.editBitfield("senses", "companion", false);
            edit.edit("waypoint", std::optional<CPoint2<int>>{CPoint2<int>{a.x + 1, a.y}});
            require(target_bias(a, a.x + 1, a.y) > 0 && target_bias(a, a.x - 1, a.y) < 0,
                    "point did not steer creature");
            require(edit.undo() && edit.undo(), "waypoint steering undo failed");
        }
        const auto original = region.vertices;
        region.vertices = {{1, 1}, {2, 2}, {3, 3}};
        bool rejected = false;
        try {
            validate(*world);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected, "degenerate habitat accepted");
        region.vertices = original;
        a.companion = &blue;
        rejected = false;
        try {
            validate(*world);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected, "cross-world raw alias accepted");
        // A raw edge can cause a graph to contain an extra node, but that
        // node would be freed when the temporary ObjectGraph is detached.
        // Reject such a document while the graph still owns it.
        rejected = false;
        try {
            std::istringstream invalid(encode(*world, *f, false));
            (void)decode<CGame>(invalid, *f, false);
        } catch (const std::exception& error) {
            rejected = std::string_view(error.what()).find("companion must belong") !=
                       std::string_view::npos;
        }
        require(rejected, "raw-only external creature not rejected on reconstruction");
        a.companion = &b;
        // Actual metabolism: the grazer inside the polygon receives extra food.
        for (auto& c : world->creatures)
            c->status &= ~(1u << enabled_bit);
        const int energy_a = a.energy, energy_b = b.energy;
        advance(*world, 1);
        require(a.energy - energy_a == region.bonus && b.energy == energy_b,
                "polygon did not affect actual food supply");
        // Death invalidates a borrowed alias before the owner leaves the population.
        auto retained = world->creatures[1];
        retained->energy = 1;
        retained->age = retained->living_type->lifespan - 1;
        // Controlled step: age is deliberately accelerated for this test.
        step(*world, *world->level, grid(*world->level));
        require(!a.companion && retained->energy == 0 &&
                    std::find(world->creatures.begin(), world->creatures.end(), retained) ==
                        world->creatures.end(),
                "dead companion alias was not cleared");
        validate(*world);
        std::istringstream seed_input(encode(*game, *f, false));
        auto breeding = decode<CGame>(seed_input, *f, false);
        auto& parent = dynamic_cast<CEcologicalCreature&>(*breeding->creatures.front());
        parent.energy = 40;
        for (auto& c : breeding->creatures)
            c->status &= ~(1u << enabled_bit);
        advance(*breeding, 1);
        require(breeding->creatures.size() == 4, "ecological creature did not reproduce");
        auto& child = dynamic_cast<CEcologicalCreature&>(*breeding->creatures.back());
        require(child.color == parent.color && child.preferred_color == parent.preferred_color &&
                    child.waypoint == parent.waypoint && child.senses == parent.senses &&
                    !child.companion,
                "offspring lost ecological traits or inherited a live alias");
        std::istringstream next(encode(*breeding, *f, false));
        auto resumed = decode<CGame>(next, *f, false);
        advance(*breeding, 20);
        advance(*resumed, 20);
        require(encode(*breeding, format<CBinary>(), false, true) ==
                    encode(*resumed, format<CBinary>(), false, true),
                "ecological replay diverged");
    }
    require(encode(*game, format<CBinary>(), false, true) == initial,
            "ecology branch mutated original");
    std::cout << "ALife ecology properties PASS\n";
}

} // namespace alife
