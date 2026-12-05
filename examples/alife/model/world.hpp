/** @file
 * @brief Game and experiment ownership, persisted simulation state and lineage.
 */
#pragma once
#include "level.hpp"
#include "genome.hpp"
#include <lo6rs/image.hpp>
#include <lo6rs/cstring.hpp>

namespace alife {
/// Owns the original level and the live world/population; observations are weak.
struct CGame : CObject {
    CLevel baseline; // original terrain, independent of the mutable world
    std::shared_ptr<CLevel> level;
    std::shared_ptr<CTerrain> landmark; // second owning path into the world (DAG)
    int generation = 0, next_id = 1;
    std::uint32_t rng = 1;
    std::vector<std::shared_ptr<CCreature>> creatures;
    std::weak_ptr<CCreature> tracked;
    LO6RS_DECLARE_CLASS(CGame, CObject);
};
// A mutable indexed image is simulation state, not a renderer cache.
enum class TrailPolicy { FOLLOW, AVOID, IGNORE };
using DiffusionKernel = std::array<std::array<int, 3>, 3>;
struct CTrailGame : CGame {
    CImage trails;
    CByteBuffer history; // peak concentration, last 256 generations
    DiffusionKernel kernel{{{0, 1, 0}, {1, 4, 1}, {0, 1, 0}}};
    int decay = 2, deposit = 48;
    double sensitivity = 0.5;
    TrailPolicy policy = TrailPolicy::FOLLOW;
    CString label;
    LO6RS_DECLARE_CLASS(CTrailGame, CGame);
};
struct CReproductiveGame : CTrailGame {
    std::array<CImage, 2> mating_fields;
    int transition_per_million = 10;
    int clonal_births = 0, sexual_births = 0, strategy_mutations = 0;
    LO6RS_DECLARE_CLASS(CReproductiveGame, CTrailGame);
};
// Separate logical world type preserves the earlier transition policy and save layout.
struct CFounderBroodGame : CReproductiveGame {
    LO6RS_DECLARE_CLASS(CFounderBroodGame, CReproductiveGame);
};
// A persistent collection of independent experiments and value snapshots.
struct CEvolutionExperiment : CObject {
    std::map<std::string, std::shared_ptr<CGame>> worlds;
    std::map<std::string, CGenome> archive;
    std::weak_ptr<CGame> selected;
    LO6RS_DECLARE_CLASS(CEvolutionExperiment, CObject);
};

/// Validate borrowed world membership before releasing graph population ownership.
void validate_companions(const CGame& game);

// Test-only: attempt to persist an address into another node's embedded map.
struct CArchiveAliasProbe : CObject {
    std::shared_ptr<CEvolutionExperiment> experiment;
    CGenome* alias = nullptr;
    LO6RS_DECLARE_CLASS(CArchiveAliasProbe, CObject);
};
} // namespace alife
