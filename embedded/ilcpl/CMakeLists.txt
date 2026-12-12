cmake_minimum_required(VERSION 3.20)
project(ILCPL VERSION 0.1.0 LANGUAGES CXX)

# A source consumer does not inherit the standalone project's test defaults.
set(ilcpl_standalone OFF)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  set(ilcpl_standalone ON)
  include(CTest)
endif()
option(ILCPL_BUILD_TESTS "Build ILCPL's own tests" ${ilcpl_standalone})
option(ILCPL_WARNINGS_AS_ERRORS "Treat warnings as errors in ILCPL-owned development targets" OFF)
option(ILCPL_BUILD_CONTRACT_TESTS "Test independent CMake build contracts" ${ilcpl_standalone})

option(ILCPL_DEVELOPER_TARGETS "Expose optional ILCPL maintenance targets" ${ilcpl_standalone})
if(NOT ilcpl_python_discovery_done AND (ILCPL_DEVELOPER_TARGETS OR
    (ILCPL_BUILD_TESTS AND (NOT ilcpl_standalone OR BUILD_TESTING))))
  find_package(Python3 QUIET COMPONENTS Interpreter)
  set(ilcpl_python_discovery_done ON)
endif()
if(ILCPL_DEVELOPER_TARGETS)
  include(cmake/developer.cmake)
endif()

# INTERFACE means no archive is built: downstream translation units compile
# the headers with the required language level. The alias is the public name
# for both a source consumer and the installed package.
add_library(ilcpl INTERFACE)
add_library(ilcpl::core ALIAS ilcpl)
target_include_directories(ilcpl INTERFACE "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(ilcpl INTERFACE cxx_std_20)

# Only the SDK-independent core is exported. Embedded consumers opt in to
# installation rather than inheriting the standalone project's defaults.
option(ILCPL_INSTALL "Install the SDK-independent core package" ${ilcpl_standalone})
if(ILCPL_INSTALL)
  include(GNUInstallDirs)
  include(CMakePackageConfigHelpers)
  target_include_directories(ilcpl INTERFACE "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
  set_target_properties(ilcpl PROPERTIES EXPORT_NAME core)
  set(ilcpl_package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/ilcpl")
  # Generate a relocatable package: INSTALL_INTERFACE uses the eventual
  # prefix, not the current build or source directory.
  configure_package_config_file(cmake/ilcpl-config.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/ilcpl-config.cmake"
    INSTALL_DESTINATION "${ilcpl_package_dir}")
  write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/ilcpl-config-version.cmake"
    VERSION ${PROJECT_VERSION} COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT)
  install(TARGETS ilcpl EXPORT ilcplTargets)
  install(DIRECTORY include/ilcpl DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}" PATTERN "bindings" EXCLUDE)
  install(EXPORT ilcplTargets NAMESPACE ilcpl:: FILE ilcpl-targets.cmake
    DESTINATION "${ilcpl_package_dir}")
  install(FILES "${CMAKE_CURRENT_BINARY_DIR}/ilcpl-config.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/ilcpl-config-version.cmake" DESTINATION "${ilcpl_package_dir}")
  install(FILES LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/ilcpl")
endif()

# These includes share the ILCPL directory scope, including its source and
# binary directory paths. Consumers can build the core with both disabled.
include(cmake/compiler-policy.cmake)
if(MSVC AND ILCPL_BUILD_TESTS AND (NOT ilcpl_standalone OR BUILD_TESTING))
  ilcpl_extract_msvc_runtime_options(ilcpl_msvc_runtime_options)
endif()
include(cmake/tests.cmake)
include(cmake/node.cmake)

# All concrete targets in this directory are development fixtures. Restore
# the normal exception policy only for those not testing disabled runtime.
get_property(ilcpl_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(target IN LISTS ilcpl_targets)
  get_target_property(kind ${target} TYPE)
  if(kind MATCHES "^(EXECUTABLE|OBJECT_LIBRARY|STATIC_LIBRARY|SHARED_LIBRARY|MODULE_LIBRARY)$")
    get_target_property(no_runtime ${target} ILCPL_NO_RUNTIME)
    if(MSVC AND NOT no_runtime AND ilcpl_msvc_runtime_options)
      target_compile_options(${target} PRIVATE ${ilcpl_msvc_runtime_options})
    endif()
    if(ILCPL_WARNINGS_AS_ERRORS)
      ilcpl_enable_fatal_warnings(${target})
    endif()
  endif()
endforeach()
