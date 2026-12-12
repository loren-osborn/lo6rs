# Unit-test the failure classifier with synthetic compiler/linker transcripts.
include("${CMAKE_CURRENT_LIST_DIR}/failure_diagnostics.cmake")
function(check status log expected wanted)
  lo6rs_validate_failure("${status}" "${log}" "${expected}" actual)
  if(NOT actual STREQUAL wanted)
    message(FATAL_ERROR "diagnostic classification '${actual}', expected '${wanted}'")
  endif()
endfunction()

# Positive and negative outcomes include unrelated errors and process crashes.
check(1 "error: serializable property must implement both directions" "both directions" "")
check(1 "undefined reference to lo6rsMakeUnknown" "undefined reference" "")
check(0 "both directions" "both directions" "unexpected success")
check(1 "missing header" "both directions" "expected diagnostic absent")
check(1 "both directions\nclang frontend command failed with exit code 139" "both directions" "compiler crash or resource failure")
check(1 "both directions\nfatal error: Killed signal terminated program cc1plus" "both directions" "compiler crash or resource failure")
check("Segmentation fault" "both directions" "both directions" "build process did not exit normally")
# Policy rejection must name the intended invalid token, not merely report
# a compiler's parser recovery error. Use the registered expected expressions.
include("${CMAKE_CURRENT_LIST_DIR}/policy_diagnostics.cmake")
check(1 "error C2338: static_assert failed: '${lo6rs_boolean_policy_diagnostic} (expected required or fallback_allowed)'" "${lo6rs_boolean_policy_diagnostic}" "")
check(1 "error: static assertion failed: ${lo6rs_invalid_policy_diagnostic}" "${lo6rs_invalid_policy_diagnostic}" "")
check(1 "error: missing unrelated header" "${lo6rs_boolean_policy_diagnostic}" "expected diagnostic absent")
check(1 "error C1001: internal compiler error ${lo6rs_boolean_policy_diagnostic}" "${lo6rs_boolean_policy_diagnostic}" "compiler crash or resource failure")
check(1 "error: ${lo6rs_invalid_policy_diagnostic}" "${lo6rs_boolean_policy_diagnostic}" "expected diagnostic absent")
check(1 "error C2039: 'RuntimeOverride_true': is not a member" "${lo6rs_boolean_policy_diagnostic}" "expected diagnostic absent")
# Strict negative tests cannot pass because an unrelated warning was fatal.
set(STRICT_WARNINGS ON)
check(1 "probe.cpp(31,1): error C2338: static_assert failed: '${lo6rs_boolean_policy_diagnostic} (expected required or fallback_allowed)'" "${lo6rs_boolean_policy_diagnostic}" "")
check(1 "probe.cpp:31:1: error: static assertion failed: ${lo6rs_invalid_policy_diagnostic}" "${lo6rs_invalid_policy_diagnostic}" "")
# The exact MSVC recovery warning from CI remains forbidden, even when an
# intended policy diagnostic is also present.
check(1 "error: ${lo6rs_boolean_policy_diagnostic}\nprobe.cpp(31,1): warning C4183: 'LO6RS_DETAIL_RUNTIME_METHOD_true': missing return type" "${lo6rs_boolean_policy_diagnostic}" "compiler warning in strict negative build")
check(1 "error: intended rejection\nprobe.cpp:7:2: error: unused variable [-Werror=unused-variable]" "intended rejection" "compiler warning in strict negative build")
check(1 "error: intended rejection\nprobe.cpp:7:2: error: unused variable [-Werror,-Wunused-variable]" "intended rejection" "compiler warning in strict negative build")
check(1 "error: intended rejection\ncl : command line  warning D9025: overriding '/EHs' with '/EHs-'" "intended rejection" "compiler warning in strict negative build")
check(1 "error: intended rejection\nprobe.cpp(3): error C2220: the following warning is treated as an error" "intended rejection" "compiler warning in strict negative build")
check(1 "error: intended rejection\nprobe.cpp:5:2: warning: unused variable [-Wunused-variable]" "intended rejection" "compiler warning in strict negative build")
check(1 "error: intended rejection\nprobe.cpp:5:2: note: the ABI of passing union with 'long double' has changed in GCC 4.4" "intended rejection" "")
check(1 "error: intended rejection\nCMake Warning at CMakeLists.txt:2 (message):\n  optional package warning" "intended rejection" "")
set(STRICT_WARNINGS OFF)
check(1 "error: intended rejection\nprobe.cpp:5:2: warning: unused variable" "intended rejection" "")
message(STATUS "Negative build diagnostic classifier PASS")
