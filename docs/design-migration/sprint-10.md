# Exception migration sprint 10 — December 14, 2026

Baseline `73f97d4a78d45d4622c8cce9b40fe9825f82d739`, independently cloned
from the complete sprint 09 bundle. Verified exact main HEAD, complete history,
`git fsck --full` and sprint 08 ancestry. No remote push. This sprint moves
beyond physical collection framing into ordinary reflected fields and the
first result-native semantic CType call chains.

## Implementation checkpoints

| Commit | Scope |
| --- | --- |
| `bdcd401b` | Shared native Text/LegacyText object and preserved field grammar; legacy facades delegate. |
| `e522f078` | Erased ordinary field/retained-layout result table and reflected consumer integration; legacy custom grammar preserved. |
| `acda9344` | Initial virtual CType result operations, explicit scalar opt-in, configured payload dispatch and reflected field integration. |
| `3d4b5c2c` | Semantic nested vector/optional result operations, recursive descriptor validation and staging with the destination vector allocator. |

Four implementation commits, 20 distinct source/test/build files, +1498/-172
lines before this documentation checkpoint. No new test executable or full CI
job. Four generated mode-specific header probe TUs added to existing targets.

## Behavior and boundaries

- `CNativeTextFields<Legacy>` supplies native object/field framing, header
  parsing and validation, and retained-layout grammar. The result paths check
  bounds, preserve field spelling and configured Text syntax, and reject an
  invalid preserved header before emitting it. Packed Binary/Wire field
  boundaries are physically empty. The old Text facades adapt these results.
- `CFieldResultCodec` contains eight required ordinary framing callbacks and
  optional named/preserved header and retained-layout hooks. `format<F>()`
  installs native tables only for exact built-ins; custom definitions may
  explicitly provide `fieldResultCodec()`. Tables are borrowed, with valid
  callbacks required for their lifetime. A changed copied format descriptor
  must replace or clear its stale result table. Existing reflected consumers
  route supported field framing/replay through results; legacy-only formats
  retain their grammar. The full erased format contract is not migrated.
- `CType` now has virtual result operations for validation, copying, explicit
  owned construction, assignment, restoration, replacement precheck,
  read-default, staged read-value, read and write. Unsupported implementations
  report a source-site error. Explicit opt-in queries distinguish semantic
  value operations from format/context-specific I/O. Native scalar dispatch
  uses configured result codecs, not implicit legacy invocation. Plain,
  bounded and explicitly defaulted native scalar descriptors opt in; a custom
  descriptor based on the same native storage does not opt in automatically.
- Native scalar operations diagnose null storage, incompatible boxed types
  and semantic range violations. Correct live storage/type/alignment, or
  suitable uninitialized storage for construction, remains the caller's
  contract. The read-default operation reads a validated replacement, not
  the semantic default. Assignment validates; restoration may preserve a
  previously invalid native representation. Legacy catches for range and
  boxed-type errors are preserved in the temporary compatibility adapter.
- Supported reflected sequences and optionals traverse their actual element
  descriptors through the result virtual interface, with recursive
  validation, collection/depth bounds and indexed diagnostic frames. The
  supported storage families are non-bool vectors and optionals with migrated
  scalar leaves (including nested supported containers), with the existing
  stateless/PMR vector allocator eligibility. Direct vector reads stage using
  the destination allocator and swap only after successful complete framing
  and validation. Boxed PMR vector copies use the existing provider policy.
  Optional reads reject excess items before publishing. Legacy-only element
  or format contracts retain their legacy behavior. No wire change intended.
- Ordinary reflected field payload traversal calls the new virtual contract
  when supported, sharing its current diagnostic context with field framing;
  it still uses the transitional exception conversion at the old reflected
  object boundary. Managed setters, independent property constraints,
  compatibility probes, transactional object/graph publication, other
  descriptor families, and remaining default/boxed/direct-native/owned
  lifetime operations need migration. The added contract is not a complete
  result-only CType, CProperty or object implementation. It does not provide
  rollback of input/output prefixes or guarantee recovery from arbitrary
  allocator/user-code failures. The extra virtual dispatch, staging, boxing,
  semantic frames and template instantiations may affect performance; no
  benchmark or full-CI speedup has been established.

## Qualification

- Text field and erased field checkpoints each pass six strict standalone
  C++20 invocations of `tests/asset_context_results.cpp` with
  `tests/memory/default.cpp`: GCC 14.2 and Clang 17, optional API enabled
  (`-DLO6RS_ENABLE_EXCEPTIONS=1`), passive (`-fno-rtti`), and actual compiler
  exception/RTTI-disabled (`-fno-exceptions -fno-rtti`). 12/12 invocations.
  All use `-O0 -Wall -Wextra -Wpedantic -Werror`.
