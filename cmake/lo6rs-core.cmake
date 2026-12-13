# Define the header-only target and its public usage requirements.
# Instrumentation belongs to the local build; the install exports only core.

# An INTERFACE library carries usage requirements, not an archive to link.
# BUILD_INTERFACE is used in the source tree; INSTALL_INTERFACE below is used
# by find_package() consumers after installation.
add_library(lo6rs INTERFACE)
target_include_directories(lo6rs INTERFACE "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(lo6rs INTERFACE cxx_std_20)
# Backend selection is program-wide: propagate it through the public target
# and through the installed package, not through individual test flags.
set(LO6RS_ANY_BACKEND AUTO CACHE STRING "Type-erased value backend (AUTO, STD, BOOST)")
set_property(CACHE LO6RS_ANY_BACKEND PROPERTY STRINGS AUTO STD BOOST)
set(lo6rs_any_backend "${LO6RS_ANY_BACKEND}")
if(lo6rs_any_backend STREQUAL "AUTO")
  if(MSVC)
    set(lo6rs_any_backend BOOST)
  else()
    set(lo6rs_any_backend STD)
  endif()
endif()
set(lo6rs_use_boost_any OFF)
if(lo6rs_any_backend STREQUAL "BOOST")
  find_package(Boost 1.83 CONFIG REQUIRED)
  target_link_libraries(lo6rs INTERFACE Boost::headers)
  target_compile_definitions(lo6rs INTERFACE LO6RS_USE_BOOST_ANY=1)
  set(lo6rs_use_boost_any ON)
elseif(lo6rs_any_backend STREQUAL "STD")
  target_compile_definitions(lo6rs INTERFACE LO6RS_USE_BOOST_ANY=0)
else()
  message(FATAL_ERROR "LO6RS_ANY_BACKEND must be AUTO, STD or BOOST")
endif()
message(STATUS "LO6RS any backend: ${lo6rs_any_backend}")

# Localization collection changes the inline header contract for every user.
option(LO6RS_COLLECT_LOCALIZATION "Collect translation source strings in editor builds" OFF)
if(LO6RS_COLLECT_LOCALIZATION)
  target_compile_definitions(lo6rs INTERFACE LO6RS_COLLECT_LOCALIZATION=1)
endif()
add_library(lo6rs::core ALIAS lo6rs)

# gcov must instrument both compilation and final linking. Set directory
# options before defining local executable targets or entering ILCPL.
option(LO6RS_ENABLE_COVERAGE "Instrument standalone GCC builds for gcov" OFF)
set(LO6RS_COVERAGE_DEBUG_LEVEL 2 CACHE STRING "GCC debug information level for coverage (1 or 2)")
set_property(CACHE LO6RS_COVERAGE_DEBUG_LEVEL PROPERTY STRINGS 1 2)
if(LO6RS_ENABLE_COVERAGE)
  if(NOT lo6rs_standalone OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    message(FATAL_ERROR "LO6RS_ENABLE_COVERAGE requires a standalone GCC build")
  endif()
  if(NOT LO6RS_COVERAGE_DEBUG_LEVEL MATCHES "^[12]$")
    message(FATAL_ERROR "LO6RS_COVERAGE_DEBUG_LEVEL must be 1 or 2")
  endif()
  # Directory-local flags do not become part of the installed public target.
  # Level 1 keeps minimal debug information; gcov uses separate notes/data.
  add_compile_options(--coverage -O0 "-g${LO6RS_COVERAGE_DEBUG_LEVEL}")
  add_link_options(--coverage)
endif()
option(LO6RS_BUILD_FUZZER "Build optional Clang libFuzzer serialization target" OFF)

# The header-only core is independently consumable. Optional SDK adapters
# remain source-built until their package dependency contracts are defined.
if(LO6RS_INSTALL)
  include(GNUInstallDirs)
  include(CMakePackageConfigHelpers)
  target_include_directories(lo6rs INTERFACE "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
  set_target_properties(lo6rs PROPERTIES EXPORT_NAME core)
  set(lo6rs_package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/lo6rs")
  # Generate a relocatable package config and a same-minor version check.
  configure_package_config_file(cmake/lo6rs-config.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/lo6rs-config.cmake"
    INSTALL_DESTINATION "${lo6rs_package_dir}")
  write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/lo6rs-config-version.cmake"
    VERSION ${PROJECT_VERSION} COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT)
  install(TARGETS lo6rs EXPORT lo6rsTargets)
  install(DIRECTORY include/lo6rs DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  install(EXPORT lo6rsTargets NAMESPACE lo6rs:: FILE lo6rs-targets.cmake DESTINATION "${lo6rs_package_dir}")
  install(FILES "${CMAKE_CURRENT_BINARY_DIR}/lo6rs-config.cmake" "${CMAKE_CURRENT_BINARY_DIR}/lo6rs-config-version.cmake" DESTINATION "${lo6rs_package_dir}")
  install(FILES LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/lo6rs")
endif()
