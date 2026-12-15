/** @file
 * @brief All native ALife schema declarations, in original registration order.
 */
#include "world.hpp"
#include "bookmark.hpp"
#include "../level.hpp"
#include "../support.hpp"
#include <lo6rs/serialization.hpp>
#include <lo6rs_example/legacy_geometry.hpp>

using namespace lo6rs;

namespace {
// Modern application constraints are independent of the historical storage
// shape. Do not use the legacy descriptors as validators: their metadata
// restrictions are representation limitations, not grid semantics.
void require_grid_point(const CPoint<int>& point, int maximum) {
    if (point.m_x < 0 || point.m_x > maximum || point.m_y < 0 || point.m_y > maximum)
        throw std::invalid_argument("coordinate outside ALife grid bounds");
}
template <int Maximum> void require_grid_polygon(const CPolygon<int>& polygon) {
    for (const auto& vertex : polygon.m_vertices.values())
        require_grid_point(vertex, Maximum);
}
void require_grid_waypoint(const std::optional<CPoint<int>>& waypoint) {
    if (waypoint)
        require_grid_point(*waypoint, 63);
}
} // namespace

LO6RS_BEGIN_CLASS_NAMED(alife::CLivingType, "alife::LivingType", "Living type")
LO6RS_PROPERTY_NAMED(m_bPredator, "predator", "Predator", boolean_type());
LO6RS_PROPERTY_NAMED(m_metabolism, "metabolism", "Metabolism", integer_type<int>(1, 20));
LO6RS_PROPERTY_NAMED(m_reproduction, "reproduction", "Reproduction threshold",
                     integer_type<int>(12, 80));
LO6RS_PROPERTY_NAMED(m_lifespan, "lifespan", "Lifespan", integer_type<int>(1, 1000));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CWallType, "alife::WallType", "Wall type")
LO6RS_PROPERTY_NAMED(m_maxHp, "max_hp", "Maximum HP", integer_type<int>(1, 100));
LO6RS_PROPERTY_NAMED(m_bDestructible, "destructible", "Destructible", boolean_type());
LO6RS_PROPERTY_NAMED(
    m_passable, "passable", "Passable living types",
    sequence_type<alife::PassRef>(resources::resource_index_type<alife::PassRef>()));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CTerrain, "alife::Terrain", "ALife terrain")
LO6RS_PRESENTED_PROPERTY_NAMED(m_x, "x", "X", PropertyPresentation::HIDDEN,
                               integer_type<int>(0, 63));
LO6RS_PRESENTED_PROPERTY_NAMED(m_y, "y", "Y", PropertyPresentation::HIDDEN,
                               integer_type<int>(0, 63));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CWall, "alife::Wall", "Wall")
LO6RS_RESOURCE_PROPERTY_NAMED(m_wallType, "wall_type", "Wall type");
LO6RS_PROPERTY_NAMED(m_hp, "hp", "Current HP", integer_type<int>(1, 100));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CFood, "alife::Food", "Food patch")
LO6RS_PROPERTY_NAMED(m_nutrition, "nutrition", "Nutrition", integer_type<int>(1, 30));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CFertilityZone, "alife::FertilityZone", "Fertility zone")
LO6RS_PROPERTY_NAMED(m_vertices, "vertices", "Vertices", object_type<CPolygon<int>>());
const auto vertices_view_ptr = legacy_polygon_type(integer_type<int>(0, 63));
builder_ptr->setPropertyFieldType("vertices", vertices_view_ptr);
builder_ptr->setPropertyInteractionType("vertices", vertices_view_ptr);
builder_ptr->addPropertyConstraint<CPolygon<int>>("vertices", require_grid_polygon<63>);
LO6RS_PROPERTY_NAMED(m_bonus, "bonus", "Food bonus", integer_type<int>(1, 12, 3));
LO6RS_PROFILE("legacy_geometry", "Legacy native geometry",
              {legacy_geometry_field("Vertices", &alife::CFertilityZone::m_vertices,
                                     polygon_type(integer_type<int>(0, 63))),
               {"bonus", "Food bonus"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CHazard, "alife::Hazard", "Hazard")
LO6RS_PROPERTY_NAMED(m_damage, "damage", "Damage", integer_type<int>(1, 30));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CSpring, "alife::Spring", "Spring")
LO6RS_PROPERTY_NAMED(m_healing, "healing", "Healing", integer_type<int>(1, 30));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CLevelSettings, "alife::LevelSettings", "ALife level settings")
LO6RS_PROPERTY_NAMED(m_title, "title", "Title", string_type());
LO6RS_PROPERTY_NAMED(m_width, "width", "Width", integer_type<int>(8, 64));
LO6RS_PROPERTY_NAMED(m_height, "height", "Height", integer_type<int>(8, 64));
LO6RS_PROPERTY_NAMED(m_grazerStart, "grazer_start", "Initial grazers",
                     integer_type<int>(0, alife::MAX_POPULATION));
