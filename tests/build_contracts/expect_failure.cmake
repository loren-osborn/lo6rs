# Diagnostic contracts must observe the current compiler/linker, not cached output.
set(ENV{CCACHE_DISABLE} "1")

# Build one intentionally invalid target using the active configuration.
# A compiler/linker failure alone is not enough: the classifier below must
# confirm the intended diagnostic and reject compiler crashes.
set(command "${CMAKE_COMMAND}" --build "${BUILD_DIR}" --target "${TARGET}")
# When CTest permits another test to run alongside this single-source target,
# reserve exactly one native build slot, irrespective of the parent's job limit.
if(SINGLE_COMPILE_JOB)
  list(APPEND command --parallel 1)
endif()
if(DEFINED CONFIG AND NOT CONFIG STREQUAL "")
  list(APPEND command --config "${CONFIG}")
endif()
execute_process(COMMAND ${command} RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
set(log "${output}\n${error}")
include("${CMAKE_CURRENT_LIST_DIR}/failure_diagnostics.cmake")
lo6rs_validate_failure("${status}" "${log}" "${EXPECTED}" reason)
if(NOT reason STREQUAL "")
  message(FATAL_ERROR "${TARGET}: ${reason}:\n${log}")
endif()
message(STATUS "Observed intended failure: ${TARGET}")
