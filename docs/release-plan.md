# Toward the initial 0.1.0 release

**Living release plan, originally based on `b00fb53`; updated after the reconciled documentation audit.** This is a proposed execution and
review process, not an approved reduction of scope or a declaration of release
readiness. The [agreed design](design-decisions-2026-11-25.md) remains normative;
the [roadmap](roadmap.md) traces requirements to code and tests. The owner selected **0.1.0** as the initial public release target, not 1.0.0.
CMake already declares 0.1.0. Alpha, beta and release-candidate milestones are
pre-release phases of that target; no stable API, production maturity or durable
file compatibility promise is implied. No alpha release has been declared.
File-format revisions are independent. Follow the [pre-alpha policy](development/pre-alpha-policy.md):
source breaks are allowed, and unreleased formats are retained for useful
qualification rather than as permanent compatibility commitments.
The supported platform matrix, stability promises and final attribution remain
publication decisions. The engineering and qualification requirements below
are unchanged by the conservative version number.

**Mandatory portability restoration (December 11):** native C++ reflection must
not depend on compiler RTTI. Structured-result APIs must work with compiler
exceptions disabled, with optional throwing convenience wrappers off by default
and enabled only when compiler exceptions are available. Qualify the complete
compiler configuration matrix and consumers described in the
[portability worklist](development/portability-restoration.md) before release.
The initial narrow casting target is not full-core qualification.

