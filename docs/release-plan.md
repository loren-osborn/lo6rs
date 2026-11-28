# Toward the first stable release

**Planning checkpoint, based on `b00fb53`.** This is a proposed execution and
review process, not an approved reduction of scope or a declaration of release
readiness. The [agreed design](design-decisions-2026-11-25.md) remains normative;
the [roadmap](roadmap.md) traces requirements to code and tests. The version
number, supported platform matrix, stability promises and final attribution are
publication decisions still to be confirmed. CMake presently declares 0.1.0.

## Release work in order

Work on unambiguous requirements in small TDD slices while reviewing a few
older decisions at a time. Do not begin an unrelated feature merely to increase
feature coverage. A review answer changes the normative specification only
when the project owner accepts it; a proposed default is not an accepted policy.

| Gate | Work and exit evidence | Current position |
|---|---|---|
| A. Finish default persistence | Make the revised human-readable format the normal `Text` configuration; migrate ordinary examples, guides, and test inputs; retain the two frozen legacy ALife files and explicit migration; check named enum identity under changed codes, actual three-way tree merges, polymorphic tree/graph ownership, and malformed-input rejection. Independent custom format acceptance must remain intact. | Revised `Text` is the ordinary default; ALife uses it and explicit `LegacyText` migration. Full regression qualification is outstanding. |
| B. Complete recovery and reflection | Recover unknown nested tree classes/properties, class-qualified population inference/promotion, missing required metadata diagnostics, ordinary reflected inspection/editing, copies and undo. Preserve opaque data with the originating format and any required graph identity context. Recover authoritative definitions on reread. | Graph recovery works in tested cases; ordinary named-field trees now recover unknown owned objects with consistent native bases, including shared inference/promotion across allocated roots and children. Automatic tree base narrowing, embedded aggregation and ordinary inferred reflection remain open. |
| C. Validate extension boundaries | Independently customize structure (e.g. sectioned/offset-based graphs and alternate identities), not only scalar encodings. Verify runtime-owned resource retention and defaults, trusted script class declaration, dispatch/lifetime and no-engine operation. Close consumer metadata capture/validation gaps for capable formats. | Initial scalar overrides, consumer framed binary, runtime layouts and optional Duktape dispatch are exercised; broader contracts remain. |
| D. Integrated acceptance and hardening | Keep ALife and other examples usable throughout A–C. Test native and runtime populations, resource lifetime/retention, editing, recovery, deterministic replay and explicit migration. Exercise long-running runtime population turnover, failures, allocation limits, rollback and malformed input. Audit public APIs, provider lifetimes and documentation for contradictions. | Existing acceptance is substantial, but a full current integration regression and further coverage are needed. |
| E. Release candidate | Freeze the reviewed public contract and default encoding; perform clean builds and full tests, independent installed/source consumers, sanitizer and fuzz campaigns, optimized builds, supported-platform/adapter verification, documentation example compilation and license/attribution audit. Resolve release-blocking defects and rerun the exact candidate. | Not ready. Recent targeted results do not substitute for full candidate verification. |

Gate ordering is dependency-driven, not a prohibition on overlapping work.
ALife is an ongoing acceptance consumer, not a final-only task. The complete
agreed requirements must be accounted for before release: implemented and
verified, explicitly unsupported/out-of-scope, or deferred by agreement. No
feature is silently dropped because implementation is inconvenient. Open
questions that affect observable behavior should be decided before freezing
that surface; implementation details may remain flexible behind it.

## Quality and publication criteria

- Keep C++20, header-only core, consumer-linked allocation and metadata
  providers, ordinary native access, and engine/toolkit independence.
  No-JavaScript builds are first-class; optional adapters may be advertised
  as stable only for configurations actually verified. The optional engine
  adapter is not a requirement to install an engine in ordinary consumers.
- Run full engine-free Debug/Release tests on supported toolchains; verify
  optional adapter configurations and independent source/installed consumers.
  Record exact revision, compiler, options, warnings, inventory, failures and
  elapsed time. Repeat native macOS verification; Windows/MSVC, 32-bit and
  actual GUI SDKs remain unverified and need an explicit support decision if
  unavailable. Do not infer support from a successful Linux build.
- Test failures before new behavior, then green and focused regressions; add
  characterization tests for existing behavior where appropriate. Maintain
  semantic and negative coverage while migrating incompatible fixtures.
  Use sanitizers, bounded malformed-input tests and fuzzing; these do not
  establish safety against arbitrary hostile inputs or scripts.
- Preserve independent-process deterministic ALife state and named resource
  identity across catalog reorderings. Normal address-derived graph bytes
  need not match between writes. Tree mode must support localized textual
  edits and merging; explicit opaque recovery retains necessary input IDs.
- Review public headers, error contracts, ownership, static initialization
  and teardown, API/format compatibility policy and examples. Confirm final
  MIT attribution and dependency license notices before publishing.
- Keep the 45-second serial regression goal visible; measure on comparable
  hosts and remove redundant work rather than dropping tests. Whether it is
  a hard publication gate is not yet agreed. The supplied native Mac full
  run at `3f6c387` was 149/149 in 145.35 seconds; the later `b00fb53` run was
  focused (8/8), not a complete rerun. See [verification history](verification-history.md).

