# Developer tools are optional and never needed for compiling the library.
# Also support isolated developer-module integration fixtures.
if(NOT ilcpl_python_discovery_done)
  find_package(Python3 QUIET COMPONENTS Interpreter)
  set(ilcpl_python_discovery_done ON)
endif()
find_package(Doxygen QUIET)
if(Python3_Interpreter_FOUND)
  set(ilcpl_python "${Python3_EXECUTABLE}")
else()
  set(ilcpl_python python3)
endif()

# Each quoted pair is one CMake list item containing a target and script mode.
# VERBATIM preserves argument quoting for paths with spaces.
foreach(pair "format;format" "format-check;check")
  list(GET pair 0 target)
  list(GET pair 1 mode)
  add_custom_target(ilcpl-${target}
    COMMAND "${ilcpl_python}" -B -S "${CMAKE_CURRENT_SOURCE_DIR}/tools/scripts/format.py" ${mode}
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" VERBATIM)
endforeach()

# Read the checked-in configuration at configure time and generate a private
# Doxyfile with build-local output. Changes to the original force reconfigure.
if(DOXYGEN_FOUND)
  file(READ "${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile" ilcpl_doxygen_config)
  file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile.ilcpl" CONTENT
    "${ilcpl_doxygen_config}\nOUTPUT_DIRECTORY = \"${CMAKE_CURRENT_BINARY_DIR}/doxygen\"\nSTRIP_FROM_PATH = \"${CMAKE_CURRENT_SOURCE_DIR}\"\n")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile")
  # Doxygen can leave files for removed/renamed declarations behind. Clean only
  # this project's generated build-tree output, not the checked-in Markdown.
  add_custom_target(ilcpl-doxygen
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${CMAKE_CURRENT_BINARY_DIR}/doxygen"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/doxygen"
    COMMAND "${DOXYGEN_EXECUTABLE}" "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile.ilcpl"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" VERBATIM)
else()
  add_custom_target(ilcpl-doxygen
    COMMAND "${CMAKE_COMMAND}" -E echo "Install Doxygen and reconfigure to generate ILCPL documentation."
    COMMAND "${CMAKE_COMMAND}" -E false VERBATIM)
endif()

# The Markdown conversion runs only after the clean HTML/XML target succeeds.
if(DOXYGEN_FOUND AND Python3_Interpreter_FOUND)
  add_custom_target(ilcpl-doxygen-markdown
    COMMAND "${Python3_EXECUTABLE}" -B -S "${CMAKE_CURRENT_SOURCE_DIR}/tools/scripts/doxygen-markdown.py"
      --xml "${CMAKE_CURRENT_BINARY_DIR}/doxygen/xml"
      --output "${CMAKE_CURRENT_SOURCE_DIR}/docs/api"
      --source-root "${CMAKE_CURRENT_SOURCE_DIR}"
    DEPENDS ilcpl-doxygen VERBATIM)
else()
  add_custom_target(ilcpl-doxygen-markdown
    COMMAND "${CMAKE_COMMAND}" -E echo "Install Doxygen and Python 3 and reconfigure to generate ILCPL Markdown."
    COMMAND "${CMAKE_COMMAND}" -E false VERBATIM)
endif()

# Use unprefixed aliases only when ILCPL owns the top-level build. Embedded
# builds keep their prefixed targets so the host can choose dependencies.
if(ilcpl_standalone)
  foreach(target format format-check doxygen doxygen-markdown)
    add_custom_target(${target} DEPENDS ilcpl-${target})
  endforeach()
endif()
