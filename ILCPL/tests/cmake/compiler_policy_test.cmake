# Exercise both flag extraction and real compiler warning severity. The fixture
# is isolated from public usage requirements and from the parent build cache.
cmake_minimum_required(VERSION 3.20)
include("${ILCPL_SOURCE}/cmake/compiler-policy.cmake")

# Simulate both single- and multi-config MSVC flags on every host. Preserve
# other options and cached values; never silently lose a normal runtime flag.
set(CMAKE_CXX_FLAGS "/DWIN32 /GR /EHsc /bigobj /EHs" CACHE STRING "test cache")
set(CMAKE_CONFIGURATION_TYPES Debug Release)
set(CMAKE_CXX_FLAGS_DEBUG "/Zi /Od /EHa /MDd")
set(CMAKE_CXX_FLAGS_RELEASE "/O2 /MD /DNDEBUG")
ilcpl_extract_msvc_runtime_options(options)
if(NOT options STREQUAL "/GR;/EHsc;/EHs;$<$<CONFIG:DEBUG>:/EHa>")
  message(FATAL_ERROR "Incorrect runtime option extraction: ${options}")
endif()
string(STRIP "${CMAKE_CXX_FLAGS}" stripped)
if(NOT stripped STREQUAL "/DWIN32 /bigobj" OR
   NOT CMAKE_CXX_FLAGS_DEBUG STREQUAL "/Zi /Od /MDd" OR
   NOT CMAKE_CXX_FLAGS_RELEASE STREQUAL "/O2 /MD /DNDEBUG")
  message(FATAL_ERROR "Other compiler flags were lost")
endif()
if(NOT "$CACHE{CMAKE_CXX_FLAGS}" STREQUAL "/DWIN32 /GR /EHsc /bigobj /EHs")
  message(FATAL_ERROR "Compiler flag extraction changed the cache")
endif()

# Check real diagnostic shapes separately from build outcome. An ABI note or
# CMake/package warning is not a C++ compiler warning.
foreach(log IN ITEMS
    "cl : command line  warning D9025: overriding '/EHs' with '/EHs-'"
    "C:/source/probe.cpp(4,2): warning C4996: deprecated"
    "probe.cpp:4:2: warning: unused variable [-Wunused-variable]"
    "clang++: warning: argument unused during compilation")
  ilcpl_find_compiler_warning("${log}" found)
  if(NOT found)
    message(FATAL_ERROR "Missed compiler diagnostic: ${log}")
  endif()
endforeach()
foreach(log IN ITEMS
    "probe.cpp:4:2: note: the ABI of passing union with 'long double' has changed in GCC 4.4"
    "CMake Warning at CMakeLists.txt:12 (message): package unavailable"
    "##[warning]lua@5.4 has been deprecated")
  ilcpl_find_compiler_warning("${log}" found)
  if(found)
    message(FATAL_ERROR "Misclassified non-compiler diagnostic: ${log}")
  endif()
endforeach()

# Configure a separate tiny C++ project with actual compiler and generator.
file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}/source")
file(WRITE "${WORK_DIR}/source/CMakeLists.txt" [=[
cmake_minimum_required(VERSION 3.20)
project(CompilerPolicyProbe LANGUAGES CXX)
include("${POLICY}")
if(MSVC)
  ilcpl_extract_msvc_runtime_options(normal_options)
endif()
add_executable(normal runtime.cpp)
add_executable(no_runtime runtime.cpp)
ilcpl_disable_runtime(no_runtime)
add_executable(lenient warning.cpp)
add_executable(strict warning.cpp)
if(MSVC)
  foreach(target normal lenient strict)
    target_compile_options(${target} PRIVATE ${normal_options})
  endforeach()
endif()
foreach(target normal no_runtime lenient strict)
  target_compile_features(${target} PRIVATE cxx_std_20)
endforeach()
ilcpl_enable_fatal_warnings(normal)
ilcpl_enable_fatal_warnings(no_runtime)
ilcpl_enable_fatal_warnings(strict)
]=])
file(WRITE "${WORK_DIR}/source/runtime.cpp" [=[
#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_exceptions) || defined(_CPPUNWIND) || defined(__cpp_rtti) || defined(_CPPRTTI)
#error "runtime must be disabled"
#endif
#else
#if !defined(__cpp_exceptions) && !defined(_CPPUNWIND)
#error "normal target must retain exception support"
#endif
#if !defined(__cpp_rtti) && !defined(_CPPRTTI)
#error "normal target must retain RTTI"
#endif
#endif
int main() { return 0; }
]=])
file(WRITE "${WORK_DIR}/source/warning.cpp" [=[
[[deprecated("ILCPL_WARNING_POLICY_PROBE")]] int old_function() { return 0; }
int main() { return old_function(); }
]=])
set(generator_args -G "${GENERATOR}")
if(GENERATOR_PLATFORM)
  list(APPEND generator_args -A "${GENERATOR_PLATFORM}")
endif()
if(GENERATOR_TOOLSET)
  list(APPEND generator_args -T "${GENERATOR_TOOLSET}")
endif()
if(NOT CONFIG)
  set(CONFIG Debug)
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -S "${WORK_DIR}/source" -B "${WORK_DIR}/build"
  ${generator_args} "-DCMAKE_CXX_COMPILER=${CXX_COMPILER}" "-DCMAKE_BUILD_TYPE=${CONFIG}"
  "-DPOLICY=${ILCPL_SOURCE}/cmake/compiler-policy.cmake"
  RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT status STREQUAL "0")
  message(FATAL_ERROR "Warning-policy configuration failed:\n${out}\n${err}")
endif()
function(build target expected)
  execute_process(COMMAND "${CMAKE_COMMAND}" --build "${WORK_DIR}/build" --config "${CONFIG}" --target ${target}
    RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(expected STREQUAL "clean")
    if(NOT status STREQUAL "0")
      message(FATAL_ERROR "Expected clean build of ${target}:\n${out}\n${err}")
    endif()
    ilcpl_require_clean_compiler_log("${out}\n${err}")
  elseif(expected STREQUAL "warning")
    if(NOT status STREQUAL "0" OR NOT "${out}\n${err}" MATCHES "ILCPL_WARNING_POLICY_PROBE")
      message(FATAL_ERROR "Expected nonfatal deprecation from ${target}:\n${out}\n${err}")
    endif()
  elseif(status STREQUAL "0" OR NOT "${out}\n${err}" MATCHES "ILCPL_WARNING_POLICY_PROBE")
    message(FATAL_ERROR "Expected fatal deprecation from ${target}:\n${out}\n${err}")
  endif()
endfunction()
build(normal clean)
build(no_runtime clean)
build(lenient warning)
build(strict error)
message(STATUS "ILCPL compiler policy PASS")
