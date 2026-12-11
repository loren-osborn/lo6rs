# Demonstrations, ALife acceptance tests and optional benchmark executables.
# This must follow adapter discovery: the acceptance inventory depends on
# actual available targets, including explicitly registered skip entries.

option(LO6RS_BUILD_EXAMPLES "Build demonstration applications" ${lo6rs_standalone})
if(LO6RS_BUILD_EXAMPLES)
  # The same native application and persistent schema are used by all engine hosts.
  set(lo6rs_alife_model_sources
    examples/alife/model/prototypes.cpp
    examples/alife/model/creature.cpp
    examples/alife/model/world.cpp
    examples/alife/model/reflection.cpp
    examples/alife/asset_format.cpp
    examples/alife/level.cpp
    examples/alife/allocation_profile.cpp
    examples/alife/metadata_provider.cpp)
  set(lo6rs_alife_simulation_sources
    examples/alife/simulation/random.cpp
    examples/alife/simulation/creatures.cpp
    examples/alife/simulation/validate.cpp
    examples/alife/simulation/steering.cpp
    examples/alife/simulation/fields.cpp
    examples/alife/simulation/clonal_birth.cpp
    examples/alife/simulation/founder_brood.cpp
    examples/alife/simulation/reproduction.cpp
    examples/alife/simulation/cleanup.cpp
    examples/alife/simulation/generation.cpp)
  set(lo6rs_alife_sources
    examples/alife/main.cpp
    ${lo6rs_alife_model_sources}
    ${lo6rs_alife_simulation_sources}
    examples/alife/scenarios/level_generation.cpp
    examples/alife/runtime/behavior.cpp
    examples/alife/runtime/document_context.cpp
    examples/alife/runtime/recovery.cpp
    examples/alife/runtime/species.cpp
    examples/alife/scenarios/colonies.cpp
    examples/alife/scenarios/ecology.cpp
    examples/alife/scenarios/experiment.cpp
    examples/alife/scenarios/new_game.cpp
    examples/alife/scenarios/reproductive.cpp
    examples/alife/tests/cooperative.cpp
    examples/alife/tests/ecology.cpp
    examples/alife/tests/evolving_trails.cpp
    examples/alife/tests/experiment.cpp
    examples/alife/tests/genome.cpp
    examples/alife/tests/learned_trails.cpp
    examples/alife/tests/local_contracts.cpp
    examples/alife/tests/mechanics.cpp
    examples/alife/tests/native_copy.cpp
    examples/alife/tests/property_contracts.cpp
    examples/alife/tests/prototypes.cpp
    examples/alife/tests/replay.cpp
    examples/alife/tests/reproduction.cpp
    examples/alife/tests/runtime_behavior.cpp
    examples/alife/tests/script_species.cpp
    examples/alife/tests/target_graph.cpp
    examples/alife/tests/trails.cpp
    examples/alife/persistence.cpp
    examples/alife/display.cpp
    examples/alife/localization.cpp
    examples/alife/inspector.cpp
    examples/alife/play.cpp)
  # Native CLI and smaller model/kernel contracts share the source lists.
  # They supply their own metadata and allocation providers.
  add_executable(lo6rs_alife ${lo6rs_alife_sources})
  if(lo6rs_testing)
    # Link only the persistent model and its provider/asset format, not main,
    # simulation or any UI/engine implementation.
    add_executable(lo6rs_alife_model_contract examples/alife/tests/model_contract.cpp
      ${lo6rs_alife_model_sources})
    target_include_directories(lo6rs_alife_model_contract PRIVATE examples/alife examples/support)
    target_compile_definitions(lo6rs_alife_model_contract PRIVATE LO6RS_FORMAT_CONFIG="format_config.hpp")
    target_link_libraries(lo6rs_alife_model_contract PRIVATE lo6rs)
    add_test(NAME lo6rs_alife_model_contract COMMAND lo6rs_alife_model_contract)
    # The native kernel has no dependency on file I/O, runtime hosts or CLI.
    add_executable(lo6rs_alife_simulation_contract examples/alife/tests/simulation_contract.cpp
      ${lo6rs_alife_model_sources} ${lo6rs_alife_simulation_sources})
    target_include_directories(lo6rs_alife_simulation_contract PRIVATE examples/alife examples/support)
    target_compile_definitions(lo6rs_alife_simulation_contract PRIVATE LO6RS_FORMAT_CONFIG="format_config.hpp")
    target_link_libraries(lo6rs_alife_simulation_contract PRIVATE lo6rs)
    add_test(NAME lo6rs_alife_simulation_contract COMMAND lo6rs_alife_simulation_contract)
  endif()
  target_include_directories(lo6rs_alife PRIVATE examples/alife examples/support)
  target_compile_definitions(lo6rs_alife PRIVATE LO6RS_FORMAT_CONFIG="format_config.hpp")
  if(TARGET lo6rs_duktape)
    target_sources(lo6rs_alife PRIVATE examples/alife/javascript_behavior.cpp)
    target_link_libraries(lo6rs_alife PRIVATE lo6rs_duktape)
    target_compile_definitions(lo6rs_alife PRIVATE LO6RS_ALIFE_JS=1)
  endif()
  find_package(Threads REQUIRED)
  target_link_libraries(lo6rs_alife PRIVATE lo6rs Threads::Threads)
  if(MSVC)
    target_compile_options(lo6rs_alife PRIVATE /W4)
    # ALife's dense native graph fixtures use a larger application depth budget
    # than the library default. Match a typical Unix main-thread stack reserve
    # without changing the graph limits or the LO6RS consumer link interface.
    target_link_options(lo6rs_alife PRIVATE /STACK:8388608)
  else()
    target_compile_options(lo6rs_alife PRIVATE -Wall -Wextra -Wpedantic)
  endif()

  # The Node host compiles the same application sources as a loadable addon.
  # node_cli is a CMake list of executable and arguments, passed as one -D
  # argument and expanded by the acceptance script.
  if(TARGET lo6rs_node)
    add_library(lo6rs_alife_node MODULE ${lo6rs_alife_sources}
      examples/alife/javascript_behavior.cpp examples/alife/node_main.cpp)
    target_include_directories(lo6rs_alife_node PRIVATE examples/alife examples/support)
    target_compile_definitions(lo6rs_alife_node PRIVATE LO6RS_ALIFE_JS=1 LO6RS_ALIFE_NODE=1 LO6RS_FORMAT_CONFIG="format_config.hpp")
    target_link_libraries(lo6rs_alife_node PRIVATE lo6rs_node Threads::Threads)
    target_compile_options(lo6rs_alife_node PRIVATE -Wall -Wextra -Wpedantic)
    set_target_properties(lo6rs_alife_node PROPERTIES PREFIX "" SUFFIX ".node")
    if(lo6rs_testing)
      set(node_cli "${LO6RS_NODE_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/node_cli.js;$<TARGET_FILE:lo6rs_alife_node>")
      add_test(NAME lo6rs_alife_node_species_acceptance COMMAND ${CMAKE_COMMAND}
        "-DTOOL=${node_cli}" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-node-species"
        "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples" -DWITH_JS=ON
        -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/species_acceptance.cmake")
      add_test(NAME lo6rs_alife_node_runtime_acceptance COMMAND ${CMAKE_COMMAND}
        "-DTOOL=${node_cli}" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-node-runtime"
        "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples" -DWITH_JS=ON
        -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/runtime_acceptance.cmake")
      if(TARGET lo6rs_duktape)
        add_test(NAME lo6rs_alife_cross_engine_acceptance COMMAND ${CMAKE_COMMAND}
          "-DDUKTAPE_TOOL=$<TARGET_FILE:lo6rs_alife>" "-DNODE_TOOL=${node_cli}"
          "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-cross-engine"
          "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/cross_engine_acceptance.cmake")
      endif()
    endif()
  endif()

  # The Lua CLI is a separate build of the same model/simulation and schema.
  if(TARGET lo6rs_lua)
    add_executable(lo6rs_alife_lua ${lo6rs_alife_sources} examples/alife/javascript_behavior.cpp)
    target_include_directories(lo6rs_alife_lua PRIVATE examples/alife examples/support)
    target_compile_definitions(lo6rs_alife_lua PRIVATE LO6RS_ALIFE_JS=1 LO6RS_ALIFE_LUA=1 LO6RS_FORMAT_CONFIG="format_config.hpp")
    target_link_libraries(lo6rs_alife_lua PRIVATE lo6rs_lua Threads::Threads)
    lo6rs_enable_warnings(lo6rs_alife_lua)
    if(lo6rs_testing)
      add_test(NAME lo6rs_alife_lua_species_acceptance COMMAND ${CMAKE_COMMAND}
        "-DLUA_TOOL=$<TARGET_FILE:lo6rs_alife_lua>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-lua-species"
        "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/lua_acceptance.cmake")
      add_test(NAME lo6rs_alife_lua_runtime_acceptance COMMAND ${CMAKE_COMMAND}
        "-DTOOL=$<TARGET_FILE:lo6rs_alife_lua>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-lua-runtime"
        "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples" -DWITH_JS=ON
        -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/runtime_acceptance.cmake")
      if(TARGET lo6rs_duktape AND TARGET lo6rs_node)
        add_test(NAME lo6rs_alife_cross_language_acceptance COMMAND ${CMAKE_COMMAND}
          "-DLUA_TOOL=$<TARGET_FILE:lo6rs_alife_lua>" "-DDUKTAPE_TOOL=$<TARGET_FILE:lo6rs_alife>" "-DNODE_TOOL=${node_cli}"
          "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-cross-language"
          "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/lua_acceptance.cmake")
      endif()
    endif()
  endif()

  # The make alife convenience target builds the native CLI, not all adapters.
  add_custom_target(alife DEPENDS lo6rs_alife)
  if(lo6rs_testing)
    add_test(NAME lo6rs_alife_acceptance COMMAND ${CMAKE_COMMAND}
      "-DTOOL=$<TARGET_FILE:lo6rs_alife>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-acceptance"
      "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/acceptance.cmake")
    add_test(NAME lo6rs_alife_tree_acceptance COMMAND ${CMAKE_COMMAND}
      "-DTOOL=$<TARGET_FILE:lo6rs_alife>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-tree-acceptance"
      "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples"
      "-DLEGACY=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/alife-legacy"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/tree_acceptance.cmake")
    add_test(NAME lo6rs_alife_dynamic_acceptance COMMAND lo6rs_alife dynamic-self-test)
    add_test(NAME lo6rs_alife_experiment_acceptance COMMAND lo6rs_alife experiment-self-test)
    add_test(NAME lo6rs_alife_trail_acceptance COMMAND lo6rs_alife trail-self-test)
    add_test(NAME lo6rs_alife_reproduction_acceptance COMMAND lo6rs_alife reproduction-self-test)
    add_test(NAME lo6rs_alife_evolving_trail_acceptance COMMAND lo6rs_alife evolving-trail-self-test)
    add_test(NAME lo6rs_alife_learned_trail_acceptance COMMAND lo6rs_alife learned-trail-self-test)
    add_test(NAME lo6rs_alife_ecology_acceptance COMMAND lo6rs_alife ecology-self-test)
    add_test(NAME lo6rs_alife_genome_acceptance COMMAND lo6rs_alife genome-self-test)
    add_test(NAME lo6rs_alife_cooperative_acceptance COMMAND lo6rs_alife cooperative-self-test)
    set(species_test lo6rs_alife_species_acceptance)
    if(NOT TARGET lo6rs_duktape)
      lo6rs_skipped_test(lo6rs_alife_species_acceptance duktape)
      # The engine-free rejection contract is real coverage, not a skip.
      set(species_test lo6rs_alife_species_no_engine_acceptance)
    endif()
    add_test(NAME ${species_test} COMMAND ${CMAKE_COMMAND}
      "-DTOOL=$<TARGET_FILE:lo6rs_alife>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-species-acceptance"
      "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples" "-DWITH_JS=${lo6rs_has_duktape}"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/species_acceptance.cmake")
    if(NOT TARGET lo6rs_node)
      lo6rs_skipped_test(lo6rs_alife_node_species_acceptance node)
      lo6rs_skipped_test(lo6rs_alife_node_runtime_acceptance node)
    endif()
    if(NOT TARGET lo6rs_lua)
      lo6rs_skipped_test(lo6rs_alife_lua_species_acceptance lua)
      lo6rs_skipped_test(lo6rs_alife_lua_runtime_acceptance lua)
    endif()
    if(NOT (TARGET lo6rs_duktape AND TARGET lo6rs_node))
      lo6rs_skipped_test(lo6rs_alife_cross_engine_acceptance duktape node)
    endif()
    if(NOT (TARGET lo6rs_duktape AND TARGET lo6rs_node AND TARGET lo6rs_lua))
      lo6rs_skipped_test(lo6rs_alife_cross_language_acceptance duktape node lua)
    endif()
    add_test(NAME lo6rs_alife_runtime_acceptance COMMAND ${CMAKE_COMMAND}
      "-DTOOL=$<TARGET_FILE:lo6rs_alife>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-runtime-acceptance"
      "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples" "-DWITH_JS=${lo6rs_has_duktape}"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/runtime_acceptance.cmake")
  endif()
  add_executable(lo6rs_scene_tool examples/scene.cpp)
  target_link_libraries(lo6rs_scene_tool PRIVATE lo6rs)
  if(lo6rs_testing)
    add_test(NAME lo6rs_scene_acceptance COMMAND ${CMAKE_COMMAND}
      "-DTOOL=$<TARGET_FILE:lo6rs_scene_tool>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/scene-acceptance"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/scene/acceptance.cmake")
  endif()

  # Small examples double as smoke tests when CTest is enabled.
  add_executable(lo6rs_catalog_demo examples/catalog.cpp)
  target_link_libraries(lo6rs_catalog_demo PRIVATE lo6rs)
  if(lo6rs_testing)
    add_test(NAME lo6rs_catalog_demo_roundtrip COMMAND lo6rs_catalog_demo)
  endif()
  add_executable(lo6rs_graph_demo examples/graph.cpp)
  target_link_libraries(lo6rs_graph_demo PRIVATE lo6rs)
  if(lo6rs_testing)
    add_test(NAME lo6rs_graph_demo_roundtrip COMMAND lo6rs_graph_demo)
  endif()
  add_executable(lo6rs_demo examples/demo.cpp)
  target_link_libraries(lo6rs_demo PRIVATE lo6rs)
  if(TARGET lo6rs_duktape)
    target_link_libraries(lo6rs_demo PRIVATE lo6rs_duktape)
    target_compile_definitions(lo6rs_demo PRIVATE LO6RS_DEMO_DUKTAPE=1)
  endif()
  if(TARGET lo6rs_ncurses)
    target_link_libraries(lo6rs_demo PRIVATE lo6rs_ncurses)
    target_compile_definitions(lo6rs_demo PRIVATE LO6RS_DEMO_NCURSES=1)
  endif()
  if(TARGET lo6rs_qt)
    target_link_libraries(lo6rs_demo PRIVATE lo6rs_qt Qt${QT_VERSION_MAJOR}::Widgets)
    target_compile_definitions(lo6rs_demo PRIVATE LO6RS_DEMO_QT=1)
  endif()
  if(lo6rs_testing)
    add_test(NAME lo6rs_demo_roundtrip COMMAND lo6rs_demo)
    add_test(NAME lo6rs_demo_legacy COMMAND lo6rs_demo --legacy)
    set_tests_properties(lo6rs_demo_legacy PROPERTIES PASS_REGULAR_EXPRESSION "Hit Points")
    if(TARGET lo6rs_duktape)
      add_test(NAME lo6rs_demo_javascript COMMAND lo6rs_demo --script)
    else()
      lo6rs_skipped_test(lo6rs_demo_javascript duktape)
    endif()
  endif()
endif()


# Optional benchmarks are never required for ordinary builds or installed use.
option(LO6RS_BUILD_BENCHMARKS "Build resource-management benchmarks" OFF)
if(LO6RS_BUILD_BENCHMARKS)
  foreach(benchmark catalog_purge catalog_cycles)
    add_executable(lo6rs_${benchmark}_benchmark benchmarks/${benchmark}.cpp)
    target_link_libraries(lo6rs_${benchmark}_benchmark PRIVATE lo6rs::core)
    if(lo6rs_testing)
      # Check the executable and its result invariants, not its elapsed time.
      add_test(NAME lo6rs_${benchmark}_smoke COMMAND lo6rs_${benchmark}_benchmark 128 4 2)
    endif()
  endforeach()
endif()