LO6RS_PROPERTY_NAMED(m_hunterStart, "hunter_start", "Initial hunters",
                     integer_type<int>(0, alife::MAX_POPULATION));
LO6RS_PROPERTY_NAMED(m_hunterLimit, "hunter_limit", "Hunter population limit",
                     integer_type<int>(0, alife::MAX_POPULATION));
LO6RS_PROPERTY_NAMED(m_ambientFood, "ambient_food", "Ambient food", integer_type<int>(0, 8));
LO6RS_PROPERTY_NAMED(m_preyReward, "prey_reward", "Prey energy", integer_type<int>(1, 50));
LO6RS_PROPERTY_NAMED(m_mutationRate, "mutation_rate", "Mutation percent",
                     integer_type<int>(0, 100));
LO6RS_PROPERTY_NAMED(m_seed, "seed", "Seed", integer_type<std::uint32_t>(1));
LO6RS_PROFILE("asset-header", "Asset header settings",
              {{"title", "Title"},
               {"grazer_start", "Initial grazers"},
               {"hunter_start", "Initial hunters"},
               {"hunter_limit", "Hunter population limit"},
               {"ambient_food", "Ambient food"},
               {"prey_reward", "Prey energy"},
               {"mutation_rate", "Mutation percent"},
               {"seed", "Seed"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CTerrainSpec, "alife::TerrainSpec", "Terrain record")
LO6RS_PROPERTY_NAMED(m_kind, "kind", "Kind", integer_type<int>(0, 3));
LO6RS_PROPERTY_NAMED(m_x, "x", "X", integer_type<int>(0, 63));
LO6RS_PROPERTY_NAMED(m_y, "y", "Y", integer_type<int>(0, 63));
LO6RS_PROPERTY_NAMED(m_parameter, "parameter", "Parameter", integer_type<int>(1, 100));
LO6RS_RESOURCE_PROPERTY_NAMED(m_wallType, "wall_type", "Wall type");
// Illustrative older schema: same native data, different names and order.
LO6RS_PROFILE("legacy", "Legacy terrain record",
              {{"x", "Column"},
               {"y", "Row"},
               {"kind", "Kind"},
               {"parameter", "Strength"},
               {"wall_type", "Wall type"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CBaseline, "alife::Baseline", "ALife baseline")
LO6RS_PROPERTY_NAMED(m_terrain, "terrain", "Terrain",
                     sequence_type<alife::CTerrainSpec>(object_type<alife::CTerrainSpec>()));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CLevel, "alife::Level", "ALife level")
LO6RS_PROPERTY_NAMED(
    m_terrain, "terrain", "Terrain",
    sequence_type<std::shared_ptr<alife::CTerrain>>(shared_object_type<alife::CTerrain>()));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CCreature, "alife::Creature", "ALife creature")
LO6RS_PRESENTED_PROPERTY_NAMED(m_id, "id", "ID", PropertyPresentation::NON_EDITABLE,
                               integer_type<int>(1));
LO6RS_PRESENTED_PROPERTY_NAMED(m_x, "x", "X", PropertyPresentation::HIDDEN,
                               integer_type<int>(0, 63));
LO6RS_PRESENTED_PROPERTY_NAMED(m_y, "y", "Y", PropertyPresentation::HIDDEN,
                               integer_type<int>(0, 63));
LO6RS_PROPERTY_NAMED(m_energy, "energy", "Energy", integer_type<int>(1, 100, 20));
LO6RS_PRESENTED_PROPERTY_NAMED(m_age, "age", "Age", PropertyPresentation::NON_EDITABLE,
                               integer_type<int>(0, alife::MAX_GENERATION));
LO6RS_PROPERTY_NAMED(m_thrift, "thrift", "Thrift", integer_type<int>(-1, 1));
LO6RS_RESOURCE_PROPERTY_NAMED(m_livingType, "living_type", "Living type");
LO6RS_PROPERTY_NAMED(m_pCreatureTarget, "creature_target", "Creature target",
                     weak_object_type<alife::CCreature>());
LO6RS_PROPERTY_NAMED(m_pFoodTarget, "food_target", "Food target", weak_object_type<alife::CFood>());
LO6RS_PROPERTY_NAMED(m_status, "status", "Status", alife::creature_status_type());
LO6RS_METHOD(heal, "Heal", integer_type<int>(1, 100),
             parameter("amount", integer_type<int>(1, 30, 5), 10));
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS_NAMED(alife::CCooperativeCreature, "alife::CooperativeCreature",
                        "Cooperative creature")
LO6RS_PROPERTY_NAMED(m_allies, "allies", "Allies",
                     map_type<int, std::weak_ptr<alife::CCreature>>(
                         integer_type<int>(1), weak_object_type<alife::CCreature>()));
LO6RS_PROPERTY_NAMED(m_reserve, "reserve", "Energy reserve", integer_type<int>(1, 100, 12));
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS_NAMED(alife::CEcologicalCreature, "alife::EcologicalCreature",
                        "Ecological creature")
LO6RS_PROPERTY_NAMED(m_color, "color", "Color", object_type<CColor>());
LO6RS_PROPERTY_NAMED(m_preferredColor, "preferred_color", "Preferred prey color",
                     object_type<CColor>());
const auto color_view_ptr = legacy_color_type();
builder_ptr->setPropertyFieldType("color", color_view_ptr);
builder_ptr->setPropertyInteractionType("color", color_view_ptr);
builder_ptr->setPropertyFieldType("preferred_color", color_view_ptr);
builder_ptr->setPropertyInteractionType("preferred_color", color_view_ptr);
LO6RS_PROPERTY_NAMED(m_waypoint, "waypoint", "Waypoint", optional_type(object_type<CPoint<int>>()));
const auto waypoint_view_ptr = optional_type(legacy_point_type(integer_type<int>(0, 63)));
builder_ptr->setPropertyFieldType("waypoint", waypoint_view_ptr);
builder_ptr->setPropertyInteractionType("waypoint", waypoint_view_ptr);
builder_ptr->addPropertyConstraint<std::optional<CPoint<int>>>("waypoint", require_grid_waypoint);
LO6RS_PROPERTY_NAMED(m_pCompanion, "companion", "Companion",
                     object_pointer_type<alife::CCreature>());
LO6RS_PROPERTY_NAMED(m_senses, "senses", "Senses", alife::ecology_senses_type());
LO6RS_PROFILE("legacy_geometry", "Legacy native geometry",
              {legacy_geometry_field("Color", &alife::CEcologicalCreature::m_color, rgba8_type()),
               legacy_geometry_field("Preferred prey color",
                                     &alife::CEcologicalCreature::m_preferredColor, rgba8_type()),
               legacy_geometry_field("Waypoint", &alife::CEcologicalCreature::m_waypoint,
                                     optional_type(point_type(integer_type<int>(0, 63)))),
               {"companion", "Companion"},
               {"senses", "Senses"}});
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS_NAMED(alife::CEvolvingTrailCreature, "alife::EvolvingTrailCreature",
                        "Evolving trail creature")
LO6RS_PROPERTY_NAMED(m_trailResponse, "trail_response", "Inherited trail response",
                     integer_type<int>(-3, 3));
LO6RS_PROPERTY_NAMED(m_emission, "emission", "Inherited scent emission",
                     integer_type<int>(0, 3, 1));
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS_NAMED(alife::CReproductiveCreature, "alife::ReproductiveCreature",
                        "Reproductive creature")
LO6RS_PROPERTY_NAMED(m_reproductionMode, "reproduction_mode", "Reproductive strategy",
                     enum_type<alife::ReproductionMode>(
                         {{alife::ReproductionMode::CLONAL, {"clonal", "Clonal"}},
                          {alife::ReproductionMode::FACULTATIVE, {"facultative", "Facultative"}},
                          {alife::ReproductionMode::SEXUAL, {"sexual", "Sexual"}}},
                         alife::ReproductionMode::CLONAL));
LO6RS_PROPERTY_NAMED(m_matingType, "mating_type", "Mating type",
                     enum_type<alife::MatingType>({{alife::MatingType::A, {"a", "A"}},
                                                   {alife::MatingType::B, {"b", "B"}}},
                                                  alife::MatingType::A));
LO6RS_PROPERTY_NAMED(m_matingEmission, "mating_emission", "Mating emission alleles",
                     array_type<int, 2>(integer_type<int>(0, 3, 2)));
LO6RS_PROPERTY_NAMED(m_matingResponse, "mating_response", "Mating response alleles",
                     array_type<int, 2>(integer_type<int>(0, 3, 2)));
LO6RS_PROPERTY_NAMED(m_cooldown, "cooldown", "Reproductive cooldown", integer_type<int>(0, 4));
LO6RS_PRESENTED_PROPERTY_NAMED(m_parentIds, "parent_ids", "Parent IDs",
                               PropertyPresentation::NON_EDITABLE,
                               array_type<int, 2>(integer_type<int>(0)));
LO6RS_PRESENTED_PROPERTY_NAMED(
    m_parents, "parents", "Living parents", PropertyPresentation::NON_EDITABLE,
    array_type<std::weak_ptr<alife::CCreature>, 2>(weak_object_type<alife::CCreature>()));
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS_NAMED(alife::CGenome, "alife::Genome", "Genome")
LO6RS_PROPERTY_NAMED(m_loci, "loci", "Loci",
                     map_type<std::string, alife::Alleles>(
                         string_type(), array_type<int, 2>(integer_type<int>(-1, 1))));
LO6RS_PROPERTY_NAMED(m_preferences, "preferences", "Prototype affinities",
                     map_type<std::string, std::vector<alife::LivingRef>>(
                         string_type(),
                         sequence_type<alife::LivingRef>(resource_index_type<alife::LivingRef>())));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CGeneticCreature, "alife::GeneticCreature", "Genetic creature")
LO6RS_PROPERTY_NAMED(m_genome, "genome", "Genome", object_type<alife::CGenome>());
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS_NAMED(alife::CBookmark, "alife::Bookmark", "ALife cell bookmark")
LO6RS_PROPERTY_NAMED(m_position, "position", "Position", value_type<alife::CCellPosition>());
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS_NAMED(alife::CTerrainPreview, "alife::TerrainPreview", "ALife terrain preview")
LO6RS_PROPERTY_NAMED(m_image, "image", "Image", alife::image_type());
LO6RS_PROPERTY_NAMED(m_boundary, "boundary", "Boundary", object_type<CPolygon<int>>());
const auto boundary_view_ptr = legacy_polygon_type(integer_type<int>(0, 64));
builder_ptr->setPropertyFieldType("boundary", boundary_view_ptr);
builder_ptr->setPropertyInteractionType("boundary", boundary_view_ptr);
builder_ptr->addPropertyConstraint<CPolygon<int>>("boundary", require_grid_polygon<64>);
LO6RS_PROPERTY_NAMED(m_color, "color", "Color", object_type<CColor>());
const auto color_view_ptr = legacy_color_type();
builder_ptr->setPropertyFieldType("color", color_view_ptr);
builder_ptr->setPropertyInteractionType("color", color_view_ptr);
LO6RS_PROPERTY_NAMED(m_label, "label", "Label", cstring_type(64, true));
LO6RS_PROFILE("legacy_geometry", "Legacy native geometry",
              {{"image", "Image"},
               legacy_geometry_field("Boundary", &alife::CTerrainPreview::m_boundary,
                                     polygon_type(integer_type<int>(0, 64))),
               legacy_geometry_field("Color", &alife::CTerrainPreview::m_color, rgba8_type()),
               {"label", "Label"}});
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS_NAMED(alife::CGame, "alife::Game", "ALife save")
LO6RS_PROPERTY_NAMED(m_baseline, "baseline", "Original level", object_type<alife::CLevel>());
LO6RS_PROPERTY_NAMED(m_pLevel, "level", "Level", shared_object_type<alife::CLevel>(false));
LO6RS_PROPERTY_NAMED(m_pLandmark, "landmark", "Landmark", shared_object_type<alife::CTerrain>());
LO6RS_PROPERTY_NAMED(m_generation, "generation", "Generation",
                     integer_type<int>(0, alife::MAX_GENERATION));
LO6RS_PROPERTY_NAMED(m_nextId, "next_id", "Next ID", integer_type<int>(1));
LO6RS_PROPERTY_NAMED(m_rng, "rng", "Random state", integer_type<std::uint32_t>(1));
LO6RS_PROPERTY_NAMED(
    m_creatures, "creatures", "Creatures",
    sequence_type<std::shared_ptr<alife::CCreature>>(shared_object_type<alife::CCreature>()));
LO6RS_PROPERTY_NAMED(m_pTracked, "tracked", "Tracked creature",
                     weak_object_type<alife::CCreature>());
LO6RS_PROFILE("legacy_save", "Legacy save",
              {CSerializedField::adapt<alife::CGame, alife::CBaseline>(
                   "Original level", object_type<alife::CBaseline>(),
                   [](const alife::CGame&) -> alife::CBaseline {
                       throw serialization::CLegacyException("legacy save writing unsupported");
                   },
                   [](alife::CGame& game, const alife::CBaseline& old) {
                       game.m_baseline = *alife::materialize(old);
                   }),
               {"level", "Level"},
               {"landmark", "Landmark"},
               {"generation", "Generation"},
               {"next_id", "Next ID"},
               {"rng", "Random state"},
               {"creatures", "Creatures"},
               {"tracked", "Tracked creature"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CTrailGame, "alife::TrailGame", "Trail world")
LO6RS_PROPERTY_NAMED(m_trails, "trails", "Pheromone field", alife::image_type());
LO6RS_PROPERTY_NAMED(m_history, "history", "Peak history", byte_buffer_type());
LO6RS_PROPERTY_NAMED(m_kernel, "kernel", "Diffusion kernel",
                     array_type<std::array<int, 3>, 3>(array_type<int, 3>(integer_type<int>(0,
                                                                                            8))));
LO6RS_PROPERTY_NAMED(m_decay, "decay", "Decay", integer_type<int>(0, 255, 2));
LO6RS_PROPERTY_NAMED(m_deposit, "deposit", "Deposit", integer_type<int>(0, 255, 48));
LO6RS_PROPERTY_NAMED(m_sensitivity, "sensitivity", "Sensitivity",
                     float_type<double>(0.0, 1.0, 0.5));
LO6RS_PROPERTY_NAMED(
    m_policy, "policy", "Trail policy",
    enum_type<alife::TrailPolicy>({{alife::TrailPolicy::FOLLOW, {"follow", "Follow"}},
                                   {alife::TrailPolicy::AVOID, {"avoid", "Avoid"}},
                                   {alife::TrailPolicy::IGNORE, {"ignore", "Ignore"}}},
                                  alife::TrailPolicy::FOLLOW));
LO6RS_PROPERTY_NAMED(m_label, "label", "Label", cstring_type(64, true));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CReproductiveGame, "alife::ReproductiveGame", "Reproductive ecology")
LO6RS_PROPERTY_NAMED(m_matingFields, "mating_fields", "Mating fields",
                     array_type<alife::CImage, 2>(alife::image_type()));
LO6RS_PROPERTY_NAMED(m_transitionPerMillion, "transition_per_million",
                     "Strategy mutation per million", integer_type<int>(0, 1000000, 10));
LO6RS_PRESENTED_PROPERTY_NAMED(m_clonalBirths, "clonal_births", "Clonal births",
                               PropertyPresentation::NON_EDITABLE, integer_type<int>(0));
LO6RS_PRESENTED_PROPERTY_NAMED(m_sexualBirths, "sexual_births", "Sexual births",
                               PropertyPresentation::NON_EDITABLE, integer_type<int>(0));
LO6RS_PRESENTED_PROPERTY_NAMED(m_strategyMutations, "strategy_mutations", "Strategy mutations",
                               PropertyPresentation::NON_EDITABLE, integer_type<int>(0));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CFounderBroodGame, "alife::FounderBroodGame",
                        "Founder brood ecology")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CEvolutionExperiment, "alife::EvolutionExperiment",
                        "Evolution experiment")
LO6RS_PROPERTY_NAMED(m_worlds, "worlds", "Worlds",
                     map_type<std::string, std::shared_ptr<alife::CGame>>(
                         string_type(), shared_object_type<alife::CGame>(false)));
LO6RS_PROPERTY_NAMED(m_archive, "archive", "Genome archive",
                     map_type<std::string, alife::CGenome>(string_type(),
                                                           object_type<alife::CGenome>()));
LO6RS_PROPERTY_NAMED(m_pSelected, "selected", "Selected world",
                     weak_object_type<alife::CGame>(false));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CArchiveAliasProbe, "alife::ArchiveAliasProbe",
                        "Archive alias probe")
LO6RS_PROPERTY_NAMED(m_pExperiment, "experiment", "Experiment",
                     shared_object_type<alife::CEvolutionExperiment>(false));
LO6RS_PROPERTY_NAMED(m_pAlias, "alias", "Alias", object_pointer_type<alife::CGenome>());
LO6RS_END_CLASS()
