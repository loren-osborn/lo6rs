/** @file
 * @brief All native ALife schema declarations, in original registration order.
 */
#include "world.hpp"
#include "bookmark.hpp"
#include "../level.hpp"
#include "../support.hpp"
#include <lo6rs/serialization.hpp>

using namespace lo6rs;
LO6RS_BEGIN_CLASS_NAMED(alife::CLivingType, "alife::LivingType", "Living type")
LO6RS_PROPERTY(predator, "Predator", boolean_type());
LO6RS_PROPERTY(metabolism, "Metabolism", integer_type<int>(1, 20));
LO6RS_PROPERTY(reproduction, "Reproduction threshold", integer_type<int>(12, 80));
LO6RS_PROPERTY(lifespan, "Lifespan", integer_type<int>(1, 1000));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CWallType, "alife::WallType", "Wall type")
LO6RS_PROPERTY(max_hp, "Maximum HP", integer_type<int>(1, 100));
LO6RS_PROPERTY(destructible, "Destructible", boolean_type());
LO6RS_PROPERTY(passable, "Passable living types",
               sequence_type<alife::PassRef>(resources::resource_index_type<alife::PassRef>()));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CTerrain, "alife::Terrain", "ALife terrain")
LO6RS_PRESENTED_PROPERTY(x, "X", PropertyPresentation::HIDDEN, integer_type<int>(0, 63));
LO6RS_PRESENTED_PROPERTY(y, "Y", PropertyPresentation::HIDDEN, integer_type<int>(0, 63));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CWall, "alife::Wall", "Wall")
LO6RS_RESOURCE_PROPERTY(wall_type, "Wall type");
LO6RS_PROPERTY(hp, "Current HP", integer_type<int>(1, 100));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CFood, "alife::Food", "Food patch")
LO6RS_PROPERTY(nutrition, "Nutrition", integer_type<int>(1, 30));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CFertilityZone, "alife::FertilityZone", "Fertility zone")
LO6RS_PROPERTY(vertices, "Vertices", polygon_type(integer_type<int>(0, 63)));
LO6RS_PROPERTY(bonus, "Food bonus", integer_type<int>(1, 12, 3));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CHazard, "alife::Hazard", "Hazard")
LO6RS_PROPERTY(damage, "Damage", integer_type<int>(1, 30));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CSpring, "alife::Spring", "Spring")
LO6RS_PROPERTY(healing, "Healing", integer_type<int>(1, 30));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CLevelSettings, "alife::LevelSettings", "ALife level settings")
LO6RS_PROPERTY(title, "Title", string_type());
LO6RS_PROPERTY(width, "Width", integer_type<int>(8, 64));
LO6RS_PROPERTY(height, "Height", integer_type<int>(8, 64));
LO6RS_PROPERTY(grazer_start, "Initial grazers", integer_type<int>(0, alife::max_population));
LO6RS_PROPERTY(hunter_start, "Initial hunters", integer_type<int>(0, alife::max_population));
LO6RS_PROPERTY(hunter_limit, "Hunter population limit",
               integer_type<int>(0, alife::max_population));
LO6RS_PROPERTY(ambient_food, "Ambient food", integer_type<int>(0, 8));
LO6RS_PROPERTY(prey_reward, "Prey energy", integer_type<int>(1, 50));
LO6RS_PROPERTY(mutation_rate, "Mutation percent", integer_type<int>(0, 100));
LO6RS_PROPERTY(seed, "Seed", integer_type<std::uint32_t>(1));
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
LO6RS_PROPERTY(kind, "Kind", integer_type<int>(0, 3));
LO6RS_PROPERTY(x, "X", integer_type<int>(0, 63));
LO6RS_PROPERTY(y, "Y", integer_type<int>(0, 63));
LO6RS_PROPERTY(parameter, "Parameter", integer_type<int>(1, 100));
LO6RS_RESOURCE_PROPERTY(wall_type, "Wall type");
// Illustrative older schema: same native data, different names and order.
LO6RS_PROFILE("legacy", "Legacy terrain record",
              {{"x", "Column"},
               {"y", "Row"},
               {"kind", "Kind"},
               {"parameter", "Strength"},
               {"wall_type", "Wall type"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CBaseline, "alife::Baseline", "ALife baseline")
LO6RS_PROPERTY(terrain, "Terrain",
               sequence_type<alife::CTerrainSpec>(object_type<alife::CTerrainSpec>()));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CLevel, "alife::Level", "ALife level")
LO6RS_PROPERTY(
    terrain, "Terrain",
    sequence_type<std::shared_ptr<alife::CTerrain>>(shared_object_type<alife::CTerrain>()));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CCreature, "alife::Creature", "ALife creature")
