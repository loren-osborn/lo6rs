# Installed consumer, configured formats, and positive/negative build contracts.
# These tests exercise application-specific compilation and link requirements;
# intentionally failing targets are excluded from the normal build.

# Record availability now for the later independent source-consumer contract.
# A requested but missing SDK is not equivalent to a compiled adapter.
set(lo6rs_has_duktape OFF)
if(TARGET lo6rs_duktape)
  set(lo6rs_has_duktape ON)
endif()
if(lo6rs_testing)
  # Forward the real generator, compiler and selected backend into a fresh
  # project. Generator expressions resolve the configuration at test time.
  add_test(NAME lo6rs_installed_consumer COMMAND ${CMAKE_COMMAND}
    "-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DCONFIG=$<CONFIG>" "-DGENERATOR=${CMAKE_GENERATOR}"
    "-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}" "-DTOOLSET=${CMAKE_GENERATOR_TOOLSET}"
    "-DCOMPILER=${CMAKE_CXX_COMPILER}" "-DFLAGS=${CMAKE_CXX_FLAGS}" "-DCMAKE_CTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
    "-DCOMPILER_LAUNCHER=${CMAKE_CXX_COMPILER_LAUNCHER}"
    "-DSTRICT_WARNINGS=${LO6RS_WARNINGS_AS_ERRORS}"
    "-DANY_BACKEND=${lo6rs_any_backend}" "-DBOOST_DIR=${Boost_DIR}"
    "-DTOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/consumer/run.cmake)
  set_tests_properties(lo6rs_installed_consumer PROPERTIES RUN_SERIAL TRUE)

  # Configure a tiny independent fixture to verify allocator reuse eligibility
  # without compiling another copy of the core.
  set(allocator_reuse_generator -G "${CMAKE_GENERATOR}")
  if(CMAKE_GENERATOR_PLATFORM)
    list(APPEND allocator_reuse_generator -A "${CMAKE_GENERATOR_PLATFORM}")
  endif()
  if(CMAKE_GENERATOR_TOOLSET)
    list(APPEND allocator_reuse_generator -T "${CMAKE_GENERATOR_TOOLSET}")
  endif()
  add_test(NAME lo6rs_allocator_reuse_contract COMMAND ${CMAKE_COMMAND}
    -S "${CMAKE_CURRENT_SOURCE_DIR}/tests/build_contracts/allocator_reuse"
    -B "${CMAKE_CURRENT_BINARY_DIR}/allocator-reuse-contract"
    ${allocator_reuse_generator} "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
    "-DLO6RS_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}")

  # Test multiple application-selected format inventories in separate targets.
  set(contract_dir ${CMAKE_CURRENT_SOURCE_DIR}/tests/build_contracts)
  lo6rs_test(lo6rs_tree_sections_tests tests/tree_sections.cpp)
  lo6rs_test(lo6rs_object_traversal_tests tests/object_traversal.cpp)
  lo6rs_test(lo6rs_class_publication_tests tests/class_publication.cpp)
  lo6rs_test(lo6rs_unity_registration_tests tests/unity_registration.cpp)
  lo6rs_test(lo6rs_context_contract_tests tests/context_contract.cpp)
  lo6rs_header_probe(lo6rs_context_contract_tests
    "${CMAKE_CURRENT_BINARY_DIR}/format-header-tests/options.cpp"
    "lo6rs/formats/options.hpp"
    "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "")
  lo6rs_test(lo6rs_compiled_operation_tests tests/compiled_operation.cpp)
  lo6rs_test(lo6rs_reconstruction_factories_tests tests/reconstruction_factories.cpp)
  lo6rs_test(lo6rs_parameterized_tree_tests tests/parameterized_tree.cpp)
  target_include_directories(lo6rs_parameterized_tree_tests PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_parameterized_tree_tests PRIVATE LO6RS_FORMAT_CONFIG="parameterized_tree_config.hpp")
  lo6rs_test(lo6rs_identified_tree_tests tests/identified_tree.cpp)
  target_include_directories(lo6rs_identified_tree_tests PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_identified_tree_tests PRIVATE LO6RS_FORMAT_CONFIG="identified_tree_config.hpp")
  lo6rs_test(lo6rs_contextual_sequence_tests tests/contextual_sequence.cpp)
  target_include_directories(lo6rs_contextual_sequence_tests PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_contextual_sequence_tests PRIVATE LO6RS_FORMAT_CONFIG="contextual_sequence_config.hpp")
  lo6rs_test(lo6rs_sectioned_graph_tests tests/sectioned_graph.cpp)
  target_sources(lo6rs_sectioned_graph_tests PRIVATE
    tests/sectioned_graph/dictionary.cpp
    tests/sectioned_graph/envelope.cpp
    tests/sectioned_graph/parameterized.cpp)
  target_include_directories(lo6rs_sectioned_graph_tests PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_sectioned_graph_tests PRIVATE LO6RS_FORMAT_CONFIG="sectioned_graph_config.hpp")
  lo6rs_test(lo6rs_graph_preflight_tests tests/graph_preflight.cpp)
  target_include_directories(lo6rs_graph_preflight_tests PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_graph_preflight_tests PRIVATE LO6RS_FORMAT_CONFIG="inline_preflight_config.hpp")
  # Graph and tree reconstruction share structural evidence traversal, but not
  # each other's object ownership engine. Physical record preflight is reflection-free.
  foreach(component graph/object_graph graph/identity graph/options graph/records graph/recovery graph/inline_write graph/read_session graph/read graph/write tree/capture tree/framing tree/discovery tree/read_session tree/read tree/write detail/reconstruction_context detail/recovery_scan detail/unknown_class_policy detail/object_traversal detail/object_construction tree)
    string(REPLACE "/" "-" stem "${component}")
    set(probe "${CMAKE_CURRENT_BINARY_DIR}/reconstruction-header-tests/${stem}.cpp")
    set(check "")
    set(guard "")
    if(component MATCHES "^(graph/identity|detail/reconstruction_context|detail/object_traversal)$")
      set(guard "#undef LO6RS_FORMAT_CONFIG\n#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n")
    endif()
    if(component MATCHES "^(graph/identity|graph/options|graph/records|detail/reconstruction_context|detail/object_traversal)$")
      set(check "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
    elseif(component STREQUAL "tree" OR component MATCHES "^tree/(read|write)$")
      set(check "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(!Complete<lo6rs::serialization::CObjectGraph>);\n")
    endif()
    lo6rs_header_probe(lo6rs_graph_preflight_tests "${probe}" "lo6rs/${component}.hpp" "${guard}" "${check}")
  endforeach()
  lo6rs_test(lo6rs_merge_text_tests tests/merge_text.cpp)
  target_sources(lo6rs_merge_text_tests PRIVATE
    tests/merge_text/embedded_population.cpp
    tests/merge_text/fixture.cpp
    tests/merge_text/opaque_layout.cpp
    tests/merge_text/population.cpp
    tests/merge_text/rejection.cpp
    tests/merge_text/roundtrip.cpp
    tests/merge_text/unknown_classes.cpp)
  target_include_directories(lo6rs_merge_text_tests PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_merge_text_tests PRIVATE LO6RS_FORMAT_CONFIG="merge_text_config.hpp")
  lo6rs_test(lo6rs_merge_graph_tests tests/merge_graph.cpp)
  target_include_directories(lo6rs_merge_graph_tests PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_merge_graph_tests PRIVATE LO6RS_FORMAT_CONFIG="merge_text_config.hpp")
  lo6rs_test(lo6rs_unknown_framed_tests tests/unknown_framed.cpp)
  target_include_directories(lo6rs_unknown_framed_tests PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_unknown_framed_tests PRIVATE LO6RS_FORMAT_CONFIG="framed_config.hpp")
  foreach(area editor_formats editor_binary_only)
    lo6rs_test(lo6rs_${area}_tests tests/build_contracts/editor_formats.cpp)
    target_include_directories(lo6rs_${area}_tests PRIVATE ${contract_dir})
    target_compile_definitions(lo6rs_${area}_tests PRIVATE LO6RS_FORMAT_CONFIG="editor_formats_config.hpp")
  endforeach()
  target_compile_definitions(lo6rs_editor_binary_only_tests PRIVATE LO6RS_EDITOR_BINARY_ONLY=1)

  add_test(NAME lo6rs_failure_diagnostics COMMAND ${CMAKE_COMMAND} -P ${contract_dir}/failure_diagnostics_test.cmake)
  if(Python3_Interpreter_FOUND)
    add_test(NAME lo6rs_msvc_runtime_diagnostics_tools
      COMMAND "${Python3_EXECUTABLE}" -B -S "${CMAKE_CURRENT_SOURCE_DIR}/tests/ci/test_msvc_runtime_diagnostics.py")
    add_test(NAME lo6rs_build_jobs_tools
      COMMAND "${Python3_EXECUTABLE}" -B -S "${CMAKE_CURRENT_SOURCE_DIR}/tests/ci/test_build_jobs.py")
  endif()
  # Deliberately split definitions across a static archive and a consumer.
  # This is a test fixture, not a compiled LO6RS distribution.
  add_library(lo6rs_contract_archive STATIC ${contract_dir}/archive.cpp)
  target_link_libraries(lo6rs_contract_archive PRIVATE lo6rs)
  target_include_directories(lo6rs_contract_archive PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_contract_archive PRIVATE LO6RS_FORMAT_CONFIG="contract_formats_config.hpp" LO6RS_EXTRA_CODEC=1)
  add_executable(lo6rs_build_contracts ${contract_dir}/child.cpp ${contract_dir}/parent.cpp ${contract_dir}/positive.cpp ${contract_dir}/custom.cpp)
  target_link_libraries(lo6rs_build_contracts PRIVATE lo6rs lo6rs_contract_archive)
  target_include_directories(lo6rs_build_contracts PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_build_contracts PRIVATE LO6RS_FORMAT_CONFIG="contract_formats_config.hpp" LO6RS_EXTRA_CODEC=1)
  add_test(NAME lo6rs_build_contracts COMMAND lo6rs_build_contracts)
  lo6rs_test(lo6rs_strict_no_placeholder ${contract_dir}/strict_no_placeholder.cpp)
  add_executable(lo6rs_split_unknown ${contract_dir}/unknown_holder.cpp ${contract_dir}/unknown_base.cpp ${contract_dir}/unknown_positive.cpp)
  target_link_libraries(lo6rs_split_unknown PRIVATE lo6rs)
  add_test(NAME lo6rs_split_unknown COMMAND lo6rs_split_unknown)

  # A negative test passes only if the target fails for the expected reason.
  # A single-source compile-only Ninja target may overlap an independent
  # runtime test, but never another build of this native tree. Link contracts
  # and other generators retain their exclusive scheduling.
  option(LO6RS_OVERLAP_NEGATIVE_COMPILES "Overlap one negative Ninja compilation with independent tests" ON)
  function(lo6rs_negative_target kind name regex)
    if(kind STREQUAL "compile")
      # Compile-only contracts must fail before linking. Do not compile or
      # link an unrelated default allocator for every rejected source.
      add_library(${name} OBJECT EXCLUDE_FROM_ALL ${ARGN})
    else()
      add_executable(${name} EXCLUDE_FROM_ALL ${ARGN})
    endif()
    target_link_libraries(${name} PRIVATE lo6rs)
    target_include_directories(${name} PRIVATE ${contract_dir})
    list(LENGTH ARGN source_count)
    lo6rs_negative_compile_can_overlap("${kind}" "${source_count}" "${CMAKE_GENERATOR}"
      "${lo6rs_standalone}" "${LO6RS_OVERLAP_NEGATIVE_COMPILES}" overlap)
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} -DBUILD_DIR=${CMAKE_BINARY_DIR} -DTARGET=${name} -DCONFIG=$<CONFIG> "-DEXPECTED=${regex}" "-DSTRICT_WARNINGS=${LO6RS_WARNINGS_AS_ERRORS}" "-DSINGLE_COMPILE_JOB=${overlap}" -P ${contract_dir}/expect_failure.cmake)
    lo6rs_schedule_negative_test(${name} ${overlap})
  endfunction()
  function(lo6rs_negative name regex)
    lo6rs_negative_target(link ${name} "${regex}" ${ARGN})
  endfunction()
  function(lo6rs_negative_compile name regex)
    lo6rs_negative_target(compile ${name} "${regex}" ${ARGN})
  endfunction()
  lo6rs_negative_compile(reject_missing_generated_factory "automatic native bridge requires a compatible unknown factory" ${contract_dir}/bridge_factory_negative.cpp)
  target_compile_definitions(reject_missing_generated_factory PRIVATE REJECT_MISSING_GENERATED_FACTORY=1)
  lo6rs_negative_compile(reject_nonrecoverable_target "nonrecoverable native class cannot be a permissive target" ${contract_dir}/bridge_factory_negative.cpp)
  target_compile_definitions(reject_nonrecoverable_target PRIVATE REJECT_NONRECOVERABLE_TARGET=1)
  lo6rs_negative(reject_missing_custom_factory "lo6rsMakeCustomUnknown" ${contract_dir}/bridge_factory_negative.cpp)
  target_compile_definitions(reject_missing_custom_factory PRIVATE REJECT_MISSING_CUSTOM_FACTORY=1)
  lo6rs_negative_compile(reject_final_inheritable_method "final class cannot expose generated overrides" ${contract_dir}/final_inheritable_method.cpp)
  lo6rs_negative_compile(reject_generated_final_method "final" ${contract_dir}/generated_method_negative.cpp)
  target_compile_definitions(reject_generated_final_method PRIVATE REJECT_FINAL_METHOD=1)
  lo6rs_negative_compile(reject_generated_reference_method "generated methods require" ${contract_dir}/generated_method_negative.cpp)
  target_compile_definitions(reject_generated_reference_method PRIVATE REJECT_REFERENCE_METHOD=1)
  lo6rs_negative_compile(reject_generated_incomplete_abstract "generated bridge missing a native abstract method" ${contract_dir}/generated_method_negative.cpp)
  include(${contract_dir}/policy_diagnostics.cmake)
  lo6rs_negative_compile(reject_generated_boolean_policy "${lo6rs_boolean_policy_diagnostic}" ${contract_dir}/generated_method_negative.cpp)
  target_compile_definitions(reject_generated_boolean_policy PRIVATE REJECT_BOOLEAN_POLICY=1)
  lo6rs_negative_compile(reject_generated_invalid_policy "${lo6rs_invalid_policy_diagnostic}" ${contract_dir}/generated_method_negative.cpp)
  target_compile_definitions(reject_generated_invalid_policy PRIVATE REJECT_INVALID_POLICY=1)
  lo6rs_negative_compile(reject_inheritable_boolean_policy "${lo6rs_boolean_policy_diagnostic}" ${contract_dir}/generated_method_negative.cpp)
  target_compile_definitions(reject_inheritable_boolean_policy PRIVATE REJECT_BOOLEAN_POLICY=1 REJECT_INHERITABLE_POLICY=1)
  lo6rs_negative_compile(reject_inheritable_invalid_policy "${lo6rs_invalid_policy_diagnostic}" ${contract_dir}/generated_method_negative.cpp)
  target_compile_definitions(reject_inheritable_invalid_policy PRIVATE REJECT_INVALID_POLICY=1 REJECT_INHERITABLE_POLICY=1)
  lo6rs_negative_compile(reject_wrong_property "add_property|deduced conflicting|no matching" ${contract_dir}/wrong_property.cpp)
  lo6rs_negative_compile(reject_native_pointer "serializable property must implement both directions" ${contract_dir}/native_pointer_property.cpp)
  lo6rs_negative_compile(reject_missing_read "serializable property must implement both directions" ${contract_dir}/missing_read.cpp)
  lo6rs_negative_compile(reject_missing_write "serializable property must implement both directions" ${contract_dir}/missing_write.cpp)
  lo6rs_negative_compile(reject_missing_format "serializable property must implement both directions" ${contract_dir}/missing_format.cpp)
  target_compile_definitions(reject_missing_format PRIVATE LO6RS_FORMAT_CONFIG="contract_formats_config.hpp")
  lo6rs_negative_compile(reject_missing_catalog_dependency "missing resource list prerequisite" ${contract_dir}/missing_catalog_dependency.cpp)
  lo6rs_negative_compile(reject_cyclic_catalog_dependency "cyclic resource list dependency" ${contract_dir}/cyclic_catalog_dependency.cpp)
  lo6rs_negative_compile(reject_undeclared_resource_reference "undeclared resource list dependency" ${contract_dir}/undeclared_resource_reference.cpp)
  lo6rs_negative_compile(reject_bypass_resource_setter "deleted|inaccessible|C2280" ${contract_dir}/bypass_resource_setter.cpp)
  lo6rs_negative_compile(reject_missing_resource_callback "onMissingCallback" ${contract_dir}/missing_resource_callback.cpp)
  lo6rs_negative_compile(reject_static_enum_duplicate_programmatic "duplicate static enum label|C2131|C7595" ${contract_dir}/duplicate_static_enum.cpp)
  foreach(kind DUPLICATE_VALUE DUPLICATE_HUMAN EMPTY_NAME)
    string(TOLOWER "${kind}" suffix)
    lo6rs_negative_compile(reject_static_enum_${suffix} "duplicate static enum label|empty static enum|C2131|C7595" ${contract_dir}/duplicate_static_enum.cpp)
    target_compile_definitions(reject_static_enum_${suffix} PRIVATE LO6RS_STATIC_ENUM_${kind}=1)
  endforeach()
  lo6rs_negative_compile(reject_static_enum_empty_list "empty static enum labels" ${contract_dir}/duplicate_static_enum.cpp)
  target_compile_definitions(reject_static_enum_empty_list PRIVATE LO6RS_STATIC_ENUM_EMPTY_LIST=1)
  lo6rs_negative(reject_missing_link "undefined reference|unresolved external|Undefined symbols" ${contract_dir}/missing_link.cpp ${contract_dir}/custom.cpp)
  target_compile_definitions(reject_missing_link PRIVATE LO6RS_MISSING_WIRE_DEFINITION=1)
endif()
