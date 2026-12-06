# Start a fresh process with a deliberately missing required metadata key.
# A crash/timeout must not masquerade as the expected startup diagnostic.
execute_process(COMMAND ${CMAKE_COMMAND} -E env "LO6RS_TEST_MISSING=${KIND}" "${PROGRAM}"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 20)
if("${result}" MATCHES "[Tt]imeout")
  message(FATAL_ERROR "Native startup failure test timed out: ${result}\n${output}\n${error}")
endif()
if("${result}" STREQUAL "0")
  message(FATAL_ERROR "Invalid native definition was accepted")
endif()
if(KIND STREQUAL "class")
  set(expected "Native metadata 'version': required key missing")
else()
  set(expected "Native::value metadata 'priority': required key missing")
endif()
string(FIND "${error}" "${expected}" found)
if(found LESS 0)
  message(FATAL_ERROR "Missing expected diagnostic: ${expected}\n${output}\n${error}")
endif()
