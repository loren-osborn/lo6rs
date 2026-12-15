# Exception migration checkpoint — 2026-12-14

Start: `1444e4f8`; owner decision commit: `5cb6bd61`. The following
implementation is a focused WIP increment, not full exception independence.
See [decisions](decisions.md) for the governing requirements.

## Implemented in this increment

- `CCallStackDebugContext` with explicit `ErrorPropagation` enum, stack-local
  `CFrame` and `CPropagationScope` guards, runtime LIFO safeguards, immutable
  owned diagnostic snapshots, and restoration during return/unwinding. The
  active mode is policy, not captured diagnostic evidence. Snapshots preserve
  semantic frames and existing inner evidence. No thread-local context.
- `CException` derives from `std::exception` and owns one immutable `CError`;
  `CSpecificException<Err>` gives exact typed access/catching with no manually
  mirrored inheritance. Both are declared only with `LO6RS_ENABLE_EXCEPTIONS`.
- `LO6RS_FAIL(context, error-expression)` accepts a concrete error or typed
  `unique_ptr` (including an error prepared over several statements). Each
  argument is evaluated once, in context-then-error order. It attaches the
  snapshot before publication and either returns a type-compatible failure or
  throws at the expansion site. Keep the concrete static error type; passing
  an erased base reference by value cannot recover a derived static type.
- Nine primitive operation pairs (byte read/write, fixed integer read/write,
  varint read/write, Binary Boolean read, expected Text delimiter, byte payload output),
  Binary/Wire length and string output, and sized/Binary/Wire string input use
  shared source-site reporting. Compound string diagnostics are captured on
  descent rather than extended on ascent; new throwing success wrappers move
  their private temporary success, preserving string allocators. Existing
  Binary Boolean recovery remains before terminal failure. The specific
  Boolean error retains the invalid byte. No automatic permission escalation.
- Predictable `ios_base::failure` is translated for migrated byte and payload
  operations when the compiler supports catching it, including with the optional
  API disabled. Arbitrary application exceptions are not universally caught.
  In compiler-disabled builds reject nonempty stream exception masks before
  touching those streams. Legacy Text paths that perform their own stream
  operations still need qualification and migration; do not infer a global
  no-throw guarantee.
- The allocator's array-size and aligned-size overflow branches are now
  compiler-feature guarded. The standard allocator ABI cannot return CResult:
  with compiler exceptions it preserves the previous standard exception; without
  them it terminates before overflow/allocation. Higher-level APIs must validate
  untrusted sizes before reaching this guard. Genuine OOM has no recovery
  guarantee. No alternate allocator or emergency diagnostic pool added.

## Deliberate implementation choices / unfinished contracts

Shared const ownership and exact typed exception catching are provisional
implementation defaults (Q01.02/Q01.03/Q01.05), not additional owner decisions.
No intrinsic reflection freezing mechanism is introduced. `CError` still
transitionally derives from `std::runtime_error`; the final reflected CObject
base, reflected snapshots, causal-error ownership and allocator/metadata
bootstrap are outstanding. In particular, the existing narrow header probes
require CObject to remain incomplete and the existing narrow tests have no
application allocator provider. The reflected error change needs coordinated
changes to those dependencies/qualification contracts, not multiple inheritance.
At this historical checkpoint, legacy `CErrorException`, `valueOrThrow`,
legacy_result_value and result-local ascent frames remained migration-era scaffolding; they are NOT the final
source-site reporting architecture and must be retired as callers migrate.
`CErrorException` has since been removed; see the current sprint record.
The existing callback signatures remain; mapper-owned callback and root/child
mapper implementation are not part of this increment. The block dispatcher is
roadmap-only. No API compatibility wrappers are promised after migration.

## Qualification

- Strict GCC and Clang standalone result tests in three modes (optional API
  enabled; compiler exceptions available but API off and RTTI off; compiler
  exceptions and RTTI both off): 6 successful configurations, each with the
  behavioral suite and 5 separate invariant checks (36 invocations).
- Strict GCC/Clang allocator tests in compiler-enabled and disabled modes:
  4 configurations, each with normal allocation and 2 overflow tests (12).
- Clang Release CMake strict warnings: 22/22 targeted CTest entries, including
  independent existing result header probes, allocator tests and reuse contract,
  Unicode, numeric and variable-integer suites. SDKs explicitly disabled for
  this local run. These are overlapping checks, not an additive count of unique
  test cases. No full matrix or CI time measurement.
- Full core disabled-feature syntax probe is deliberately still failing:
  legacy_result_value callers, exact numeric output and other direct throws.
  Two unconditional inline-object typeid checks remain (separate RTTI follow-up).
- ASan/UBSan attempt timed out before completion; no sanitizer pass claimed.
  Pinned clang-format/Doxygen unavailable; external Windows/Apple/SDK builds,
  full tests, ZaxReadTest rebuild and CI gates are unqualified. WIP; no known
  failing targeted ordinary test was committed. The deliberately failing
  full-core disabled probe is not a claimed green configuration.

## Scope estimate and next work

A lexical scan ignoring comments/strings found 2,050 explicit throw tokens and
75 catch clauses in include/lo6rs at the starting checkpoint; current totals
are 2,050 and 80, with 27 new failure-macro calls in formats (plus the two macro
definitions). This is a raw inventory, NOT a count of mandatory sites: it
includes guarded throw/catch, macro definitions and rethrows, and excludes src
and ILCPL. Three previously unguarded direct sites were removed/guarded in this
increment (Text delimiter and two allocator overflow guards); the guarded
source-site macro adds one textual throw. Additional dependency catches are
intentionally guarded. The bulk of the effort is still ahead.

Most explicit sites remain in stream (561), serialization (298), binary (242),
reflection (231) and top-level headers (211). Prioritize complete call chains
rather than a mechanical replacement count. Provisional work packages:

1. Finish reporting foundation / reflected-error bootstrap; reconcile narrow
   include and allocator contracts. Existing reflection macros expose
   `Lo6rsParent`; hierarchical exception catching remains optional, not a blocker.
2. Complete Text/physical primitive and codec contracts, then compound stream
   and Binary formats; eliminate legacy adapter dependencies progressively.
3. Convert class/metadata/registry and CType virtual fallible boundaries;
   add staged construction and safe production checks.
4. Convert object/graph/tree/resource/editor operations with transactional
   guarantees and application-authorized recovery; integrate layered mapper
   work where necessary for the agreed semantics.
5. Finish native invocation/scripting boundaries, remove scaffolding, qualify
   disabled full core and optional throwing APIs, rebuild ZaxReadTest, run full
   compiler/SDK CI. Ask owner for CI logs when pushed; retain existing targets.

The first package is partially implemented and demonstrated in real narrow
operations. Earlier result-first work helps package 2. Overall this remains
an early implementation stage; any percentage or calendar estimate would be
low-confidence until the virtual contracts and bootstrap dependency graph are
resolved. Do not use raw lexical count as a completion percentage.

## Subsequent development

This is the historical first checkpoint, not the current migration status.
See the [review index](README.md), [sprint 08](sprint-08.md) and the
[current handoff](../development/exception-migration-continuation.md).
