cmake_minimum_required(VERSION 3.20)
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/lo6rs-consumer-launcher.cmake")

# A tiny independent build validates the launcher without requiring ccache,
# a network connection, or another compilation of the LO6RS headers.
set(base "${BUILD_DIR}/consumer-launcher-contract")
file(REMOVE_RECURSE "${base}")
file(MAKE_DIRECTORY "${base}/source" "${base}/launcher files")
file(WRITE "${base}/source/CMakeLists.txt" [=[
cmake_minimum_required(VERSION 3.20)
project(launcher_contract LANGUAGES CXX)
add_executable(valid main.cpp)
add_executable(invalid EXCLUDE_FROM_ALL invalid.cpp)
]=])
file(WRITE "${base}/source/main.cpp" "int main() { return 0; }\n")
file(WRITE "${base}/source/invalid.cpp" "#error LO6RS_LAUNCHER_REJECTION\n")
file(WRITE "${base}/launcher files/forward.cmake" [=[
cmake_minimum_required(VERSION 3.20)
if(NOT "$ENV{LO6RS_LAUNCHER_TOKEN}" STREQUAL "argument with spaces")
  message(FATAL_ERROR "Compiler launcher arguments were lost")
endif()
set(args)
set(found FALSE)
math(EXPR last "${CMAKE_ARGC}-1")
foreach(i RANGE 0 ${last})
  if(found)
    string(REPLACE ";" "\\;" arg "${CMAKE_ARGV${i}}")
    list(APPEND args "${arg}")
  elseif("${CMAKE_ARGV${i}}" STREQUAL "--")
    set(found TRUE)
  endif()
endforeach()
if(NOT found OR NOT args)
  message(FATAL_ERROR "Compiler command not forwarded")
endif()
file(APPEND "$ENV{LO6RS_LAUNCHER_LOG}" "${args}\n")
execute_process(COMMAND ${args} RESULT_VARIABLE status)
if(NOT "${status}" STREQUAL "0")
  message(FATAL_ERROR "Compiler failed: ${status}")
endif()
]=])

function(run)
  execute_process(COMMAND ${ARGV} RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT "${status}" STREQUAL "0")
    message(FATAL_ERROR "Launcher contract command failed: ${ARGV}\n${out}\n${err}")
  endif()
endfunction()

set(ENV{LO6RS_LAUNCHER_LOG} "${base}/invocations.txt")
set(COMPILER_LAUNCHER "${CMAKE_COMMAND};-E;env;LO6RS_LAUNCHER_TOKEN=argument with spaces;${CMAKE_COMMAND};-P;${base}/launcher files/forward.cmake;--")
lo6rs_forward_consumer_launcher()
run("${CMAKE_COMMAND}" -S "${base}/source" -B "${base}/enabled" -G "${GENERATOR}"
  "-DCMAKE_CXX_COMPILER=${COMPILER}" "-DCMAKE_BUILD_TYPE=${CONFIG}")
lo6rs_check_consumer_launcher("${base}/enabled")
# Ignore any compiler identification work; the actual object must use the launcher.
file(WRITE "${base}/invocations.txt" "")
run("${CMAKE_COMMAND}" --build "${base}/enabled" --config "${CONFIG}" --target valid)
file(READ "${base}/invocations.txt" invocations)
if(NOT invocations MATCHES "main\\.cpp")
  message(FATAL_ERROR "Valid source bypassed its compiler launcher")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" --build "${base}/enabled" --config "${CONFIG}" --target invalid
  RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
if("${status}" STREQUAL "0" OR NOT "${out}\n${err}" MATCHES "LO6RS_LAUNCHER_REJECTION")
  message(FATAL_ERROR "Compiler launcher hid the real rejection:\n${out}\n${err}")
endif()

# Explicitly disabled launchers must not inherit an ambient launcher.
set(COMPILER_LAUNCHER "")
lo6rs_forward_consumer_launcher()
run("${CMAKE_COMMAND}" -S "${base}/source" -B "${base}/disabled" -G "${GENERATOR}"
  "-DCMAKE_CXX_COMPILER=${COMPILER}" "-DCMAKE_BUILD_TYPE=${CONFIG}")
lo6rs_check_consumer_launcher("${base}/disabled")
file(WRITE "${base}/invocations.txt" "")
run("${CMAKE_COMMAND}" --build "${base}/disabled" --config "${CONFIG}" --target valid)
file(READ "${base}/invocations.txt" invocations)
if(NOT invocations STREQUAL "")
  message(FATAL_ERROR "Disabled launcher was invoked")
endif()

# Catch an inconsistent consumer configuration rather than silently bypassing
# the selected tool. A separate script process lets us assert the failure.
file(WRITE "${base}/mismatch.cmake" "include(\"${CMAKE_CURRENT_LIST_DIR}/../../cmake/lo6rs-consumer-launcher.cmake\")\nset(COMPILER_LAUNCHER wrong-launcher)\nlo6rs_check_consumer_launcher(\"${base}/enabled\")\n")
execute_process(COMMAND "${CMAKE_COMMAND}" -P "${base}/mismatch.cmake"
  RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
if("${status}" STREQUAL "0" OR NOT "${out}\n${err}" MATCHES "Consumer compiler launcher mismatch")
  message(FATAL_ERROR "Launcher mismatch was not rejected:\n${out}\n${err}")
endif()
