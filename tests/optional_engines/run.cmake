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
  -R "^(${pattern})$" --output-on-failure RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT status EQUAL 0)
  message(FATAL_ERROR "Optional tests did not skip successfully:\n${out}\n${err}")
endif()
foreach(name IN LISTS skips)
  if(NOT out MATCHES "${name} \\(Skipped\\)")
    message(FATAL_ERROR "Expected an explicit CTest skip for ${name}:\n${out}")
  endif()
endforeach()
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
  list(APPEND strict_args "-DLO6RS_WITH_${upper}=OFF")
endforeach()
message(STATUS "Missing engine configure/CTest skip and strict-mode contracts PASS")
