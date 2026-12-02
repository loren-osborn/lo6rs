# Different compiler macro traces name either the invalid policy constant or
# its token-pasted runtime override macro. Match the offending token itself.
set(lo6rs_boolean_policy_diagnostic "RuntimeOverride_true|LO6RS_DETAIL_RUNTIME_METHOD_true")
set(lo6rs_invalid_policy_diagnostic "RuntimeOverride_unknown_policy|LO6RS_DETAIL_RUNTIME_METHOD_unknown_policy")
