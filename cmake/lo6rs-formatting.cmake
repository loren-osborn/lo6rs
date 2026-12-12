# Developer-only targets: do not require Python or clang-format to build LO6RS.
# Use the same script and version policy for CMake, GNU Make and Git hooks.
# Also support isolated developer-module integration fixtures.
if(NOT lo6rs_python_discovery_done)
  find_package(Python3 QUIET COMPONENTS Interpreter)
  set(lo6rs_python_discovery_done ON)
endif()
if(Python3_Interpreter_FOUND)
  set(lo6rs_format_python "${Python3_EXECUTABLE}")
else()
  set(lo6rs_format_python python3)
endif()

# Each quoted pair is one CMake list item containing a target and script mode.
# VERBATIM preserves argument quoting for paths with spaces.
foreach(pair "format;format" "format-check;check")
  list(GET pair 0 target)
  list(GET pair 1 mode)
  add_custom_target(${target}
    COMMAND "${lo6rs_format_python}" -S "${CMAKE_CURRENT_SOURCE_DIR}/tools/scripts/format.py" ${mode}
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" VERBATIM)
endforeach()

# Hook management is an explicit command, never a side effect of configuring.
foreach(pair "install-hooks;install" "uninstall-hooks;uninstall")
  list(GET pair 0 target)
  list(GET pair 1 mode)
  add_custom_target(${target}
    COMMAND "${lo6rs_format_python}" -S "${CMAKE_CURRENT_SOURCE_DIR}/tools/scripts/install-hooks.py" ${mode}
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" VERBATIM)
endforeach()
if(lo6rs_testing AND UNIX AND Python3_Interpreter_FOUND)
  find_package(Git QUIET)
  if(Git_FOUND)
    add_test(NAME lo6rs_formatting_tools
      COMMAND "${Python3_EXECUTABLE}" -S "${CMAKE_CURRENT_SOURCE_DIR}/tests/formatting/test_tools.py")
  endif()
endif()
