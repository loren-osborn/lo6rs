# Exception migration sprint 08 — December 14, 2026

Baseline: `7d7c705a` (verified sprint 07 main bundle). Continue mandatory
exception removal under the owner-approved design. No remote push. The
scope is opaque Text evidence and the collection-framing-to-native-value
call chain, not the completed reflected property or error bootstrap.

## Implementation checkpoints

| Commit | Scope |
| --- | --- |
| `c1871607` | Result-native bounded opaque Text parser and evidence comparison; preserve raw spelling and delimiter boundaries, distinguish nonmatch from malformed evidence. |
| `f1ee9de1` | Result virtual contract for counted, marker-delimited and Text collection framing; checked factories, shared Text layout helper, independent header probes. |
| `8a56ca02` | Result-native sequence cursor and Binary/Wire array, vector (non-bool) and optional codecs for result-native elements; shared diagnostic context and staged construction. |

Three implementation commits, 11 distinct files, +1093/-269 lines before
this documentation checkpoint. No new test executables or full CI jobs.
Six additional generated independent header probe translation units are
attached to existing result-test targets (three headers in two modes).

## Behavior and migration boundaries

- The parser checks byte, depth and node budgets, handles foreseeable stream
  exceptions when compiler support exists, retains the original lexemes and
  leaves the terminating semicolon unread. Failure does not publish a partial
  parse tree. A valid evidence mismatch is a successful negative result.
- Collection policy construction validates parameters before publication;
  virtual opening, next/item and closing operations carry the active debug
  context. Text indentation and empty/count boundaries share their layout
  helper. State changes follow successful writes; no general I/O rollback.
- The native cursor propagates errors from configured framing or native
  counts; the collection codec adds per-element diagnostic frames and stages
  decoded values. Excess marked items are rejected without consuming their
  next marker. The array path avoids requiring a default constructor for
  element values. Vector allocation policy is preserved, including PMR.
  Nested native collections share the context. No intended wire changes.
- The narrow native collection contract selects only Binary/Wire array,
  non-bool vector and optional codecs with result-native elements. Custom
  formats, legacy-only elements, vector<bool>, reflected/erased dispatch and
  old collection grammars are not yet fully migrated. Legacy-created cursors
  can still invoke throwing callbacks; guarded old wrappers are temporary
  and not the final optional throwing APIs. Do not count them as migrated.
- The new diagnostic frames and array staging can incur additional memory
  and execution costs. These effects have not been benchmarked.

## Qualification

- All three implementation checkpoints pass six strict compiler/mode
  invocations each: GCC 14 and Clang 17, optional exception API enabled,
  passive (API disabled, compiler exceptions available, RTTI off), and
  compiler exceptions and RTTI disabled. Total 18/18 invocations; tests use
  the existing `asset_context_results.cpp` suite. Narrow commands use
  C++20, `-O1 -Wall -Wextra -Wpedantic -Werror`, and the matching macros/flags.
- Clang Release CMake: 5/5 selected CTest entries after the Text evidence
  commit, 7/7 after collection-policy migration, and 10/10 in the final
  combined integration run. Tests overlap, not 22 distinct suites. Final
  targets: asset_context_result (enabled and disabled), contextual_sequence,
  stream_profiles, formats, structural_lists, physical_profiles,
  fallback_values, framed_index, binary_compatibility_authority.
- Eight manual independent evidence/collection-policy header probes pass
  (GCC/Clang, enabled/disabled). Four corresponding sequence-header syntax
  probes also passed during the third implementation, before the final
  simplification of legacy callbacks. Final CMake tests compile the new
  generated provider probes, including the native collection header.
- Clang ASan/UBSan on the final narrow suite passes with compiler exceptions
  and RTTI disabled. New tests cover truncated prefixes, budgets, malformed
  tokens and framing, count/array/optional cardinality, nested sequences,
  PMR, preserving marker boundaries, and equal terminal exception/result
  diagnostic descriptions using the context-aware implementation.
- Full umbrella Clang RTTI-disabled syntax probe passes. The full umbrella
  compiler-exceptions-disabled probe fails; first reported failures now
  occur in `formats/legacy_text.hpp` (legacy literal/quoted helpers and
  direct throws). This does not mean later headers are exception-independent.
- No full external CI, pinned clang-format/Doxygen, Apple/MSVC, optional
  SDK or private ZaxReadTest qualification. No measured CI speedup.

## Progress inventory

Lexical audit of include/lo6rs, stripping comments and string/character
literals (counts include guarded and transitional code):

| Metric | Sprint 07 | Sprint 08 |
| --- | ---: | ---: |
| Explicit throw tokens | 1942 | 1920 |
| Catch clauses | 84 | 84 |
| LO6RS_FAIL call sites (excluding two definitions) | 206 | 244 |

Stream subsystem throw tokens 501 -> 490; formats 60 -> 49. This is not a
count of mandatory exception dependencies or a completion percentage.

## Next actionable engineering priorities

1. Migrate legacy Text grammar and the erased `CFormat` descriptor contract
   (including collection callbacks) into the active result call chain. Extend
   to reflected sequence/array/optional property consumers; migrate `CType`
   validation, construct/read/write/copy/assign/restore operations. Avoid
   introducing another generation of adapters merely to add narrow APIs.
2. Resolve the reflected CError bootstrap with a small explicit compile/link
   experiment. The direct declaration cycle has already been removed, but
   `CObject` is a `CAllocated` with allocation-provider linkage and reflection
   lifecycle. Existing narrow result headers have deliberate incomplete-object
   and provider-free contracts. Inventory these and test error construction
   before class metadata/registry installation. Decide and document any real
   linkage contract changes. Do not hide the issue with weak default providers,
   incompatible class layouts, multiple inheritance or an untested bootstrap.
   Remove runtime_error-specific legacy assumptions in affected call chains,
   then test actual CObject inheritance, typed identity and serialized
   snapshots/causes in both compiler modes. This sprint did not change the
   error base or virtual CType property contracts.
3. Remove temporary adapters as their users migrate. Repeat full umbrella
   no-exceptions and no-RTTI probes. Broader integration and full CI remain
   required. Request fresh CI logs when the owner pushes and monitor measured
   bottlenecks; preserve the existing CI and coverage targets.

The approved root/child mapper and configurable named block dispatch remain
roadmap requirements, not implemented features. The owner decision register
is unchanged; no unreviewed proposals were promoted to requirements.

The [fresh standalone continuation prompt](../development/exception-migration-continuation.md)
records the active priorities, architectural constraints, and delivery protocol
for the new thread. It supplements the complete historical roadmap and design
record rather than replacing them.
