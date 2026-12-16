# Optional API/source reference generation. Doxygen and Python never participate
# in ordinary compilation, installation, or engine discovery.
# Also support isolated developer-module integration fixtures.
if(NOT lo6rs_python_discovery_done)
  find_package(Python3 QUIET COMPONENTS Interpreter)
  set(lo6rs_python_discovery_done ON)
endif()
find_package(Doxygen QUIET)

# Read the checked-in configuration at configure time and generate a private
# Doxyfile with build-local output. Changes to the original force reconfigure.
if(DOXYGEN_FOUND)
  file(READ "${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile" lo6rs_doxygen_config)
  file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile.lo6rs" CONTENT
    "${lo6rs_doxygen_config}\nOUTPUT_DIRECTORY = \"${CMAKE_CURRENT_BINARY_DIR}/doxygen\"\nSTRIP_FROM_PATH = \"${CMAKE_CURRENT_SOURCE_DIR}\"\n")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile")
  # Doxygen can leave files for removed/renamed declarations behind. Clean only
  # this project's generated build-tree output, not the checked-in Markdown.
  add_custom_target(doxygen
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${CMAKE_CURRENT_BINARY_DIR}/doxygen"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/doxygen"
    COMMAND "${DOXYGEN_EXECUTABLE}" "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile.lo6rs"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Generating LO6RS API and source reference documentation"
    VERBATIM)
else()
  add_custom_target(doxygen
    COMMAND "${CMAKE_COMMAND}" -E echo
      "Doxygen was not found. Install Doxygen, then run: make doxygen"
    COMMAND "${CMAKE_COMMAND}" -E false
    VERBATIM)
endif()

# The Markdown conversion runs only after the clean HTML/XML target succeeds.
if(DOXYGEN_FOUND AND Python3_Interpreter_FOUND)
  # Explicit developer command: the checked-in reference is source-tree output.
  add_custom_target(doxygen-markdown
    COMMAND "${Python3_EXECUTABLE}" -B -S
      "${CMAKE_CURRENT_SOURCE_DIR}/tools/scripts/doxygen-markdown.py"
      --xml "${CMAKE_CURRENT_BINARY_DIR}/doxygen/xml"
      --output "${CMAKE_CURRENT_SOURCE_DIR}/docs/api"
      --source-root "${CMAKE_CURRENT_SOURCE_DIR}"
    DEPENDS doxygen
    COMMENT "Regenerating GitHub-readable reference under docs/api"
    VERBATIM)
else()
  add_custom_target(doxygen-markdown
    COMMAND "${CMAKE_COMMAND}" -E echo
      "Doxygen and Python 3 are required for make doxygen-markdown. Install both and reconfigure."
    COMMAND "${CMAKE_COMMAND}" -E false VERBATIM)
endif()
if(lo6rs_testing AND Python3_Interpreter_FOUND)
  add_test(NAME lo6rs_doxygen_markdown_tools
    COMMAND "${Python3_EXECUTABLE}" -B -S "${CMAKE_CURRENT_SOURCE_DIR}/tests/documentation/test_doxygen_markdown.py")
  add_test(NAME lo6rs_doxygen_api_tools
    COMMAND "${Python3_EXECUTABLE}" -B -S "${CMAKE_CURRENT_SOURCE_DIR}/tests/documentation/test_doxygen_api.py")
  find_package(Git QUIET)
  if(Git_FOUND)
    add_test(NAME lo6rs_reference_freshness_tools
      COMMAND "${Python3_EXECUTABLE}" -B -S "${CMAKE_CURRENT_SOURCE_DIR}/tests/ci/test_reference_check.py")
  endif()
endif()
