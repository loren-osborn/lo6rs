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
struct Game : CObject {
    Level baseline; // original terrain, independent of the mutable world
    std::shared_ptr<Level> level;
    std::shared_ptr<Terrain> landmark; // second owning path into the world (DAG)
    int generation = 0, next_id = 1;
    std::uint32_t rng = 1;
    std::vector<std::shared_ptr<Creature>> creatures;
    std::weak_ptr<Creature> tracked;
    LO6RS_DECLARE_CLASS(Game, CObject);
};
// A mutable indexed image is simulation state, not a renderer cache.
enum class TrailPolicy { follow, avoid, ignore };
using DiffusionKernel = std::array<std::array<int, 3>, 3>;
struct TrailGame : Game {
    CImage trails;
    CByteBuffer history; // peak concentration, last 256 generations
    DiffusionKernel kernel{{{0, 1, 0}, {1, 4, 1}, {0, 1, 0}}};
    int decay = 2, deposit = 48;
    double sensitivity = 0.5;
    TrailPolicy policy = TrailPolicy::follow;
    CString label;
    LO6RS_DECLARE_CLASS(TrailGame, Game);
};
struct ReproductiveGame : TrailGame {
    std::array<CImage, 2> mating_fields;
    int transition_per_million = 10;
    int clonal_births = 0, sexual_births = 0, strategy_mutations = 0;
    LO6RS_DECLARE_CLASS(ReproductiveGame, TrailGame);
};
// Separate logical world type preserves the earlier transition policy and save layout.
struct FounderBroodGame : ReproductiveGame {
    LO6RS_DECLARE_CLASS(FounderBroodGame, ReproductiveGame);
};
// A persistent collection of independent experiments and value snapshots.
struct EvolutionExperiment : CObject {
    std::map<std::string, std::shared_ptr<Game>> worlds;
    std::map<std::string, Genome> archive;
    std::weak_ptr<Game> selected;
    LO6RS_DECLARE_CLASS(EvolutionExperiment, CObject);
};

/// Validate borrowed world membership before releasing graph population ownership.
void validate_companions(const Game& game);

// Test-only: attempt to persist an address into another node's embedded map.
struct ArchiveAliasProbe : CObject {
    std::shared_ptr<EvolutionExperiment> experiment;
    Genome* alias = nullptr;
    LO6RS_DECLARE_CLASS(ArchiveAliasProbe, CObject);
};
} // namespace alife
