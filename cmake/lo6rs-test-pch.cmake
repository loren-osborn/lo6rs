# Optional, test-only Clang experiment. Never export a precompiled header or
# require it for normal consumers, narrow-header probes or rejection tests.
# The anchor has the complete target-local compile context before comparison.
function(lo6rs_attach_test_pch anchor)
  set(eligible)
  foreach(target IN LISTS ARGN)
    if(NOT TARGET ${target})
      continue() # A reviewed cohort may be consolidated into a different target.
    endif()
    lo6rs_same_test_compile_context(${target} ${anchor} matching)
    lo6rs_test_sources_use_umbrella_first(${target} first_include)
    if(matching AND first_include)
      list(APPEND eligible ${target})
    endif()
  endforeach()
  if(eligible)
    target_precompile_headers(${anchor} PRIVATE <lo6rs/lo6rs.hpp>)
    foreach(target IN LISTS eligible)
      target_precompile_headers(${target} REUSE_FROM ${anchor})
    endforeach()
  endif()
  list(LENGTH eligible count)
  message(STATUS "LO6RS test PCH ${anchor}: ${count} eligible targets")
endfunction()

option(LO6RS_TEST_PCH "Experimentally reuse a Clang umbrella PCH in selected tests" OFF)
if(LO6RS_TEST_PCH)
  if(NOT lo6rs_testing OR MSVC OR NOT CMAKE_CXX_COMPILER_ID MATCHES "^(Clang|AppleClang)$"
      OR LO6RS_ENABLE_COVERAGE)
    message(FATAL_ERROR "LO6RS_TEST_PCH requires a Clang/AppleClang test build without gcov instrumentation")
  endif()
  set(anchor "${CMAKE_CURRENT_BINARY_DIR}/test-pch-anchor.cpp")
  file(CONFIGURE OUTPUT "${anchor}" CONTENT "// Test-only PCH anchor.\n" @ONLY)
  add_library(lo6rs_test_umbrella_pch OBJECT EXCLUDE_FROM_ALL "${anchor}")
  target_link_libraries(lo6rs_test_umbrella_pch PRIVATE lo6rs)
  lo6rs_enable_warnings(lo6rs_test_umbrella_pch)
  # Explicit ordinary behavioral tests; recheck their source and compile
  # context rather than assuming all executables can use the same PCH.
  set(pch_targets
    lo6rs_native_cast_reflection_tests lo6rs_type_capabilities_tests
    lo6rs_semantic_expansion_tests lo6rs_variant_types_tests
    lo6rs_associative_tests lo6rs_dynamic_properties_tests lo6rs_semantic_defaults_tests
    lo6rs_asset_catalogs_tests lo6rs_contextual_overrides_tests lo6rs_composition_tests
    lo6rs_list_editing_tests lo6rs_resource_properties_tests lo6rs_smart_objects_tests
    lo6rs_editor_presentation_tests lo6rs_class_catalog_tests lo6rs_catalog_graph_tests
    lo6rs_resource_collections_tests lo6rs_reflected_catalog_tests
    lo6rs_serialization_limits_tests lo6rs_editor_navigation_tests
    lo6rs_editor_collections_tests lo6rs_graph_mutations_tests
    lo6rs_resource_identity_tests lo6rs_name_validation_tests lo6rs_tree_sections_tests
    lo6rs_object_traversal_tests lo6rs_class_publication_tests
    lo6rs_reconstruction_factories_tests lo6rs_property_constraints_tests
    lo6rs_unity_registration_tests lo6rs_self_reflection_tests
    lo6rs_schema_definitions_tests lo6rs_context_contract_tests)
  lo6rs_attach_test_pch(lo6rs_test_umbrella_pch ${pch_targets})

  # A second, intentionally isolated PCH for the frozen merge-text format.
  # Never reuse the default header in this compile context.
  set(anchor "${CMAKE_CURRENT_BINARY_DIR}/test-merge-text-pch-anchor.cpp")
  file(CONFIGURE OUTPUT "${anchor}" CONTENT "// Frozen format test-only PCH anchor.\n" @ONLY)
  add_library(lo6rs_test_merge_text_pch OBJECT EXCLUDE_FROM_ALL "${anchor}")
  target_link_libraries(lo6rs_test_merge_text_pch PRIVATE lo6rs)
  lo6rs_enable_warnings(lo6rs_test_merge_text_pch)
  target_include_directories(lo6rs_test_merge_text_pch PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests/build_contracts)
  target_compile_definitions(lo6rs_test_merge_text_pch PRIVATE LO6RS_FORMAT_CONFIG="merge_text_config.hpp")
  lo6rs_attach_test_pch(lo6rs_test_merge_text_pch
    lo6rs_graph_tests lo6rs_unknown_tests lo6rs_unknown_classes_tests
    lo6rs_unknown_inference_tests lo6rs_unknown_definitions_tests
    lo6rs_address_identity_tests lo6rs_graph_rollback_tests
    lo6rs_runtime_classes_tests lo6rs_merge_graph_tests lo6rs_generated_bridges_tests)
  # Large behavioral suites repeat the same fixture include across many
  # independently compiled sources. Their PCH is target-private, including
  # the exact configured format; no fixture types leak into other targets.
  foreach(suite configured_binary stream_components sectioned_graph merge_text)
    set(target lo6rs_${suite}_tests)
    set(fixture "${CMAKE_CURRENT_SOURCE_DIR}/tests/${suite}/fixture.hpp")
    lo6rs_fixture_pch_sources(${target} "${fixture}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/${suite}.cpp"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/memory/default.cpp" eligible)
    if(eligible)
      target_precompile_headers(${target} PRIVATE "${fixture}")
      message(STATUS "LO6RS test fixture PCH: ${target}")
    endif()
  endforeach()
endif()
