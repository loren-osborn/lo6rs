# Check the complete captured build log after a successful strict build.
cmake_minimum_required(VERSION 3.20)
if(NOT DEFINED LOG OR NOT EXISTS "${LOG}")
  message(FATAL_ERROR "Missing compiler build log: ${LOG}")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/lo6rs-compiler-diagnostics.cmake")
file(READ "${LOG}" contents)
lo6rs_require_clean_compiler_log("${contents}")
message(STATUS "Compiler warning log check passed")
