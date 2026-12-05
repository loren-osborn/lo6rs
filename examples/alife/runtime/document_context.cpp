/** @file
 * @brief Document limits, native and runtime class authorization.
 */
#include "runtime/behavior.hpp"
#include "runtime/species.hpp"
#include "persistence.hpp"
#include "model/bookmark.hpp"

namespace alife {
CContext context(bool canonical, bool legacy_level) {
    CContext c;
    if (legacy_level)
        c.select(TerrainSpec::staticClassInfo(), "legacy");
    c.m_maxCollection = 8192;
    // Inline Text may discover a new creature through an ally map before the
    // population sequence reaches it. Budget for a path through all 140
    // creatures, plus container framing, without changing library defaults.
    c.m_maxDepth = 8 * max_population + 32;
    c.m_maxGraphBytes = max_save_bytes;
    c.m_objectIdentity =
        canonical ? ObjectIdentityEncoding::SEQUENTIAL : ObjectIdentityEncoding::ADDRESS32;
    if (behavior_host)
        c.m_loadGraphClass = [](std::string_view name, const CFormat& f) {
            if (auto definition = behavior_definition(name, f.m_humanReadable))
                behavior_host->ensure(*definition);
        };
    c.m_allowGraphClass = [](const CClassInfo& t) {
#ifdef LO6RS_ALIFE_JS
        if (script_species_host && script_species_host->allows(t))
            return true;
#endif
        if (behavior_host && dynamic_cast<const CRuntimeDefinedClass*>(&t) &&
            t.isA(Creature::staticClassInfo()) &&
            behavior_definition(t.name().m_programmatic, false))
            return true;
        return &t == &Level::staticClassInfo() || &t == &Wall::staticClassInfo() ||
               &t == &Food::staticClassInfo() || &t == &Hazard::staticClassInfo() ||
               &t == &FertilityZone::staticClassInfo() || &t == &Spring::staticClassInfo() ||
               &t == &Game::staticClassInfo() || &t == &TrailGame::staticClassInfo() ||
               &t == &ReproductiveGame::staticClassInfo() ||
               &t == &FounderBroodGame::staticClassInfo() ||
               &t == &Creature::staticClassInfo() ||
               &t == &CooperativeCreature::staticClassInfo() ||
               &t == &EcologicalCreature::staticClassInfo() ||
               &t == &EvolvingTrailCreature::staticClassInfo() ||
               &t == &ReproductiveCreature::staticClassInfo() ||
               &t == &GeneticCreature::staticClassInfo() || &t == &Genome::staticClassInfo() ||
               &t == &EvolutionExperiment::staticClassInfo() ||
               &t == &Bookmark::staticClassInfo() || &t == &TerrainPreview::staticClassInfo();
    };
    return c;
}
} // namespace alife
