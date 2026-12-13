# Existing multi-TU behavioral suites already have an isolated executable and
# a common fixture. Group only reviewed case implementations, never the driver,
# fixture registration implementation, provider objects or header probes.
# The ordinary (non-consolidated) lanes continue compiling every source alone.
if(lo6rs_testing AND LO6RS_TEST_CONSOLIDATION AND LO6RS_TEST_UNITY_BATCH_SIZE GREATER 1)
  function(lo6rs_group_fixture_suite suite)
    set(sources)
    foreach(case IN LISTS ARGN)
      list(APPEND sources "${CMAKE_CURRENT_SOURCE_DIR}/tests/${suite}/${case}.cpp")
    endforeach()
    lo6rs_fixture_unity_sources(lo6rs_${suite}_tests
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/${suite}/fixture.hpp"
      "${LO6RS_TEST_UNITY_BATCH_SIZE}" eligible ${sources})
    if(eligible)
      message(STATUS "LO6RS fixture unity: ${suite}, batch ${LO6RS_TEST_UNITY_BATCH_SIZE}")
    else()
      message(STATUS "LO6RS fixture unity: ${suite} no longer eligible; compiling separately")
    endif()
  endfunction()
  lo6rs_group_fixture_suite(configured_binary
    bounded_recovery composition dynamic_properties field_recovery headers schema validation)
  lo6rs_group_fixture_suite(stream_components
    boundaries collections composition empty_sections external_sections primitives)
  lo6rs_group_fixture_suite(sectioned_graph dictionary envelope parameterized)
  lo6rs_group_fixture_suite(merge_text
    embedded_population opaque_layout population rejection roundtrip unknown_classes)
endif()
