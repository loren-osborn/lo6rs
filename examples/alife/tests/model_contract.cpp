/** @file
 * @brief Link the persistent model without the simulation, runtime hosts or UI.
 */
#include "model/bookmark.hpp"
#include "model/world.hpp"
#include "level.hpp"
#include <lo6rs/tree.hpp>
#include <lo6rs/configured_stream.hpp>
#include <lo6rs/editor.hpp>
#include <lo6rs/scripting.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace {
using namespace alife;

void test_registered_model() {
    const auto& creature = CCreature::GetStaticClassInfo();
    const auto& derived = CReproductiveCreature::GetStaticClassInfo();
    require(creature.name().m_programmatic == "alife::Creature" &&
                derived.name().m_programmatic == "alife::ReproductiveCreature" &&
                derived.isA(creature),
            "native class identity changed");
    require(std::count(class_registry().begin(), class_registry().end(), &creature) == 1 &&
                std::count(class_registry().begin(), class_registry().end(), &derived) == 1,
            "model class registered more than once");
    auto created_ptr = derived.create();
    auto* animal_ptr = dynamic_cast<CReproductiveCreature*>(created_ptr.get());
    require(animal_ptr && animal_ptr->permitsMovement() && &animal_ptr->GetClassInfo() == &derived,
            "native class factory or inherited method missing");
    require(animal_ptr->m_status == lo6rs::memory::any_cast<std::uint16_t>(
                                        creature_status_type()->defaultValue()) &&
                animal_ptr->m_senses ==
                    lo6rs::memory::any_cast<std::uint8_t>(ecology_senses_type()->defaultValue()),
            "native defaults diverged from semantic descriptors");
    auto unknown_ptr = CReproductiveCreature::lo6rsMakeUnknown();
    auto* unresolved_ptr = dynamic_cast<CReproductiveCreature*>(unknown_ptr.get());
    require(unresolved_ptr, "generated placeholder lost native base");
    bool rejected_bool = false;
    try {
        (void)unresolved_ptr->permitsMovement();
    } catch (const std::logic_error&) {
        rejected_bool = true;
    }
    require(rejected_bool, "generated unresolved behavior did not reject movement");
}

void test_prototype_and_level() {
    const auto scout = living_types().findCanonicalId("scout");
    const auto gate = wall_types().findCanonicalId("gate");
    const auto retained = wall_types().count(gate);
    {
        CLevel level(8, 8);
        level.m_title = "Model contract";
        auto wall_ptr = place<CWall>(level, 2, 3);
        wall_ptr->setType(gate);
        wall_ptr->m_hp = 20;
        LivingRef allowed(scout);
        LivingRef blocked(living_types().findCanonicalId("grazer"));
        require(wall_ptr->permits(allowed) && !wall_ptr->permits(blocked),
                "prototype dependency lost");
        require(wall_types().count(gate) == retained + 1 &&
                    grid(level)[cell(level, 2, 3)] == wall_ptr.get(),
                "catalog or transient grid identity mismatch");
        auto legacy = baseline_from(level);
        auto restored_ptr = materialize(legacy);
        auto copy_ptr = dynamic_cast<CWall*>(grid(*restored_ptr)[cell(*restored_ptr, 2, 3)]);
        require(copy_ptr && copy_ptr != wall_ptr.get() && copy_ptr->m_wallType.index() == gate &&
                    copy_ptr->m_hp == wall_ptr->m_hp,
                "legacy model conversion changed values or ownership");
        CSerializationOptions profile;
        profile.select(CLevelSettings::GetStaticClassInfo(), "asset-header");
        std::stringstream bytes;
        write_tree(bytes, level, format<CAssetHeaderBinary>(), profile);
        auto asset_ptr = read_tree_strict(bytes, format<CAssetHeaderBinary>(), profile,
                                          CLevel::GetStaticClassInfo());
        auto& loaded = dynamic_cast<CLevel&>(*asset_ptr);
        require(loaded.m_width == 8 && loaded.m_height == 8 && grid(loaded)[cell(loaded, 2, 3)],
                "asset format hook lost dimensions or terrain");
        bool rejected_bool = false;
        try {
            (void)write_tree(bytes, level, format<CAssetHeaderBinary>());
        } catch (const CLegacyException&) {
            rejected_bool = true;
        }
        require(rejected_bool, "asset format accepted missing header profile");
        place<CFood>(level, 2, 3);
        rejected_bool = false;
        try {
            (void)grid(level);
        } catch (const std::runtime_error&) {
            rejected_bool = true;
        }
        require(rejected_bool, "duplicate terrain cell accepted");
    }
    require(wall_types().count(gate) == retained, "model contract leaked retaining references");
}

