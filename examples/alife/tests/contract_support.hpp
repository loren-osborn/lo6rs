/** @file
 * @brief Private common includes and local contract declarations for CLI acceptance tests.
 */
#pragma once
#include "tests/acceptance.hpp"
#include "scenarios/worlds.hpp"
#include "scenarios/level_generation.hpp"
#include "model/bookmark.hpp"
#include "persistence.hpp"
#include "presentation.hpp"
#include "simulation/rules.hpp"
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/configured_stream.hpp>
#include <lo6rs/metadata.hpp>
#include <algorithm>
#include <array>
#include <iostream>
#include <iterator>
#include <limits>
#include <sstream>
#include <type_traits>
#include <unordered_set>

namespace alife {
void test_local_contracts();
void test_allocation_profile();
void test_prototype_retention();
void test_native_object_copy();
void test_mechanics();
void test_prototypes();
void test_packed_status();
void test_target_graph();
} // namespace alife
