# Reject missing, unknown and extra arguments instead of silently succeeding.
foreach(case missing unknown extra)
  set(args)
  if(case STREQUAL "unknown")
    set(args not_a_test)
  elseif(case STREQUAL "extra")
    set(args "${FIRST_AREA}" unexpected_extra_argument)
  endif()
  execute_process(COMMAND "${PROGRAM}" ${args}
    RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT "${result}" STREQUAL "2" OR NOT err MATCHES "Expected exactly one known test name")
    message(FATAL_ERROR "Dispatcher ${case} unexpectedly returned ${result}: ${out}${err}")
  endif()
endforeach()
