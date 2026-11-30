# Optional API/source reference generation. Doxygen never participates in the
# ordinary build or test graph.
find_package(Doxygen QUIET)
if(DOXYGEN_FOUND)
  add_custom_target(doxygen
    COMMAND "${DOXYGEN_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile"
      "-DOUTPUT_DIRECTORY=${CMAKE_CURRENT_BINARY_DIR}/doxygen"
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
