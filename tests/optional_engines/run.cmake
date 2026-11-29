# Configure an isolated copy of the build inventory with deliberately unavailable
# SDKs. No compilation or system dependency installation is necessary.
set(base "${BUILD_DIR}/optional-engine-contract")
file(REMOVE_RECURSE "${base}")
set(generator_args -G "${GENERATOR}")
if(PLATFORM)
  list(APPEND generator_args -A "${PLATFORM}")
endif()
if(TOOLSET)
  list(APPEND generator_args -T "${TOOLSET}")
endif()
set(args -S "${SOURCE_DIR}" ${generator_args}
  "-DCMAKE_CXX_COMPILER=${COMPILER}" -DBUILD_TESTING=ON
  -DLO6RS_BUILD_TESTS=ON -DLO6RS_BUILD_EXAMPLES=ON
  -DLO6RS_WITH_DUKTAPE=ON -DLO6RS_WITH_NODE=ON -DLO6RS_WITH_LUA=ON
  "-DDUKTAPE_LIBRARY=${base}/absent/libduktape.so"
  "-DDUKTAPE_INCLUDE_DIR=${base}/absent/include"
  "-DLO6RS_NODE_EXECUTABLE=${base}/absent/node"
  "-DLO6RS_NODE_INCLUDE_DIR=${base}/absent/include"
  -DCMAKE_DISABLE_FIND_PACKAGE_Lua=ON)
execute_process(COMMAND "${CMAKE_COMMAND}" ${args} -B "${base}/relaxed"
  -DLO6RS_REQUIRE_SCRIPT_ENGINES=OFF RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT status EQUAL 0)
  message(FATAL_ERROR "Unavailable scripting SDKs prevented configuration:\n${out}\n${err}")
endif()
set(skips lo6rs_duktape_tests lo6rs_node_tests lo6rs_lua_tests
  lo6rs_alife_species_acceptance lo6rs_alife_node_species_acceptance
  lo6rs_alife_node_runtime_acceptance lo6rs_alife_lua_species_acceptance
  lo6rs_alife_lua_runtime_acceptance lo6rs_alife_cross_engine_acceptance
  lo6rs_alife_cross_language_acceptance lo6rs_demo_javascript)
list(JOIN skips "|" pattern)
set(config_arg)
if(CONFIG)
  set(config_arg -C "${CONFIG}")
endif()
execute_process(COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${base}/relaxed" ${config_arg}
  -R "^(${pattern})$" --verbose RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT status EQUAL 0)
  message(FATAL_ERROR "Optional tests did not skip successfully:\n${out}\n${err}")
endif()
foreach(name IN LISTS skips)
  if(NOT out MATCHES "${name} \\(Skipped\\)")
    message(FATAL_ERROR "Expected an explicit CTest skip for ${name}:\n${out}")
  endif()
endforeach()
# Each placeholder must explain the actionable cause, not merely emit a skip.
function(check_hints output)
  foreach(flag LO6RS_WITH_DUKTAPE LO6RS_WITH_NODE LO6RS_WITH_LUA)
    if(NOT "${output}" MATCHES "-D${flag}=ON")
      message(FATAL_ERROR "Missing enable hint for ${flag}:\n${output}")
    endif()
  endforeach()
  foreach(hint DUKTAPE_INCLUDE_DIR DUKTAPE_LIBRARY LO6RS_NODE_EXECUTABLE LO6RS_NODE_INCLUDE_DIR LUA_INCLUDE_DIR LUA_LIBRARY)
    if(NOT "${output}" MATCHES "${hint}")
      message(FATAL_ERROR "Missing SDK discovery hint for ${hint}:\n${output}")
    endif()
  endforeach()
endfunction()
check_hints("${out}")
foreach(name IN LISTS skips)
  execute_process(COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${base}/relaxed" ${config_arg}
    -R "^${name}$" -V RESULT_VARIABLE status OUTPUT_VARIABLE test_output ERROR_VARIABLE err)
  if(NOT status EQUAL 0 OR NOT test_output MATCHES "LO6RS_SKIP:")
    message(FATAL_ERROR "Missing skip output for ${name}:\n${test_output}\n${err}")
  endif()
  if(name MATCHES "duktape|javascript|^lo6rs_alife_species|cross_")
    if(NOT test_output MATCHES "-DLO6RS_WITH_DUKTAPE=ON")
      message(FATAL_ERROR "Missing Duktape enable hint for ${name}")
    endif()
  endif()
  if(name MATCHES "node|cross_")
    if(NOT test_output MATCHES "-DLO6RS_WITH_NODE=ON")
      message(FATAL_ERROR "Missing Node enable hint for ${name}")
    endif()
  endif()
  if(name MATCHES "lua|cross_language")
    if(NOT test_output MATCHES "-DLO6RS_WITH_LUA=ON")
      message(FATAL_ERROR "Missing Lua enable hint for ${name}")
    endif()
  endif()
endforeach()
file(READ "${base}/relaxed/lo6rs-scripting-status.txt" summary)
check_hints("${summary}")
# Mandatory engine-neutral tests must still be registered with their real commands.
execute_process(COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${base}/relaxed" ${config_arg}
  --show-only=json-v1 RESULT_VARIABLE status OUTPUT_VARIABLE inventory ERROR_VARIABLE err)
if(NOT status EQUAL 0)
  message(FATAL_ERROR "Could not inspect test inventory: ${err}")
