/** @file
 * @brief Document limits, native and runtime class authorization.
 */
#include "runtime/behavior.hpp"
#include "runtime/species.hpp"
#include "persistence.hpp"
#include "model/bookmark.hpp"

namespace alife {
CContext context(bool canonical_bool, bool legacy_level_bool) {
    CContext c;
    if (legacy_level_bool)
        c.select(CTerrainSpec::staticClassInfo(), "legacy");
    c.m_maxCollection = 8192;
    // Inline Text may discover a new creature through an ally map before the
    // population sequence reaches it. Budget for a path through all 140
    // creatures, plus container framing, without changing library defaults.
    c.m_maxDepth = 8 * MAX_POPULATION + 32;
    c.m_maxGraphBytes = MAX_SAVE_BYTES;
    c.m_objectIdentity =
        canonical_bool ? ObjectIdentityEncoding::SEQUENTIAL : ObjectIdentityEncoding::ADDRESS32;
    if (g_pBehaviorHost)
        c.m_loadGraphClass = [](std::string_view name, const CFormat& f) {
            if (auto definition_ptr = behavior_definition(name, f.m_bHumanReadable))
                g_pBehaviorHost->ensure(*definition_ptr);
        };
    c.m_allowGraphClass = [](const CClassInfo& t) {
#ifdef LO6RS_ALIFE_JS
        if (g_pScriptSpeciesHost && g_pScriptSpeciesHost->allows(t))
            return true;
#endif
        if (g_pBehaviorHost && dynamic_cast<const CRuntimeDefinedClass*>(&t) &&
            t.isA(CCreature::staticClassInfo()) &&
            behavior_definition(t.name().m_programmatic, false))
            return true;
        return &t == &CLevel::staticClassInfo() || &t == &CWall::staticClassInfo() ||
               &t == &CFood::staticClassInfo() || &t == &CHazard::staticClassInfo() ||
               &t == &CFertilityZone::staticClassInfo() || &t == &CSpring::staticClassInfo() ||
               &t == &CGame::staticClassInfo() || &t == &CTrailGame::staticClassInfo() ||
               &t == &CReproductiveGame::staticClassInfo() ||
               &t == &CFounderBroodGame::staticClassInfo() ||
               &t == &CCreature::staticClassInfo() ||
               &t == &CCooperativeCreature::staticClassInfo() ||
               &t == &CEcologicalCreature::staticClassInfo() ||
               &t == &CEvolvingTrailCreature::staticClassInfo() ||
               &t == &CReproductiveCreature::staticClassInfo() ||
               &t == &CGeneticCreature::staticClassInfo() || &t == &CGenome::staticClassInfo() ||
               &t == &CEvolutionExperiment::staticClassInfo() ||
               &t == &CBookmark::staticClassInfo() || &t == &CTerrainPreview::staticClassInfo();
    };
    return c;
}
} // namespace alife
