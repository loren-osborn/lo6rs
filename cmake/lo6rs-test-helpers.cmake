# Reusable test registration helpers. Include before any test module.
# Warnings are private to project-owned tests, never consumer requirements.

# PRIVATE applies the flags only to the named target. MSVC uses its own
# warning syntax; GCC and Clang use the portable Unix-style spelling.
function(lo6rs_enable_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endfunction()

# CTest resolves an executable target in COMMAND to its configuration-specific
# path, which also works with Visual Studio and other multi-config generators.
function(lo6rs_test name source)
  add_executable(${name} ${source})
  target_link_libraries(${name} PRIVATE lo6rs)
  lo6rs_enable_warnings(${name})
  add_test(NAME ${name} COMMAND ${name})
endfunction()
# Batch scoped, independent behavioral cases to avoid repeated process startup.
# Opt into individual CTest names for focused debugging or process isolation.
option(LO6RS_ISOLATED_CONTRACTS "Register each behavioral contract as a separate CTest entry" OFF)
function(lo6rs_contract_suite suite)
  set(source "${CMAKE_CURRENT_SOURCE_DIR}/tests/contracts/${suite}.cpp")
  set(target lo6rs_contract_${suite})
  add_executable(${target} "${source}")
  target_link_libraries(${target} PRIVATE lo6rs)
  lo6rs_enable_warnings(${target})
  # The C++ registration macros are the source of truth for case names.
  # Reconfigure automatically when that file changes, including renames.
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
  file(READ "${source}" contents)
  # The literal newline anchors matching to the start of a source line.
  string(REGEX MATCHALL "
[ \t]*(LO6RS_TEST_CASE|LO6RS_TEST_FORMAT_CASE)[ \t]*\\([ \t]*[A-Za-z0-9_]+[ \t]*," cases "${contents}")
  set(batch)
  foreach(line IN LISTS cases)
    string(STRIP "${line}" line)
    string(REGEX REPLACE "^(LO6RS_TEST_CASE|LO6RS_TEST_FORMAT_CASE)[ \t]*\\([ \t]*([A-Za-z0-9_]+)[ \t]*,.*" "\\2" name "${line}")
    # Format cases expand into three stable test arguments; batching affects
    # only the number of CTest processes, not which cases run.
    if(line MATCHES "^LO6RS_TEST_FORMAT_CASE")
      foreach(format text binary wire)
        if(LO6RS_ISOLATED_CONTRACTS)
          add_test(NAME contract.${suite}.${name}.${format} COMMAND ${target} ${name}.${format})
        endif()
        list(APPEND batch ${name}.${format})
      endforeach()
    else()
      if(LO6RS_ISOLATED_CONTRACTS)
        add_test(NAME contract.${suite}.${name} COMMAND ${target} ${name})
      endif()
      list(APPEND batch ${name})
    endif()
  endforeach()
  if(NOT LO6RS_ISOLATED_CONTRACTS)
    add_test(NAME contract.${suite} COMMAND ${target} ${batch})
  endif()
endfunction()

# Build each header in its own translation unit, including it twice to expose
# missing include guards and accidental transitive dependencies. A guard can
# poison the configured-format include; a check can require incomplete types.
# The caller supplies the existing output path so the generated file inventory
# and compiler commands remain stable. Quoted arguments preserve C++ semicolons.
function(lo6rs_header_probe target probe header guard check)
  file(GENERATE OUTPUT "${probe}" CONTENT
    "${guard}#include <${header}>\n#include <${header}>\n${check}")
  target_sources(${target} PRIVATE "${probe}")
endfunction()

# Strict builds also enable compiler-specific control-flow diagnostics. In particular,
# do not propagate this option through any INTERFACE library.
function(lo6rs_enable_fatal_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /WX)
  elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(${target} PRIVATE -Werror -Wswitch-unreachable
      -Wduplicated-cond -Wduplicated-branches -Wlogical-op)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(${target} PRIVATE -Werror -Wunreachable-code-aggressive)
  else()
    message(FATAL_ERROR "LO6RS_WARNINGS_AS_ERRORS: unsupported compiler ${CMAKE_CXX_COMPILER_ID}")
  endif()
endfunction()
