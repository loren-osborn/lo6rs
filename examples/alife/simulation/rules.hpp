/** @file
 * @brief Native simulation rules and direct rule-test seams; private to ALife.
 */
#pragma once
#include "simulation.hpp"
#include "simulation/random.hpp"
#include "level.hpp"
#include <cstdlib>

namespace alife {
std::shared_ptr<Creature> create(bool hunter, const CClassInfo* runtime = nullptr);
template <class T> int distance(int x, int y, const T& target) {
    return std::abs(x - target.x) + std::abs(y - target.y);
}
inline int distance(int x, int y, const lo6rs::CPoint2<int>& target) {
    return std::abs(x - target.m_x) + std::abs(y - target.m_y);
}
void choose_targets(Creature& creature, const Game& game, const Level& level);
int target_bias(const Creature& creature, int x, int y);
void diffuse_image(CImage& image, const DiffusionKernel& kernel, int decay, const Level& level);
void diffuse(TrailGame& game, const Level& level);
int trail_bias(const TrailGame& game, const Creature& creature, int from, int to);
void record_trails(TrailGame& game, const Level& level);
int trail_cost(const Creature& creature);
int mutate_trail_trait(int value, int low, int high, std::uint32_t& rng);
int expression(const MatingAlleles& alleles);
std::size_t mating_index(MatingType type);
bool mating_ready(const ReproductiveCreature& creature);
bool reproductive_ready(const ReproductiveCreature& creature);
int mating_bias(const ReproductiveGame& game, const Creature& creature, int from, int to);
void record_mating_fields(ReproductiveGame& game, const Level& level);
bool founder_brood(ReproductiveGame& game, const Level& level, const Grid& terrain,
                   std::vector<Creature*>& occupied,
                   const std::shared_ptr<ReproductiveCreature>& parent, std::size_t& live);
void reproduce(ReproductiveGame& game, const Level& level, const Grid& terrain,
               std::vector<Creature*>& occupied, std::size_t initial, std::size_t& live);
bool clonal_birth(Game& game, const Level& level, const Grid& terrain,
                  std::vector<Creature*>& occupied, Creature& parent, bool hunter_role);
void remove_dead(Game& game);
// Low-level single turn: caller supplies a valid live world and grid.
// The checked application entry point is advance().
void step(Game& game, const Level& level, const Grid& terrain);
} // namespace alife
