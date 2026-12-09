/** @file
 * @brief Game and experiment ownership, persisted simulation state and lineage.
 */
#pragma once
#include "level.hpp"
#include "genome.hpp"
#include <lo6rs/deprecated/image.hpp>
#include <lo6rs/cstring.hpp>

namespace alife {
/// Owns the original level and the live world/population; observations are weak.
struct CGame : CObject {
    CLevel m_baseline; // original terrain, independent of the mutable world
    std::shared_ptr<CLevel> m_pLevel;
    std::shared_ptr<CTerrain> m_pLandmark; // second owning path into the world (DAG)
    int m_generation = 0, m_nextId = 1;
    std::uint32_t m_rng = 1;
    std::vector<std::shared_ptr<CCreature>> m_creatures;
    std::weak_ptr<CCreature> m_pTracked;
    LO6RS_DECLARE_CLASS(CGame, CObject);
};
// A mutable indexed image is simulation state, not a renderer cache.
enum class TrailPolicy { FOLLOW, AVOID, IGNORE };
using DiffusionKernel = std::array<std::array<int, 3>, 3>;
struct CTrailGame : CGame {
    CImage m_trails;
    CByteBuffer m_history; // peak concentration, last 256 generations
    DiffusionKernel m_kernel{{{0, 1, 0}, {1, 4, 1}, {0, 1, 0}}};
    int m_decay = 2, m_deposit = 48;
    double m_sensitivity = 0.5;
    TrailPolicy m_policy = TrailPolicy::FOLLOW;
    CString m_label;
    LO6RS_DECLARE_CLASS(CTrailGame, CGame);
};
struct CReproductiveGame : CTrailGame {
    std::array<CImage, 2> m_matingFields;
    int m_transitionPerMillion = 10;
    int m_clonalBirths = 0, m_sexualBirths = 0, m_strategyMutations = 0;
    LO6RS_DECLARE_CLASS(CReproductiveGame, CTrailGame);
};
// Separate logical world type preserves the earlier transition policy and save layout.
struct CFounderBroodGame : CReproductiveGame {
    LO6RS_DECLARE_CLASS(CFounderBroodGame, CReproductiveGame);
};
// A persistent collection of independent experiments and value snapshots.
struct CEvolutionExperiment : CObject {
    std::map<std::string, std::shared_ptr<CGame>> m_worlds;
    std::map<std::string, CGenome> m_archive;
    std::weak_ptr<CGame> m_pSelected;
    LO6RS_DECLARE_CLASS(CEvolutionExperiment, CObject);
};

/// Validate borrowed world membership before releasing graph population ownership.
void validate_companions(const CGame& game);

// Test-only: attempt to persist an address into another node's embedded map.
struct CArchiveAliasProbe : CObject {
    std::shared_ptr<CEvolutionExperiment> m_pExperiment;
    CGenome* m_pAlias = nullptr;
    LO6RS_DECLARE_CLASS(CArchiveAliasProbe, CObject);
};
} // namespace alife
