/** @file
 * @brief Scenario factories and multi-world experiment operations.
 */
#pragma once
#include "model/world.hpp"
#include "support.hpp"
#include <optional>

namespace alife {
std::shared_ptr<CGame> new_game(std::string_view name, std::optional<std::uint32_t> seed = {});
std::shared_ptr<CGame> cooperative_demo();
std::shared_ptr<CGame> genome_demo();
#ifdef LO6RS_ALIFE_JS
std::shared_ptr<CGame> species_demo(std::string_view name);
#endif
std::shared_ptr<CGame> ecology_demo();
std::shared_ptr<CTrailGame> trail_demo();
enum class TrailHabitat { ABUNDANT, LEAN };
std::shared_ptr<CTrailGame> evolving_trail_demo(std::uint32_t seed = 1,
                                                TrailHabitat habitat = TrailHabitat::ABUNDANT);
template <typename World = CReproductiveGame>
std::shared_ptr<World> reproductive_demo(std::uint32_t seed = 1,
                                         ReproductionMode mode = ReproductionMode::FACULTATIVE,
                                         int transition_rate = 10);
std::shared_ptr<CEvolutionExperiment> experiment_demo();
void validate_experiment(const CEvolutionExperiment& experiment);
void advance_experiment(CEvolutionExperiment& experiment, int generations);
} // namespace alife
