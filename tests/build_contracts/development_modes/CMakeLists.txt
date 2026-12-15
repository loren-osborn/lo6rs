cmake_minimum_required(VERSION 3.20)
project(development_modes LANGUAGES CXX)
set(lo6rs_standalone ON)
include("${LO6RS_SOURCE}/cmake/lo6rs-development-modes.cmake")
add_executable(mode "${LO6RS_SOURCE}/tests/development_features.cpp")
target_include_directories(mode PRIVATE "${LO6RS_SOURCE}/include")
target_compile_features(mode PRIVATE cxx_std_20)
target_compile_definitions(mode PRIVATE "EXPECT_RTTI=$<BOOL:${LO6RS_COMPILER_RTTI}>"
  "EXPECT_EXCEPTIONS=$<BOOL:${LO6RS_COMPILER_EXCEPTIONS}>"
  "EXPECT_WRAPPERS=$<BOOL:${LO6RS_NATIVE_EXCEPTION_PROPAGATION}>")
lo6rs_record_build_identity()
lo6rs_normalize_development_flags()
lo6rs_apply_development_modes()
