/** @file
 * @brief Document limits, native and runtime class authorization.
 */
#include "runtime/behavior.hpp"
#include "runtime/species.hpp"
#include "persistence.hpp"
#include "model/bookmark.hpp"

namespace alife {
Context context(bool canonical, bool legacy_level) {
    Context c;
    if (legacy_level)
        c.select(TerrainSpec::static_class_info(), "legacy");
    c.max_collection = 8192;
    // Inline Text may discover a new creature through an ally map before the
    // population sequence reaches it. Budget for a path through all 140
    // creatures, plus container framing, without changing library defaults.
    c.max_depth = 8 * max_population + 32;
    c.max_graph_bytes = max_save_bytes;
    c.object_identity =
        canonical ? ObjectIdentityEncoding::sequential : ObjectIdentityEncoding::address32;
    if (behavior_host)
        c.load_graph_class = [](std::string_view name, const Format& f) {
            if (auto definition = behavior_definition(name, f.human_readable))
                behavior_host->ensure(*definition);
        };
    c.allow_graph_class = [](const CClassInfo& t) {
#ifdef LO6RS_ALIFE_JS
        if (script_species_host && script_species_host->allows(t))
            return true;
#endif
        if (behavior_host && dynamic_cast<const CRuntimeDefinedClass*>(&t) &&
            t.is_a(Creature::static_class_info()) &&
            behavior_definition(t.name().programmatic, false))
            return true;
        return &t == &Level::static_class_info() || &t == &Wall::static_class_info() ||
               &t == &Food::static_class_info() || &t == &Hazard::static_class_info() ||
               &t == &FertilityZone::static_class_info() || &t == &Spring::static_class_info() ||
               &t == &Game::static_class_info() || &t == &TrailGame::static_class_info() ||
               &t == &ReproductiveGame::static_class_info() ||
               &t == &FounderBroodGame::static_class_info() ||
               &t == &Creature::static_class_info() ||
               &t == &CooperativeCreature::static_class_info() ||
               &t == &EcologicalCreature::static_class_info() ||
               &t == &EvolvingTrailCreature::static_class_info() ||
               &t == &ReproductiveCreature::static_class_info() ||
               &t == &GeneticCreature::static_class_info() || &t == &Genome::static_class_info() ||
               &t == &EvolutionExperiment::static_class_info() ||
               &t == &Bookmark::static_class_info() || &t == &TerrainPreview::static_class_info();
    };
    return c;
}
} // namespace alife
