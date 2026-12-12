# Optional, test-only Clang experiment. Never export a precompiled header or
# require it for normal consumers, narrow-header probes or rejection tests.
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
    lo6rs_reconstruction_factories_tests)
  set(eligible)
  foreach(target IN LISTS pch_targets)
    lo6rs_same_test_compile_context(${target} lo6rs_test_umbrella_pch matching)
    lo6rs_test_sources_use_umbrella_first(${target} first_include)
    if(matching AND first_include)
      list(APPEND eligible ${target})
    endif()
  endforeach()
  if(eligible)
    target_precompile_headers(lo6rs_test_umbrella_pch PRIVATE <lo6rs/lo6rs.hpp>)
    foreach(target IN LISTS eligible)
      target_precompile_headers(${target} REUSE_FROM lo6rs_test_umbrella_pch)
    endforeach()
  endif()
  list(LENGTH eligible count)
  message(STATUS "LO6RS test umbrella PCH: ${count} eligible targets")
endif()
