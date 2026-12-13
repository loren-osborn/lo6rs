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
  # These deliberately isolated translation units must never inherit a PCH,
  # even if the behavioral sources in the same executable are eligible.
  set_source_files_properties("${probe}" PROPERTIES
    LO6RS_INDEPENDENT_HEADER_PROBE ON SKIP_PRECOMPILE_HEADERS ON
    SKIP_UNITY_BUILD_INCLUSION ON)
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

# Compare targets after all target-local configuration is known. Be deliberately conservative: an
# adapter, a custom format, sanitizer flags, or a different ABI may change
# inline definitions or code generation. The final directory-wide strict
# warning pass applies equally to the provider and its consumers.
function(lo6rs_same_test_compile_context target provider output)
  set(${output} OFF PARENT_SCOPE)
  foreach(prop LINK_LIBRARIES COMPILE_DEFINITIONS COMPILE_OPTIONS
      COMPILE_FEATURES COMPILE_FLAGS INCLUDE_DIRECTORIES SYSTEM_INCLUDE_DIRECTORIES
      CXX_STANDARD CXX_STANDARD_REQUIRED CXX_EXTENSIONS MSVC_RUNTIME_LIBRARY
      MSVC_DEBUG_INFORMATION_FORMAT INTERPROCEDURAL_OPTIMIZATION
      PRECOMPILE_HEADERS PRECOMPILE_HEADERS_REUSE_FROM DISABLE_PRECOMPILE_HEADERS
      CXX_COMPILER_LAUNCHER CXX_VISIBILITY_PRESET VISIBILITY_INLINES_HIDDEN
      CXX_CLANG_TIDY CXX_CPPCHECK CXX_INCLUDE_WHAT_YOU_USE)
    get_property(actual TARGET ${target} PROPERTY ${prop})
    get_property(expected TARGET ${provider} PROPERTY ${prop})
    if(NOT "${actual}" STREQUAL "${expected}")
      return()
    endif()
  endforeach()
  # Configuration-specific IPO can override the generic property.
  foreach(config IN LISTS CMAKE_CONFIGURATION_TYPES CMAKE_BUILD_TYPE)
    string(TOUPPER "${config}" config_upper)
    get_property(actual TARGET ${target} PROPERTY INTERPROCEDURAL_OPTIMIZATION_${config_upper})
    get_property(expected TARGET ${provider} PROPERTY INTERPROCEDURAL_OPTIMIZATION_${config_upper})
    if(NOT "${actual}" STREQUAL "${expected}")
      return()
    endif()
  endforeach()
  # Executables and object libraries can use different PIE/PIC flags.
  get_property(pic TARGET ${target} PROPERTY POSITION_INDEPENDENT_CODE)
  get_property(provider_pic TARGET ${provider} PROPERTY POSITION_INDEPENDENT_CODE)
  if(pic OR provider_pic)
    return()
  endif()
  set(${output} ON PARENT_SCOPE)
endfunction()

# Select an explicitly configured object provider, or retain per-target
# compilation. Each group has its own complete target compile context.
function(lo6rs_select_test_allocator target output)
  set(${output} "" PARENT_SCOPE)
  if(NOT LO6RS_REUSE_TEST_ALLOCATOR)
    return()
  endif()
  foreach(provider lo6rs_memory_default_provider lo6rs_memory_merge_text_provider
      lo6rs_memory_consolidated_provider)
    if(TARGET ${provider})
      lo6rs_same_test_compile_context(${target} ${provider} matching)
      if(matching)
        set(${output} ${provider} PARENT_SCOPE)
        return()
      endif()
    endif()
  endforeach()
endfunction()

