# Exception migration sprint 05 — December 14, 2026

Baseline: `90a7c560` (sprint 04 main bundle). Requested scope: implement the
approved propagation macro everywhere return-mode scopes are used, then at
least four additional substantive migration commits. No remote push.

## Implementation checkpoints

| Commit | Scope |
| --- | --- |
| `e2a62c79` | Adopt `LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE`, eliminate disabled mode storage and scope class, convert the only previous return-mode guard call site, and qualify scope behavior. Direct guards remaining in tests deliberately select throwing mode or invalid modes. |
| `50a816b2` | Extract the direct-object identity bindings into a narrow header; result-first validation and source-site optional binding, with RAII rollback rather than catch/rethrow. Options/context expose checked bindings; old callers temporarily adapt. |
| `f63aaf9d` | Check asset context mode/ceiling, transition, freezing and catalog bindings before state mutation; use the same checks for active operation state. |
| `18fe0414` | Result-first text grammar validation, nested value/document/sequence execution contexts, structural tree claims, and typed Binary recovery notification. Remaining legacy session hooks and class-only batch are guarded, not migrated. |
| `41c718d1` | Checked transaction setup and scoped result-owned asset reads; RAII closes the active-read state on rejected preparation or foreign exception; synchronous result-returning preparation callback with explicit diagnostic context. Existing document readers share the setup. |

Five implementation commits (the requested macro plus four additional commits),
14 distinct files changed, +775/-139 lines before the documentation checkpoint.

## Qualification

- Macro: all 48 regression/invariant invocations pass on GCC 14 and Clang 17,
  in optional exceptions enabled, compiler exceptions available but optional API
  and RTTI disabled, and compiler exceptions plus RTTI disabled configurations.
  Checks include complete absence of the guard type, single/zero argument
  evaluation, nested scopes, diagnostic retention, unwinding and invalid mode
  safeguards.
- Each of the four follow-on implementation commits passes its narrow suite
  in the same six strict compiler/mode combinations (24 suite invocations;
  not 24 unique individual tests). Context and asset transaction setup now
  compile and run without compiler exception or RTTI support.
- Combined Clang Release CMake qualification: all 24 selected CTest entries
  pass, including the existing asset, catalog, context, Binary compatibility
  authority and result-reader integration regressions (0.06 seconds test time,
  excluding compilation; not a full suite timing).
- ASan/UBSan: identity bindings and context/asset transaction tests pass in
  disabled compiler-feature configurations.
- Full umbrella header RTTI-disabled syntax probes pass with GCC and Clang.
  The full-core probe with exceptions and RTTI disabled still fails, now first
  in legacy Binary format adapters (`legacy_result_value` unavailable) rather
  than the previously blocking session/catalog/asset-context declarations.
- No complete external CI or Apple/MSVC qualification, pinned clang-format or
  Doxygen, SDK-enabled or private consumer integration. No measured CI speedup.
  Four lightweight test executables are added to existing jobs; no full job added.

## Inventory and limitations

The same lexical inventory used in the prior sprint counts 2,024 -> 2,006
explicit throw tokens, 81 -> 79 catch clauses, and 106 -> 131 `LO6RS_FAIL`
call sites (macro definitions excluded). Guarded legacy throws count; this is
not a measure of remaining mandatory dependencies or percentage completion.
The guarded graph boundary, schema and opaque session hooks still need actual
result-based virtual contracts. The class-only batch is not yet migrated.
Existing context/asset compatibility adapters still require compiler exceptions.
The new asset-read setup uses the existing copy-staged asset state, not the
planned parent/child overlay. `m_tryPrepareAssetRead` is transitional policy in
serialization options pending mapper ownership. The result-owned transaction
allocates a scope and must remain synchronous on the originating thread; the
legacy stack constructor avoids that allocation. Additional diagnostic frames
and large context results may affect cost; measure rather than assume.

Reflected `CError`, serialized snapshots and causes, full virtual `CType`
contracts and complete format dispatch remain the highest-priority blockers.
Do not treat conditional exclusion of old session hooks as their replacement.
Continue toward complete call chains; remove all temporary adapters when
migrated. Root/child mapper and block dispatch remain approved roadmap items.
Preserve application recovery authority and the pre-alpha clarity policy.
Request fresh owner CI logs when pushed; retain full CI time targets.
