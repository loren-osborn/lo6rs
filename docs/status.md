# Current implementation status

LO6RS is an independently implemented C++20 library in pre-alpha development toward
0.1.0, not a completed production game engine or authenticated implementation
of historical external formats. This guide helps developers evaluate what they
can use now, what is experimental, and what still needs design or qualification.
The [agreed design decisions](design-decisions-2026-11-25.md) govern intended
scope; the [roadmap](roadmap.md) tracks remaining requirements. They are not
lists of already delivered functionality.

**December 13 update:** last owner-confirmed external CI green is `c00835f1`.
Later WIP increments retain focused qualification only. Native Binary/Wire
scalar operations now use immutable structured results and can be used in a
narrow header without compiler RTTI or exceptions; the full library cannot yet
claim that capability. See [error handling](error-handling.md),
[portability restoration](development/portability-restoration.md) and
[build efficiency](development/build-efficiency.md). Coverage comparison
checks exact source-line and branch evidence; probe de-instrumentation was not
adopted after the local experiment showed no speedup. An eighth reviewed
stream/checksum consolidation cohort reduces the local four-suite coverage
build from 16.52 to 10.82 seconds with identical measured and covered source
line identities. Native Text-name and canonical decimal graph-identity result
operations now also compile independently with RTTI and exceptions disabled;
legacy object and graph APIs remain transitional. Full matrix qualification
is outstanding.

