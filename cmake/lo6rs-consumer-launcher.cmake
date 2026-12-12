# Preserve compiler launcher lists without flattening their semicolon-separated
# arguments in the consumer runner's execute_process command. This environment
# initializer applies to the fresh CMake tree, not to the installed interface.
function(lo6rs_forward_consumer_launcher)
  if(DEFINED COMPILER_LAUNCHER)
    set(ENV{CMAKE_CXX_COMPILER_LAUNCHER} "${COMPILER_LAUNCHER}")
  endif()
endfunction()

function(lo6rs_check_consumer_launcher build_dir)
  if(DEFINED COMPILER_LAUNCHER)
    load_cache("${build_dir}" READ_WITH_PREFIX consumer_ CMAKE_CXX_COMPILER_LAUNCHER)
    if(NOT "${consumer_CMAKE_CXX_COMPILER_LAUNCHER}" STREQUAL "${COMPILER_LAUNCHER}")
      message(FATAL_ERROR "Consumer compiler launcher mismatch: expected '${COMPILER_LAUNCHER}', got '${consumer_CMAKE_CXX_COMPILER_LAUNCHER}'")
    endif()
  endif()
endfunction()
