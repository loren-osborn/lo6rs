# Exception migration sprint 12 — December 14, 2026

Baseline: sprint 11 `b04351263f3b0c96bb4e7b7f597289256aed8868`.
Resume mandatory exception removal after the reflected diagnostic bootstrap.
Preserve the original roadmap and consumer requirements. No remote push.

## Implementation checkpoints

| Commit | Scope |
| --- | --- |
| `214055cf` | Semantic fixed reflected arrays with safe native replacement and staged result reads. |
| `c200d396` | Native CProperty result storage lookup, snapshot copy, validation, assignment and restoration; managed setter and independent constraint result callback registration. |
| `be620ec3` | Staged native object assignment and validation failures reach rollback as results; remove intermediate throw adapters from the apply/rollback phase. |

## Scope and contract choices

- `CArrayType` opts into the virtual result contract for supported semantic
  elements only when native replacement is allowed and nonthrowing. It reads
  exact cardinality, stages individual elements and validates before live
  replacement; zero-length and nested arrays are supported. Existing direct
  native and format capability checks still apply. Nonmigrated element types,
  custom replacement hooks and allocator-sensitive storage keep their prior
  per-element behavior. The typed legacy helper `nativeReadDefault` used by
  other descriptors is not itself migrated by this change.
- Writable native properties with result-capable descriptors and no legacy-only
  callbacks implement checked owner/address, copy, validate, assign and restore.
  Wrong-owner and boxed-storage failures report typed error codes. Managed
  setters may accept `(Owner&, const T&, CCallStackDebugContext&)` and independent
  constraints `(const T&, CCallStackDebugContext&)`, both returning
  `CType::OperationResult`. Registration accepts the existing legacy signatures
  as well. The descriptor is validated before managed setter invocation, and
  independent constraints remain independent of reusable descriptors. Legacy
  property methods delegate where supported. The direct typed `set` method
  still has a legacy boundary; legacy-only callbacks are not counted as result
  operations. `CType::validateBoxedImpl` is an additional virtual operation
  used by migrated descriptors and setters. Read-only/runtime slots remain
  outside the new property contract.
- Copying actual native storage for snapshots and restoring it must not
  semantically revalidate an already-invalid old value. Managed restoration
  still invokes the setter, preserving its ownership contract; it can fail.
  The managed callback is responsible for the effects of its own operation.
- Staged native assignments in the existing object reader now return the
  operation status and share one active diagnostic context. Recovery paths
  staging native values use the same operation. Result failure in apply or
  final property validation goes to a shared rollback routine without
  throwing; restoration of result-capable snapshots also uses the result
  contract. If rollback succeeds, the existing outer legacy interface adapts
  the primary failure; if rollback fails, its message is reported with the
  primary result diagnostic as cause. A separate structured identity for the
  restoration error is not yet preserved in that aggregate. Legacy callback
  exceptions remain handled by the existing catch boundary. Restore failure
  can leave partial changes and is not represented as a successful transaction.
- The reader remains a legacy public interface: parse/field decoding, snapshot
  capture, custom staging, translated objects, unknown/dynamic data and
  finalization still contain legacy calls. Full reflected operations and
  compiler-exception-disabled builds remain incomplete. No legacy caller
  is simply excluded to make a no-exceptions compile appear successful.
- No changes to the sprint 11 reflected diagnostic hierarchy or provider
  bootstrap. New property callback storage, virtual operation and staged
  result closures have unmeasured memory/build/runtime consequences. No new
  test executable, full CI job or benchmark is introduced.

## Qualification

All results are targeted local checks. Logs and reproduction commands are
included in the verification archive. Strict standalone C++20 uses `-O0
-Wall -Wextra -Wpedantic -Werror`; reflection builds exercise optional
exception API enabled and passive API-disabled modes, both RTTI off.
Clang Release CMake additionally enables the project's warning-as-error
policy and disables optional SDKs and examples. The repeated tests below
are invocations, not distinct suites.

- Fixed arrays: GCC 14 and Clang 17, 4/4 strict reflection-value tests;
  3/3 selected CTest entries (reflected array layout, reflection value only,
  contextual sequence). Tests cover nested/empty arrays, exact cardinality,
  limits, semantic failures, truncation, bytes and unchanged destination.
- Native property policies: 4/4 strict GCC/Clang property-constraint
  invocations; 5/5 Clang Release CTest entries (property constraints, graph
  rollback, reflected array layout, error reflection and editor transactions).
  Tests cover native owner and boxed mismatch, independent constraints,
  setter semantic validation, old invalid-value restoration, callback failure,
  legacy typed set, source-site typed throwing and real reflected object
  rollback. One initial parallel GCC build was killed by the 4 GiB container
  memory limit; a rerun passed. The failed build log is retained. No source
  fix was necessary for the rerun and no CI speedup is inferred.
- Transaction: 4/4 strict GCC/Clang reflection invocations and 4/4 selected Clang Release CTest entries (property constraints, graph rollback, error reflection, editor transactions). New tests force native setter
  rejection and rollback failure, check the primary error/captured property
  frame, and verify that preceding snapshots were restored.
- Final narrow provider-free `result_read` tests: 6/6 GCC/Clang invocations,
  enabled, passive and actual compiler-exceptions/RTTI disabled.
- Final Clang ASan/UBSan provider-free disabled result suite: passed.
  Full umbrella strict `-fno-rtti` syntax passed; strict `-fno-exceptions
  -fno-rtti` still fails first in `formats/legacy_text.hpp` because
  `legacy_result_value` is not available. That is a known remaining migration
  boundary, not a regression claimed fixed by this sprint.
- Full external CI, Apple/MSVC, pinned clang-format and Doxygen, optional
  SDKs, LTO and ZaxReadTest remain unqualified. No measured CI speedup.

## Next engineering priorities

1. Move complete object transaction parsing, staged decoding and snapshot
   capture to result operations; include custom/translation/recovery/unknown
   and dynamic paths and publication. Remove adapters as consumers migrate,
   rather than creating more parallel convenience entry points.
2. Finish remaining semantic descriptor families and their direct/boxed/owned
   lifetime contracts: strings, enumerations, variants, associative containers,
   reference and list descriptors, custom or allocator-sensitive arrays, and
   runtime-defined slots. Continue editor and native invocation migration
   through those actual operations.
3. Resolve remaining erased generic/tree/graph and legacy Text facade compile
   blockers in dependency order. Preserve reflected diagnostics and provider
   independence. Establish full compiler-exception-disabled compilation with
   no excluded capabilities, followed by full external qualification.
4. Evaluate actual CI logs against existing performance targets when supplied.
   Preserve all R01–R25 requirements and private acceptance coverage.
