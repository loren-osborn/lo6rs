# Classification separate from invocation so the negative-test harness can be
# tested without actually crashing a compiler.
function(lo6rs_validate_failure status log expected reason)
  # Check fatal infrastructure errors before accepting a matching diagnostic.
  if("${status}" STREQUAL "0")
    set(result "unexpected success")
  elseif("${log}" MATCHES "[Ii]nternal compiler error|[Cc]lang frontend command failed|[Ss]egmentation fault|PLEASE submit a bug report|[Kk]illed signal|fatal error: Killed|[Cc]ompiler crash|fatal error C1001")
    set(result "compiler crash or resource failure")
  elseif(NOT "${status}" MATCHES "^[0-9]+$")
    set(result "build process did not exit normally")
  elseif(NOT "${log}" MATCHES "${expected}")
    set(result "expected diagnostic absent")
  else()
    set(result "")
  endif()
  set(${reason} "${result}" PARENT_SCOPE)
endfunction()