void test_bookmark_codec() {
    CBookmark bookmark;
    bookmark.m_position = {7, 12};
    for (auto f_ptr : formats()) {
        std::stringstream bytes;
        // LegacyText has only direct-object framing. Exercise the same
        // capability distinction as the application's document helpers.
        auto write = [&] {
            if (f_ptr->m_pTreeClassWrite)
                write_tree(bytes, bookmark, *f_ptr);
            else
                write_object(bytes, bookmark, *f_ptr);
        };
        write();
        CBookmark copy;
        if (f_ptr->m_pTreeClassRead) {
            auto loaded_ptr = read_tree_strict(bytes, *f_ptr, {}, CBookmark::GetStaticClassInfo());
            copy = dynamic_cast<const CBookmark&>(*loaded_ptr);
        } else
            read_object_strict(bytes, copy, *f_ptr);
        require(copy.m_position.m_x == 7 && copy.m_position.m_y == 12,
                "custom native codec not linked");
        bookmark.m_position.m_x = 64;
        bool rejected_bool = false;
        try {
            write();
        } catch (const CLegacyException&) {
            rejected_bool = true;
        }
        require(rejected_bool, "bookmark codec accepted invalid coordinate");
        bookmark.m_position.m_x = 7;
    }
}
void test_reflected_waypoint() {
    static_assert(
        std::derived_from<decltype(CEcologicalCreature::m_waypoint)::value_type, CObject>);
    CEcologicalCreature animal;
    animal.m_waypoint = CPoint<int>{7, 12};
    const auto& property = animal.GetClassInfo().property("waypoint");
    require(property.type().elementType()->referencedClass() == &CPoint<int>::GetStaticClassInfo(),
            "waypoint lost canonical reflected point identity");
    require(property.interactionType().elementType()->elementType()->numericBounds()->m_maximum ==
                63,
            "waypoint coordinate constraints changed");
    require(property.hasConstraint(), "waypoint needs an independent native property constraint");
    property.validateConstraint(animal);
    for (auto f_ptr : formats()) {
        // Exercise the migrated property with the exact old descriptor body,
        // without requiring unrelated creature resource/identity bindings.
        auto old_type_ptr = optional_type(point_type(integer_type<int>(0, 63)));
        std::optional<CPoint2<int>> legacy{CPoint2<int>{7, 12}};
        std::ostringstream before, after;
        old_type_ptr->write(before, &legacy, *f_ptr, {});
        property.fieldType().write(after, &animal.m_waypoint, *f_ptr, {});
        require(before.str() == after.str(), "waypoint wire body changed");
        CEcologicalCreature copy;
        std::istringstream in(after.str());
        property.fieldType().read(in, &copy.m_waypoint, *f_ptr, {});
        require(copy.m_waypoint == animal.m_waypoint, "waypoint reconstruction changed");
        copy.m_waypoint = CPoint<int>{64, 0};
        bool rejected_bool = false;
        try {
            property.fieldType().validate(&copy.m_waypoint);
        } catch (const std::exception&) {
            rejected_bool = true;
        }
        require(rejected_bool, "waypoint accepted an out-of-range coordinate");
        rejected_bool = false;
        try {
            property.validateConstraint(copy);
        } catch (const std::exception&) {
            rejected_bool = true;
        }
        require(rejected_bool, "native waypoint constraint accepted an out-of-range coordinate");
    }
}
void test_reflected_preview_color() {
    static_assert(std::derived_from<decltype(CTerrainPreview::m_color), lo6rs::CObject>);
    CTerrainPreview preview;
    preview.m_color = {50, 80, 120, 255};
    preview.m_boundary = CPolygon<int>({{1, 2}, {3, 4}});
    preview.m_label = lo6rs::CString("Preview");
    for (auto f_ptr : formats()) {
        std::stringstream bytes;
        CTerrainPreview copy;
        if (f_ptr->m_pTreeClassWrite) {
            write_tree(bytes, preview, *f_ptr);
            auto restored_ptr =
                read_tree_strict(bytes, *f_ptr, {}, CTerrainPreview::GetStaticClassInfo());
            copy = dynamic_cast<const CTerrainPreview&>(*restored_ptr);
        } else {
            write_object(bytes, preview, *f_ptr);
            read_object_strict(bytes, copy, *f_ptr);
        }
        require(copy.m_color == preview.m_color && copy.m_boundary == preview.m_boundary &&
                    copy.m_label == preview.m_label && copy.m_image == preview.m_image,
                "reflected preview color migration changed persistent values");
    }
}
std::string geometry_fixture(const std::string& name) {
    const auto path = std::filesystem::path(__FILE__).parent_path() /
                      "../../../tests/fixtures/alife-geometry" / name;
    std::ifstream input(path, std::ios::binary);
    require(input.is_open(), "missing ALife geometry fixture: " + name);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}
