# Share the explicit policy validation diagnostics between compile contracts
# and the failure-classifier unit test. No compiler-specific recovery errors
# or warnings are needed to identify the rejected policy.
set(lo6rs_boolean_policy_diagnostic "invalid generated runtime override policy: true")
set(lo6rs_invalid_policy_diagnostic "invalid generated runtime override policy: unknown_policy")
