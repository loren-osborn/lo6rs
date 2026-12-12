# Optional PhysicsFS archive adapter and independent discovery tests.
# No PhysicsFS compile/link dependency is exported from lo6rs::core.

# PhysicsFS is a separate opt-in target for consumers; the core target never
# links it. Standalone AUTO probes the installed header and link library.
set(lo6rs_physfs_reason "PhysicsFS disabled (LO6RS_WITH_PHYSFS=OFF)")
if(NOT lo6rs_physfs_mode STREQUAL "OFF")
  lo6rs_brew_keg(physfs physfs_prefix)
  find_path(PHYSFS_INCLUDE_DIR physfs.h HINTS ${physfs_prefix} PATH_SUFFIXES include include/physfs)
  find_library(PHYSFS_LIBRARY NAMES physfs HINTS ${physfs_prefix} PATH_SUFFIXES lib)
  if(NOT EXISTS "${PHYSFS_INCLUDE_DIR}/physfs.h" OR NOT EXISTS "${PHYSFS_LIBRARY}")
    set(lo6rs_physfs_reason "PhysicsFS 3.x development SDK not found")
  else()
    include(CheckCXXSourceCompiles)
    # Scope the probe flags: they must not leak into other find/check commands.
    function(lo6rs_check_physfs)
      set(CMAKE_CXX_STANDARD 20)
      set(CMAKE_REQUIRED_INCLUDES "${PHYSFS_INCLUDE_DIR}")
      set(CMAKE_REQUIRED_LIBRARIES "${PHYSFS_LIBRARY}")
      # Recheck on reconfiguration: an SDK may have been upgraded in place.
      unset(LO6RS_PHYSFS_LINKS CACHE)
      check_cxx_source_compiles([=[
#include <physfs.h>
#if PHYSFS_VER_MAJOR < 3
#error PhysicsFS 3 or later required
#endif
int main() {
  PHYSFS_Stat st{};
  PHYSFS_stat("", &st);
  return PHYSFS_getErrorByCode(PHYSFS_getLastErrorCode()) == nullptr;
}
]=] LO6RS_PHYSFS_LINKS)
      set(LO6RS_PHYSFS_LINKS "${LO6RS_PHYSFS_LINKS}" PARENT_SCOPE)
    endfunction()
    lo6rs_check_physfs()
    if(LO6RS_PHYSFS_LINKS)
      set(lo6rs_physfs_reason "")
      add_library(lo6rs_physfs INTERFACE)
      add_library(lo6rs::physfs ALIAS lo6rs_physfs)
      target_link_libraries(lo6rs_physfs INTERFACE lo6rs "${PHYSFS_LIBRARY}")
      target_include_directories(lo6rs_physfs SYSTEM INTERFACE "${PHYSFS_INCLUDE_DIR}")
    else()
      set(lo6rs_physfs_reason "PhysicsFS 3.x headers/library failed the compile/link probe")
    endif()
  endif()
endif()
set(lo6rs_physfs_help "${lo6rs_physfs_reason}. Install PhysicsFS 3 or later (macOS: brew install physfs; Debian/Ubuntu: apt install libphysfs-dev). Reconfigure with -DLO6RS_WITH_PHYSFS=AUTO (automatic) or -DLO6RS_WITH_PHYSFS=ON (required). For nonstandard paths set -DPHYSFS_INCLUDE_DIR and -DPHYSFS_LIBRARY or CMAKE_PREFIX_PATH.")
if(lo6rs_physfs_reason AND lo6rs_physfs_mode STREQUAL "ON")
  message(FATAL_ERROR "PhysicsFS unavailable: ${lo6rs_physfs_help}")
endif()

# Test the engine-neutral virtual filesystem regardless of archive support.
if(lo6rs_testing)
  lo6rs_test(lo6rs_virtual_filesystem_tests tests/virtual_filesystem.cpp)
  if(TARGET lo6rs_physfs)
    add_executable(lo6rs_physfs_tests tests/physfs.cpp)
    target_link_libraries(lo6rs_physfs_tests PRIVATE lo6rs_physfs)
    add_test(NAME lo6rs_physfs_tests COMMAND lo6rs_physfs_tests "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/physfs")
  else()
    add_test(NAME lo6rs_physfs_tests COMMAND ${CMAKE_COMMAND} -E echo "LO6RS_SKIP: ${lo6rs_physfs_help}")
    set_tests_properties(lo6rs_physfs_tests PROPERTIES SKIP_REGULAR_EXPRESSION "LO6RS_SKIP:" LABELS "optional-physfs")
  endif()
  add_test(NAME lo6rs_optional_physfs_contract COMMAND ${CMAKE_COMMAND}
    "-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
    "-DCONFIG=$<CONFIG>" "-DGENERATOR=${CMAKE_GENERATOR}"
    "-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}" "-DTOOLSET=${CMAKE_GENERATOR_TOOLSET}"
    "-DCOMPILER=${CMAKE_CXX_COMPILER}" "-DCMAKE_CTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/optional_physfs/run.cmake)
  set_tests_properties(lo6rs_optional_physfs_contract PROPERTIES RUN_SERIAL TRUE)
endif()
if(lo6rs_standalone)
  set(lo6rs_physfs_status "")
  if(lo6rs_testing AND lo6rs_physfs_reason)
    set(lo6rs_physfs_status "LO6RS optional PhysicsFS tests: ${lo6rs_physfs_help}\n")
    message(STATUS "${lo6rs_physfs_status}")
  endif()
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/lo6rs-physfs-status.txt" "${lo6rs_physfs_status}")
endif()
