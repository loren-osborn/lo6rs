# Opt-in consolidation of an explicitly reviewed cohort of ordinary behavioral
# tests. Each CTest invocation still starts a fresh process and has its old name.
# No header probes, compile/link contracts, special providers or mixed formats.
option(LO6RS_TEST_CONSOLIDATION "Build selected behavioral tests in a shared executable" OFF)
set(LO6RS_TEST_UNITY_BATCH_SIZE 4 CACHE STRING "Behavioral sources per unity TU (1 disables unity)")
set(lo6rs_consolidated_areas
  semantic_expansion variant_types composition editor_collections
  resource_properties catalog_graph resource_collections class_catalog)

function(lo6rs_add_consolidated_tests)
  if(NOT LO6RS_TEST_UNITY_BATCH_SIZE MATCHES "^(1|2|3|4|5|6|7|8|9|10|11|12|13|14|15|16)$")
    message(FATAL_ERROR "LO6RS_TEST_UNITY_BATCH_SIZE must be an integer from 1 to 16")
  endif()
  set(target lo6rs_consolidated_tests)
  set(driver "${CMAKE_CURRENT_BINARY_DIR}/consolidated-test-driver.cpp")
  set(declarations "")
  set(entries "")
  set(sources "")
  set(index 0)
  foreach(area IN LISTS lo6rs_consolidated_areas)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/tests/${area}.cpp")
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
  foreach(area IN LISTS lo6rs_consolidated_areas)
    add_test(NAME lo6rs_${area}_tests COMMAND ${target} ${area})
  endforeach()
  # Test the dispatcher without changing the original eight CTest entries.
  add_test(NAME lo6rs_consolidated_dispatch_contract COMMAND ${CMAKE_COMMAND}
    "-DPROGRAM=$<TARGET_FILE:${target}>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/consolidated_dispatch.cmake")
  message(STATUS "LO6RS consolidated tests: ${index} sources, unity batch ${LO6RS_TEST_UNITY_BATCH_SIZE}")
endfunction()