**Contextual compatibility qualification (December 9):** The primary consumer
use case is a multi-game editor with shared native class implementations, not
chronological migration alone. Release qualification must exercise selected
class descriptions exclusively in supported readers/writers and property
editors. The initial implementation includes exact named-schema enforcement,
contextual field enumeration, direct mapped edits and nested navigation.
Synthetic/translated editing, contextual controls, safe compound replacement
and remaining recovery paths are still open; no change to the 0.1.0 release
scope or final qualification gates is implied. See the
[governing contract](asset-contexts.md#owner-approved-contextual-class-definitions-2026-12-09).

**Latest qualification checkpoint (December 10):** the owner confirms
external CI is green at `684d0a2`. Subsequent polymorphic, count-free and
derived serialization work through `f299f098` has focused local evidence,
not full external qualification. The [unified goals and current roadmap](development/current-goals-and-roadmap.md)
records remaining integration and all unchanged release gates. The new
consumer proposal has not independently expanded or reduced release scope.
The [mixed representation checkpoint](development/mixed-representation-handoff.md)
adds focused R14 and R06 evidence without altering any release gate. The
[binary object checkpoint](development/binary-object-handoff.md) adds focused
R12 binary name/null selection and private unique factory body qualification;
the subsequent [owning record](development/owned-record-handoff.md) and
[named-slot](development/named-record-slots-handoff.md) checkpoints add direct
native shared fields, vectors and paired name/nullable owning vectors. Broader
ownership and full consumer acceptance remain open. The owner-requested
[documentation review](development/documentation-review.md) pauses feature
work without changing any release gate.

## Contents

- [Release work in order](#release-work-in-order)
- [Current stabilization priorities](#current-stabilization-priorities)
- [Quality and publication criteria](#quality-and-publication-criteria)
- [Design review alongside development](#design-review-alongside-development)
- [External-format acceptance workstream (owner direction, 2026-11-27)](#external-format-acceptance-workstream-owner-direction-2026-11-27)
- [Documentation/design audit follow-up (2026-11-28)](#documentationdesign-audit-follow-up-2026-11-28)

## Release work in order

Work on unambiguous requirements in small TDD slices while reviewing a few
older decisions at a time. Do not begin an unrelated feature merely to increase
feature coverage. A review answer changes the normative specification only
when the project owner accepts it; a proposed default is not an accepted policy.

| Gate | Work and exit evidence | Current position |
|---|---|---|
| A. Finish default persistence | Make the revised human-readable format the normal `CText` configuration; migrate ordinary examples, guides, and test inputs; retain the two frozen legacy ALife files and explicit migration; check named enum identity under changed codes, actual three-way tree merges, polymorphic tree/graph ownership, and malformed-input rejection. Independent custom format acceptance must remain intact. | Revised `CText` is the ordinary default; ALife uses it and explicit `CLegacyText` migration. Exit evidence met: pre-merge full engine-free Linux Debug suite passed 172/172 at `baa6943`, including migration, merge, identities and malformed input. |
| B. Complete recovery and reflection | Recover unknown nested tree classes/properties, class-qualified population inference/promotion, missing required metadata diagnostics, ordinary reflected inspection/editing, copies and undo. Preserve opaque data with the originating format and any required graph identity context. Recover authoritative definitions on reread. | Graph recovery works in tested cases; initial owning-tree placeholders and same-format re-export work with consistent native bases or trusted hints. Owning-tree population snapshots, required metadata diagnostics and opt-in inference/promotion share the graph implementation. Capable named-field trees now discover class-wide native bases before construction, and graph/tree populations include physically embedded values in selected ordinary fields. Instance-scoped promoted-property reflection and ordinary editor/script access are implemented; direct-object reads now finalize their embedded population transactionally; consumer-supplied inferred metadata capture and projection are implemented. Revised Text layout preservation and staged framed binary recovery with opaque document-context checks now have focused tests. Generated native bridge factories and scoped method contracts now have tests and ordinary examples have migrated. R04 now has automatic composition of header-visible inherited method contracts and build-time checks for ordinary native bridge factories, exceptional custom symbols and typed non-final opt-outs at explicit permissive entry points. Generic recovery acceptance and R04 verified in the pre-merge full run; see reconciliation verification for current coverage. Broader external formats remain open. |
| C. Validate extension boundaries | Independently customize structure (e.g. sectioned/offset-based graphs and alternate identities), not only scalar encodings. Verify runtime-owned resource retention and defaults, trusted script class declaration, dispatch/lifetime and no-engine operation. Close consumer metadata capture/validation gaps for capable formats. | Scalar overrides, consumer framed binary, runtime layouts, metadata evidence, property families and a consumer-defined staged graph envelope with alternate identity encoding are implemented; contextual staged graph factories/bodies, individual-field framing and file-local resource-name dictionaries now have independent synthetic fixtures. Generic independent-format acceptance verified in pre-merge full run; external historical compatibility and broader combinations remain unverified. |
| D. Integrated acceptance and hardening | Keep ALife and other examples usable throughout A–C. Test native and runtime populations, resource lifetime/retention, editing, recovery, deterministic replay and explicit migration. Exercise long-running runtime population turnover, failures, allocation limits, rollback and malformed input. Audit public APIs, provider lifetimes and documentation for contradictions. | Existing acceptance is substantial; controlled runtime turnover now exercises repeated real-kernel birth/death and resource-retention cleanup. Generated bridge migration and the allocation-failure sweep (179 failure points over five codecs) passed focused tests; Pre-merge full engine-free regression passed 172/172; optional adapter tests passed 3/3, Duktape-enabled ALife 4/4. Focused API, provider lifetime, ownership and documentation audit recorded. Full reconciled engine-free Debug regression passed 173/173; 11 executable documentation tests also passed. Broader qualification remains open. |
| E. Release candidate | Freeze the reviewed public contract and default encoding; perform clean builds and full tests, independent installed/source consumers, sanitizer and fuzz campaigns, optimized builds, supported-platform/adapter verification, documentation example compilation and license/attribution audit. Resolve release-blocking defects and rerun the exact candidate. | Initial qualification after owner formatting: expanded direct/graph/tree/forest fuzz harness, fail-fast UBSan target, and focused optimized regressions; see verification history. Not ready: targeted results do not substitute for the full candidate matrix. |

Gate ordering is dependency-driven, not a prohibition on overlapping work.
ALife is an ongoing acceptance consumer, not a final-only task. The complete
agreed requirements must be accounted for before release: implemented and
verified, explicitly unsupported/out-of-scope, or deferred by agreement. No
feature is silently dropped because implementation is inconvenient. Open
questions that affect observable behavior should be decided before freezing
that surface; implementation details may remain flexible behind it.

## Current stabilization priorities

The independent consumer-format workstream has exposed concrete usability and
composition requirements. Initial generic implementations now cover unity
registration, multi-input typed dependencies, semantic header dependencies,
split fixed arrays and record-value framing. Continue the
[consumer extension worklist](development/consumer-format-feedback.md) alongside
contextual qualification and supplementary preservation. External consumer
acceptance must exercise the actual historical format through these public
mechanisms; synthetic tests do not establish named-format compatibility.
No release gate has been removed. The initial contextual structural direct-value
binding is experimental; compound and synthetic bindings, schema evidence
and authentic downstream qualification remain required. The independent ordered
line grammar has initial lexical support and direct contextual typed
occurrence bindings, plus bounded fixed-tag nested and nullable child blocks.
Approved polymorphic child tables, count-dependent nullable sequences and
count-free collections with explicit bounded extents are now supported in
native record plans using registered factories and exclusive
contextual layouts. Ownership-bearing reflected parent bindings remain open.
Explicit external ordered schema selection now has an initial
provider/evidence preflight for standalone records; generic schema compilation,
contextual physical evidence and authentic downstream qualification remain open.
Full nested named-field reconstruction, optional occurrence lookahead and
preservation of lexical evidence through semantic edits remain required.

The additional [derived serialization consumer assessment](development/derived-serialization-feedback.md)
records initial generic transform, optional compression, array rearrangement,
inclusive length, checksum and indexed-region implementations. They require
normal core and explicitly enabled adapter qualification; the optional zlib
adapter does not become a core dependency or a new required SDK. Retained
physical evidence, coupled cursor plans and authentic consumer integration
remain open. No existing release gate is changed.

The [historical object consumer addendum](development/historical-object-consumer-feedback.md)
records R12–R19 as development objectives and a complementary synthetic
historical-format acceptance milestone. No mandatory release gate is added or
removed, and no implementation qualification is claimed by this update.

The [recursive record checkpoint](development/recursive-record-handoff.md)
qualifies typed recursive staging grammars; the existing reflected ownership,
portable evidence and authentic consumer integration work remains open. The
owner clarified that ZaxReadTest participates in determining LO6RS completion:
exercise authentic independent assets throughout development and feed generic
failures back into library regression tests. No release gate is added or waived.

The contextual class qualification now includes unknown-class factory and
opaque replay preflight, inherited shims in standalone Text definitions, and
contradictory Text layout inventories. These are focused local checks, not
completion of the custom reconstruction or contextual editor release gates.
The [supplementary metadata worklist](development/supplementary-metadata.md)
keeps the preservation increments separate from historical formats. A standalone
experimental typed carrier now preserves primary structural bytes and nested
metadata; direct-document integration, dictionary/graph identity and contextual
applicability remain release work.

The initial 0.1.0 release is still gated on completion and qualification. The
latest slice adds public fixed-extent Binary headers and recovery of unknown
fields of known native classes with original dictionary and graph provenance.
The bounded direct-object and forest recovery slice now shares that provenance
mechanism, with transactional root attachment and conservative direct-reference
restrictions.
See [the Binary recovery contract](configured-binary.md#recovery-contract-and-remaining-work).
Finish unavailable-class reconstruction and typed promotion, general schema
providers and grammar extension contracts, and the
remaining resource/API audits. Run the full clean Debug and optimized matrix
on the final source, optional engines where available, and sanitizer/fuzz
qualification before beta/RC. The cognitive clarity closeout subsequently accounted for 235 engine-free
Linux Debug CTest entries (223 passed, 12 configured skips, zero failures);
see [checkpoint 22](development/understandability-progress.md#checkpoint-22--final-cognitive-clarity-closeout).
The owner formatted the source and generated the checked-in reference after
that baseline. The exact release candidate still requires qualification.
An earlier full Linux Debug baseline after the `1f983d9` owner formatting
and resource-collection portability repair is 199 passed, 11 skipped, zero
failed (101.47 s). The owner confirmed the portability repair at `1f392e5`
on Intel macOS/AppleClang: 199 passed, 11 scripting skips, zero failures
(228.09 s serial). Optional-engine and final-candidate qualification remain
open; see verification history.
ALife remains a terminal acceptance application; a graphical UI is not a
release requirement. Owner formatting checkpoint `6e74713` is preserved; final
qualification will apply to the exact candidate source. Historical external verification requires external fixtures
and is separately tracked, not a claim of 0.1.0 compatibility.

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
  unavailable. Do not infer support from a successful Linux build. In
  particular, qualify both libstdc++ and libc++: Clang and GCC using the same
  standard library are not two independent library implementations. The owner
  reported an Apple libc++ build failure at `1f983d9` (container assignment of
  nonassignable resource indices); the owner confirmed the subsequent repair
  at `1f392e5`. Requalify the exact final candidate on both standard libraries.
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
requirements. Actual historical external integration requires verified format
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
| R03 | Corrected: separate strict/permissive reconstruction entry points and dependency contracts. Every native reflected class has a runtime derivative; automatically generate both native derivative types using shared declarations where possible. Unknown factories are obligations only of applicable permissive targets. Both loaders support authoritative runtime definitions. | Named strict/permissive APIs and explicit recovery factory contracts now separate ordinary pointer reflection from unknown factory linkage. R04 generated bridges are integrated with these entry points. The underlying modal implementation, full recovery-code isolation and automatic base enumeration remain open. [Method-list/inheritance experiment](research/automatic-native-derivatives-2026-11-27.md) remains historical research. |

Do not reopen these decisions without new evidence. In the next review batch
consider the concrete remaining policy questions for resource borrowing,
class registration and metadata rather than re-asking R01–R03.

## External-format acceptance workstream (owner direction, 2026-11-27)

Use independent consumer formats to exercise the existing extensible
reflection, reconstruction and persistence contract, not to replace
LO6RS's semantic model or default Text. This updates the priority of the
research workstream; it does not approve every proposed API, upstream quirk,
additional dependency or release/platform policy. Maintain independent
implementation, provenance, TDD and ALife acceptance.

| Work item | Evidence required to close it | State |
|---|---|---|
| A.1 Explicit counted legacy codec | Distinct opt-in tag; same bytes; migration of original Maze assets; normal ALife editor uses revised text | Implemented in this slice; see verification history |
| A.2 Global default Text | Ordinary consumer/test migration including legacy recovery layouts and scene/localization tools; no competing normal default | Default switched; actual ALife Git merge and pre-merge full 172-test regression passed; final release matrix remains Gate E |
| C.1 Text format | Pinned upstream grammar and representative legal fixtures; independently configured exact reader/writer | Open |
| C.2 Binary formats | Representative authorized fixtures; distinguish specialized asset envelopes from generic object persistence | External grammar and verification remain open |
| C.3 Structural extensibility | Context-aware labels, implied types, multi-root bounded sections, parameterized construction/body; common core reconstruction | Context-aware collection openings/item prefixes, implied tree class headers, bounded multi-root tree sections and parameterized tree construction and specialized tree body framing implemented with synthetic fixtures; independent staged graph sections and alternate identities implemented; paired contextual graph construction/body hooks, per-field payload framing and file-local resource dictionaries implemented in synthetic fixtures; arbitrary layouts still require consumer codecs |
| C.4 Property coverage | Associative types, legitimate title-mode dynamic properties, image/bulk data, geometry and safe C-string semantics; editing/undo/retention | Ordered/hash maps and owned image/bulk values implemented; specialized map/image UI remains; reusable geometry, owned C-string values and title-mode dynamic properties implemented; external section syntax unverified |
| C.5 External verification | Both directions where upstream support exists, deterministic bytes where applicable, malformed input and allocation/rollback cases | Open |
| D/E Integrated and release acceptance | ALife and full release-gate verification, engine-free and applicable optional adapters | Full reconciled engine-free Debug integration verified; optimized, sanitizer, optional adapter, external-format and platform qualification remain open. Gate E remains open |

Exact external compatibility requires verified format knowledge, authorized
fixtures and an independent verification oracle. These do not block generic
work. R01–R03 were resolved on 2026-11-27. Reconciliation preserves those
decisions; see the current verification record.

Gate B owning-tree population inference shares graph recovery; automatic
native-base narrowing is implemented in structurally scan-capable named formats
and embedded aggregation through selected ordinary fields is implemented.
The instance-level typed reflection overlay closes the ordinary inspection/edit path for present promoted values; direct-object aggregation also shares the same transactional finalizer. Consumer-supplied metadata capture and validation are implemented; generic recovery acceptance is verified, with external-envelope recovery dependent on the available framing/schema.

### Review R04 — automatic internal native bridges (direction resolved; generated contracts implemented and integration verified)

Owner clarification (2026-11-28): generate both native unknown and runtime-defined bridge implementations through the ordinary native class definition terminator, currently `LO6RS_END_CLASS()`. The suggested internal names for a native `CWall` are `CUnknown_Internal_CWall` and `CRuntimeDefined_Internal_CWall`. These are implementation-only types, not serialized logical classes. Collision-free template equivalents may be considered because the existing terminator has access to `Lo6rsSelf` rather than a preprocessing token for the class name. The owner has clarified the direction, not selected a specific C++ implementation technique.

Additional owner clarification (2026-11-28): the ordinary class-definition terminator consumes a scoped `DEFINE_EACH_METHOD_FOR_LO6RS(X)` X-macro list after the property definitions, then the consumer undefines it. This supplies the named method signatures needed to emit the overridable native methods in **both** generated bridge classes, not just their factories. A generic template specialization by itself cannot generate arbitrary named virtual overrides. The implemented entry starts with the bare `required` or `fallback_allowed` policy token (owner clarification: no generic Boolean or redundant qualification). The macro supplies the scoped `RuntimeOverride` qualification for registration and selects distinct runtime expansion macros by token pasting. Both are exercised by the generated-method fixtures; Boolean and unrecognized policy tokens must fail compilation. Header-visible inherited method contracts compose automatically; a scoped list hidden in another implementation file must be made visible or explicitly composed.

Acceptance criteria:

- One per-class description of the extensible native methods drives both bridge implementations and, where applicable, reflected registration. Ordinary method reflection remains available for non-overridable methods. Test inherited extensible and abstract methods, overloads, const and void methods, qualified native fallback without recursion, missing required runtime bindings, explicit unknown-class fallback/error behavior, final types/methods, and compile-time diagnostics for unsupported signatures. Classes with no additional extensible methods should not require an empty list declaration. Preserve the existing parameterless terminator if feasible; do not silently drop inherited methods or introduce a JavaScript dependency.
- A concrete eligible native class needs only its usual declaration and reflection definition. Neither separate bridge macros nor per-base runtime bridge declarations are necessary for ordinary use.
- Recovery of multiple missing logical classes uses the compatible generated unknown native specialization, with independent inferred definitions, diagnostics, properties and persistent names. Runtime definitions use the separate generated authoritative bridge and normal typed storage. Neither family adds a JavaScript dependency.
- Ordinary examples do not name, register, cast to or authorize generated implementation types. Authoritative runtime definition authorization remains explicit; unknown authorization uses logical identity and inferred native base. Internal implementation descriptors must not be ordinary authorable classes.
- Final types cannot generate derived bridges. Abstract bases, exceptional constructors and application-specific native virtual behavior retain typed customization and safe compile/link enforcement where a compatible factory is required. Method descriptors alone cannot synthesize arbitrary C++ virtual overrides.
- TDD covers ordinary concrete bases without extra macros, split translation units and archive symbol retention, multiple logical classes, metadata validation, graph/tree recovery, runtime definition creation, rejection cases and ALife. The existing explicit factory APIs and fixtures need deliberate migration rather than indiscriminate deletion.

This remains the normative direction in design §§7 and 9. The generated bridge implementation consumes the scoped list and header-visible inherited contracts; ordinary examples no longer declare implementation types. The normal terminator rejects unconstructible automatic bridges, explicitly named exceptional permissive targets must resolve an out-of-line factory symbol, and non-final no-bridge native classes cannot be explicit permissive targets. Strict-only reflected pointers impose no such link dependency. Runtime-selected descriptor/root hints still require validation. A hidden, incomplete scoped-only inherited contract fails native registration or compilation. See the runtime-class guide and verification history.

See [Gate A–D evidence audit](gate-abcd-audit-2026-11-28.md) for pre-merge acceptance traceability and limits.


## Documentation/design audit follow-up (2026-11-28)

[Audit](documentation-audit-2026-11-28.md) reviews all tracked guides and maps
remaining obligations by design section. The 173 original reconciled Debug
entries and 11 executable documentation tests passed in separate matching
configurations. Keep these tests in the normal inventory. Specifically track
lossless typed candidate inference (§7), borrowed resource payload lifetime
(§1), combined physical-format acceptance (§7), and script-originated native
dispatch and persistent callable expiry (§9). No new owner disposition or
scope reduction was made. A complete Debug result does not finish Gate E.

### Lossless inference follow-up

The §7 population requirement now has exact-decimal Text/LegacyText evidence,
whole-population candidate rejection, bounded witness generation and independent
format equivalence hooks. See [unknown recovery](unknown-recovery.md). Ranking
and cross-read provisional-schema reconciliation remain owner-policy questions.
Historical format acceptance and remaining borrowed-resource, script-callable and
qualification obligations are unchanged.

### Scoped borrowing, canonical discovery and retained callable follow-up

Gate D now has an explicit scoped retaining payload access mechanism, including
cycle roots, reassignment, and failed-load rollback. Direct raw access and
catalog lifetime remain caller preconditions. R02 ordinary examples and directory
discovery use exact canonical names; transitional internal alias storage remains.
Gate C now has a Duktape function snapshot with closure state, final-root release,
engine-expiry rejection, and generated native dispatch from JavaScript-originated
classes reconstructed through normal strict persistence. The engine-neutral core
remains independent. ALife's optional provider uses retained handles. Gate B
strict/permissive isolation, richer recovery and the exact-decimal versus
format-round-trip candidate policy remain under review; no requirement has been
waived. Combined independent and historical format acceptance and full Gate E
qualification remain outstanding. See verification history for actual runs.

### JavaScript species acceptance follow-up

Gates C/D have additional evidence from independent trusted scripts defining
new reflected classes, runtime inheritance, metadata, array properties,
ordinary editor undo/redo, generated native virtual dispatch, reproduction
and cross-process strict Text/Binary/Wire replay. Engine-free operation
continues to work; the optional mode rejects use without its adapter.
The probe of native embedded Genome access exposed an outstanding script
interop boundary. No arbitrary JavaScript-defined CType, script closure
serialization, general hot reload or new release policy is implied.
See the verification history; Gate E and independent historical-format
acceptance remain open.

### Second-engine acceptance follow-up

Gates C/D now have concrete evidence for Node-hosted V8 and Duktape through
the same JavaScript conformance source, ordinary species/runtime ALife
acceptance and cross-process replay through Text/Binary/Wire in both
engine orders. Selected 16/16 GCC Debug tests passed. Engine-free core
remains independent; no publication or historical-format qualification
claim follows. See verification history for precise boundaries.

### Cross-language acceptance follow-up

Gates C/D now have additional Lua-originated species and three-runtime
cross-process reconstruction evidence. Lua remains experimental: the normal
5.4 SDK build and nonlocal allocation-failure handling are not qualified.
The combined selected 20/20 and focused Lua sanitizer result do not close
Gate E or historical compatibility. No new mandatory scripting dependency
or release scope change.