LO6RS_PRESENTED_PROPERTY(id, "ID", PropertyPresentation::NON_EDITABLE, integer_type<int>(1));
LO6RS_PRESENTED_PROPERTY(x, "X", PropertyPresentation::HIDDEN, integer_type<int>(0, 63));
LO6RS_PRESENTED_PROPERTY(y, "Y", PropertyPresentation::HIDDEN, integer_type<int>(0, 63));
LO6RS_PROPERTY(energy, "Energy", integer_type<int>(1, 100, 20));
LO6RS_PRESENTED_PROPERTY(age, "Age", PropertyPresentation::NON_EDITABLE,
                         integer_type<int>(0, alife::max_generation));
LO6RS_PROPERTY(thrift, "Thrift", integer_type<int>(-1, 1));
LO6RS_RESOURCE_PROPERTY(living_type, "Living type");
LO6RS_PROPERTY(creature_target, "Creature target", weak_object_type<alife::CCreature>());
LO6RS_PROPERTY(food_target, "Food target", weak_object_type<alife::CFood>());
LO6RS_PROPERTY(status, "Status", alife::creature_status_type());
LO6RS_METHOD(heal, "Heal", integer_type<int>(1, 100),
             parameter("amount", integer_type<int>(1, 30, 5), 10));
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS_NAMED(alife::CCooperativeCreature, "alife::CooperativeCreature", "Cooperative creature")
LO6RS_PROPERTY(allies, "Allies",
               map_type<int, std::weak_ptr<alife::CCreature>>(integer_type<int>(1),
                                                             weak_object_type<alife::CCreature>()));
LO6RS_PROPERTY(reserve, "Energy reserve", integer_type<int>(1, 100, 12));
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS_NAMED(alife::CEcologicalCreature, "alife::EcologicalCreature", "Ecological creature")
LO6RS_PROPERTY(color, "Color", rgba8_type());
LO6RS_PROPERTY(preferred_color, "Preferred prey color", rgba8_type());
LO6RS_PROPERTY(waypoint, "Waypoint", optional_type(point_type(integer_type<int>(0, 63))));
LO6RS_PROPERTY(companion, "Companion", object_pointer_type<alife::CCreature>());
LO6RS_PROPERTY(senses, "Senses", alife::ecology_senses_type());
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS_NAMED(alife::CEvolvingTrailCreature, "alife::EvolvingTrailCreature", "Evolving trail creature")
LO6RS_PROPERTY(trail_response, "Inherited trail response", integer_type<int>(-3, 3));
LO6RS_PROPERTY(emission, "Inherited scent emission", integer_type<int>(0, 3, 1));
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS_NAMED(alife::CReproductiveCreature, "alife::ReproductiveCreature", "Reproductive creature")
LO6RS_PROPERTY(reproduction_mode, "Reproductive strategy",
               enum_type<alife::ReproductionMode>(
                   {{alife::ReproductionMode::CLONAL, {"clonal", "Clonal"}},
                    {alife::ReproductionMode::FACULTATIVE, {"facultative", "Facultative"}},
                    {alife::ReproductionMode::SEXUAL, {"sexual", "Sexual"}}},
                   alife::ReproductionMode::CLONAL));
LO6RS_PROPERTY(mating_type, "Mating type",
               enum_type<alife::MatingType>({{alife::MatingType::A, {"a", "A"}},
                                             {alife::MatingType::B, {"b", "B"}}},
                                            alife::MatingType::A));
LO6RS_PROPERTY(mating_emission, "Mating emission alleles",
               array_type<int, 2>(integer_type<int>(0, 3, 2)));
LO6RS_PROPERTY(mating_response, "Mating response alleles",
               array_type<int, 2>(integer_type<int>(0, 3, 2)));
LO6RS_PROPERTY(cooldown, "Reproductive cooldown", integer_type<int>(0, 4));
LO6RS_PRESENTED_PROPERTY(parent_ids, "Parent IDs", PropertyPresentation::NON_EDITABLE,
                         array_type<int, 2>(integer_type<int>(0)));
LO6RS_PRESENTED_PROPERTY(
    parents, "Living parents", PropertyPresentation::NON_EDITABLE,
    array_type<std::weak_ptr<alife::CCreature>, 2>(weak_object_type<alife::CCreature>()));
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS_NAMED(alife::CGenome, "alife::Genome", "Genome")
LO6RS_PROPERTY(loci, "Loci",
               map_type<std::string, alife::Alleles>(string_type(),
                                                     array_type<int, 2>(integer_type<int>(-1, 1))));
LO6RS_PROPERTY(preferences, "Prototype affinities",
               map_type<std::string, std::vector<alife::LivingRef>>(
                   string_type(),
                   sequence_type<alife::LivingRef>(resource_index_type<alife::LivingRef>())));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CGeneticCreature, "alife::GeneticCreature", "Genetic creature")
