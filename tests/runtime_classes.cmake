# Independent processes: the consumer must start without the producer's registrations.

# Only the dedicated scratch directory is reset; the consumer reads producer files.
file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}")
foreach(mode produce consume)
  execute_process(COMMAND "${PROGRAM}" ${mode} "${WORK_DIR}"
    RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "runtime class ${mode} failed (${result}):\n${out}\n${err}")
  endif()
  message(STATUS "${out}")
endforeach()