endif()
foreach(name lo6rs_alife_acceptance lo6rs_alife_runtime_acceptance lo6rs_alife_species_no_engine_acceptance lo6rs_scripting_tests)
  if(NOT inventory MATCHES "\"name\" *: *\"${name}\"")
    message(FATAL_ERROR "Missing engine-neutral test ${name}")
  endif()
endforeach()
# Reuse the configured directory for strict checks so we do not pay for
# compiler discovery again. Disable the earlier engines to test each failure.
set(strict_args)
foreach(engine Duktape Node Lua)
  execute_process(COMMAND "${CMAKE_COMMAND}" ${args} -B "${base}/relaxed"
    -DLO6RS_REQUIRE_SCRIPT_ENGINES=ON ${strict_args}
    RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(status EQUAL 0 OR NOT err MATCHES "${engine}[^\n]*unavailable")
    message(FATAL_ERROR "Expected strict ${engine} dependency failure:\n${out}\n${err}")
  endif()
  string(TOUPPER "${engine}" upper)
  if(NOT err MATCHES "-DLO6RS_WITH_${upper}=ON")
    message(FATAL_ERROR "Strict error did not provide the enable hint for ${engine}: ${err}")
  endif()
  list(APPEND strict_args "-DLO6RS_WITH_${upper}=OFF")
endforeach()
# Reconfigure with engines disabled: even strict mode must not probe or require them.
execute_process(COMMAND "${CMAKE_COMMAND}" ${args} -B "${base}/relaxed"
  -DLO6RS_REQUIRE_SCRIPT_ENGINES=ON -DLO6RS_WITH_DUKTAPE=OFF -DLO6RS_WITH_NODE=OFF -DLO6RS_WITH_LUA=OFF
  RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT status EQUAL 0)
  message(FATAL_ERROR "Disabled adapters prevented strict configuration:\n${out}\n${err}")
endif()
check_hints("${out}")
file(READ "${base}/relaxed/lo6rs-scripting-status.txt" summary)
check_hints("${summary}")
foreach(flag LO6RS_WITH_DUKTAPE LO6RS_WITH_NODE LO6RS_WITH_LUA)
  if(NOT summary MATCHES "${flag}=OFF")
    message(FATAL_ERROR "Disabled adapter was not identified: ${flag}")
  endif()
endforeach()
execute_process(COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${base}/relaxed" ${config_arg}
  -L optional-scripting -V RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT status EQUAL 0)
  message(FATAL_ERROR "Disabled adapter skip tests failed:\n${out}\n${err}")
endif()
check_hints("${out}")
# Model coinstalled Lua versions, without compiling/linking fake SDK files.
# This is a FindLua configuration contract, not an adapter runtime test.
set(sdk "${base}/lua-sdk")
file(MAKE_DIRECTORY "${sdk}/newer/include" "${sdk}/supported/include")
file(WRITE "${sdk}/newer/include/lua.h" "#define LUA_VERSION_MAJOR \"5\"\n#define LUA_VERSION_MINOR \"5\"\n#define LUA_VERSION_RELEASE \"1\"\n")
file(WRITE "${sdk}/supported/include/lua.h" "#define LUA_VERSION_MAJOR \"5\"\n#define LUA_VERSION_MINOR \"4\"\n#define LUA_VERSION_RELEASE \"9\"\n")
file(WRITE "${sdk}/supported/liblua5.4.a" "")
execute_process(COMMAND "${CMAKE_COMMAND}" ${args} -B "${base}/relaxed"
  -DLO6RS_REQUIRE_SCRIPT_ENGINES=ON -DLO6RS_WITH_DUKTAPE=OFF -DLO6RS_WITH_NODE=OFF -DLO6RS_WITH_LUA=ON
  -DCMAKE_DISABLE_FIND_PACKAGE_Lua=OFF "-DCMAKE_PREFIX_PATH=${sdk}/newer;${sdk}/supported"
  "-DLUA_LIBRARY=${sdk}/supported/liblua5.4.a" -U LUA_INCLUDE_DIR
  RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT status EQUAL 0)
  message(FATAL_ERROR "Lua 5.4 patch release was not selected:\n${out}\n${err}")
endif()
file(READ "${base}/relaxed/CMakeCache.txt" cache)
if(NOT cache MATCHES "LUA_INCLUDE_DIR:PATH=[^\n]*/supported/include")
  message(FATAL_ERROR "FindLua did not select the supported version")
endif()
file(READ "${base}/relaxed/lo6rs-scripting-status.txt" summary)
if(summary MATCHES "LO6RS_WITH_LUA")
  message(FATAL_ERROR "Available Lua adapter still appears in the unavailable summary")
endif()
execute_process(COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${base}/relaxed" ${config_arg}
  -R "^lo6rs_alife_cross_language_acceptance$" -V RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT status EQUAL 0 OR NOT out MATCHES "-DLO6RS_WITH_DUKTAPE=ON" OR
    NOT out MATCHES "-DLO6RS_WITH_NODE=ON" OR out MATCHES "-DLO6RS_WITH_LUA=ON")
  message(FATAL_ERROR "Cross-engine skip must report only unavailable adapters:\n${out}\n${err}")
endif()
message(STATUS "Missing/disabled engine diagnostics, CTest skip, Lua version and strict-mode contracts PASS")
