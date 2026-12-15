# Continuation prompt — LO6RS exception migration after sprint 10

I am Loren Osborn, owner of LO6RS (C++20) and its independent embedded ILCPL
library. Continue actual development, not just planning. My objective is to
stabilize LO6RS and its private ZaxReadTest acceptance consumer and move on to
other projects. Avoid reopening settled design questions or spending multiple
sprints on unrelated small primitive APIs.

## Starting point and source of truth

Use the attached `lo6rs-exception-sprint-10-main.gitbundle` (or a newer
owner-supplied descendant if I provide one). Independently clone/verify the
bundle, determine actual main HEAD with Git, and check ancestry from sprint 09
`73f97d4a78d45d4622c8cce9b40fe9825f82d739` (also sprint 08
`c16afa719e2650c038cc1f0410c588e2d7ac8d72`). The sprint 10 report identifies
the implementation commits and qualification. Do not reset to GitHub, replay earlier commits, use a stale
bundle, or push remotely. No newer external green result is implied by a
local checkpoint.

Read these committed documents first:

- `docs/development/current-goals-and-roadmap.md` and `docs/roadmap.md`.
- `docs/design-migration/decisions.md`, `questions.md`, `README.md` and
  `sprint-10.md` (earlier sprint reports remain authoritative history).
- `docs/error-handling.md`, `docs/pre-alpha-migration.md`, and
  `docs/development/portability-restoration.md`.
- `docs/development/build-efficiency.md` and the original
  `docs/development/continuation-prompt.md` for the historical CI and consumer
  requirements. Latest owner direction supersedes older sequencing.

Keep the full R01–R25 roadmap, original reflection/serialization/editor/script
and ALife acceptance requirements, and private ZaxReadTest byte-faithful format
reconstruction requirements. ILCPL must remain independently usable; do not
introduce a LO6RS dependency into it. Keep game-specific data and internal
consumer research out of the public repository.

## Immediate engineering priorities

1. Remove mandatory C++ exceptions throughout complete call chains, including
   virtual contracts. Preserve actual no-RTTI support (known unconditional
   native RTTI checks removed; local umbrella no-RTTI probes pass). The full
   core still does **not** compile with compiler exceptions disabled. Native
   collection and ordinary field framing, and initial semantic CType
   operations, now share result implementations. They are not a substitute
   for full object transactions, remaining descriptor families, or the erased
   tree, graph and generic format contracts. Do not count conditionally excluded
   legacy functionality as migrated.
2. Extend the now-implemented virtual CType result contract directly through
   the remaining semantic descriptors and actual property/transaction consumers.
   Sprint 10 connected Text/legacy field grammar and erased field/retained
   layout operations to existing reflected traversal; scalar and supported
   nested vector/optional descriptors implement the initial virtual operations.
   Migrate reflected arrays (preserve per-element restore guarantees), strings,
   remaining scalar/enumeration and variant/associative families, object/list
   references, and default/boxed/direct-native/owned-lifetime operations not yet
   migrated. Do not bypass managed setters or independent property constraints.
   Make reflected object staging/commit and recovery result-native, and remove
   transitional adapters as the consuming paths migrate. Remaining erased
   generic/tree/graph/envelope contracts need the same treatment. Preserve
   configured and custom formats and avoid new duplicate convenience APIs.
3. Resolve reflected-error bootstrapping in parallel as a concrete compile/link
   experiment, not another open-ended design review. `CError` still extends
   `std::runtime_error`; `CObject` derives from `CAllocated` and entails provider
   linkage and class-info lifecycle. Some narrow result headers intentionally
   leave CObject incomplete and link without application providers. The direct
   declaration include cycle is already removed. Sprint 09 reproduced the
   provider-free link failure and incomplete-CObject probe failure using a
   direct-inheritance overlay; early construction with an explicit allocator
   and a deliberately nonfunctional metadata stub succeeded. The actual base
   change remains blocked. See the sprint 09 report and decision-register
   evidence. Resolve the incompatible guarantees explicitly; do not just
   delete the independent header or link probes. No multiple inheritance, weak hidden provider or configuration-
   dependent diagnostic layout. Remove old runtime-error assumptions in
   affected chains before switching the base. Test error-class metadata,
   dynamic-type preservation and serializable snapshots/causes, with and
   without compiler exceptions/RTTI. Avoid requiring registration to construct
   a diagnostic about registration failure. Do not silently weaken contracts.
4. Monitor actual CI performance in parallel. Interim full CI target 45 min,
   longer-term 10 min, comparable behavioral test runtime <=45 s. Ask me for
   new CI logs when I push; do not claim a new full green run or speedup without
   evidence. Last recorded owner-confirmed full green is `c00835f1` (before
   these migration sprints). Preserve strict diagnostics, independent header
   probes, sanitizer/SDK gates and coverage source-line identities and branch
   evidence. No new full CI jobs merely to multiply feature combinations.
   Prioritize measured build bottlenecks rather than speculative optimizations.

