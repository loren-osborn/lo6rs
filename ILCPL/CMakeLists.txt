cmake_minimum_required(VERSION 3.20)
project(ILCPL VERSION 0.1.0 LANGUAGES CXX)

# A source consumer does not inherit the standalone project's test defaults.
set(ilcpl_standalone OFF)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  set(ilcpl_standalone ON)
  include(CTest)
endif()
option(ILCPL_BUILD_TESTS "Build ILCPL's own tests" ${ilcpl_standalone})

add_library(ilcpl INTERFACE)
add_library(ilcpl::core ALIAS ilcpl)
target_include_directories(ilcpl INTERFACE "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(ilcpl INTERFACE cxx_std_20)

# When embedded, the enclosing project is responsible for enabling CTest.
if(ILCPL_BUILD_TESTS AND (NOT ilcpl_standalone OR BUILD_TESTING))
  add_executable(ilcpl_project_smoke tests/project_smoke.cpp)
  target_link_libraries(ilcpl_project_smoke PRIVATE ilcpl::core)
  add_test(NAME ilcpl.project_smoke COMMAND ilcpl_project_smoke)
endif()
