/** @file
 * @brief Link the persistent model without the simulation, runtime hosts or UI.
 */
#include "model/bookmark.hpp"
#include "model/world.hpp"
#include "level.hpp"
#include <lo6rs/tree.hpp>
#include <iostream>
#include <sstream>

namespace {
using namespace alife;

void test_registered_model() {
    const auto& creature = Creature::static_class_info();
    const auto& derived = ReproductiveCreature::static_class_info();
    require(creature.name().programmatic == "alife::Creature" &&
                derived.name().programmatic == "alife::ReproductiveCreature" &&
                derived.is_a(creature),
            "native class identity changed");
    require(std::count(class_registry().begin(), class_registry().end(), &creature) == 1 &&
                std::count(class_registry().begin(), class_registry().end(), &derived) == 1,
            "model class registered more than once");
    auto created = derived.create();
    auto* animal = dynamic_cast<ReproductiveCreature*>(created.get());
    require(animal && animal->permits_movement() && &animal->class_info() == &derived,
            "native class factory or inherited method missing");
    require(animal->status == lo6rs::memory::any_cast<std::uint16_t>(
                                  creature_status_type()->default_value()) &&
                animal->senses ==
                    lo6rs::memory::any_cast<std::uint8_t>(ecology_senses_type()->default_value()),
            "native defaults diverged from semantic descriptors");
    auto unknown = ReproductiveCreature::lo6rs_make_unknown();
    auto* unresolved = dynamic_cast<ReproductiveCreature*>(unknown.get());
    require(unresolved, "generated placeholder lost native base");
    bool rejected = false;
    try {
        (void)unresolved->permits_movement();
    } catch (const std::logic_error&) {
        rejected = true;
    }
    require(rejected, "generated unresolved behavior did not reject movement");
}

void test_prototype_and_level() {
    const auto scout = living_types().find_canonical_id("scout");
    const auto gate = wall_types().find_canonical_id("gate");
    const auto retained = wall_types().count(gate);
    {
        Level level(8, 8);
        level.title = "Model contract";
        auto wall = place<Wall>(level, 2, 3);
        wall->set_type(gate);
        wall->hp = 20;
        LivingRef allowed(scout);
        LivingRef blocked(living_types().find_canonical_id("grazer"));
        require(wall->permits(allowed) && !wall->permits(blocked), "prototype dependency lost");
        require(wall_types().count(gate) == retained + 1 &&
                    grid(level)[cell(level, 2, 3)] == wall.get(),
                "catalog or transient grid identity mismatch");
        auto legacy = baseline_from(level);
        auto restored = materialize(legacy);
        auto copy = dynamic_cast<Wall*>(grid(*restored)[cell(*restored, 2, 3)]);
        require(copy && copy != wall.get() && copy->wall_type.index() == gate &&
                    copy->hp == wall->hp,
                "legacy model conversion changed values or ownership");
        Context profile;
        profile.select(LevelSettings::static_class_info(), "asset-header");
        std::stringstream bytes;
        write_tree(bytes, level, format<AssetHeaderBinary>(), profile);
        auto asset = read_tree_strict(bytes, format<AssetHeaderBinary>(), profile,
                                      Level::static_class_info());
        auto& loaded = dynamic_cast<Level&>(*asset);
        require(loaded.width == 8 && loaded.height == 8 && grid(loaded)[cell(loaded, 2, 3)],
                "asset format hook lost dimensions or terrain");
        bool rejected = false;
        try {
            (void)write_tree(bytes, level, format<AssetHeaderBinary>());
        } catch (const Error&) {
            rejected = true;
        }
        require(rejected, "asset format accepted missing header profile");
        place<Food>(level, 2, 3);
        rejected = false;
        try {
            (void)grid(level);
        } catch (const std::runtime_error&) {
            rejected = true;
        }
        require(rejected, "duplicate terrain cell accepted");
    }
    require(wall_types().count(gate) == retained, "model contract leaked retaining references");
}

void test_bookmark_codec() {
    Bookmark bookmark;
    bookmark.position = {7, 12};
    for (auto f : formats()) {
        std::stringstream bytes;
        // LegacyText has only direct-object framing. Exercise the same
        // capability distinction as the application's document helpers.
        auto write = [&] {
            if (f->tree_class_write)
                write_tree(bytes, bookmark, *f);
            else
                write_object(bytes, bookmark, *f);
        };
        write();
        Bookmark copy;
        if (f->tree_class_read) {
            auto loaded = read_tree_strict(bytes, *f, {}, Bookmark::static_class_info());
            copy = dynamic_cast<const Bookmark&>(*loaded);
        } else
            read_object_strict(bytes, copy, *f);
        require(copy.position.x == 7 && copy.position.y == 12, "custom native codec not linked");
        bookmark.position.x = 64;
        bool rejected = false;
        try {
            write();
        } catch (const Error&) {
            rejected = true;
        }
        require(rejected, "bookmark codec accepted invalid coordinate");
        bookmark.position.x = 7;
    }
}
} // namespace

int main() try {
    init_prototypes();
    test_registered_model();
    test_prototype_and_level();
    test_bookmark_codec();
    std::cout << "ALife independent model contract: PASS\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
