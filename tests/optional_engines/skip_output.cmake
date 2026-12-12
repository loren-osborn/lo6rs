# Extract the output of a named skip test from a verbose CTest batch. Only
# numbered output lines count; a hint from another test or its displayed
# command must not satisfy the assertion. Return empty for a missing marker.
function(lo6rs_skip_output output name result)
  string(REGEX MATCH "(^|\n)([0-9]+): LO6RS_SKIP: ${name} requires unavailable scripting adapters\\." marker "${output}")
  if(NOT marker)
    set(${result} "" PARENT_SCOPE)
    return()
  endif()
  set(test_number "${CMAKE_MATCH_2}")
  string(FIND "${output}" "${marker}" start)
  string(SUBSTRING "${output}" ${start} -1 tail)
  string(REGEX MATCHALL "(^|\n)${test_number}: [^\n]*" lines "${tail}")
  set(${result} "${lines}" PARENT_SCOPE)
endfunction()
