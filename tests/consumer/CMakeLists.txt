cmake_minimum_required(VERSION 3.20)
project(lo6rs_consumer LANGUAGES CXX)

# This project sees only the installed package; no source-tree include paths.
find_package(lo6rs 0.1 CONFIG REQUIRED)
if(NOT TARGET ilcpl::core)
  message(FATAL_ERROR "The installed LO6RS package must resolve its bundled ILCPL core")
endif()
if(EXPECT_ANY_BACKEND)
  get_target_property(any_definitions lo6rs::core INTERFACE_COMPILE_DEFINITIONS)
  if(EXPECT_ANY_BACKEND STREQUAL "BOOST")
    set(expected_definition LO6RS_USE_BOOST_ANY=1)
  else()
    set(expected_definition LO6RS_USE_BOOST_ANY=0)
  endif()
  if(NOT expected_definition IN_LIST any_definitions)
    message(FATAL_ERROR "Core target did not propagate the expected any backend: ${any_definitions}")
  endif()
endif()
# Neither installed nor source targets may export strict developer flags.
foreach(core lo6rs::core ilcpl::core)
  get_target_property(options ${core} INTERFACE_COMPILE_OPTIONS)
  if(options MATCHES "(^|[;:])(-Werror|/WX|-Wunreachable-code-aggressive|-Wswitch-unreachable|-Wduplicated-cond|-Wduplicated-branches|-Wlogical-op)([;>]|$)")
    message(FATAL_ERROR "Developer warning policy leaked through ${core}: ${options}")
  endif()
endforeach()
# Test-owned strict policy; exported library targets must not impose it.
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/lo6rs-test-helpers.cmake")
add_executable(consumer main.cpp stream.cpp binary.cpp serialization.cpp reflection.cpp editor.cpp tree.cpp)
target_link_libraries(consumer PRIVATE lo6rs::core)
enable_testing()
add_test(NAME consumer_roundtrip COMMAND consumer)

# Exercise the public any interface using only the consumer target's settings.
add_executable(consumer_any ../memory/any.cpp)
target_link_libraries(consumer_any PRIVATE lo6rs::core)
add_test(NAME consumer_any COMMAND consumer_any)

# Reuse the neutral-boundary contract against installed headers only. The
# application supplies its allocator and schema just like a source consumer.
add_executable(consumer_native_boundary ../native_boundary.cpp
  ../memory/default.cpp ../metadata_contract/empty.cpp)
target_link_libraries(consumer_native_boundary PRIVATE lo6rs::core)
add_test(NAME consumer_native_boundary COMMAND consumer_native_boundary)

if(STRICT_WARNINGS)
  foreach(target consumer consumer_any consumer_native_boundary)
    lo6rs_enable_fatal_warnings(${target})
  endforeach()
endif()
