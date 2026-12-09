# Native and independent build/install contracts.
# This file is included in the ILCPL project scope; source paths remain relative
# to ILCPL, whether configured alone or embedded in another project.

# When embedded, the enclosing project is responsible for enabling CTest.
if(ILCPL_BUILD_TESTS AND (NOT ilcpl_standalone OR BUILD_TESTING))
  add_executable(ilcpl_project_smoke tests/project_smoke.cpp)
  target_link_libraries(ilcpl_project_smoke PRIVATE ilcpl::core)
  add_test(NAME ilcpl.project_smoke COMMAND ilcpl_project_smoke)

  # A common naming/linking scheme for the native executable variants.
  function(ilcpl_add_native_test name)
    add_executable(ilcpl_${name} ${ARGN})
    target_link_libraries(ilcpl_${name} PRIVATE ilcpl::core)
    add_test(NAME ilcpl.${name} COMMAND ilcpl_${name})
  endfunction()

  # Compile the identical sources a second time without RTTI or exceptions.
  # These are actual compiler flags, not just a test-side preprocessor switch.
  # On MSVC, disable standard-library exception support in those TUs as well.
  function(ilcpl_add_contract_test name)
    ilcpl_add_native_test(${name} ${ARGN})
    if(MSVC OR CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
      set(target ilcpl_${name}_no_runtime)
      ilcpl_add_native_test(${name}_no_runtime ${ARGN})
      ilcpl_disable_runtime(${target})
    endif()
  endfunction()

  find_package(Python3 QUIET COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND)
    add_test(NAME ilcpl.doxygen_markdown_tools
      COMMAND "${Python3_EXECUTABLE}" -B -S "${CMAKE_CURRENT_SOURCE_DIR}/tests/documentation/test_doxygen_markdown.py")
  endif()
  ilcpl_add_contract_test(type_identity tests/type_identity.cpp tests/type_identity_other.cpp)
  ilcpl_add_contract_test(type_catalog tests/type_catalog.cpp)
  ilcpl_add_contract_test(type_names tests/type_names.cpp)
  ilcpl_add_contract_test(boundary_values tests/boundary_values.cpp)
  ilcpl_add_contract_test(conversions tests/conversions.cpp)
  ilcpl_add_contract_test(native_functions tests/native_functions.cpp)
  ilcpl_add_contract_test(prepared_calls tests/prepared_calls.cpp)
  ilcpl_add_contract_test(native_object_functions tests/native_object_functions.cpp)
  ilcpl_add_contract_test(enum_invocation tests/enum_invocation.cpp)
  ilcpl_add_contract_test(overloads tests/overloads.cpp)
  ilcpl_add_contract_test(object_handles tests/object_handles.cpp)
  ilcpl_add_contract_test(native_objects tests/native_objects.cpp)
  ilcpl_add_contract_test(native_reference_returns tests/native_reference_returns.cpp)
  ilcpl_add_contract_test(native_ownership tests/native_ownership.cpp)
  ilcpl_add_contract_test(native_inheritance tests/native_inheritance.cpp)
  ilcpl_add_contract_test(native_classes tests/native_classes.cpp)
  ilcpl_add_contract_test(callables tests/callables.cpp)
  ilcpl_add_contract_test(shared_state tests/shared_state.cpp)
  # The two nested projects intentionally receive the parent generator and
  # configuration. Run them via cmake -P to keep their scratch trees isolated.
  if(ILCPL_BUILD_CONTRACT_TESTS)
    if(MSVC OR CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
      add_test(NAME ilcpl.compiler_policy COMMAND "${CMAKE_COMMAND}"
        "-DILCPL_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/compiler-policy"
        "-DGENERATOR=${CMAKE_GENERATOR}"
        "-DGENERATOR_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
        "-DGENERATOR_TOOLSET=${CMAKE_GENERATOR_TOOLSET}"
        "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
        "-DCONFIG=$<CONFIG>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/compiler_policy_test.cmake")
      set_tests_properties(ilcpl.compiler_policy PROPERTIES TIMEOUT 60)
    endif()
    foreach(contract build install)
      add_test(NAME ilcpl.${contract}_contract
        COMMAND "${CMAKE_COMMAND}"
          "-DILCPL_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}"
          "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/${contract}-contract"
          "-DGENERATOR=${CMAKE_GENERATOR}"
          "-DGENERATOR_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
          "-DGENERATOR_TOOLSET=${CMAKE_GENERATOR_TOOLSET}"
          "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
          "-DCTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
          "-DCONFIG=$<CONFIG>"
          "-DSTRICT_WARNINGS=${ILCPL_WARNINGS_AS_ERRORS}"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/${contract}_contract.cmake")
      set_tests_properties(ilcpl.${contract}_contract PROPERTIES TIMEOUT 120)
    endforeach()
  endif()
endif()
