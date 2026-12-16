/** @file
 * @brief Document limits, native and runtime class authorization.
 */
#include "runtime/behavior.hpp"
#include "runtime/species.hpp"
#include "persistence.hpp"
#include "model/bookmark.hpp"

namespace alife {
CSerializationOptions context(bool canonical_bool, bool legacy_level_bool) {
    CSerializationOptions c;
    if (legacy_level_bool)
        c.select(CTerrainSpec::GetStaticClassInfo(), "legacy");
    c.limits().m_maxCollection = 8192;
    // Inline Text may discover a new creature through an ally map before the
    // population sequence reaches it. Budget for a path through all 140
    // creatures, plus container framing, without changing library defaults.
    c.limits().m_maxDepth = 8 * MAX_POPULATION + 32;
    c.limits().m_maxGraphBytes = MAX_SAVE_BYTES;
    c.identityEncoding() =
        canonical_bool ? ObjectIdentityEncoding::SEQUENTIAL : ObjectIdentityEncoding::ADDRESS32;
    if (g_pBehaviorHost)
        c.policy().m_loadGraphClass = [](std::string_view name, const CFormat& f) {
            if (auto definition_ptr = behavior_definition(name, f.m_bHumanReadable))
                g_pBehaviorHost->ensure(*definition_ptr);
        };
    c.policy().m_allowGraphClass = [](const CClassInfo& t) {
#ifdef LO6RS_ALIFE_JS
        if (g_pScriptSpeciesHost && g_pScriptSpeciesHost->allows(t))
            return true;
#endif
        if (g_pBehaviorHost && dynamic_cast<const CRuntimeDefinedClass*>(&t) &&
            t.isA(CCreature::GetStaticClassInfo()) &&
            behavior_definition(t.name().m_programmatic, false))
            return true;
        return &t == &CLevel::GetStaticClassInfo() || &t == &CWall::GetStaticClassInfo() ||
               &t == &CFood::GetStaticClassInfo() || &t == &CHazard::GetStaticClassInfo() ||
               &t == &CFertilityZone::GetStaticClassInfo() ||
               &t == &CSpring::GetStaticClassInfo() || &t == &CGame::GetStaticClassInfo() ||
               &t == &CTrailGame::GetStaticClassInfo() ||
               &t == &CReproductiveGame::GetStaticClassInfo() ||
               &t == &CFounderBroodGame::GetStaticClassInfo() ||
               &t == &CCreature::GetStaticClassInfo() ||
               &t == &CCooperativeCreature::GetStaticClassInfo() ||
               &t == &CEcologicalCreature::GetStaticClassInfo() ||
               &t == &CEvolvingTrailCreature::GetStaticClassInfo() ||
               &t == &CReproductiveCreature::GetStaticClassInfo() ||
               &t == &CGeneticCreature::GetStaticClassInfo() ||
               &t == &CGenome::GetStaticClassInfo() ||
               &t == &CEvolutionExperiment::GetStaticClassInfo() ||
               &t == &CBookmark::GetStaticClassInfo() ||
               &t == &CTerrainPreview::GetStaticClassInfo();
    };
    return c;
}
} // namespace alife
