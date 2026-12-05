# Exercise the real source-consumer contract without accessing the parent tree.
cmake_minimum_required(VERSION 3.20)

foreach(required IN ITEMS ILCPL_SOURCE WORK_DIR GENERATOR CXX_COMPILER CTEST_COMMAND)
  if(NOT DEFINED ${required} OR "${${required}}" STREQUAL "")
    message(FATAL_ERROR "Missing build-contract argument: ${required}")
  endif()
endforeach()

function(run_checked)
  execute_process(COMMAND ${ARGV} RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT "${result}" STREQUAL "0")
    message(FATAL_ERROR "Command failed (${result}): ${ARGV}\n${out}\n${err}")
  endif()
endfunction()

set(source "${WORK_DIR}/standalone-source")
file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${source}")
foreach(item IN ITEMS CMakeLists.txt include tests)
  file(COPY "${ILCPL_SOURCE}/${item}" DESTINATION "${source}")
endforeach()

set(generator_args -G "${GENERATOR}")
if(NOT "${GENERATOR_PLATFORM}" STREQUAL "")
  list(APPEND generator_args -A "${GENERATOR_PLATFORM}")
endif()
if(NOT "${GENERATOR_TOOLSET}" STREQUAL "")
  list(APPEND generator_args -T "${GENERATOR_TOOLSET}")
endif()
if(NOT CONFIG)
  set(CONFIG Debug)
endif()

function(configure source_dir build_dir)
  run_checked("${CMAKE_COMMAND}" -S "${source_dir}" -B "${build_dir}"
    ${generator_args} "-DCMAKE_CXX_COMPILER=${CXX_COMPILER}" "-DCMAKE_BUILD_TYPE=${CONFIG}"
    -DILCPL_BUILD_CONTRACT_TESTS=OFF ${ARGN})
endfunction()

function(build_and_test build_dir)
  run_checked("${CMAKE_COMMAND}" --build "${build_dir}" --config "${CONFIG}" --parallel 2)
  run_checked("${CTEST_COMMAND}" --test-dir "${build_dir}" -C "${CONFIG}" --output-on-failure)
endfunction()

function(check_test_registration build_dir expected)
  execute_process(COMMAND "${CTEST_COMMAND}" --test-dir "${build_dir}" -C "${CONFIG}" -N
    RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT "${result}" STREQUAL "0")
    message(FATAL_ERROR "CTest listing failed: ${out}\n${err}")
  endif()
  if(expected)
    if(NOT out MATCHES "ilcpl\\.project_smoke" OR NOT out MATCHES "ilcpl\\.type_identity"
       OR NOT out MATCHES "ilcpl\\.type_catalog" OR NOT out MATCHES "ilcpl\\.type_names"
       OR NOT out MATCHES "ilcpl\\.boundary_values" OR NOT out MATCHES "ilcpl\\.conversions"
       OR NOT out MATCHES "ilcpl\\.native_functions")
      message(FATAL_ERROR "Expected ILCPL tests in ${build_dir}: ${out}")
    endif()
  elseif(out MATCHES "ilcpl\\.")
    message(FATAL_ERROR "Unexpected ILCPL tests in ${build_dir}: ${out}")
  endif()
endfunction()

configure("${source}" "${WORK_DIR}/standalone")
build_and_test("${WORK_DIR}/standalone")
check_test_registration("${WORK_DIR}/standalone" TRUE)

configure("${source}" "${WORK_DIR}/standalone-disabled" -DILCPL_BUILD_TESTS=OFF)
check_test_registration("${WORK_DIR}/standalone-disabled" FALSE)
configure("${source}" "${WORK_DIR}/ctest-disabled" -DBUILD_TESTING=OFF)
check_test_registration("${WORK_DIR}/ctest-disabled" FALSE)

set(consumer "${WORK_DIR}/consumer-source")
file(MAKE_DIRECTORY "${consumer}")
file(WRITE "${consumer}/CMakeLists.txt" [=[
cmake_minimum_required(VERSION 3.20)
project(ILCPLConsumer LANGUAGES CXX)
include(CTest)
add_subdirectory("../standalone-source" ilcpl)
add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE ilcpl::core)
add_test(NAME consumer.smoke COMMAND consumer)
if(ILCPL_BUILD_TESTS)
  if(NOT TARGET ilcpl_type_identity)
    message(FATAL_ERROR "Embedded tests requested but targets missing")
  endif()
elseif(TARGET ilcpl_type_identity OR TARGET ilcpl_project_smoke)
  message(FATAL_ERROR "Embedded consumer unexpectedly inherited test targets")
endif()
]=])
file(WRITE "${consumer}/main.cpp" [=[
#include <ilcpl/ilcpl.hpp>
static_assert(ilcpl::type_id<int>() != ilcpl::type_id<unsigned>());
int main() { return 0; }
]=])
configure("${consumer}" "${WORK_DIR}/embedded")
build_and_test("${WORK_DIR}/embedded")
check_test_registration("${WORK_DIR}/embedded" FALSE)
configure("${consumer}" "${WORK_DIR}/embedded-tests" -DILCPL_BUILD_TESTS=ON)
build_and_test("${WORK_DIR}/embedded-tests")
check_test_registration("${WORK_DIR}/embedded-tests" TRUE)
