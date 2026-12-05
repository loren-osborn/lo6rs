cmake_minimum_required(VERSION 3.20)
project(ILCPL VERSION 0.1.0 LANGUAGES CXX)

# A source consumer does not inherit the standalone project's test defaults.
set(ilcpl_standalone OFF)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  set(ilcpl_standalone ON)
  include(CTest)
endif()
option(ILCPL_BUILD_TESTS "Build ILCPL's own tests" ${ilcpl_standalone})
option(ILCPL_BUILD_CONTRACT_TESTS "Test independent CMake build contracts" ${ilcpl_standalone})

add_library(ilcpl INTERFACE)
add_library(ilcpl::core ALIAS ilcpl)
target_include_directories(ilcpl INTERFACE "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(ilcpl INTERFACE cxx_std_20)

# When embedded, the enclosing project is responsible for enabling CTest.
if(ILCPL_BUILD_TESTS AND (NOT ilcpl_standalone OR BUILD_TESTING))
  add_executable(ilcpl_project_smoke tests/project_smoke.cpp)
  target_link_libraries(ilcpl_project_smoke PRIVATE ilcpl::core)
  add_test(NAME ilcpl.project_smoke COMMAND ilcpl_project_smoke)

  function(ilcpl_add_contract_test name)
    add_executable(ilcpl_${name} ${ARGN})
    target_link_libraries(ilcpl_${name} PRIVATE ilcpl::core)
    add_test(NAME ilcpl.${name} COMMAND ilcpl_${name})
    if(MSVC OR CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
      add_executable(ilcpl_${name}_no_runtime ${ARGN})
      target_link_libraries(ilcpl_${name}_no_runtime PRIVATE ilcpl::core)
      target_compile_definitions(ilcpl_${name}_no_runtime PRIVATE ILCPL_TEST_NO_RUNTIME=1)
      if(MSVC)
        target_compile_options(ilcpl_${name}_no_runtime PRIVATE /GR- /EHs-c-)
        target_compile_definitions(ilcpl_${name}_no_runtime PRIVATE _HAS_EXCEPTIONS=0)
      else()
        target_compile_options(ilcpl_${name}_no_runtime PRIVATE -fno-rtti -fno-exceptions)
      endif()
      add_test(NAME ilcpl.${name}_no_runtime COMMAND ilcpl_${name}_no_runtime)
    endif()
  endfunction()
  ilcpl_add_contract_test(type_identity tests/type_identity.cpp tests/type_identity_other.cpp)
  ilcpl_add_contract_test(type_catalog tests/type_catalog.cpp)
  ilcpl_add_contract_test(type_names tests/type_names.cpp)
  ilcpl_add_contract_test(boundary_values tests/boundary_values.cpp)
  ilcpl_add_contract_test(conversions tests/conversions.cpp)
  ilcpl_add_contract_test(native_functions tests/native_functions.cpp)
  ilcpl_add_contract_test(overloads tests/overloads.cpp)
  ilcpl_add_contract_test(object_handles tests/object_handles.cpp)
  ilcpl_add_contract_test(native_objects tests/native_objects.cpp)
  ilcpl_add_contract_test(native_classes tests/native_classes.cpp)
  ilcpl_add_contract_test(callables tests/callables.cpp)
  ilcpl_add_contract_test(shared_state tests/shared_state.cpp)
  if(ILCPL_BUILD_CONTRACT_TESTS)
    add_test(NAME ilcpl.build_contract
      COMMAND "${CMAKE_COMMAND}"
        "-DILCPL_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/build-contract"
        "-DGENERATOR=${CMAKE_GENERATOR}"
        "-DGENERATOR_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
        "-DGENERATOR_TOOLSET=${CMAKE_GENERATOR_TOOLSET}"
        "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
        "-DCTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
        "-DCONFIG=$<CONFIG>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/build_contract.cmake")
    set_tests_properties(ilcpl.build_contract PROPERTIES TIMEOUT 120)
  endif()
endif()
