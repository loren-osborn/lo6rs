/** @file
 * @brief Native simulation rules and direct rule-test seams; private to ALife.
 */
#pragma once
#include "simulation.hpp"
#include "simulation/random.hpp"
#include "level.hpp"
#include <cstdlib>

namespace alife {
std::shared_ptr<CCreature> create(bool hunter_bool, const CClassInfo* runtime_ptr = nullptr);
template <class T> int distance(int x, int y, const T& target) {
    return std::abs(x - target.m_x) + std::abs(y - target.m_y);
}
inline int distance(int x, int y, const lo6rs::CPoint2<int>& target) {
    return std::abs(x - target.m_x) + std::abs(y - target.m_y);
}
void choose_targets(CCreature& creature, const CGame& game, const CLevel& level);
int target_bias(const CCreature& creature, int x, int y);
void diffuse_image(CImage& image, const DiffusionKernel& kernel, int decay, const CLevel& level);
void diffuse(CTrailGame& game, const CLevel& level);
int trail_bias(const CTrailGame& game, const CCreature& creature, int from, int to);
void record_trails(CTrailGame& game, const CLevel& level);
int trail_cost(const CCreature& creature);
int mutate_trail_trait(int value, int low, int high, std::uint32_t& rng);
int expression(const MatingAlleles& alleles);
std::size_t mating_index(MatingType type);
bool mating_ready(const CReproductiveCreature& creature);
bool reproductive_ready(const CReproductiveCreature& creature);
int mating_bias(const CReproductiveGame& game, const CCreature& creature, int from, int to);
void record_mating_fields(CReproductiveGame& game, const CLevel& level);
bool founder_brood(CReproductiveGame& game, const CLevel& level, const Grid& terrain,
                   std::vector<CCreature*>& occupied,
                   const std::shared_ptr<CReproductiveCreature>& parent, std::size_t& live);
void reproduce(CReproductiveGame& game, const CLevel& level, const Grid& terrain,
               std::vector<CCreature*>& occupied, std::size_t initial, std::size_t& live);
bool clonal_birth(CGame& game, const CLevel& level, const Grid& terrain,
                  std::vector<CCreature*>& occupied, CCreature& parent, bool hunter_role_bool);
void remove_dead(CGame& game);
// Low-level single turn: caller supplies a valid live world and grid.
// The checked application entry point is advance().
void step(CGame& game, const CLevel& level, const Grid& terrain);
} // namespace alife
