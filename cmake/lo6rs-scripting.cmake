# Optional Duktape, Node/V8 and Lua adapters; their conformance tests; ILCPL.
# Actual target existence, not a cache request, indicates availability.
# Each adapter is source-built with the consuming application's core settings.

# Duktape: use development headers when available. The Debian ABI fallback
# is deliberately opt-in and only accepts the tested runtime SONAME.
option(LO6RS_DUKTAPE_DEBIAN_ABI "Use the minimal Duktape 2.7 Debian ABI declarations when headers are absent" OFF)
set(lo6rs_duktape_reason "Duktape disabled (LO6RS_WITH_DUKTAPE=OFF)")
if(NOT lo6rs_duktape_mode STREQUAL "OFF")
  lo6rs_brew_keg(duktape duktape_prefix)
  find_path(DUKTAPE_INCLUDE_DIR duktape.h HINTS ${duktape_prefix} PATH_SUFFIXES include)
  find_library(DUKTAPE_LIBRARY NAMES duktape libduktape.so.207 HINTS ${duktape_prefix} PATH_SUFFIXES lib)
  set(lo6rs_duktape_abi OFF)
  if(LO6RS_DUKTAPE_DEBIAN_ABI AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND DUKTAPE_LIBRARY MATCHES "libduktape.so.207$")
    set(lo6rs_duktape_abi ON)
  endif()
  if(NOT EXISTS "${DUKTAPE_LIBRARY}")
    set(lo6rs_duktape_reason "Duktape library not found")
  elseif(NOT EXISTS "${DUKTAPE_INCLUDE_DIR}/duktape.h" AND NOT lo6rs_duktape_abi)
    set(lo6rs_duktape_reason "Duktape development headers not found (or explicitly opt into the tested Debian 2.7 ABI)")
  else()
    set(lo6rs_duktape_reason "")
    # INTERFACE sources compile in each host with its format and memory settings.
    add_library(lo6rs_duktape INTERFACE)
    target_sources(lo6rs_duktape INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/src/duktape.cpp")
    target_link_libraries(lo6rs_duktape INTERFACE lo6rs ${DUKTAPE_LIBRARY})
    if(EXISTS "${DUKTAPE_INCLUDE_DIR}/duktape.h")
      target_include_directories(lo6rs_duktape INTERFACE ${DUKTAPE_INCLUDE_DIR})
    else()
      target_compile_definitions(lo6rs_duktape INTERFACE LO6RS_DUKTAPE_DEBIAN_ABI=1)
    endif()
  endif()
  if(lo6rs_duktape_reason)
    lo6rs_engine_unavailable(duktape Duktape)
  endif()
endif()

# Both JavaScript engines execute the same C++ behavioral fixture sources.
if(lo6rs_testing)
  set(lo6rs_javascript_conformance_sources
    tests/duktape.cpp
    tests/javascript_conformance/callables.cpp
    tests/javascript_conformance/custom_values.cpp
    tests/javascript_conformance/fixture.cpp
    tests/javascript_conformance/properties.cpp
    tests/javascript_conformance/runtime_classes.cpp)
  if(TARGET lo6rs_duktape)
    add_executable(lo6rs_duktape_tests ${lo6rs_javascript_conformance_sources})
    target_link_libraries(lo6rs_duktape_tests PRIVATE lo6rs_duktape)
    add_test(NAME lo6rs_duktape_tests COMMAND lo6rs_duktape_tests)
  else()
    lo6rs_skipped_test(lo6rs_duktape_tests duktape)
  endif()
endif()

# Node/V8: load a .node MODULE into the Node executable rather than linking
# the executable against V8. Check the actual runtime capability, not just
# whether node_api.h happens to exist.
set(lo6rs_node_reason "Node/V8 disabled (LO6RS_WITH_NODE=OFF)")
if(NOT lo6rs_node_mode STREQUAL "OFF")
  if(NOT CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin)$")
    set(lo6rs_node_reason "Node addon build is currently supported on Linux and macOS")
  else()
    lo6rs_brew_keg(node node_prefix)
    find_program(LO6RS_NODE_EXECUTABLE node HINTS ${node_prefix} PATH_SUFFIXES bin)
    get_filename_component(lo6rs_node_real "${LO6RS_NODE_EXECUTABLE}" REALPATH)
    get_filename_component(lo6rs_node_bin "${lo6rs_node_real}" DIRECTORY)
    find_path(LO6RS_NODE_INCLUDE_DIR node_api.h
      HINTS "${lo6rs_node_bin}/../include/node" /usr/include/node)
    if(NOT EXISTS "${LO6RS_NODE_EXECUTABLE}")
      set(lo6rs_node_reason "Node executable not found")
    elseif(NOT EXISTS "${LO6RS_NODE_INCLUDE_DIR}/node_api.h")
      set(lo6rs_node_reason "Node-API development headers not found")
    else()
      execute_process(COMMAND "${LO6RS_NODE_EXECUTABLE}" -p
        "Boolean(process.versions.v8 && Number(process.versions.napi) >= 8)"
        RESULT_VARIABLE node_result OUTPUT_VARIABLE node_capability
        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET TIMEOUT 10)
      if(NOT node_result STREQUAL "0" OR NOT node_capability STREQUAL "true")
        set(lo6rs_node_reason "Node runtime with V8 and Node-API 8 or later not available")
      else()
        set(lo6rs_node_reason "")
        add_library(lo6rs_node INTERFACE)
        target_sources(lo6rs_node INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/src/node.cpp")
        target_link_libraries(lo6rs_node INTERFACE lo6rs)
        target_include_directories(lo6rs_node SYSTEM INTERFACE "${LO6RS_NODE_INCLUDE_DIR}")
        target_compile_definitions(lo6rs_node INTERFACE NAPI_VERSION=8)
        # The host Node process supplies Node-API symbols at load time on macOS.
        if(APPLE)
          target_link_options(lo6rs_node INTERFACE "LINKER:-undefined,dynamic_lookup")
        endif()
      endif()
    endif()
  endif()
  if(lo6rs_node_reason)
    lo6rs_engine_unavailable(node "Node/V8")
  endif()
endif()
if(lo6rs_testing)
  if(TARGET lo6rs_node)
    add_library(lo6rs_node_tests MODULE ${lo6rs_javascript_conformance_sources} tests/memory/default.cpp tests/metadata_contract/empty.cpp)
    target_link_libraries(lo6rs_node_tests PRIVATE lo6rs_node)
    target_compile_definitions(lo6rs_node_tests PRIVATE LO6RS_TEST_NODE=1)
    set_target_properties(lo6rs_node_tests PROPERTIES PREFIX "" SUFFIX ".node")
    target_compile_options(lo6rs_node_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME lo6rs_node_tests COMMAND "${LO6RS_NODE_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/node_runner.js" "$<TARGET_FILE:lo6rs_node_tests>")
  else()
    lo6rs_skipped_test(lo6rs_node_tests node)
  endif()
endif()
# ILCPL is a production header-only dependency, even for test-disabled hosts.
# Configure after Node discovery to share the optional test binding's SDK.
# Function scope confines the child-specific normal variable overrides; the
# child remains an independent project and never depends on LO6RS.
function(lo6rs_add_ilcpl)
  # The child inherits the unconstrained Interpreter-only discovery result,
  # including an unavailable interpreter. Independent ILCPL builds discover
  # Python themselves.
  set(ilcpl_python_discovery_done ${lo6rs_python_discovery_done})
  set(ILCPL_BUILD_TESTS ${lo6rs_testing})
  if(LO6RS_WARNINGS_AS_ERRORS)
    set(ILCPL_WARNINGS_AS_ERRORS ON)
  endif()
  set(ILCPL_BUILD_CONTRACT_TESTS ${lo6rs_testing})
  set(ILCPL_DEVELOPER_TARGETS ${lo6rs_standalone})
  set(ILCPL_INSTALL ${LO6RS_INSTALL})
  set(ILCPL_WITH_NODE OFF)
  if(lo6rs_testing AND TARGET lo6rs_node)
    set(ILCPL_WITH_NODE ON)
    set(ILCPL_NODE_EXECUTABLE "${LO6RS_NODE_EXECUTABLE}")
    set(ILCPL_NODE_INCLUDE_DIR "${LO6RS_NODE_INCLUDE_DIR}")
  endif()
  add_subdirectory(embedded/ilcpl)
endfunction()
lo6rs_add_ilcpl()
target_link_libraries(lo6rs INTERFACE ilcpl::core)
if(lo6rs_standalone)
  foreach(target format format-check doxygen doxygen-markdown)
    add_dependencies(${target} ilcpl-${target})
  endforeach()
endif()

# Lua: require exactly the 5.4 family, not a newer incompatible ABI.
set(lo6rs_lua_reason "Lua disabled (LO6RS_WITH_LUA=OFF)")
if(NOT lo6rs_lua_mode STREQUAL "OFF")
  # Scope the temporary Homebrew search prefix to this one SDK lookup.
  function(lo6rs_find_lua)
    lo6rs_brew_keg(lua@5.4 lua_prefix)
    if(lua_prefix)
      list(PREPEND CMAKE_PREFIX_PATH "${lua_prefix}")
    endif()
    find_package(Lua 5.4 EXACT QUIET)
    foreach(var LUA_FOUND LUA_VERSION_STRING LUA_INCLUDE_DIR LUA_LIBRARIES)
      set(${var} "${${var}}" PARENT_SCOPE)
    endforeach()
  endfunction()
  lo6rs_find_lua()
  if(NOT LUA_FOUND OR NOT LUA_VERSION_STRING MATCHES "^5\\.4\\.")
    set(lo6rs_lua_reason "Lua 5.4 development SDK not found")
    lo6rs_engine_unavailable(lua Lua)
  else()
    set(lo6rs_lua_reason "")
    add_library(lo6rs_lua INTERFACE)
    target_sources(lo6rs_lua INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/src/lua.cpp")
    target_include_directories(lo6rs_lua SYSTEM INTERFACE ${LUA_INCLUDE_DIR})
    target_link_libraries(lo6rs_lua INTERFACE lo6rs ${LUA_LIBRARIES})
  endif()
endif()
# Exercise actual shared sessions across every available pair. The JavaScript
# conformance executables already provide their own independent engine realms;
# add the peer adapter only when discovered, with no extra SDK in core.
if(lo6rs_testing)
  if(TARGET lo6rs_node_tests AND TARGET lo6rs_duktape)
    target_link_libraries(lo6rs_node_tests PRIVATE lo6rs_duktape)
    target_compile_definitions(lo6rs_node_tests PRIVATE LO6RS_TEST_SHARED_DUKTAPE=1)
  endif()
  if(TARGET lo6rs_lua)
    foreach(target lo6rs_duktape_tests lo6rs_node_tests)
      if(TARGET ${target})
        target_link_libraries(${target} PRIVATE lo6rs_lua)
        target_compile_definitions(${target} PRIVATE LO6RS_TEST_SHARED_LUA=1)
      endif()
    endforeach()
  endif()
  if(TARGET lo6rs_node_tests)
    target_sources(lo6rs_node_tests PRIVATE tests/javascript_conformance/shared_engines.cpp)
  endif()
  if(TARGET lo6rs_duktape_tests AND TARGET lo6rs_lua)
    target_sources(lo6rs_duktape_tests PRIVATE tests/javascript_conformance/shared_engines.cpp)
  endif()
endif()

if(lo6rs_testing)
  if(TARGET lo6rs_lua)
    lo6rs_test(lo6rs_lua_tests tests/lua.cpp)
    target_link_libraries(lo6rs_lua_tests PRIVATE lo6rs_lua)
  else()
    lo6rs_skipped_test(lo6rs_lua_tests lua)
  endif()
  add_test(NAME lo6rs_optional_engine_contract COMMAND ${CMAKE_COMMAND}
    "-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
    "-DCONFIG=$<CONFIG>" "-DGENERATOR=${CMAKE_GENERATOR}"
    "-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}" "-DTOOLSET=${CMAKE_GENERATOR_TOOLSET}"
    "-DCOMPILER=${CMAKE_CXX_COMPILER}" "-DCMAKE_CTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/optional_engines/run.cmake)
  set_tests_properties(lo6rs_optional_engine_contract PROPERTIES RUN_SERIAL TRUE)
endif()