## Agreed architecture — preserve it

- CError is ultimately a serializable reflected CObject, separate from the
  optional CException deriving from std::exception. CSpecificException<Err>
  owns the corresponding error; exact-type and common-base catching suffice.
  Automatic mirrored hierarchy is optional, not required. Generic error
  description design is flexible. Shared const error ownership and ordinary
  const immutability are provisional implementation defaults, not a new
  intrinsic object-freezing subsystem. Causal errors retain the original.
- CCallStackDebugContext is explicitly propagated, with named
  RETURN_ERROR/THROW_EXCEPTION modes, semantic RAII frames, and immutable
  captured diagnostic snapshots. LO6RS_FAIL accepts an error object/expression,
  evaluates once, preserves type, and throws at the actual terminal failure
  site when requested. Ordinary result propagation preserves the original
  error. Do not defer throwing to an outer public wrapper.
- LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(callStackDebugCtx) temporarily forces
  return mode and restores it on scope exit; it expands to nothing when the
  optional exception API is off and does not evaluate its argument. The guard,
  mode storage and depth bookkeeping also disappear. Distinguish compiler
  capability (LO6RS_HAS_EXCEPTIONS) from API enablement
  (LO6RS_ENABLE_EXCEPTIONS, default off). Result `tryRead`/`tryWrite` etc. stay
  available; optional throwing public APIs must be absent when disabled.
  Existing HAS-guarded legacy wrappers are explicitly temporary scaffolding.
- Actual OOM has no recovery guarantee. Reject invalid extents/overflows and
  configured limits before allocating. Prefer concepts/static_assert, then
  development assertions, plus production safeguards wherever otherwise unsafe.
  Catch foreseeable dependency exceptions used by our code when supported;
  no universal interception of application exceptions. Script-language failure
  translation belongs in the scripting configuration, respecting the language's
  native control flow and C++ API/build contract.
- Recovery callbacks are application behavior owned by the compatibility mapper;
  consult them where applicable before reporting a terminal failure. They may
  inspect candidate errors and the active context, act or queue actions.
  Speculative queries distinguish ordinary nonmatches from operational failures;
  scoped return mode is permitted. No hidden thread-local diagnostic state.
- Root compatibility mapper contains global classes, loaded script objects and
  global system state. Child overlays inherit, override and stage changes;
  application-approved promotion to the parent/root, discard or retention is
  explicit. Unknown class discoveries are local first; the application may
  retain/promote even after an unsuccessful read. Exclusive per-class shims
  replace native definitions for persistence and property editing; no native
  fallback while installed. STRICT/TRANSLATED/PERMISSIVE and mapper selection
  remain application-authorized, not changed automatically by a mismatch.
- Prefer constructing replacement objects/graphs and publishing on success.
  Transactional edits where supported: stage fallible work before commit;
  rollback failure must not be silently ignored. Irreversible I/O can have
  documented partial effects. The layered mapper and named stream-block handler
  dispatch remain roadmap requirements, not finished features. Block framing,
  identifier encoding and payload codecs configurable; application chooses
  automatic decode+execute or separate decode and execution.
- Pre-alpha: prioritize a clear simple API, not old API compatibility. Document
  breaking changes in `docs/pre-alpha-migration.md`; temporary internal adapters
  for independently green commits must be removed by migration completion.
  Review topics 07–11 only when genuine decisions block implementation; keep
  question IDs and distinguish confirmed decisions, proposals, and open details.

## Delivery expectations

Make several substantive, coherent implementation commits where practical;
never pad commit count. No known-red commits. Use strict compiler warnings,
complete targeted success/error/invariant tests and neighboring integration
regressions. Exercise GCC and Clang in optional-exceptions-enabled, passive
(compiler exceptions supported but optional API off, RTTI off), and actual
compiler-exceptions/RTTI-disabled modes. Run sanitizer and umbrella probes as
appropriate. Preserve independent header/source/install contracts. Record
unqualified configurations honestly, including pinned clang-format/Doxygen,
MSVC/Apple, SDKs and ZaxReadTest; never imply the whole matrix passed.

Keep changes narrowly relevant, preserve unrelated identifiers, and write
reasonably complete docs and unit tests. Update the sprint report, migration
guide, design review index, roadmap/current goals, and continuation prompt in
Git every sprint. Measure real progress by migrated end-to-end contracts and
compile blockers; lexical throw/catch counts are only a secondary inventory,
not a completion percentage. Include actual commit IDs, test commands/results,
known limitations, and next actionable priorities. Return a full main Git
bundle (independent clone/fsck/ancestry verified), commit-preserving and combined
patches, and verification logs. Keep the working tree clean; no remote push.
