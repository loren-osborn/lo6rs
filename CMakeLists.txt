cmake_minimum_required(VERSION 3.20)
project(lo6rs VERSION 0.1.0 LANGUAGES CXX)

# Standalone builds own their CTest registration, developer tools and defaults.
# An add_subdirectory() consumer normally receives only the core interface.
# Source consumers should not inherit our standalone test/example defaults.
set(lo6rs_standalone OFF)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(lo6rs_standalone ON)
  include(CTest)
endif()

include(cmake/lo6rs-development-modes.cmake)

option(LO6RS_WARNINGS_AS_ERRORS "Treat warnings as errors in LO6RS-owned development targets" OFF)

# Keep the user's cache request distinct from the effective test switch.
# Standalone CTest BUILD_TESTING=OFF must still disable test registration.
option(LO6RS_BUILD_TESTS "Build LO6RS's own tests" ${lo6rs_standalone})
set(lo6rs_testing OFF)
if(LO6RS_BUILD_TESTS AND (BUILD_TESTING OR NOT lo6rs_standalone))
  set(lo6rs_testing ON)
endif()

# The installed-package contract requires installation even in test-enabled
# embedded builds; ordinary embedded consumers need not install anything.
set(lo6rs_install_default ${lo6rs_standalone})
if(lo6rs_testing)
  set(lo6rs_install_default ON)
endif()
option(LO6RS_INSTALL "Install the header-only core package" ${lo6rs_install_default})
if(lo6rs_testing AND NOT LO6RS_INSTALL)
  message(FATAL_ERROR "LO6RS tests include the installed-package contract; enable LO6RS_INSTALL")
endif()

# Discover the optional interpreter once for developer targets and tests.
# Repeated FindPython3 calls can launch several interpreter processes each.
if(lo6rs_standalone OR lo6rs_testing)
  find_package(Python3 QUIET COMPONENTS Interpreter)
  set(lo6rs_python_discovery_done ON)
endif()

# Maintenance targets are opt-in invocations, not dependencies of ALL.
if(lo6rs_standalone)
  include(cmake/lo6rs-formatting.cmake)
  include(cmake/lo6rs-doxygen.cmake)
endif()

# Configure in dependency order. include() executes in this directory's scope,
# so paths relative to CMAKE_CURRENT_SOURCE_DIR still mean the repository root,
# and later modules see earlier variables and targets. Unlike add_subdirectory(),
# these includes do not create separate build/CTest directories or change target
# ownership. The one independent subproject, ILCPL, uses add_subdirectory().

# Public core target, package, and instrumentation before creating executables.
include(cmake/lo6rs-core.cmake)
include(cmake/lo6rs-test-helpers.cmake)
include(cmake/lo6rs-test-consolidation.cmake)
include(cmake/lo6rs-core-tests.cmake)

# Resolve optional SDKs before tests/examples that consume their targets.
include(cmake/lo6rs-engine-options.cmake)
include(cmake/lo6rs-scripting.cmake)
include(cmake/lo6rs-physfs.cmake)
include(cmake/lo6rs-scripting-status.cmake)
include(cmake/lo6rs-build-contracts.cmake)
include(cmake/lo6rs-editors.cmake)
include(cmake/lo6rs-examples.cmake)
include(cmake/lo6rs-consumer-contracts.cmake)

# Provider assignment deliberately follows all ordinary executable definitions.
include(cmake/lo6rs-provider-contracts.cmake)
include(cmake/lo6rs-test-pch.cmake)
include(cmake/lo6rs-fixture-unity.cmake)

# Apply the strict policy after all local targets exist, including object
# providers, modules and intentional negative-compilation fixtures. Do not
# export it or reach into the independently configured ILCPL directory.
if(LO6RS_WARNINGS_AS_ERRORS)
  get_property(lo6rs_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
  foreach(target IN LISTS lo6rs_targets)
    get_target_property(kind ${target} TYPE)
    if(kind MATCHES "^(EXECUTABLE|OBJECT_LIBRARY|STATIC_LIBRARY|SHARED_LIBRARY|MODULE_LIBRARY)$")
      lo6rs_enable_fatal_warnings(${target})
    endif()
  endforeach()
endif()

lo6rs_record_build_identity()
lo6rs_normalize_development_flags()
lo6rs_apply_development_modes()
