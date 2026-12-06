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
# Exercise the actual MSVC diagnostic spellings from CI, using the same
# expected expressions as the registered compile contracts.
include("${CMAKE_CURRENT_LIST_DIR}/policy_diagnostics.cmake")
check(1 "error C7510: 'LO6RS_DETAIL_RUNTIME_METHOD_true': use of dependent type name" "${lo6rs_boolean_policy_diagnostic}" "")
check(1 "error C7510: 'LO6RS_DETAIL_RUNTIME_METHOD_unknown_policy': use of dependent type name" "${lo6rs_invalid_policy_diagnostic}" "")
check(1 "error C2039: 'RuntimeOverride_true': is not a member" "${lo6rs_boolean_policy_diagnostic}" "")
check(1 "error: missing unrelated header" "${lo6rs_boolean_policy_diagnostic}" "expected diagnostic absent")
check(1 "error C1001: internal compiler error LO6RS_DETAIL_RUNTIME_METHOD_true" "${lo6rs_boolean_policy_diagnostic}" "compiler crash or resource failure")
check(1 "error C7510: 'LO6RS_DETAIL_RUNTIME_METHOD_unknown_policy'" "${lo6rs_boolean_policy_diagnostic}" "expected diagnostic absent")
message(STATUS "Negative build diagnostic classifier PASS")
