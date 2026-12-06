# Shared AUTO/ON/OFF policy and SDK discovery diagnostics.
# This module defines the normalized modes and helpers used by the optional
# scripting and PhysicsFS modules; it does not create SDK targets itself.

# Request flags remain cache preferences; target existence is actual availability.
# Embedded applications retain fail-fast behavior unless they explicitly opt out.
set(lo6rs_require_engines_default ON)
if(lo6rs_standalone)
  set(lo6rs_require_engines_default OFF)
endif()
option(LO6RS_REQUIRE_SCRIPT_ENGINES "Fail configuration if a requested scripting engine is unavailable" ${lo6rs_require_engines_default})
# Standalone development discovers optional SDKs automatically. Embedded
# consumers remain core-only unless they explicitly choose an adapter.
set(lo6rs_engine_default OFF)
if(lo6rs_standalone OR lo6rs_testing)
  set(lo6rs_engine_default AUTO)
endif()

# A cache string is the persistent user preference. Normalize it in a local
# function scope so old BOOL caches remain compatible without rewriting them.
# PARENT_SCOPE returns only the effective mode to the calling directory.
function(lo6rs_engine_option engine description)
  string(TOUPPER "${engine}" upper)
  set(flag "LO6RS_WITH_${upper}")
  if(NOT DEFINED ${flag})
    set(${flag} "${lo6rs_engine_default}" CACHE STRING "${description} (AUTO, ON, OFF)")
  endif()
  if(DEFINED CACHE{${flag}})
    # Existing BOOL caches retain their explicit values; expose AUTO in GUIs.
    set_property(CACHE ${flag} PROPERTY TYPE STRING)
    set_property(CACHE ${flag} PROPERTY STRINGS AUTO ON OFF)
  endif()
  string(TOUPPER "${${flag}}" mode)
  if(mode MATCHES "^(1|TRUE|YES|Y)$")
    set(mode ON)
  elseif(mode MATCHES "^(0|FALSE|NO|N|)$")
    set(mode OFF)
  endif()
  if(NOT mode MATCHES "^(AUTO|ON|OFF)$")
    message(FATAL_ERROR "${flag} must be AUTO, ON or OFF (got '${${flag}}')")
  endif()
  set(lo6rs_${engine}_mode "${mode}" PARENT_SCOPE)
endfunction()
lo6rs_engine_option(duktape "Build the optional embedded Duktape adapter")
lo6rs_engine_option(node "Build the optional Node-hosted V8 adapter (Linux/macOS)")
lo6rs_engine_option(lua "Build the experimental embedded Lua 5.4 adapter")
lo6rs_engine_option(physfs "Build the optional PhysicsFS archive adapter")
# Homebrew versioned kegs need not be linked into the common prefix. Query
# the local brew installation without installing or upgrading anything.
set(lo6rs_brew_prefix "")
if(APPLE AND NOT CMAKE_CROSSCOMPILING AND
    (NOT lo6rs_duktape_mode STREQUAL "OFF" OR NOT lo6rs_node_mode STREQUAL "OFF" OR NOT lo6rs_lua_mode STREQUAL "OFF" OR NOT lo6rs_physfs_mode STREQUAL "OFF"))
  find_program(LO6RS_BREW_EXECUTABLE brew)
  if(LO6RS_BREW_EXECUTABLE)
    execute_process(COMMAND "${LO6RS_BREW_EXECUTABLE}" --prefix
      RESULT_VARIABLE brew_result OUTPUT_VARIABLE brew_prefix
      OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET TIMEOUT 10)
    if(brew_result STREQUAL "0" AND IS_ABSOLUTE "${brew_prefix}" AND IS_DIRECTORY "${brew_prefix}")
      set(lo6rs_brew_prefix "${brew_prefix}")
    endif()
  endif()
endif()

# Return an optional versioned SDK hint; normal CMake search paths still apply.
function(lo6rs_brew_keg formula output)
  set(prefix "")
  if(lo6rs_brew_prefix AND IS_DIRECTORY "${lo6rs_brew_prefix}/opt/${formula}")
    set(prefix "${lo6rs_brew_prefix}/opt/${formula}")
  endif()
  set(${output} "${prefix}" PARENT_SCOPE)
endfunction()
# A single source of actionable diagnostics for configure, strict errors and
# skipped tests. Installation alone never overrides an explicit OFF choice.
set(lo6rs_duktape_help "If needed, install Duktape development headers and library (macOS: brew install duktape; Debian/Ubuntu: apt install duktape-dev). For nonstandard paths, set -DCMAKE_PREFIX_PATH or -DDUKTAPE_INCLUDE_DIR and -DDUKTAPE_LIBRARY.")
set(lo6rs_node_help "If needed, install Node with matching Node-API headers (macOS: brew install node; Debian/Ubuntu: apt install nodejs libnode-dev). Node supplies V8 and must support Node-API 8 or later on Linux/macOS. For nonstandard paths, set -DLO6RS_NODE_EXECUTABLE and -DLO6RS_NODE_INCLUDE_DIR.")
set(lo6rs_lua_help "If needed, install the Lua 5.4 development SDK (macOS: brew install lua@5.4; Debian/Ubuntu: apt install liblua5.4-dev). If automatic Homebrew discovery needs help, set -DCMAKE_PREFIX_PATH=\"$(brew --prefix lua@5.4)\" rather than relinking Lua. For nonstandard paths, set -DLUA_INCLUDE_DIR and -DLUA_LIBRARY.")
function(lo6rs_engine_diagnostic engine result)
  string(TOUPPER "${engine}" flag)
  if(lo6rs_${engine}_mode STREQUAL "OFF")
    set(action "Reconfigure with -DLO6RS_WITH_${flag}=AUTO or -DLO6RS_WITH_${flag}=ON.")
  else()
    set(action "After installing the SDK, reconfigure (AUTO probes automatically); -DLO6RS_WITH_${flag}=ON explicitly requests this adapter.")
  endif()
  set(${result} "${lo6rs_${engine}_reason}. ${action} ${lo6rs_${engine}_help}" PARENT_SCOPE)
endfunction()
function(lo6rs_engine_unavailable engine display_name)
  lo6rs_engine_diagnostic(${engine} diagnostic)
  if(LO6RS_REQUIRE_SCRIPT_ENGINES AND lo6rs_${engine}_mode STREQUAL "ON")
    message(FATAL_ERROR "${display_name} unavailable: ${diagnostic}")
  endif()
  message(STATUS "${display_name} unavailable: ${lo6rs_${engine}_reason}; dependent tests will skip")
endfunction()

# Keep a predictable CTest inventory even when a requested SDK is unavailable.
function(lo6rs_skipped_test name)
  set(diagnostics "LO6RS_SKIP: ${name} requires unavailable scripting adapters.")
  foreach(engine IN LISTS ARGN)
    if(lo6rs_${engine}_reason)
      lo6rs_engine_diagnostic(${engine} diagnostic)
      string(APPEND diagnostics "\n  ${diagnostic}")
    endif()
  endforeach()
  string(APPEND diagnostics "\n  Rebuild and rerun CTest after reconfiguring (see docs/build.md).")
  # Only this dedicated command can emit the skip marker. Real test failures
  # are never converted to skips by matching their diagnostic output.
  add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} -E echo "${diagnostics}")
  set_tests_properties(${name} PROPERTIES SKIP_REGULAR_EXPRESSION "LO6RS_SKIP:" LABELS "optional-scripting")
endfunction()
