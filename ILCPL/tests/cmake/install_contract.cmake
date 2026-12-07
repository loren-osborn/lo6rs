# Exercise a relocated installation without accessing the parent source tree.
cmake_minimum_required(VERSION 3.20)

foreach(required IN ITEMS ILCPL_SOURCE WORK_DIR GENERATOR CXX_COMPILER CTEST_COMMAND)
  if(NOT DEFINED ${required} OR "${${required}}" STREQUAL "")
    message(FATAL_ERROR "Missing build-contract argument: ${required}")
  endif()
endforeach()


# Fail with the original command and both output streams, not a silent status.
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


# The copy excludes tests/tools by design: only the installed core is required.
set(source "${WORK_DIR}/standalone-source")
file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${source}")
foreach(item IN ITEMS CMakeLists.txt include cmake LICENSE)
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
    ${generator_args} "-DCMAKE_CXX_COMPILER=${CXX_COMPILER}" "-DCMAKE_BUILD_TYPE=${CONFIG}" "-DILCPL_WARNINGS_AS_ERRORS=${STRICT_WARNINGS}"
    -DILCPL_BUILD_TESTS=OFF -DILCPL_BUILD_CONTRACT_TESTS=OFF -DILCPL_DEVELOPER_TARGETS=OFF ${ARGN})
endfunction()

function(build_and_test build_dir test_pattern)
  run_checked("${CMAKE_COMMAND}" --build "${build_dir}" --config "${CONFIG}" --parallel 2 --target ${ARGN})
  run_checked("${CTEST_COMMAND}" --test-dir "${build_dir}" -C "${CONFIG}" --output-on-failure -R "${test_pattern}")
endfunction()

configure("${source}" "${WORK_DIR}/standalone-disabled")

# First verify that an embedded core consumer does not install the child by default.
set(consumer "${WORK_DIR}/consumer-source")
file(MAKE_DIRECTORY "${consumer}")
file(WRITE "${consumer}/CMakeLists.txt" [=[
cmake_minimum_required(VERSION 3.20)
project(ILCPLInstallConsumer LANGUAGES CXX)
add_subdirectory("../standalone-source" ilcpl)
]=])
configure("${consumer}" "${WORK_DIR}/embedded")

# Install the core from the test-disabled isolated project, then relocate the
# prefix before configuring an unrelated consumer. The source consumer above
# must not introduce install rules unless explicitly requested.
set(prefix "${WORK_DIR}/original prefix")
set(relocated "${WORK_DIR}/relocated prefix")
run_checked("${CMAKE_COMMAND}" --install "${WORK_DIR}/standalone-disabled" --config "${CONFIG}" --prefix "${prefix}")
if(NOT EXISTS "${prefix}/include/ilcpl/ilcpl.hpp")
  message(FATAL_ERROR "ILCPL core headers missing from standalone installation")
endif()
if(EXISTS "${prefix}/include/ilcpl/bindings/node.hpp")
  message(FATAL_ERROR "Core installation unexpectedly contains Node binding headers")
endif()
file(RENAME "${prefix}" "${relocated}")
set(installed_consumer "${WORK_DIR}/installed-consumer-source")
file(MAKE_DIRECTORY "${installed_consumer}")
file(WRITE "${installed_consumer}/CMakeLists.txt" [=[
cmake_minimum_required(VERSION 3.20)
project(InstalledILCPLConsumer LANGUAGES CXX)
include(CTest)
find_package(ilcpl 0.2 QUIET CONFIG PATHS "${PACKAGE_PREFIX}" NO_DEFAULT_PATH)
if(ilcpl_FOUND)
  message(FATAL_ERROR "Incompatible minor version was accepted")
endif()
find_package(ilcpl 0.1.0 EXACT REQUIRED CONFIG PATHS "${PACKAGE_PREFIX}" NO_DEFAULT_PATH)
if(TARGET ilcpl::node OR TARGET ilcpl_project_smoke OR TARGET ilcpl-format)
  message(FATAL_ERROR "Core package unexpectedly exported development or SDK targets")
endif()
get_target_property(includes ilcpl::core INTERFACE_INCLUDE_DIRECTORIES)
foreach(include_dir IN LISTS includes)
  cmake_path(IS_PREFIX PACKAGE_PREFIX "${include_dir}" NORMALIZE in_prefix)
  if(NOT in_prefix)
    message(FATAL_ERROR "Installed target refers outside relocated prefix: ${include_dir}")
  endif()
endforeach()
add_executable(installed main.cpp)
target_link_libraries(installed PRIVATE ilcpl::core)
get_target_property(options ilcpl::core INTERFACE_COMPILE_OPTIONS)
if(options MATCHES "(^|[;:])(-Werror|/WX|-Wunreachable-code-aggressive|-Wswitch-unreachable|-Wduplicated-cond|-Wduplicated-branches|-Wlogical-op)([;>]|$)")
  message(FATAL_ERROR "ILCPL exported its developer warning policy: ${options}")
endif()
add_test(NAME consumer.installed COMMAND installed)
# Use the private test helper, not an installed usage requirement. The
# sibling isolated source copy exists only in this build-contract fixture.
include("${CMAKE_CURRENT_SOURCE_DIR}/../standalone-source/cmake/compiler-policy.cmake")
if(MSVC)
  ilcpl_extract_msvc_runtime_options(unused_runtime_options)
endif()
if(MSVC OR CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  ilcpl_disable_runtime(installed)
endif()
if(ILCPL_WARNINGS_AS_ERRORS)
  ilcpl_enable_fatal_warnings(installed)
endif()
]=])
file(WRITE "${installed_consumer}/main.cpp" [=[
#include <ilcpl/ilcpl.hpp>
#include <array>
#if defined(ILCPL_TEST_NO_RUNTIME) && (defined(__cpp_exceptions) || defined(_CPPUNWIND) || defined(__cpp_rtti) || defined(_CPPRTTI))
#error "Installed test must compile without exceptions and RTTI"
#endif
int twice(int n) noexcept { return 2 * n; }
int main() {
    ilcpl::CTypeCatalog catalog;
    auto function = ilcpl::CFunction::bind<&twice>(catalog);
    const std::array<ilcpl::BoundaryValue, 1> args{ilcpl::CNumber{std::int64_t{21}, {}}};
    auto result = function.invoke(args);
    return result && ilcpl::convert<int>(*result.m_value).m_value == 42 ? 0 : 1;
}
]=])
configure("${installed_consumer}" "${WORK_DIR}/installed-consumer" "-DPACKAGE_PREFIX=${relocated}")
build_and_test("${WORK_DIR}/installed-consumer" "^consumer[.]installed$" installed)
set(embedded_prefix "${WORK_DIR}/embedded-prefix")
run_checked("${CMAKE_COMMAND}" --install "${WORK_DIR}/embedded" --config "${CONFIG}" --prefix "${embedded_prefix}")
if(EXISTS "${embedded_prefix}/include/ilcpl/ilcpl.hpp")
  message(FATAL_ERROR "Embedded project unexpectedly installed ILCPL")
endif()
configure("${consumer}" "${WORK_DIR}/embedded-install" -DILCPL_INSTALL=ON)
run_checked("${CMAKE_COMMAND}" --install "${WORK_DIR}/embedded-install" --config "${CONFIG}" --prefix "${embedded_prefix}")
if(NOT EXISTS "${embedded_prefix}/include/ilcpl/ilcpl.hpp")
  message(FATAL_ERROR "Embedded explicit installation failed")
endif()
