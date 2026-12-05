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
    const auto& creature = CCreature::staticClassInfo();
    const auto& derived = CReproductiveCreature::staticClassInfo();
    require(creature.name().m_programmatic == "alife::Creature" &&
                derived.name().m_programmatic == "alife::ReproductiveCreature" &&
                derived.isA(creature),
            "native class identity changed");
    require(std::count(class_registry().begin(), class_registry().end(), &creature) == 1 &&
                std::count(class_registry().begin(), class_registry().end(), &derived) == 1,
            "model class registered more than once");
    auto created = derived.create();
    auto* animal = dynamic_cast<CReproductiveCreature*>(created.get());
    require(animal && animal->permits_movement() && &animal->classInfo() == &derived,
            "native class factory or inherited method missing");
    require(animal->m_status == lo6rs::memory::any_cast<std::uint16_t>(
                                  creature_status_type()->defaultValue()) &&
                animal->m_senses ==
                    lo6rs::memory::any_cast<std::uint8_t>(ecology_senses_type()->defaultValue()),
            "native defaults diverged from semantic descriptors");
    auto unknown = CReproductiveCreature::lo6rsMakeUnknown();
    auto* unresolved = dynamic_cast<CReproductiveCreature*>(unknown.get());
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
    const auto scout = living_types().findCanonicalId("scout");
    const auto gate = wall_types().findCanonicalId("gate");
    const auto retained = wall_types().count(gate);
    {
        CLevel level(8, 8);
        level.m_title = "Model contract";
        auto wall = place<CWall>(level, 2, 3);
        wall->set_type(gate);
        wall->m_hp = 20;
        LivingRef allowed(scout);
        LivingRef blocked(living_types().findCanonicalId("grazer"));
        require(wall->permits(allowed) && !wall->permits(blocked), "prototype dependency lost");
        require(wall_types().count(gate) == retained + 1 &&
                    grid(level)[cell(level, 2, 3)] == wall.get(),
                "catalog or transient grid identity mismatch");
        auto legacy = baseline_from(level);
        auto restored = materialize(legacy);
        auto copy = dynamic_cast<CWall*>(grid(*restored)[cell(*restored, 2, 3)]);
        require(copy && copy != wall.get() && copy->m_wallType.index() == gate &&
                    copy->m_hp == wall->m_hp,
                "legacy model conversion changed values or ownership");
        CContext profile;
        profile.select(CLevelSettings::staticClassInfo(), "asset-header");
        std::stringstream bytes;
        write_tree(bytes, level, format<CAssetHeaderBinary>(), profile);
        auto asset = read_tree_strict(bytes, format<CAssetHeaderBinary>(), profile,
                                      CLevel::staticClassInfo());
        auto& loaded = dynamic_cast<CLevel&>(*asset);
        require(loaded.m_width == 8 && loaded.m_height == 8 && grid(loaded)[cell(loaded, 2, 3)],
                "asset format hook lost dimensions or terrain");
        bool rejected = false;
        try {
            (void)write_tree(bytes, level, format<CAssetHeaderBinary>());
        } catch (const CError&) {
            rejected = true;
        }
        require(rejected, "asset format accepted missing header profile");
        place<CFood>(level, 2, 3);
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
    CBookmark bookmark;
    bookmark.m_position = {7, 12};
    for (auto f : formats()) {
        std::stringstream bytes;
        // LegacyText has only direct-object framing. Exercise the same
        // capability distinction as the application's document helpers.
        auto write = [&] {
            if (f->m_pTreeClassWrite)
                write_tree(bytes, bookmark, *f);
            else
                write_object(bytes, bookmark, *f);
        };
        write();
        CBookmark copy;
        if (f->m_pTreeClassRead) {
            auto loaded = read_tree_strict(bytes, *f, {}, CBookmark::staticClassInfo());
            copy = dynamic_cast<const CBookmark&>(*loaded);
        } else
            read_object_strict(bytes, copy, *f);
        require(copy.m_position.m_x == 7 && copy.m_position.m_y == 12, "custom native codec not linked");
        bookmark.m_position.m_x = 64;
        bool rejected = false;
        try {
            write();
        } catch (const CError&) {
            rejected = true;
        }
        require(rejected, "bookmark codec accepted invalid coordinate");
        bookmark.m_position.m_x = 7;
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
