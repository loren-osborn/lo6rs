# Opt-in consolidation of an explicitly reviewed cohort of ordinary behavioral
# tests. Each CTest invocation still starts a fresh process and has its old name.
# No header probes, compile/link contracts, special providers or mixed formats.
option(LO6RS_TEST_CONSOLIDATION "Build selected behavioral tests in a shared executable" OFF)
set(LO6RS_TEST_UNITY_BATCH_SIZE 4 CACHE STRING "Behavioral sources per unity TU (1 disables unity)")
set(lo6rs_consolidated_reflection_areas
  semantic_expansion variant_types composition editor_collections
  resource_properties catalog_graph resource_collections class_catalog)

# A separate executable limits registry interaction, link size and rebuild scope.
# Pair expensive format/descriptor suites with smaller catalog suites so the
# two four-source batches have a more balanced compiler workload.
set(lo6rs_consolidated_catalog_areas
  associative contextual_overrides formats catalog_candidates
  asset_catalogs catalog_loading catalog_mutations cross_catalog_loading)
# These fixtures eagerly register serialized names (not just C++ names).
# Node occurs in three suites, Leaf in two, and Derived in two. Keep the
# conflicting names in different executables, even when unity is disabled.
# The default four-source maximum leaves three independent build jobs.
set(lo6rs_consolidated_editing_areas
  dynamic_properties graph_mutations list_editing)
set(lo6rs_consolidated_transaction_areas
  editor_navigation editor_transactions serialization_limits)
set(lo6rs_consolidated_presentation_areas
  smart_objects editor_presentation)
# Explicit serialized names Actor, Entity and Model are distinct within this
# runner. Keep the metadata snapshot and registry-inventory suites separate.
set(lo6rs_consolidated_value_areas
  type_capabilities static_enum lists resource_identity)
# These two collection suites have distinct native class registries. Their
# generated independent header probes stay separate even in the shared runner.
set(lo6rs_consolidated_container_areas virtual_lists virtual_maps)
set(lo6rs_consolidated_areas
  ${lo6rs_consolidated_reflection_areas} ${lo6rs_consolidated_catalog_areas}
  ${lo6rs_consolidated_editing_areas} ${lo6rs_consolidated_transaction_areas}
  ${lo6rs_consolidated_presentation_areas} ${lo6rs_consolidated_value_areas}
  ${lo6rs_consolidated_container_areas})

function(lo6rs_add_consolidated_cohort target driver_name dispatch_test)
  if(NOT LO6RS_TEST_UNITY_BATCH_SIZE MATCHES "^(1|2|3|4|5|6|7|8|9|10|11|12|13|14|15|16)$")
    message(FATAL_ERROR "LO6RS_TEST_UNITY_BATCH_SIZE must be an integer from 1 to 16")
  endif()
  set(driver "${CMAKE_CURRENT_BINARY_DIR}/${driver_name}")
  set(declarations "")
  set(entries "")
  set(sources "")
  set(index 0)
  foreach(entry IN LISTS ARGN)
    # An explicit source stem preserves historical CTest names where they differ.
    string(REPLACE ":" ";" parts "${entry}")
    list(GET parts 0 area)
    list(GET parts -1 stem)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/tests/${stem}.cpp")
    list(APPEND sources "${source}")
    string(APPEND declarations "namespace lo6rs_test_${area} { int run(); }\n")
    string(APPEND entries "    {\"${area}\", &lo6rs_test_${area}::run},\n")
    math(EXPR group "${index} / ${LO6RS_TEST_UNITY_BATCH_SIZE}")
    # GROUP mode never combines any source that has no explicit group. This
    # includes the generated driver and allocator added by the provider pass.
    set_source_files_properties("${source}" PROPERTIES UNITY_GROUP "behavior_${group}")
    math(EXPR index "${index} + 1")
  endforeach()
  configure_file("${CMAKE_CURRENT_SOURCE_DIR}/tests/consolidated_driver.cpp.in" "${driver}" @ONLY)
  add_executable(${target} "${driver}" ${sources})
  target_link_libraries(${target} PRIVATE lo6rs)
  lo6rs_enable_warnings(${target})
  target_compile_definitions(${target} PRIVATE LO6RS_CONSOLIDATED_TESTS=1)
  set_target_properties(${target} PROPERTIES UNITY_BUILD OFF UNITY_BUILD_MODE GROUP)
  if(LO6RS_TEST_UNITY_BATCH_SIZE GREATER 1)
    set_target_properties(${target} PROPERTIES UNITY_BUILD ON)
  endif()
  foreach(entry IN LISTS ARGN)
    string(REGEX REPLACE ":.*$" "" area "${entry}")
    add_test(NAME lo6rs_${area}_tests COMMAND ${target} ${area})
  endforeach()
  # Test the dispatcher without changing the original CTest entries.
  list(GET ARGN 0 first_area)
  string(REGEX REPLACE ":.*$" "" first_area "${first_area}")
  add_test(NAME ${dispatch_test} COMMAND ${CMAKE_COMMAND}
    "-DPROGRAM=$<TARGET_FILE:${target}>" "-DFIRST_AREA=${first_area}"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/consolidated_dispatch.cmake")
  message(STATUS "LO6RS consolidated tests (${target}): ${index} sources, unity batch ${LO6RS_TEST_UNITY_BATCH_SIZE}")
endfunction()

function(lo6rs_add_consolidated_tests)
  lo6rs_add_consolidated_cohort(lo6rs_consolidated_tests consolidated-test-driver.cpp
    lo6rs_consolidated_dispatch_contract ${lo6rs_consolidated_reflection_areas})
  lo6rs_add_consolidated_cohort(lo6rs_consolidated_catalog_tests consolidated-catalog-test-driver.cpp
    lo6rs_consolidated_catalog_dispatch_contract ${lo6rs_consolidated_catalog_areas})
  lo6rs_add_consolidated_cohort(lo6rs_consolidated_editing_tests consolidated-editing-test-driver.cpp
    lo6rs_consolidated_editing_dispatch_contract ${lo6rs_consolidated_editing_areas})
  lo6rs_add_consolidated_cohort(lo6rs_consolidated_transaction_tests consolidated-transaction-test-driver.cpp
    lo6rs_consolidated_transaction_dispatch_contract ${lo6rs_consolidated_transaction_areas})
  lo6rs_add_consolidated_cohort(lo6rs_consolidated_presentation_tests consolidated-presentation-test-driver.cpp
    lo6rs_consolidated_presentation_dispatch_contract ${lo6rs_consolidated_presentation_areas})
  lo6rs_add_consolidated_cohort(lo6rs_consolidated_value_tests consolidated-value-test-driver.cpp
    lo6rs_consolidated_value_dispatch_contract ${lo6rs_consolidated_value_areas})
  lo6rs_add_consolidated_cohort(lo6rs_consolidated_container_tests consolidated-container-test-driver.cpp
    lo6rs_consolidated_container_dispatch_contract ${lo6rs_consolidated_container_areas})
endfunction()