**December 10 update:** owner-confirmed external CI green at `684d0a2`.
Later `f299f098` includes explicit polymorphic child tables, bounded count-free
collections, reversible transform pipelines, optional zlib, planar rearrangement,
fixed-width inclusive lengths, computed checksum frames and checked byte regions.
These are scoped experimental features, not a complete historical-format reader
or release candidate. See the [current goals and roadmap](development/current-goals-and-roadmap.md)
and [derived serialization handoff](development/derived-serialization-handoff.md).
The subsequent [mixed representation increment](development/mixed-representation-handoff.md)
adds opt-in counted strings with an excluded mandatory NUL and bounded ordered
byte-region digest evidence. The [recursive owning record checkpoint](development/owned-record-handoff.md)
qualifies direct native shared-owning fields and vectors; the
[named slot checkpoint](development/named-record-slots-handoff.md) qualifies
explicit presence/name/body composition, duplicate policy and direct reflected
parallel name/nullable owning vectors. Other ownership forms, structural graph
references and full consumer acceptance remain open. These are focused local
results, not a green external matrix. Feature work was paused for the
[documentation and comprehensibility review](development/documentation-review.md).
The [interface-layer pass](development/documentation-review.md#december-11-pass-interface-comprehensibility)
clarifies reflected-layout construction and class override selection without
changing the underlying persistence contracts. The initial [serialization
options/context split](serialization-options.md) separates reusable caller
configuration from active execution, with fresh independent document state. The owner subsequently authorized scoped R20–R25 feature work. The
[packed-record guide](packed-records.md) introduces opt-in bounded bit integers,
mixed reflected bit groups, frozen numeric variants and byte-ended EOF records.
The [assessment](development/packed-stream-assessment.md) distinguishes the
qualified subset and remaining work.

## Contents

- [Implemented capabilities and explicit boundaries](#implemented-capabilities-and-explicit-boundaries)
- [Choose a persistence strategy](#choose-a-persistence-strategy)
- [Optional adapters and integration](#optional-adapters-and-integration)
- [Native object scope](#native-object-scope)
- [ALife integration example](#alife-integration-example)
- [Verification scope](#verification-scope)
- [Initial public release target](#initial-public-release-target)
- [Historical implementation checkpoints](#historical-implementation-checkpoints)

## Implemented capabilities and explicit boundaries

Use this table as an evaluation overview. Follow the usage guide for the exact
operation and the current review/verification records for evidence. Older
checkpoint descriptions follow the table rather than being prerequisites to it.

| Area | Available | Important limitations | Guide |
|---|---|---|---|
| Reflection | Native member access, single inheritance, methods, dual names, semantic descriptors, executable-local native property constraints and independent physical/interaction bindings, generated native bridges, static and trusted runtime registration, live read-only class/property/type/method/parameter metaclasses and portable runtime-class declarations | Not general C++ reflection; no arbitrary multiple inheritance, ABI synthesis or complete persistence of compatibility environments | [Architecture](architecture.md), [self-reflection](self-reflection.md), [portable schema](schema-definitions.md) |
| Value types | Numeric bounds, semantic defaults, named enums, packed fields, arrays, vectors, native associative maps, `CVirtualMap` and `CMap`, `CVirtualList` and fixed/variable list property descriptors, optionals, legacy images and geometry, reflected `CColor`, `CPoint<T>`, `CLine<T>`, `CRectangle<T>`, `CPolygon<T>`, C strings, custom codecs and runtime-owned values | Exact portable collection-wrapper storage reconstruction, broader structural collection bindings and general nested class-policy selection beyond the qualified opt-in profiles open | [Semantic types](semantic-types.md), [collections](collections.md), [runtime values](runtime-values.md) |
| Metadata | Application-linked class/property schema, required and optional typed attributes, validation before publication and read-only inspection | Metadata is not automatically serialized; inferred evidence is not authoritative metadata | [Metadata contract](metadata-contract.md) |
| Resource catalogs | Named static/dynamic lists, typed retaining indices, lazy loaders, same-name reinstatement, dependency validation and explicit purge including supported same-list cycles | No asynchronous loading or general concurrency; native changes outside managed paths may require explicit audits; transitional asset aliases remain | [Catalogs](catalogs.md) |
| Allocation | Link-selected provider, allocator-aware strings/containers, shared ownership adapters and PMR interoperability | Not universal allocation interception; provider must remain valid through startup and teardown | [Memory](memory.md) |
| Ordered structural layouts | Typed ordered fields, derived physical-only metadata, dependent raw extents/counts, independent optional/collection/nested values, snapshot plans, existing count/marker codecs and shared bounded transport | Trusted native and direct reflected bindings, compound values, explicit inline structural bodies, derived locals and complete-record checks; opt-in native Text and initial bounded Binary/Wire embedded selection; portable declarations remain open | [Ordered record layouts](record-layouts.md) |
| Recursive and named owning records | Recursive structural grammar references, direct native shared-owning properties and vectors, nullable and class-name-selected bodies, independent slot name/presence/body encoding with explicit duplicate policy | Tree semantics reject repeated identities and cycles; other ownership shapes, portable recursive schemas, structural graph references and complete consumer acceptance remain open | [Recursive owning bodies](record-layouts.md#bind-recursively-owned-reflected-objects), [named slots](named-record-slots.md) |
| Specialized Text objects | Punctuation-framed structural bodies, typed-call dynamic suffixes, optional exact names for embedded values and vectors, mandatory canonical names for standalone definitions | Explicit native Text plans and opt-in direct/tree/inline-graph traversal; configured lexical profiles and global factory aliases remain open; separate bounded Binary/Wire direct policy available | [Structural Text example](record-layouts.md#punctuation-delimited-text-bodies-and-object-identification) |
| Bounded Binary/Wire embedded bodies | Opt-in exact-class value-body selection in direct objects, trees, forests and ordinary table graphs; packed Binary, qualified dictionary Binary and byte-oriented Wire; enclosing traversal and framing retained | Independently addressable selected definitions, nonstandard envelopes, recovery and asset/profile integration remain open | [Named serialization](named-serialization.md#opt-in-bounded-binary-and-wire-embedded-bodies) |
| Legacy geometry compatibility | 27 original fixtures plus 36 ALife documents; reflected polygon storage, historical profiles, indexed bounds, exact-byte round trips and collection replacement checks | ALife canonical descriptors with independent field and interaction bindings; legacy descriptor factories isolated in an explicit header; replacement of remaining application bindings and full qualification remain open | [Legacy geometry](legacy-geometry.md) |
| Object metadata preservation | Prepared body coverage query, fixed-field rejection of dynamic/retained metadata, registered dynamic vocabulary checks for ordinary reflection, optional typed Text suffix for compact reflected geometry | Per-body structural capability, not graph-wide fidelity; no implicit fallback or portable dynamic-section declaration | [Metadata preservation](record-layouts.md#object-metadata-preservation) |
| Persistence | Strict reflected direct-object, tree/forest and graph operations, identity and class validation, configurable codecs, schema profiles and bounded streams | No authenticated historical formats, universal cross-format conversion or hostile-input certification | [Serialization](serialization.md), [stream formats](stream-formats.md) |
| Compatibility authority | Application-controlled Binary schema/version mismatch decisions and explicit historical profiles | Permissive mode and explicit narrower policies authorize their supported operations without redundant callbacks; unapproved known-field discrepancies require approval; broader per-format and value-level mismatch policy remains open | [Asset contexts](asset-contexts.md#application-authority-over-binary-mismatches) |
| Recovery | Explicit permissive loading, typed compatible placeholders, read-scoped class/property inference, retained opaque bytes, candidate proof, four-alternative fallback storage and typed editing in supported formats | Cannot infer arbitrary semantics from bytes; unknown classes and arbitrary custom representations require format capabilities or trusted hints | [Unknown recovery](unknown-recovery.md), [fallback values](fallback-values.md) |
| Editing | Headless and stream editing, nested collections, generic/dynamic properties, composite controls, transactional mutation, optional retained undo/redo | Does not own arbitrary application state or roll back arbitrary native side effects | [Editing](editor-scripting.md) |
| Runtime classes | Trusted authoritative definitions, ordinary reflected properties, inherited native virtual overrides and engine-neutral script declarations | No class unloading, hot replacement, general reentrancy or untrusted script sandbox | [Runtime classes](runtime-classes.md) |
| Localization | Context-aware source keys, language packs, extraction with resource provenance | Application selects packs and extraction inputs; no atomic output directory replacement | [Localization](localization.md) |
| Networking | Static Wire, explicit ordered dictionary negotiation and batched reconciliation, bounded messages, dependent Binary graphs, recordings/replay, serializable CEvents | No final live protocol, adaptive strategy or automatic event routing | [Stream formats](stream-formats.md) |

### Recent implementation context

The preceding shim preflight checkpoint starts from the owner's `c1757c7b` format/API
reference revision. Unknown-class recovery and opaque replay preflight selected
shims; standalone native Text definitions preflight inherited shims; supplied
Text layout evidence cannot contradict a selected shim even under an advisory
policy. Unshimmed advisory/recovery policies are unchanged. Eleven selected
strict Clang contracts, both independent reconstruction helper header checks
and 63 unchanged fixture hashes pass locally. The [metadata carrier worklist](development/supplementary-metadata.md)
records the preservation slices. The initial standalone experimental carrier
now round-trips registered scalar/string metadata through explicit structural
paths, including inline objects, vectors and positional lists, in separate
packed Binary/Wire buffers. Existing primary and historical formats are
unchanged. The preceding shim and editor results below remain historical.

Contextual class profiles now have initial exclusive named-schema enforcement
and a shared contextual instance-property/editor resolver. Direct mapped
properties support checked edits and undo/redo; adapter projections are
read-only, and replacement of native compounds containing a shimmed embedded
class is restricted to prevent loss of omitted state. See the
[contextual editor guide](editor-scripting.md#editing-through-a-game-specific-compatibility-context).
Remaining contextual controls, synthetic edits and complete reconstruction
qualification are release work, not completed features. The focused local
checkpoint passed 12 Clang contracts (including ALife), two GCC contracts,
and all 63 frozen fixture hash checks. Full release qualification remains
outstanding.

Memory-backed and sequential stream-backed bit cursors support explicit
extent, independent packing and significance orders, aligned byte transfers
and padding with structured errors. Unsigned, signed, Boolean and IEEE
floating bit codecs, bit-length frames and bounded byte-codec bridges share
those cursors. Ordinary prepared documents now also offer independent
byte-stream floating bit-pattern bindings. Known-layout prepared direct objects now execute bit-level Booleans and
byte properties through a shared cursor; general graph and per-property
integration remains open. Named serialization modes and virtual root/direct
plan selection are available through `lo6rs/serialization/modes.hpp`. See the
[December 8 serialization status breakdown](development/serialization-status-2026-12-08.md)
and [stream composition](stream-formats.md#bounded-bit-cursors) for the
remaining work.

## Choose a persistence strategy

Ordinary `format<CText>()` is the count-free readable encoding. The old
`MergeText` source alias has been removed. Trees reject repeated objects; graphs preserve aliases and
cycles. The normal graph writer emits definitions on first encounter; the
current reader can also accept forward references. Ordinary tree reads and graph
population ownership have different lifetime contracts. See [the persistence decision guide](persistence-guide.md) before choosing an API.

The compiled default profiles (`default_stream_text()`,
`default_stream_binary()`, `default_stream_wire()`) share a document interface.
The dictionary Binary profile supports known-class opaque field recovery in
ordinary direct objects, trees, bounded forests and graphs, with retained
provenance and supported framing. `format<CBinary>()` still uses the original
packed encoding. Altered encodings must explicitly establish safe opaque
recovery; a successful ordinary strict read is not evidence of that capability.
See [Binary recovery](configured-binary.md#recovery-contract-and-remaining-work).
The [named mode registry](named-serialization.md) and virtual class-specific
selection support bounded direct-object reads and writes. For new roots and
independently framed nested payloads the host establishes the plan before I/O;
opt-in [native Text nested selection](named-serialization.md#opt-in-nested-text-document-bodies)
now supports direct, tree and inline-graph operations. The opt-in
[bounded Binary/Wire embedded policy](named-serialization.md#opt-in-bounded-binary-and-wire-embedded-bodies)
also supports qualified direct, tree, forest and ordinary table graph operations.
General nested selection and reader document-plan discovery remain open. The
[application envelope version hook](asset-contexts.md#version-discovery-during-a-read)
is covered by a synthetic two-layout regression under one fixed compiled
Binary plan; the application selects translations, not physical codecs.
Explicit external dictionary providers and routed Binary sections with a host
transaction contract are implemented. General source selection, storage
adapters and fully streaming multi-source operations remain development work.

Unknown fields/classes, arbitrary external grammar components and compatibility
profiles have different restrictions; check the relevant guide rather than
assuming every combination is implemented. Same-format preservation of opaque
fields is not a promise of whole-file byte equality, particularly for known
native values or newly assigned graph identities.

## Optional adapters and integration

| Component | Verification boundary |
|---|---|
| Core | Header-only, C++20; full core currently requires RTTI and exceptions pending mandatory [portability restoration](development/portability-restoration.md). Native casts work in a narrow RTTI-disabled target; no third-party SDK required. Source and installed consumer contracts exist. |
| Duktape | Real-engine conformance and ALife replay exercised using the explicit Debian 2.7 ABI configuration in Linux; matching official SDK qualification remains separate. |
| Node/V8 | Node 22.16.0 / Node-API 8 conformance, ALife and cross-engine replay exercised. |
| Lua | Experimental 5.4 adapter, tested against actual Debian 5.4.7 runtime using explicit local ABI declarations; official development headers and broader platform qualification remain outstanding. |
| PhysicsFS | Optional archive overlays and virtual resource discovery; historical owner Intel macOS SDK verification recorded in [status history](status-history.md). |
| UI | Headless/stream and ncurses paths exercised historically; Qt and Dear ImGui SDK qualification remains outstanding. |
| Documentation | Handwritten guides, executable examples and [generated API reference](api/README.md); optional Doxygen XML/HTML and Markdown regeneration tooling. Source remains authoritative for constraints and exact signatures. |

The scripting adapters support retained named callable snapshots and checked
engine expiry; mutable registered host callable state persists across calls.
The explicit [ILCPL neutral bridge](ilcpl-integration.md#explicit-neutral-interoperability)
shares existing guarded object identities and retained callbacks with independent
ILCPL bindings. Real Node/Duktape/Lua shared-session and independent ILCPL Node
interop regressions pass locally, including rejected conversions and expiry.
They remain trusted synchronous integrations, not a sandbox. No adapter is
required for native reflection or runtime class definitions. See
[build options](build.md#options-and-optional-adapters) and
[scripting](scripting.md) for configuration and limitations.

## Native object scope

Native `CObject` subclasses normally support default construction, copy
construction and copy assignment; equality comparison is not required. These
are conventions with exceptions. Reflected operations validate descriptors;
ordinary native access remains ordinary C++. Copyable snapshots underpin
editing and rollback. Noncopyable resource payloads are supported; arbitrary
noncopyable reflected values are outside the current ordinary value contract.

Application ownership matters: an `CObjectGraph` retains reconstructed nodes,
resource catalogs own their loaded payloads, and an editing/scripting session
usually borrows objects. The resource collector is not a garbage collector for
arbitrary `shared_ptr` cycles. See [object lifetime](serialization.md#object-lifetime-after-reconstruction)
and [catalog retention](catalogs.md#retention-is-independent-of-loading).

## ALife integration example

[ALife](../examples/alife/README.md) is the terminal-based acceptance application.
It exercises named prototypes, a separate original level and live graph,
identity, runtime species, seeded simulation, migration, localization, custom
value formats, unknown-data inspection and live editing. Native, JavaScript
and Lua hosts exercise a shared application model. Its [developer guide](../examples/alife/DEVELOPMENT.md)
locates the independent model, simulation kernel, persistence, presentation,
runtime hosts, scenarios and acceptance checks. The application is not a
separate game engine or proof of historical compatibility.

## Verification scope

The ILCPL integration closeout (based on `de5713c3`) passed the full configured
Linux Clang Debug build and 284-entry regression inventory: 283 passes, one
PhysicsFS skip, zero failures. This includes all 40 ILCPL tests, actual Node,
Duktape and Lua adapters, three-engine ALife acceptance, and both independent
LO6RS consumer contracts. Duktape and Lua used the documented local runtime
ABI paths. The neutral boundary passed an installed-header GCC 14.2 check and
an installed-header Clang ASan/UBSan check. The Python CI utilities recorded
81 passes and two environment-dependent skips. Cross-platform CI, actual
unavailable SDKs, coverage and regenerated references remain to be verified.
See [the integration contract](ilcpl-integration.md#qualification-boundary-and-next-work).

Checkpoint 17 (`d632c0b`) records 36 selected passes in a Linux Clang Debug
configuration with Duktape, Node and the explicit local Lua runtime ABI probe,
including cross-language replay and optional-engine detection. It also records
engine-free, consumer, GCC and sanitizer checks. These are selected results,
not a full current regression or release matrix. Checkpoint 18 concentrates on
handwritten documentation; all 15 documentation programs and the converter
fixture suite passed in the selected Linux Debug run. Checkpoint 19 repairs
class publication and compiled Binary reentry checks, centralizes Context
boundaries and normalizes graph envelope selection: 35 selected native
tests passed; 18 serialization comparisons in a separate witness program
were byte-identical. CP 20 scopes physical and graph reconstruction state;
22 selected tests and independent consumers passed. CP 21 clarifies recovery
stages and shared snapshots, validates default factory results, and completes
the individual source-size cohesion review. Fourteen focused final-source
suites passed and all 18 serialization witnesses remain unchanged. The final
[clarity closeout](development/understandability-completion.md) records the
completed implementation/documentation scope and all fifteen design-review
dispositions. The [progress ledger](development/understandability-progress.md#checkpoint-22--final-cognitive-clarity-closeout)
records final-source verification and remaining qualification limitations.
The complete final engine-free Linux Debug build and test inventory are
accounted for: 223 passed, 12 configured skips, zero failures. Enabled
Node/V8 conformance passed separately; all 18 serialization witnesses are
unchanged in Clang Debug and optimized GCC.
Historical full-suite runs are evidence for their respective revisions only.

The December 9 property-constraint checkpoint adds independent ALife grid
validation and exact editor failure rollback. Strict Clang Debug selected
CTest 8/8 and the strict GCC focused property-constraint suite passed;
114 Python tooling cases passed with two environment-dependent skips, and
all 63 frozen geometry/ALife fixture hashes match. This is not full current
CI or release qualification. See the
[active continuation checkpoint](development/continuation-handoff.md).

No universal portability, thread safety, real-time safety, stable binary ABI,
security audit or third-party license audit is claimed. Native macOS has been
exercised historically by the owner, but the current complete Debug/Release
and SDK matrix remains outstanding for the current source. The owner
confirmed external CI green at `684d0a2` on December 10; the subsequent
implementation through `f299f098` requires a fresh full external run. No external-format compatibility is implied by these results.

## Initial public release target

The owner selected 0.1.0 as the initial release, not a 1.0 compatibility promise.
The earlier cognitive clarity refactor is complete. A renewed documentation
and source-cohesion pass is active after the December 8 serialization work.
See the [governing roadmap](roadmap.md#owner-approved-sequence-2026-12-08)
and [current source review](development/source-cohesion-review-2026-12-08.md).
Current release priorities also include remaining qualification and external
historical-format acceptance work. The generated API reference is checked in; regenerate it
when public declarations or documentation comments change. See the
[release plan](release-plan.md) and [roadmap](roadmap.md) for the outstanding
requirements; this summary does not close or modify them.

## Historical implementation checkpoints

The [historical status archive](status-history.md) preserves the full previous
status document, including old capability tables and sequential checkpoint
notes. [Verification history](verification-history.md) retains detailed older
build evidence. The [understandability progress ledger](development/understandability-progress.md)
records the more recent refactoring and documentation checkpoints.