- Scalar and reflected collection checkpoints each pass four strict standalone
  invocations of `tests/reflection_value_only.cpp` plus the test allocator:
  GCC and Clang, `-fno-rtti`, optional API enabled and passive. 8/8 invocations.
  An additional Clang passive test with all four built-ins configured passed.
  No claim that these reflection translation units compile without compiler
  exceptions: the remaining legacy headers prevent that today. This value-only
  executable does not link an application metadata provider.
- Clang Release CMake selected CTest entries: 3/3 at the first checkpoint,
  6/6 at the second, 7/7 at the third, and 7/7 at the fourth (23 total,
  seven distinct). The final set is stream_profiles, text_structural_objects,
  formats, contextual_sequence, asset_context_result (enabled and disabled),
  and reflection_value_only. Warnings-as-errors enabled, including Clang's
  unreachable-code diagnostic. SDKs/examples disabled. The first run's
  initial CTest filter matched no tests; the corrected filter is logged and
  the actual three suites passed.
- Six independent-header syntax probes passed under both compilers with
  actual exceptions/RTTI disabled, deliberately unavailable format config
  and the incomplete-CObject assertion (text_fields, field_dispatch,
  result_dispatch). Both production provider-free result-read modes also
  compile, link and run without an allocation or metadata provider (Clang).
- ASan/UBSan pass on the final narrow suite with actual exceptions/RTTI
  disabled and on the final reflection-value-only suite with RTTI disabled
  and passive optional API. Full umbrella Clang syntax with RTTI disabled
  passes; full umbrella without compiler exceptions still fails, now first
  at transitional `legacy_text.hpp` facade calls to `legacy_result_value`.
  The new narrow result grammar is qualified independently; this is not
  evidence that the full core is exception-independent.
- New regression coverage includes malformed/truncated headers, field-name
  mismatch, configured delimiters, bounds, retained spelling/indentation,
  missing capabilities without I/O, custom legacy grammar, boxed type mismatch,
  range/NaN errors, restoration, owned construction, source-site optional
  exception reporting, staged scalar/collection reads, indexed diagnostics,
  nested semantic values, golden/native byte comparison, PMR and depth/extent
  limits. No new CI jobs or test executables. `git diff --check` passes.
- Complete external CI, pinned clang-format/Doxygen, MSVC/Apple Clang,
  optional SDKs, private ZaxReadTest and complete no-exceptions core remain
  unqualified. No new external CI logs or measured CI speedup; last
  owner-confirmed external green remains `c00835f1`. No policy or acceptance
  gate changed. The final report and verification archive accompany the bundle.

## Reflected diagnostic bootstrap

No base-class change or hidden allocation provider was introduced. The sprint
09 experiment established incompatible direct-inheritance and narrow-header
completeness guarantees, plus a separate provider-free link failure. No new
owner authorization to change these contracts was supplied. The target is still
`CError : CObject` with a separate optional composed CException. The narrow
provider-free link and header probes remain intact. An explicit, tested
boundary or authorized revision of the incompatible contracts is necessary;
actual reflected error identity, causes and early construction remain open.
See [sprint 09](sprint-09.md) for concrete experimental evidence.

## Next actionable priorities

1. Extend the result virtual contract to reflected arrays (respect their
   per-element restore contract), strings, other scalar/enum/variant and
   associative families, object/list references, and remaining boxed/default/
   native/lifetime operations. Complete property/managed-setter and object
   transaction result consumers; remove the legacy adapters once those
   callers migrate. Keep application authority and configured/custom formats.
2. Migrate remaining erased generic/tree/graph/envelope and compatibility
   recovery contracts. Do not treat conditionally absent old functionality as
   migrated. Continue actual compiler-exceptions-disabled umbrella checks.
3. Resolve the explicit reflected-error bootstrap conflict without silently
   weakening provider/header contracts; qualify actual metadata identity and
   serialization. Do not repeat the stub-only inheritance experiment as if
   it qualifies the reflected model.
4. Request fresh CI logs when owner pushes; evaluate actual bottlenecks and
   preserve the 45-minute interim, 10-minute longer-term and 45-second
   comparable behavioral-test targets. No new CI claim without measurements.

All R01–R25 requirements, root/child compatibility mapper, named block
execution, and private byte-faithful consumer acceptance criteria remain in
force. See the [continuation handoff](../development/exception-migration-continuation.md).
