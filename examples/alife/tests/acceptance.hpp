/** @file
 * @brief Command-invoked acceptance entry points shared by all engine hosts.
 */
#pragma once
#include "support.hpp"
#include <optional>

namespace alife {
void self_test(const fs::path& directory, const std::optional<fs::path>& checkpoints = {});
void test_cooperative_colony();
void test_genome_branches();
void test_ecology();
void test_reproduction();
void test_trails();
void test_evolving_trails();
void test_learned_trails();
void test_experiment();
void test_runtime_behavior();
void test_dynamic_properties();
#ifdef LO6RS_ALIFE_JS
void test_script_species();
#endif
} // namespace alife
