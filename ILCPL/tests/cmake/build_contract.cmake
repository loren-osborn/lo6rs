# Exercise the real source-consumer contract without accessing the parent tree.
cmake_minimum_required(VERSION 3.20)

foreach(required IN ITEMS ILCPL_SOURCE WORK_DIR GENERATOR CXX_COMPILER CTEST_COMMAND)
  if(NOT DEFINED ${required} OR "${${required}}" STREQUAL "")
    message(FATAL_ERROR "Missing build-contract argument: ${required}")
  endif()
endforeach()


# ARGV is the complete command argument list. Capture both output streams so
# an isolated failure is diagnosable from the enclosing CTest log.
include("${ILCPL_SOURCE}/cmake/compiler-policy.cmake")
function(run_checked)
  execute_process(COMMAND ${ARGV} RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT "${result}" STREQUAL "0")
    message(FATAL_ERROR "Command failed (${result}): ${ARGV}\n${out}\n${err}")
  endif()
  if(STRICT_WARNINGS)
    ilcpl_require_clean_compiler_log("${out}\n${err}")
  endif()
endfunction()


# Copy only the child project: accidental references to the parent must fail.
set(source "${WORK_DIR}/standalone-source")
file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${source}")
foreach(item IN ITEMS CMakeLists.txt include tests cmake tools Doxyfile .clang-format LICENSE)
  file(COPY "${ILCPL_SOURCE}/${item}" DESTINATION "${source}")
endforeach()


# Reuse generator/platform/toolset so this test exercises the actual CI toolchain.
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
    ${generator_args} "-DCMAKE_CXX_COMPILER=${CXX_COMPILER}" "-DCMAKE_BUILD_TYPE=${CONFIG}" "-DILCPL_WARNINGS_AS_ERRORS=${STRICT_WARNINGS}"
    -DILCPL_BUILD_CONTRACT_TESTS=OFF ${ARGN})
endfunction()

# This contract checks source isolation and test registration, not the entire
# unit suite a second and third time. The normal top-level CTest run executes
# every registered test. Compile representative targets in the isolated and
# embedded projects, keeping this nested contract bounded as the suite grows.
function(build_and_test build_dir test_pattern)
  run_checked("${CMAKE_COMMAND}" --build "${build_dir}" --config "${CONFIG}" --parallel 2 --target ${ARGN})
  run_checked("${CTEST_COMMAND}" --test-dir "${build_dir}" -C "${CONFIG}" --output-on-failure -R "${test_pattern}")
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
       OR NOT out MATCHES "ilcpl\\.native_functions" OR NOT out MATCHES "ilcpl\\.overloads"
       OR NOT out MATCHES "ilcpl\\.object_handles" OR NOT out MATCHES "ilcpl\\.native_objects"
       OR NOT out MATCHES "ilcpl\\.native_classes" OR NOT out MATCHES "ilcpl\\.callables"
       OR NOT out MATCHES "ilcpl\\.shared_state")
      message(FATAL_ERROR "Expected ILCPL tests in ${build_dir}: ${out}")
    endif()
  elseif(out MATCHES "ilcpl\\.")
    message(FATAL_ERROR "Unexpected ILCPL tests in ${build_dir}: ${out}")
  endif()
endfunction()

configure("${source}" "${WORK_DIR}/standalone")
build_and_test("${WORK_DIR}/standalone" "^ilcpl[.](project_smoke|type_identity|native_classes)$" ilcpl_project_smoke ilcpl_type_identity ilcpl_native_classes)
check_test_registration("${WORK_DIR}/standalone" TRUE)

configure("${source}" "${WORK_DIR}/standalone-disabled" -DILCPL_BUILD_TESTS=OFF)
check_test_registration("${WORK_DIR}/standalone-disabled" FALSE)
configure("${source}" "${WORK_DIR}/ctest-disabled" -DBUILD_TESTING=OFF)
check_test_registration("${WORK_DIR}/ctest-disabled" FALSE)


# Exercise add_subdirectory() from a fresh host with its own CTest settings.
set(consumer "${WORK_DIR}/consumer-source")
file(MAKE_DIRECTORY "${consumer}")
file(WRITE "${consumer}/CMakeLists.txt" [=[
cmake_minimum_required(VERSION 3.20)
project(ILCPLConsumer LANGUAGES CXX)
include(CTest)
add_subdirectory("../standalone-source" ilcpl)
foreach(target format format-check doxygen doxygen-markdown)
  if(TARGET ${target})
    message(FATAL_ERROR "ILCPL must not introduce generic developer targets into its consumer")
  endif()
  if(ILCPL_DEVELOPER_TARGETS AND NOT TARGET ilcpl-${target})
    message(FATAL_ERROR "Requested ILCPL developer target missing: ${target}")
  elseif(NOT ILCPL_DEVELOPER_TARGETS AND TARGET ilcpl-${target})
    message(FATAL_ERROR "Unexpected embedded developer target: ${target}")
  endif()
endforeach()
add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE ilcpl::core)
get_target_property(options ilcpl::core INTERFACE_COMPILE_OPTIONS)
if(options MATCHES "(^|[;:])(-Werror|/WX|-Wunreachable-code-aggressive|-Wswitch-unreachable|-Wduplicated-cond|-Wduplicated-branches|-Wlogical-op)([;>]|$)")
  message(FATAL_ERROR "ILCPL exported its developer warning policy: ${options}")
endif()
if(ILCPL_WARNINGS_AS_ERRORS)
  include("${CMAKE_CURRENT_SOURCE_DIR}/../standalone-source/cmake/compiler-policy.cmake")
  ilcpl_enable_fatal_warnings(consumer)
endif()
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
build_and_test("${WORK_DIR}/embedded" "^consumer[.]smoke$" consumer)
check_test_registration("${WORK_DIR}/embedded" FALSE)
configure("${consumer}" "${WORK_DIR}/embedded-tests" -DILCPL_BUILD_TESTS=ON)
build_and_test("${WORK_DIR}/embedded-tests" "^(consumer[.]smoke|ilcpl[.](project_smoke|native_classes))$" consumer ilcpl_project_smoke ilcpl_native_classes)
check_test_registration("${WORK_DIR}/embedded-tests" TRUE)

configure("${consumer}" "${WORK_DIR}/embedded-tools" -DILCPL_DEVELOPER_TARGETS=ON)
