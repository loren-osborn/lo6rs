/** @file
 * @brief Scenario factories and multi-world experiment operations.
 */
#pragma once
#include "model/world.hpp"
#include "support.hpp"
#include <optional>

namespace alife {
std::shared_ptr<Game> new_game(std::string_view name, std::optional<std::uint32_t> seed = {});
std::shared_ptr<Game> cooperative_demo();
std::shared_ptr<Game> genome_demo();
#ifdef LO6RS_ALIFE_JS
std::shared_ptr<Game> species_demo(std::string_view name);
#endif
std::shared_ptr<Game> ecology_demo();
std::shared_ptr<TrailGame> trail_demo();
enum class TrailHabitat { abundant, lean };
std::shared_ptr<TrailGame> evolving_trail_demo(std::uint32_t seed = 1,
                                               TrailHabitat habitat = TrailHabitat::abundant);
template <typename World = ReproductiveGame>
std::shared_ptr<World> reproductive_demo(std::uint32_t seed = 1,
                                         ReproductionMode mode = ReproductionMode::facultative,
                                         int transition_rate = 10);
std::shared_ptr<EvolutionExperiment> experiment_demo();
void validate_experiment(const EvolutionExperiment& experiment);
void advance_experiment(EvolutionExperiment& experiment, int generations);
} // namespace alife
