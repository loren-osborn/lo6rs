# Isolated negative configurations; no external package installation.
set(base "${BUILD_DIR}/optional-physfs-contract")
file(REMOVE_RECURSE "${base}")
set(args -S "${SOURCE_DIR}" -B "${base}" -G "${GENERATOR}"
  "-DCMAKE_CXX_COMPILER=${COMPILER}" -DBUILD_TESTING=ON -DLO6RS_ANY_BACKEND=STD
  -DLO6RS_BUILD_TESTS=ON -DLO6RS_BUILD_EXAMPLES=OFF
  -DLO6RS_WITH_DUKTAPE=OFF -DLO6RS_WITH_NODE=OFF -DLO6RS_WITH_LUA=OFF
  "-DPHYSFS_INCLUDE_DIR=${base}/absent/include" "-DPHYSFS_LIBRARY=${base}/absent/library")
if(PLATFORM)
  list(APPEND args -A "${PLATFORM}")
endif()
if(TOOLSET)
  list(APPEND args -T "${TOOLSET}")
endif()
set(config_arg)
if(CONFIG)
  set(config_arg -C "${CONFIG}")
endif()

# AUTO and OFF must both retain a visible skipped test and launcher hint.
function(expect_skip mode reason)
  execute_process(COMMAND "${CMAKE_COMMAND}" ${args} "-DLO6RS_WITH_PHYSFS=${mode}"
    RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT status EQUAL 0)
    message(FATAL_ERROR "${mode} configuration failed:\n${out}\n${err}")
  endif()
  execute_process(COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${base}" ${config_arg}
    -R "^lo6rs_physfs_tests$" -V RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
  foreach(pattern "lo6rs_physfs_tests \\(Skipped\\)" "${reason}" "brew install physfs" "libphysfs-dev" "LO6RS_WITH_PHYSFS" "PHYSFS_INCLUDE_DIR" "PHYSFS_LIBRARY")
    if(NOT status EQUAL 0 OR NOT out MATCHES "${pattern}")
      message(FATAL_ERROR "Missing skip/diagnostic '${pattern}':\n${out}\n${err}")
    endif()
  endforeach()
  file(READ "${base}/lo6rs-physfs-status.txt" summary)
  if(NOT summary MATCHES "${reason}" OR NOT summary MATCHES "brew install physfs")
    message(FATAL_ERROR "Missing normal Make diagnostic: ${summary}")
  endif()
endfunction()

# ON must fail configuration; an unrecognized cache value must also fail.
expect_skip(AUTO "development SDK not found")
expect_skip(OFF "disabled")
execute_process(COMMAND "${CMAKE_COMMAND}" ${args} -DLO6RS_WITH_PHYSFS=ON
  RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(status EQUAL 0 OR NOT "${out}${err}" MATCHES "PhysicsFS unavailable")
  message(FATAL_ERROR "Explicit ON should reject the unavailable SDK:\n${out}\n${err}")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" ${args} -DLO6RS_WITH_PHYSFS=invalid
  RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(status EQUAL 0 OR NOT "${out}${err}" MATCHES "LO6RS_WITH_PHYSFS must be AUTO, ON or OFF")
  message(FATAL_ERROR "Invalid mode should reject:\n${out}\n${err}")
endif()