# PCH is safe only for explicitly selected test TUs that already include the
# exact same umbrella first. Do not force it into a narrow header probe or a
# source that establishes its own macros before including the library.
function(lo6rs_test_sources_use_umbrella_first target output)
  set(${output} OFF PARENT_SCOPE)
  get_target_property(sources ${target} SOURCES)
  set(found_source OFF)
  foreach(source IN LISTS sources)
    if(source MATCHES "^\\$<TARGET_OBJECTS:[^>]+>$")
      continue() # These objects have their own independent compilation.
    endif()
    if(source MATCHES "\\$<")
      return()
    endif()
    get_filename_component(path "${source}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    get_source_file_property(generated "${path}" GENERATED)
    get_source_file_property(probe "${path}" LO6RS_INDEPENDENT_HEADER_PROBE)
    get_source_file_property(skip "${path}" SKIP_PRECOMPILE_HEADERS)
    if(probe)
      if(NOT skip)
        return() # Only the explicit registration helper may mark a probe.
      endif()
      continue()
    endif()
    if(generated OR NOT EXISTS "${path}" OR NOT path MATCHES "\\.cpp$")
      return()
    endif()
    # Recheck when a source edit changes its first include or macro ordering.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
    file(READ "${path}" prefix LIMIT 128)
    if(NOT prefix MATCHES "^#include <lo6rs/lo6rs\\.hpp>[\r\n]")
      return()
    endif()
    foreach(prop COMPILE_DEFINITIONS COMPILE_OPTIONS COMPILE_FLAGS INCLUDE_DIRECTORIES
        SKIP_PRECOMPILE_HEADERS)
      get_source_file_property(value "${path}" ${prop})
      if(NOT value STREQUAL "NOTFOUND" AND NOT "${value}" STREQUAL "")
        return()
      endif()
    endforeach()
    set(found_source ON)
  endforeach()
  set(${output} ${found_source} PARENT_SCOPE)
endfunction()

# A multi-TU suite may precompile its own fixture, but only if every ordinary
# source already starts with that exact local header. Keep the lightweight
# driver, allocator provider and independent header probes unprecompiled.
# Validate the complete source list before changing any source properties.
function(lo6rs_fixture_pch_sources target fixture driver allocator output)
  set(${output} OFF PARENT_SCOPE)
  get_filename_component(fixture "${fixture}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
  get_filename_component(driver "${driver}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
  get_filename_component(allocator "${allocator}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
  if(NOT EXISTS "${fixture}")
    return()
  endif()
  get_filename_component(fixture_dir "${fixture}" DIRECTORY)
  get_filename_component(fixture_name "${fixture}" NAME)
  get_target_property(sources ${target} SOURCES)
  set(excluded)
  set(count 0)
  set(found_driver OFF)
  foreach(source IN LISTS sources)
    if(source MATCHES "^\\$<TARGET_OBJECTS:[^>]+>$")
      continue()
    endif()
    if(source MATCHES "\\$<")
      return()
    endif()
    get_filename_component(path "${source}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    get_source_file_property(probe "${path}" LO6RS_INDEPENDENT_HEADER_PROBE)
    get_source_file_property(skip "${path}" SKIP_PRECOMPILE_HEADERS)
    if(probe)
      if(NOT skip)
        return()
      endif()
      continue()
    endif()
    if(path STREQUAL driver OR path STREQUAL allocator)
      list(APPEND excluded "${path}")
      if(path STREQUAL driver)
        set(found_driver ON)
      endif()
      continue()
    endif()
    get_source_file_property(generated "${path}" GENERATED)
    get_filename_component(source_dir "${path}" DIRECTORY)
    if(generated OR NOT EXISTS "${path}" OR NOT path MATCHES "\\.cpp$"
        OR NOT source_dir STREQUAL fixture_dir)
      return()
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
    file(READ "${path}" prefix LIMIT 128)
    string(REPLACE "\r\n" "\n" prefix "${prefix}")
    string(FIND "${prefix}" "#include \"${fixture_name}\"\n" first_include)
    if(NOT first_include EQUAL 0)
      return()
    endif()
    foreach(prop COMPILE_DEFINITIONS COMPILE_OPTIONS COMPILE_FLAGS INCLUDE_DIRECTORIES
        SKIP_PRECOMPILE_HEADERS)
      get_source_file_property(value "${path}" ${prop})
      if(NOT value STREQUAL "NOTFOUND" AND NOT "${value}" STREQUAL "")
        return()
      endif()
    endforeach()
    math(EXPR count "${count} + 1")
  endforeach()
  # At least three expensive sources are needed to amortize the PCH; the
  # explicitly named driver must still be present in this executable.
  if(count LESS 3 OR NOT found_driver)
    return()
  endif()
  set_source_files_properties(${excluded} PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
  set(${output} ON PARENT_SCOPE)
endfunction()

# Group only explicitly reviewed, target-owned behavioral sources that begin
# with the same fixture. GROUP mode leaves every unlisted source independent.
# Validate the full list before changing any properties; source-level flags,
# earlier macros and generated probes must never be hidden by another source.
function(lo6rs_fixture_unity_sources target fixture batch output)
  set(${output} OFF PARENT_SCOPE)
  if(NOT batch MATCHES "^(2|3|4|5|6|7|8|9|10|11|12|13|14|15|16)$")
    return()
  endif()
  get_filename_component(fixture_dir "${fixture}" DIRECTORY)
  get_filename_component(fixture_name "${fixture}" NAME)
  if(NOT EXISTS "${fixture}")
    return()
  endif()
  get_target_property(target_sources ${target} SOURCES)
  set(owned_sources)
  foreach(source IN LISTS target_sources)
    if(NOT source MATCHES "\\$<")
      get_filename_component(path "${source}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
      list(APPEND owned_sources "${path}")
    endif()
  endforeach()
  set(reviewed)
  foreach(source IN LISTS ARGN)
    get_filename_component(path "${source}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    get_filename_component(source_dir "${path}" DIRECTORY)
    get_filename_component(source_name "${path}" NAME)
    if(NOT path IN_LIST owned_sources OR path IN_LIST reviewed OR NOT EXISTS "${path}"
        OR NOT source_dir STREQUAL fixture_dir OR source_name STREQUAL "fixture.cpp"
        OR NOT path MATCHES "\\.cpp$")
      return()
    endif()
    foreach(prop GENERATED LO6RS_INDEPENDENT_HEADER_PROBE SKIP_UNITY_BUILD_INCLUSION
        SKIP_PRECOMPILE_HEADERS)
      get_source_file_property(value "${path}" ${prop})
      if(value)
        return()
      endif()
    endforeach()
    foreach(prop COMPILE_DEFINITIONS COMPILE_OPTIONS COMPILE_FLAGS INCLUDE_DIRECTORIES)
      get_source_file_property(value "${path}" ${prop})
      if(NOT value STREQUAL "NOTFOUND" AND NOT "${value}" STREQUAL "")
        return()
      endif()
    endforeach()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
    file(READ "${path}" prefix LIMIT 128)
    string(REPLACE "\r\n" "\n" prefix "${prefix}")
    string(FIND "${prefix}" "#include \"${fixture_name}\"\n" first_include)
    if(NOT first_include EQUAL 0)
      return()
    endif()
    list(APPEND reviewed "${path}")
  endforeach()
  list(LENGTH reviewed count)
  if(count LESS 2)
    return()
  endif()
  set(index 0)
  foreach(path IN LISTS reviewed)
    math(EXPR group "${index} / ${batch}")
    set_source_files_properties("${path}" PROPERTIES UNITY_GROUP "fixture_${group}")
    math(EXPR index "${index} + 1")
  endforeach()
  set_target_properties(${target} PROPERTIES UNITY_BUILD ON UNITY_BUILD_MODE GROUP)
  set(${output} ON PARENT_SCOPE)
endfunction()

# Compile rejection targets have no native link step and only one source.
# Keep all other negative builds exclusive, including embedded host builds.
function(lo6rs_negative_compile_can_overlap kind source_count generator standalone enabled output)
  set(overlap OFF)
  if(enabled AND standalone AND kind STREQUAL "compile"
      AND source_count EQUAL 1 AND generator STREQUAL "Ninja")
    set(overlap ON)
  endif()
  set(${output} ${overlap} PARENT_SCOPE)
endfunction()

function(lo6rs_schedule_negative_test name overlap)
  if(overlap)
    set_tests_properties(${name} PROPERTIES RESOURCE_LOCK lo6rs_main_native_build PROCESSORS 1)
  else()
    set_tests_properties(${name} PROPERTIES RUN_SERIAL TRUE)
  endif()
endfunction()