Previously deferred networking/synchronization, general concurrency/real-time
safety, arbitrary native vtable synthesis, hot class replacement/unloading and
live metadata self-reflection are not automatically elevated into first-release
requirements. Actual historical Velocity integration requires verified format
knowledge and permission where necessary; it is not a blocker to generic
format extension work. Any proposed change to this scope must be reviewed.

## Design review alongside development

Use short batches (normally two or three decisions), not a wholesale
specification reread. Prioritize externally observable contracts and choices
that could cause expensive rework. Each entry identifies (1) what the code or
specification actually does, (2) a concrete consequence, (3) a recommendation
or meaningful alternatives, and (4) the owner's decision and resulting test or
change. The owner can confirm, correct, or defer individual entries. Silence is
not approval; review of one entry need not halt unrelated TDD work. Record
accepted corrections in the normative specification and protect them with
behavioral tests, including a red test when current behavior conflicts.

Upcoming batches, subject to findings: default format and public API transition;
resource retention and dependency order; class and property registration,
metadata and defaults; unknown-data inference and storage; runtime callable and
engine lifetime; editor transactions and presentation; allocation and packaging.
Avoid reopening decisions already explicitly resolved (tree-only merging,
write-time graph addresses, named enum/resource persistence, optional JS,
separation of unknown and authoritative runtime classes) without new evidence.

### Review batch 1 — ownership, names, and unresolved data

Owner review completed for the first batch. Implementation status is separate
from the agreed direction; see normative §§2, 7, 9.

| ID | Owner disposition | Implementation |
|---|---|---|
| R01 | Confirm strict tree semantics: reject any ordinary object relationships requiring graph identity, including cycles and repeated objects. Named resource references remain names. | Existing behavior; retain tree/graph regression coverage. |
| R02 | Corrected: canonical human/resource name is identity, same-name registration reinstates the original slot after zero-count deletion, never reassign a slot to a different name. Ordinary assets need no second programmatic identity; class/property/enum names remain separate. | Same-name reinstatement and canonical Text/Binary/Wire persistence implemented, with explicit legacy migration. Removal of transitional aliases and old API/storage remains. |
| R03 | Corrected: separate strict/permissive reconstruction entry points and dependency contracts. Every native reflected class has a runtime derivative; automatically generate both native derivative types using shared declarations where possible. Unknown factories are obligations only of applicable permissive targets. Both loaders support authoritative runtime definitions. | Named strict/permissive APIs and explicit recovery factory contracts now separate ordinary pointer reflection from unknown factory linkage. Underlying modal implementation, complete isolation and manual bridge/factory registration still require refactoring. [Method-list/inheritance experiment](research/automatic-native-derivatives-2026-11-27.md) passes GCC and Clang; production integration remains open. |

Do not reopen these decisions without new evidence. In the next review batch
consider the concrete remaining policy questions for resource borrowing,
class registration and metadata rather than re-asking R01–R03.

## External-format acceptance workstream (owner direction, 2026-11-27)

Use NuVelocity compatibility as a concrete target for the existing extensible
reflection, reconstruction and persistence contract, not a replacement for
LO6RS's semantic model or default Text. This updates the priority of the
research workstream; it does not approve every proposed API, upstream quirk,
additional dependency or release/platform policy. Maintain independent
implementation, provenance, TDD and ALife acceptance.

| Work item | Evidence required to close it | State |
|---|---|---|
| A.1 Explicit counted legacy codec | Distinct opt-in tag; same bytes; migration of original Maze assets; normal ALife editor uses revised text | Implemented in this slice; see verification history |
| A.2 Global default Text | Ordinary consumer/test migration including legacy recovery layouts and scene/localization tools; no competing normal default | Default switched; 59 targeted entries and actual ALife Git merge passed; full migration qualification required |
| C.1 Text format | Pinned upstream grammar and representative legal fixtures; independently configured exact reader/writer | Open |
| C.2 Binary formats | Pin and investigate decoder variants, distinguish mixed asset envelopes from generic object persistence | Source survey of Mode 3/4 begun; no external execution |
| C.2w Historical Wire | Locate original recording/playback schema, authorized stream fixtures and independent playback oracle; implement independently selectable codec | Owner recalls Ricochet interstitial playback; bounded FreeRS42/NuVelocity source search did not locate the codec; open |
| C.3 Structural extensibility | Context-aware labels, implied types, multi-root bounded sections, parameterized construction/body; common core reconstruction | Context-aware collection openings/item prefixes, implied tree class headers, bounded multi-root tree sections and parameterized tree construction and specialized tree body framing implemented with synthetic fixtures; arbitrary body replacement/interleaving, contextual graph headers and arbitrary graph sections open |
| C.4 Property coverage | Associative types, legitimate title-mode dynamic properties, image/bulk data, geometry and safe C-string semantics; editing/undo/retention | Open |
| C.5 External verification | Both directions where upstream support exists, deterministic bytes where applicable, malformed input and allocation/rollback cases | Open |
| D/E Integrated and release acceptance | ALife and full release-gate verification, engine-free and applicable optional adapters | Open |

See the [binary survey](research/nuvelocity-binary-formats-2026-11-27.md) for
new evidence and candidate fixtures. The current blockers to asserting exact
external compatibility are lack of complete pinned upstream checkouts, executable
oracle and authentic, authorized fixtures; selected engine sources are now
pinned via the FreeRS42 gitlink. See the [three-format follow-up](research/velocity-three-format-acceptance-2026-11-27.md). These gaps do not block generic work.
The owner dispositions R01–R03 above govern the next implementation slices.