template <class T, class Check>
void verify_geometry_documents(std::string_view name, Check check, const CContext& options = {}) {
    const std::array plans{std::pair{"text", CDocumentConfiguration::text()},
                           std::pair{"packed", CDocumentConfiguration::packed()},
                           std::pair{"wire", CDocumentConfiguration::wire()},
                           std::pair{"dictionary", CDocumentConfiguration::binary()}};
    for (const auto& [encoding, configuration] : plans) {
        CPreparedSerializationPlan plan(configuration);
        const auto prefix = std::string(name) + "-" + encoding;
        const auto object_bytes = geometry_fixture(prefix + "-object.fixture");
        T restored;
        std::istringstream input(object_bytes + "!");
        plan.readObject(input, object_bytes.size(), restored, options);
        require(input.get() == '!', "geometry fixture consumed its boundary");
        check(restored);
        require(plan.encodeObject(restored, options) == object_bytes,
                "historical ALife direct object changed bytes");
        const auto tree_bytes = geometry_fixture(prefix + "-tree.fixture");
        std::istringstream tree_input(tree_bytes);
        auto tree_ptr = plan.readTreeStrict(tree_input, options, T::GetStaticClassInfo());
        check(dynamic_cast<const T&>(*tree_ptr));
        std::ostringstream tree_output;
        plan.writeTree(tree_output, *tree_ptr, options);
        require(tree_output.str() == tree_bytes, "historical ALife tree changed bytes");
        const auto graph_bytes = geometry_fixture(prefix + "-graph.fixture");
        std::istringstream graph_input(graph_bytes);
        const auto graph = plan.readGraphStrict(graph_input, options);
        check(dynamic_cast<const T&>(graph.root()));
        std::ostringstream graph_output;
        plan.writeGraph(graph_output, graph.root(), options);
        require(graph_output.str() == graph_bytes, "historical ALife graph changed bytes");
        for (std::size_t n : {std::size_t{0}, object_bytes.size() / 2, object_bytes.size() - 1}) {
            std::istringstream truncated(object_bytes.substr(0, n));
            bool rejected_bool = false;
            try {
                plan.readObject(truncated, object_bytes.size(), restored, options);
            } catch (const std::exception&) {
                rejected_bool = true;
            }
            require(rejected_bool, "truncated ALife geometry document accepted");
            check(restored);
        }
    }
}
void test_historical_geometry_documents(const CContext& options = {}) {
    static_assert(std::same_as<decltype(CFertilityZone::m_vertices), CPolygon<int>>);
    static_assert(std::same_as<decltype(CTerrainPreview::m_boundary), CPolygon<int>>);
    verify_geometry_documents<CFertilityZone>(
        "fertility",
        [](const CFertilityZone& zone) {
            require(zone.m_x == 2 && zone.m_y == 3 && zone.m_bonus == 7 &&
                        zone.m_vertices ==
                            CPolygon<int>({{1, 1}, {9, 1}, {9, 3}, {3, 3}, {3, 9}, {1, 9}}) &&
                        zone.contains({2, 2}) && !zone.contains({8, 8}),
                    "legacy fertility reconstruction changed shape or behavior");
        },
        options);
    verify_geometry_documents<CTerrainPreview>(
        "preview",
        [](const CTerrainPreview& preview) {
            require(preview.m_boundary == CPolygon<int>({{0, 0}, {64, 0}, {64, 32}, {0, 32}}) &&
                        preview.m_color == CColor(50, 80, 120, 127) &&
                        preview.m_label == CString("Historical preview"),
                    "legacy preview reconstruction changed values");
        },
        options);
    verify_geometry_documents<CEcologicalCreature>(
        "ecological",
        [](const CEcologicalCreature& creature) {
            require(creature.m_id == 42 && creature.m_x == 2 && creature.m_y == 3 &&
                        creature.m_color == CColor(1, 2, 3, 4) &&
                        creature.m_preferredColor == CColor(12, 34, 56, 78) &&
                        creature.m_waypoint == CPoint<int>(7, 12) &&
                        creature.m_livingType.index() == living_types().findCanonicalId("scout"),
                    "legacy creature reconstruction changed values or resource binding");
        },
        options);
}
CSerializationOptions historical_geometry_context() {
    CSerializationOptions options;
    options.select(CFertilityZone::GetStaticClassInfo(), "legacy_geometry");
    options.select(CTerrainPreview::GetStaticClassInfo(), "legacy_geometry");
    options.select(CEcologicalCreature::GetStaticClassInfo(), "legacy_geometry");
    return options;
}
template <class Action> void reject_geometry(Action action) {
    bool rejected_bool = false;
    try {
        action();
    } catch (const std::exception&) {
        rejected_bool = true;
    }
    require(rejected_bool, "invalid geometry operation accepted");
}
void test_geometry_editor() {
    CFertilityZone zone;
    const auto initial = zone.m_vertices;
    const auto& property = zone.GetClassInfo().property("vertices");
    const auto& type = property.interactionType();
    require(property.typeDescriptor() == object_type<CPolygon<int>>(),
            "fertility polygon does not use canonical reflection");
    require(property.hasConstraint(), "fertility polygon needs an independent native constraint");
    property.validateConstraint(zone);
    zone.m_vertices.m_vertices.at(0).m_x = 64;
    reject_geometry([&] { property.validateConstraint(zone); });
    zone.m_vertices = initial;
    require(type.semanticKind() == SemanticKind::POLYGON &&
                type.elementType()->elementType()->numericBounds()->m_maximum == 63,
            "fertility editor presentation or constraint changed");
    editor::CSession edit;
    edit.select(zone);
    edit.editPath("vertices", {0, 0}, 63);
    require(zone.m_vertices.m_vertices.at(0).m_x == 63 && edit.undo() && zone.m_vertices == initial,
            "reflected fertility coordinate editing/undo failed");
    reject_geometry([&] { edit.editPath("vertices", {0, 0}, 64); });
    reject_geometry([&] { edit.editPath("vertices", {4, 0}, 1); });
    require(zone.m_vertices == initial, "invalid fertility edit changed geometry");
    edit.insertElement("vertices", 1, CPoint<int>(2, 2));
    require(zone.m_vertices.m_vertices.size() == 5 && edit.undo() && zone.m_vertices == initial,
            "reflected fertility insertion/undo failed");
    CTerrainPreview preview;
    preview.m_boundary = CPolygon<int>({{0, 0}, {64, 64}});
    const auto before = preview.m_boundary;
    const auto& boundary = preview.GetClassInfo().property("boundary");
    require(boundary.typeDescriptor() == property.typeDescriptor(),
            "property-specific presentation changed polygon identity");
    require(preview.GetClassInfo().property("color").typeDescriptor() == object_type<CColor>() &&
                CEcologicalCreature::GetStaticClassInfo().property("color").typeDescriptor() ==
                    object_type<CColor>(),
            "color lost canonical reflected identity");
    require(boundary.hasConstraint(), "preview polygon needs an independent native constraint");
    boundary.validateConstraint(preview);
    preview.m_boundary.m_vertices.at(0).m_x = 65;
    reject_geometry([&] { boundary.validateConstraint(preview); });
    preview.m_boundary = before;
    edit.select(preview);
    edit.editPath("boundary", {0, 0}, 64);
    require(preview.m_boundary.m_vertices.at(0).m_x == 64 && edit.undo() &&
                preview.m_boundary == before,
            "preview-specific coordinate bound lost");
    reject_geometry([&] { edit.editPath("boundary", {0, 0}, 65); });
    require(preview.m_boundary == before, "invalid preview edit changed geometry");
    scripting::CSession script;
    auto zone_token = script.bind(zone);
    auto preview_token = script.bind(preview);
    const scripting::Array vertices{scripting::Array{1.0, 2.0}, scripting::Array{63.0, 0.0}};
    script.set(zone_token, "vertices", vertices);
    require(zone.m_vertices == CPolygon<int>({{1, 2}, {63, 0}}) &&
                std::get<scripting::Array>(script.get(zone_token, "vertices")).size() == 2,
            "historical polygon script array failed");
    reject_geometry([&] {
        script.set(zone_token, "vertices",
                   scripting::Array{scripting::CValue(scripting::Array{64.0, 0.0})});
    });
    script.set(preview_token, "boundary",
               scripting::Array{scripting::CValue(scripting::Array{64.0, 0.0})});
    require(zone.m_vertices == CPolygon<int>({{1, 2}, {63, 0}}) &&
                preview.m_boundary == CPolygon<int>({{64, 0}}),
            "polygon script bounds diverged from editor bounds");
    script.set(preview_token, "color", scripting::Array{1.0, 2.0, 3.0, 255.0});
    require(preview.m_color == CColor(1, 2, 3, 255), "color script array changed");
    CEcologicalCreature animal;
    auto animal_token = script.bind(animal);
    script.set(animal_token, "waypoint", scripting::Array{63.0, 63.0});
    require(animal.m_waypoint == CPoint<int>(63, 63), "optional point script array changed");
    reject_geometry([&] { script.set(animal_token, "waypoint", scripting::Array{64.0, 0.0}); });
    script.set(animal_token, "waypoint", std::monostate{});
    require(!animal.m_waypoint, "optional point script null changed");
}
void test_historical_geometry_preservation() {
    configure_dynamic_properties({{"string", string_type()}});
    const auto options = historical_geometry_context();
    const CPreparedSerializationPlan plan(CDocumentConfiguration::text());
    CFertilityZone zone;
    zone.m_x = 1;
    const auto bytes = plan.encodeObject(zone, options);
    zone.m_vertices.m_vertices.at(0).addDynamicProperty("Label", "string", std::string("keep"));
    // Coordinate policy must not conflate valid coordinates with metadata that
    // the historical wire descriptor cannot represent.
    zone.GetClassInfo().property("vertices").validate(zone);
    editor::CSession edit;
    edit.select(zone);
    reject_geometry([&] { edit.editPath("vertices", {0, 0}, 2); });
    reject_geometry([&] { edit.edit("vertices", CPolygon<int>({{1, 1}, {2, 2}})); });
    reject_geometry([&] { (void)plan.encodeObject(zone, options); });
    reject_geometry([&] { (void)plan.encodeObject(zone); });
    zone.m_x = 3;
    std::istringstream input(bytes);
    reject_geometry([&] { plan.readObject(input, bytes.size(), zone, options); });
    require(
        zone.m_x == 3 &&
            zone.m_vertices.m_vertices.at(0).dynamicProperty("Label").m_value.get<std::string>() ==
                "keep",
        "legacy profile discarded metadata or failed rollback");
    CEcologicalCreature creature;
    creature.m_id = 1;
    creature.setType(living_types().findCanonicalId("scout"));
    creature.m_waypoint = CPoint<int>(3, 4);
    const auto creature_bytes = plan.encodeObject(creature, options);
    creature.m_waypoint->addDynamicProperty("Label", "string", std::string("waypoint"));
    creature.GetClassInfo().property("waypoint").validateConstraint(creature);
    reject_geometry([&] { (void)plan.encodeObject(creature, options); });
    std::istringstream replacement(creature_bytes);
    reject_geometry(
        [&] { plan.readObject(replacement, creature_bytes.size(), creature, options); });
    require(creature.m_waypoint->dynamicProperty("Label").m_value.get<std::string>() == "waypoint",
            "legacy waypoint profile discarded metadata");
    std::istringstream default_replacement(creature_bytes);
    reject_geometry([&] { plan.readObject(default_replacement, creature_bytes.size(), creature); });
    require(creature.m_waypoint->dynamicProperty("Label").m_value.get<std::string>() == "waypoint",
            "legacy optional descriptor discarded metadata");
}
} // namespace

int main() try {
    init_prototypes();
    test_registered_model();
    test_prototype_and_level();
    test_bookmark_codec();
    test_reflected_preview_color();
    test_reflected_waypoint();
    test_historical_geometry_documents();
    test_historical_geometry_documents(historical_geometry_context());
    test_geometry_editor();
    test_historical_geometry_preservation();
    std::cout << "ALife independent model contract: PASS\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
