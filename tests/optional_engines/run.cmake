# Configure an isolated copy of the build inventory with deliberately unavailable
# SDKs. No compilation or system dependency installation is necessary.
include("${CMAKE_CURRENT_LIST_DIR}/skip_output.cmake")
# Exercise prefix collisions, absent markers and misleading command text
# independently of the host's actual CTest numbering.
set(sample [=[
1: Test command: cmake -E echo "-DLO6RS_WITH_LUA=ON"
1: LO6RS_SKIP: first requires unavailable scripting adapters.
1:   -DLO6RS_WITH_NODE=ON
11: LO6RS_SKIP: second requires unavailable scripting adapters.
11:   -DLO6RS_WITH_DUKTAPE=ON
Test command: cmake -E echo "LO6RS_SKIP: missing requires unavailable scripting adapters."
]=])
lo6rs_skip_output("${sample}" first first_output)
lo6rs_skip_output("${sample}" second second_output)
lo6rs_skip_output("${sample}" missing missing_output)
if(NOT first_output MATCHES "-DLO6RS_WITH_NODE=ON" OR first_output MATCHES "-DLO6RS_WITH_DUKTAPE=ON|-DLO6RS_WITH_LUA=ON" OR
    NOT second_output MATCHES "-DLO6RS_WITH_DUKTAPE=ON" OR second_output MATCHES "-DLO6RS_WITH_NODE=ON" OR
    missing_output)
  message(FATAL_ERROR "Skip output extraction must isolate exact test numbers and require an executed marker")
endif()
set(base "${BUILD_DIR}/optional-engine-contract")
file(REMOVE_RECURSE "${base}")

# Carry generator settings into the synthetic SDK inventory, not SDK flags.
set(generator_args -G "${GENERATOR}")
if(PLATFORM)
  list(APPEND generator_args -A "${PLATFORM}")
endif()
if(TOOLSET)
  list(APPEND generator_args -T "${TOOLSET}")
endif()
# The synthetic SDK inventory must not be overridden by an installed Homebrew
# Lua keg on the SDK-enabled macOS CI runner.
set(args -S "${SOURCE_DIR}" ${generator_args}
  "-DCMAKE_CXX_COMPILER=${COMPILER}" -DBUILD_TESTING=ON -DLO6RS_ANY_BACKEND=STD
  "-DLO6RS_BREW_EXECUTABLE=${base}/absent/brew"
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

# Verify the unavailable-adapter placeholders by name and diagnostic.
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
# The verbose batch already executed every skip test. Extract only lines
# belonging to the exact test number, so one adapter's hint cannot satisfy
# another adapter's assertion. Avoid reloading the whole CTest inventory once
# per name (particularly costly with large inventories on slower runners).
foreach(name IN LISTS skips)
  lo6rs_skip_output("${out}" "${name}" test_output)
  if(NOT test_output)
    message(FATAL_ERROR "Missing skip output for ${name}:\n${out}")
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

# Standalone defaults must probe automatically, even in strict mode. Explicit
# ON requests remain strict, and OFF remains an intentional opt-out.
execute_process(COMMAND "${CMAKE_COMMAND}" ${args} -B "${base}/auto"
  -U "LO6RS_WITH_*" -DLO6RS_REQUIRE_SCRIPT_ENGINES=ON
  RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT status EQUAL 0)
  message(FATAL_ERROR "Automatic missing SDK detection must not fail:\n${out}\n${err}")
endif()
file(READ "${base}/auto/CMakeCache.txt" cache)
foreach(engine DUKTAPE NODE LUA)
  if(NOT cache MATCHES "LO6RS_WITH_${engine}:STRING=AUTO")
    message(FATAL_ERROR "Standalone ${engine} default is not AUTO")
  endif()
endforeach()
file(READ "${base}/auto/lo6rs-scripting-status.txt" summary)
set(reasons "Duktape library not found" "Lua 5.4 development SDK not found")
if(CMAKE_HOST_SYSTEM_NAME MATCHES "^(Linux|Darwin)$")
  list(APPEND reasons "Node executable not found")
endif()
foreach(reason IN LISTS reasons)
  if(NOT summary MATCHES "${reason}")
    message(FATAL_ERROR "AUTO did not report attempted discovery: ${summary}")
  endif()
endforeach()
# Reconfigure the very same cache with SDKs now available. Fake headers and
# libraries are only for configure-time discovery, never compiled or linked.
file(MAKE_DIRECTORY "${sdk}/duktape/include" "${sdk}/duktape/lib")
file(WRITE "${sdk}/duktape/include/duktape.h" "")
file(WRITE "${sdk}/duktape/lib/libduktape.a" "")
set(auto_args -DLO6RS_REQUIRE_SCRIPT_ENGINES=ON
  "-DDUKTAPE_INCLUDE_DIR=${sdk}/duktape/include" "-DDUKTAPE_LIBRARY=${sdk}/duktape/lib/libduktape.a"
  -DCMAKE_DISABLE_FIND_PACKAGE_Lua=OFF "-DCMAKE_PREFIX_PATH=${sdk}/newer\;${sdk}/supported"
  "-DLUA_LIBRARY=${sdk}/supported/liblua5.4.a" -U LUA_INCLUDE_DIR)
if(CMAKE_HOST_SYSTEM_NAME MATCHES "^(Linux|Darwin)$")
  file(MAKE_DIRECTORY "${sdk}/node/bin" "${sdk}/node/include/node")
  file(WRITE "${sdk}/node/bin/node" "#!/bin/sh\nprintf 'true\\n'\n")
  file(CHMOD "${sdk}/node/bin/node" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
  file(WRITE "${sdk}/node/include/node/node_api.h" "")
  list(APPEND auto_args "-DLO6RS_NODE_EXECUTABLE=${sdk}/node/bin/node" -U LO6RS_NODE_INCLUDE_DIR)
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -S "${SOURCE_DIR}" ${generator_args} -B "${base}/auto" -DLO6RS_ANY_BACKEND=STD ${auto_args}
  RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT status EQUAL 0)
  message(FATAL_ERROR "AUTO did not activate newly available SDKs:\n${out}\n${err}")
endif()
file(READ "${base}/auto/lo6rs-scripting-status.txt" summary)
if(summary MATCHES "LO6RS_WITH_DUKTAPE|LO6RS_WITH_LUA" OR
    (CMAKE_HOST_SYSTEM_NAME MATCHES "^(Linux|Darwin)$" AND summary MATCHES "LO6RS_WITH_NODE"))
  message(FATAL_ERROR "Available AUTO adapters still skipped: ${summary}")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -S "${SOURCE_DIR}" ${generator_args} -B "${base}/auto"
  -DLO6RS_ANY_BACKEND=STD -DLO6RS_WITH_DUKTAPE=OFF -DLO6RS_WITH_LUA=OFF -DLO6RS_WITH_NODE=OFF
  RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT status EQUAL 0)
  message(FATAL_ERROR "Explicit OFF must override available SDKs: ${out}\n${err}")
endif()
file(READ "${base}/auto/lo6rs-scripting-status.txt" summary)
foreach(engine DUKTAPE NODE LUA)
  if(NOT summary MATCHES "LO6RS_WITH_${engine}=OFF")
    message(FATAL_ERROR "Explicit OFF ignored: ${summary}")
  endif()
endforeach()
message(STATUS "Automatic discovery, cache refresh and explicit OFF contracts PASS")