LO6RS_PROPERTY(genome, "Genome", object_type<alife::CGenome>());
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS_NAMED(alife::CBookmark, "alife::Bookmark", "ALife cell bookmark")
LO6RS_PROPERTY(position, "Position", value_type<alife::CCellPosition>());
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS_NAMED(alife::CTerrainPreview, "alife::TerrainPreview", "ALife terrain preview")
LO6RS_PROPERTY(image, "Image", image_type());
LO6RS_PROPERTY(boundary, "Boundary", polygon_type(integer_type<int>(0, 64)));
LO6RS_PROPERTY(color, "Color", rgba8_type());
LO6RS_PROPERTY(label, "Label", cstring_type(64, true));
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS_NAMED(alife::CGame, "alife::Game", "ALife save")
LO6RS_PROPERTY(baseline, "Original level", object_type<alife::CLevel>());
LO6RS_PROPERTY(level, "Level", shared_object_type<alife::CLevel>(false));
LO6RS_PROPERTY(landmark, "Landmark", shared_object_type<alife::CTerrain>());
LO6RS_PROPERTY(generation, "Generation", integer_type<int>(0, alife::max_generation));
LO6RS_PROPERTY(next_id, "Next ID", integer_type<int>(1));
LO6RS_PROPERTY(rng, "Random state", integer_type<std::uint32_t>(1));
LO6RS_PROPERTY(
    creatures, "Creatures",
    sequence_type<std::shared_ptr<alife::CCreature>>(shared_object_type<alife::CCreature>()));
LO6RS_PROPERTY(tracked, "Tracked creature", weak_object_type<alife::CCreature>());
LO6RS_PROFILE("legacy_save", "Legacy save",
              {CSerializedField::adapt<alife::CGame, alife::CBaseline>(
                   "Original level", object_type<alife::CBaseline>(),
                   [](const alife::CGame&) -> alife::CBaseline {
                       throw serialization::CError("legacy save writing unsupported");
                   },
                   [](alife::CGame& game, const alife::CBaseline& old) {
                       game.baseline = *alife::materialize(old);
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
LO6RS_PROPERTY(trails, "Pheromone field", image_type());
LO6RS_PROPERTY(history, "Peak history", byte_buffer_type());
LO6RS_PROPERTY(kernel, "Diffusion kernel",
               array_type<std::array<int, 3>, 3>(array_type<int, 3>(integer_type<int>(0, 8))));
LO6RS_PROPERTY(decay, "Decay", integer_type<int>(0, 255, 2));
LO6RS_PROPERTY(deposit, "Deposit", integer_type<int>(0, 255, 48));
LO6RS_PROPERTY(sensitivity, "Sensitivity", float_type<double>(0.0, 1.0, 0.5));
LO6RS_PROPERTY(policy, "Trail policy",
               enum_type<alife::TrailPolicy>({{alife::TrailPolicy::FOLLOW, {"follow", "Follow"}},
                                              {alife::TrailPolicy::AVOID, {"avoid", "Avoid"}},
                                              {alife::TrailPolicy::IGNORE, {"ignore", "Ignore"}}},
                                             alife::TrailPolicy::FOLLOW));
LO6RS_PROPERTY(label, "Label", cstring_type(64, true));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CReproductiveGame, "alife::ReproductiveGame", "Reproductive ecology")
LO6RS_PROPERTY(mating_fields, "Mating fields", array_type<CImage, 2>(image_type()));
LO6RS_PROPERTY(transition_per_million, "Strategy mutation per million",
               integer_type<int>(0, 1000000, 10));
LO6RS_PRESENTED_PROPERTY(clonal_births, "Clonal births", PropertyPresentation::NON_EDITABLE,
                         integer_type<int>(0));
LO6RS_PRESENTED_PROPERTY(sexual_births, "Sexual births", PropertyPresentation::NON_EDITABLE,
                         integer_type<int>(0));
LO6RS_PRESENTED_PROPERTY(strategy_mutations, "Strategy mutations",
                         PropertyPresentation::NON_EDITABLE, integer_type<int>(0));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CFounderBroodGame, "alife::FounderBroodGame", "Founder brood ecology")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CEvolutionExperiment, "alife::EvolutionExperiment", "Evolution experiment")
LO6RS_PROPERTY(worlds, "Worlds",
               map_type<std::string, std::shared_ptr<alife::CGame>>(
                   string_type(), shared_object_type<alife::CGame>(false)));
LO6RS_PROPERTY(archive, "Genome archive",
               map_type<std::string, alife::CGenome>(string_type(), object_type<alife::CGenome>()));
LO6RS_PROPERTY(selected, "Selected world", weak_object_type<alife::CGame>(false));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(alife::CArchiveAliasProbe, "alife::ArchiveAliasProbe", "Archive alias probe")
LO6RS_PROPERTY(experiment, "Experiment", shared_object_type<alife::CEvolutionExperiment>(false));
LO6RS_PROPERTY(alias, "Alias", object_pointer_type<alife::CGenome>());
LO6RS_END_CLASS()
