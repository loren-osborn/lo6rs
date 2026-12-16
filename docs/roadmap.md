# Development direction and requirements traceability

**December 16 stability-first planning:** start with the [prioritized stability
and feature checklist](stability-and-feature-roadmap.md). It separates broken
existing contracts and CI qualification from remaining features, records each
item's origin, and preserves the original requirements.

**December 14 owner addendum:** [design migration decisions](design-migration/decisions.md)
record root/transactional layered compatibility mappers and configurable named
stream block dispatch (decode with automatic execution or decode then explicitly
execute, selected by the application). Qualify protocol/framing flexibility and
explicit handler routing; schedule after immediate exception-independence work.

**Latest migration checkpoint:** [sprint 36](design-migration/sprint-36.md)
connects graph reconstruction rollback and editor command grammar/rendering
to native results. Five previously diagnosed try sites were removed; the
full GCC actual-disabled umbrella remains red. The owner recommends prioritizing
the highest concentrations of `try`/`catch` boundaries. The [remaining blocker inventory](development/exception-migration-blockers.md)
records full compiler-disabled diagnostics and dependency-ordered work. The
foundation linkage decision and full disabled core remain unresolved. The
[continuation handoff](development/exception-migration-continuation.md)
retains all earlier release and consumer requirements.

This is a planning document, not an API guide. The [agreed design specification](design-decisions-2026-11-25.md) governs requirements; [current status](status.md) records available capabilities and verification. Do not interpret an item below as a commitment to an implementation algorithm or timeline. Evidence references identify representative source and test files, not proof of exhaustive coverage.

The [owner's pre-alpha API and historical-format policy](development/pre-alpha-policy.md) supersedes earlier blanket source/format compatibility language. Current defaults are provisional; external format definitions are application-owned.

The [shared C++ naming conventions](development/naming-conventions.md) record the source/API refactor and qualification boundary. The serialized data and scripting contracts are unchanged. Complete external CI, pinned formatting and reference generation separately from invocation development.

**Current checkpoint (December 10):** start with the [unified project goals and
roadmap](development/current-goals-and-roadmap.md), which reconciles the
consumer worklists with the original release gates and includes the owner
confirmation that `684d0a2` is externally green. The subsequent derived
serialization baseline `f299f098` is focused-qualified, not full CI-qualified.
See the [continuation prompt](development/continuation-prompt.md).
The [named-slot checkpoint](development/named-record-slots-handoff.md) is the
last feature increment before the owner-requested
[documentation and comprehensibility review](development/documentation-review.md).
The [advanced programming review](development/documentation-review.md#december-11-pass-advanced-programming-workflows)
is complete for this increment. The [interface-layer refactor](development/documentation-review.md#december-11-pass-interface-comprehensibility)
clarifies reflected-layout construction and class policy; continue the wider
source/API reference comprehensibility review. The [pre-alpha cleanup and
next interface worklist](development/interface-next.md) remove obsolete source
spellings and keep historical qualification outside core wherever practical.
The [options/context separation](serialization-options.md) is implemented in
its initial scope: reusable application options, private execution services and
explicit fresh independent-document state. Continue the remaining interface
worklist without adding compatibility aliases.
The owner has resumed scoped feature work with the consolidated R20–R25
requirements. See [packed stream acceptance](development/packed-stream-requirements.md)
and [implementation assessment](development/packed-stream-assessment.md).
Retain the comprehensibility review, R01–R19, original requirements and release
gates; do not claim completion from a focused local run.

**Current owner direction (December 12):** follow the [near-term engineering priorities](development/near-term-engineering-priorities.md): restore green CI, prioritize build and test efficiency in current development, and continue foundational RTTI/exception independence in parallel. Retain the original 45-second comparable behavioral test-execution aspiration; the owner now sets 45 minutes as an interim full-CI target and 10 minutes as the longer-term target. Repurpose existing CI jobs rather than add full builds for feature combinations.

**Previous owner priority (December 11):** restore the agreed RTTI-independent
and structured-result architecture before further packed-stream features.
See [portability restoration](development/portability-restoration.md) for the
native casting implementation and the remaining mandatory release gates.
All R01–R25 requirements and prior interface review findings remain in force.

## Doxygen and native class declaration consistency — owner direction (2026-12-16)

Correct the API reference on the active exception/RTTI development branch before
changing the native registration architecture.

- Remove stale Doxygen-only substitutions for the class declaration macros.
  Prefer expansion of the real source definitions, selectively if necessary;
  document any unavoidable parser-specific substitutions and test them against
  the actual interface. Preserve both `GetStaticClassInfo()` (static) and
  `GetClassInfo() const` (virtual), and keep warnings fatal.
- Configure the reference for a deliberate compiler feature profile. Document
  throwing entry points with explicit availability requirements for
  `LO6RS_HAS_EXCEPTIONS` or, where applicable, `LO6RS_ENABLE_EXCEPTIONS`.
  Distinguish compiler support from the opt-in propagation policy. Consider
  configuration-specific reference generation as a regression check.
- Resolve unmatched conditional Text declarations/definitions and README links
  to guides excluded from Doxygen input. Regenerate the checked-in reference
  with the pinned Doxygen version; test the XML, Markdown conversion, and
  freshness check without suppressing unrelated diagnostics.
- Separately audit and generalize the matched declaration/begin/end registration
  macro family for ordinary classes, header-defined inline classes, abstract
  classes, class templates, and core/internal registration. Preserve class
  identity publication, factory/bridge policies, application metadata
  requirements, template specialization registration, linkage and startup
  behavior. Keep abstractness independent of recovery/runtime bridge policy.
  Share implementation machinery across variants; retain justified bootstrap
  exceptions. Qualify representative positive and negative usage, multi-TU
  linkage and runtime reconstruction before migrating the existing classes.

December 16 documentation checkpoint: the full-reference Doxyfile now uses
real macro definitions and the compiler feature macro for exception support.
The pinned Doxygen 1.18.0 extraction succeeds in all three documentation
profiles, including the two restricted XML-only profiles. The generated API
check verifies all 39 direct core class macro invocations and the exception
availability notes against these profiles; the existing reference CI job now
runs it. See [reference regeneration](reference.md#compiler-dependent-api-availability).
The native class macro family generalization and actual compiler-disabled
core qualification remain open; the documentation profiles are not C++
compilation evidence.

## Contextual class descriptions — owner clarification (2026-12-09)

The [multi-game editor contract](asset-contexts.md#owner-approved-contextual-class-definitions-2026-12-09)
clarifies the governing migration roadmap. Before adding supplementary metadata
carriers, qualify exclusive per-class shims against native-only input even in
permissive mode, contextual class names, shared effective property resolution,
editor visibility and mapped edits, nested traversal, and context isolation.
Keep ordinary native reflection and physical encoding independent. Then resume
supplementary Binary/Wire metadata, remaining geometry bridge qualification,
portable declarations and comprehensibility work, followed by full strict
release qualification. Do not treat these milestones as completed until tested.

Initial exact selected Binary dictionary and named-field enforcement and
contextual direct-member editor mapping are implemented. Remaining work:
transactional synthetic/translated property editing, contextual control and
label declarations, safe compound replacement preserving omitted native state,
and audit of remaining schema/opaque/custom reconstruction paths. Qualify
these alongside supplementary metadata carriers, without automatically
restoring the native definition. A first experimental direct structural
layout now binds exclusively selected contextual value fields (see the
[record layout guide](record-layouts.md#direct-structural-layouts-for-selected-class-shims-experimental)); synthetic, managed and nested bindings remain open. Unknown-class recovery and replay now
preflight selected base-class shims; standalone native Text definitions
preflight inherited shims; supplied exact/supplementary Text layout evidence
cannot contradict a selected shim. See the [carrier design worklist](development/supplementary-metadata.md)
for preservation progress. An experimental separate-buffer carrier is implemented
for described standalone native structural Binary/Wire records, including
nested vector/list values. Integrate it into ordinary direct document plans
without changing their defaults, then qualify dictionary and graph identities,
contextual applicability and portable declarations.

## Serialization implementation checklist

See the [rolling serialization checklist](development/serialization-roadmap.md)
for completed building blocks, outstanding integration and release work.

## Current invocation redesign

The independent [ILCPL component](../embedded/ilcpl/README.md) establishes the native invocation foundation. Its [roadmap](../embedded/ilcpl/docs/roadmap.md) records the separately tested native invocation foundation and completed LO6RS dispatch migration. See the [integration decisions](ilcpl-integration.md) for the dependency boundary and LO6RS-specific naming and semantic-type decisions. Phase D1–D4 now use ILCPL production linkage, exact native signatures, prepared invocation, overload ranking, guarded typed object handles and retained callbacks. Native-only method and virtual-method registration need no semantic descriptor. The existing LO6RS rich script transport remains an application adapter, with explicit neutral value and callable interoperability for independent ILCPL bindings. D5 local qualification is complete (283 passes, one configured skip, no failures), including real Node, Duktape and Lua shared-session and ALife tests. The full compiler/SDK CI matrix, coverage and generated-reference jobs passed at `57383e4`, closing Phase D for the initial integration scope. The new strict-warning CI policy awaits external qualification. Independent standalone engine-binding work remains separate. The [asset-context environment](asset-contexts.md) now supplies strict/translated/permissive policies, version transitions, owned class and catalog bindings, whole-class translation, frozen schema evidence and scalar recovery in supported Text/Binary formats. The semantic CType track now has compile-time concept capabilities, a reduced base virtual interface, explicit geometry/localized semantic identities and discriminated variants. Explicit value-only compound and variant overrides now reuse context-local property bindings in Text and framed Binary. The [live self-reflection milestone](self-reflection.md) makes the actual class, property, CType, method and parameter descriptors CObjects, with read-only metaclasses, exact concrete numeric identities and checked casts. [Portable runtime-class declarations](schema-definitions.md) now round-trip through existing Text and Binary serializers and reconstruct scalar and consumer-approved compound property schemas atomically in a context. The principal milestone in progress is [configurable serialization](stream-formats.md#next-configurable-serialization-milestone). The initial physical inventory and [portable component/profile declarations](stream-formats.md#portable-physical-profile-declarations) are implemented. The application-controlled version notification envelope seam is covered by a two-historical-layout acceptance test using one fixed compiled Binary plan. A [bounded Base64 payload adapter](stream-formats.md#general-binary-to-text-adaptation) now composes arbitrary inner bytes with independently selected framing, including nested dictionary Binary documents. Declarative parameters and policy settings, independent dictionary encodings and destinations, additional physical components and real historical-format acceptance remain. Physical plans are chosen before I/O and are not switched mid-document. Additional self-reflection, automatic compound inference and safe native constraint relaxation should be advanced where this milestone needs them.

## Contents

- [1. Agreed scope and evidence](#1-agreed-scope-and-evidence)
- [2. Priorities for continued development](#2-priorities-for-continued-development)
- [3. External blockers and completion criteria](#3-external-blockers-and-completion-criteria)
- [4. Unresolved semantics — ask only when they matter](#4-unresolved-semantics--ask-only-when-they-matter)
- [5. Deferred, optional and rejected directions](#5-deferred-optional-and-rejected-directions)
- [6. Keeping this document current](#6-keeping-this-document-current)

## 1. Agreed scope and evidence

| Requirement (design section) | Current evidence | Remaining obligation or limitation |
|---|---|---|
| §1: ordinary collections distinct from named catalogs; shared/weak ownership | `lists.hpp`, `reflection.hpp`, `catalogs.hpp`; `tests/smart_objects.cpp`, `resource_collections.cpp`, `static_enum.cpp` | Copyable reflected members are the intended baseline (§14); arbitrary noncopyable snapshots are out of current scope. General shared-pointer cycles are not collected by LO6RS. |
| §2: static/dynamic catalogs, immutable names, stable in-run indices, ordered iteration, class catalog | `catalogs.hpp`, `lists.hpp`, `filesystem_catalog.hpp`; `tests/catalogs.cpp`, `class_catalog.cpp`, `resource_identity.cpp`, `filesystem_catalog.cpp` | Both name domains revalidated at publication (`tests/name_validation.cpp`); same-name tombstone reinstatement implemented; single-name catalog API migration pending; SDK-independent virtual discovery and optional PhysicsFS overlay adapter; real SDK integration passed on owner’s Intel macOS build at `c040afd`, not a built-in archive reader. |
| §3: counts separate from residency; explicit purge, checked deletion/null | `catalogs.hpp`; `tests/catalog_loading.cpp`, `catalog_candidates.cpp`, `catalog_retention.cpp`, `contracts/catalog.cpp` | Preserve independent loading and cleanup of failed payloads; do not reintroduce coordinated rollback. |
| §4: typed integer references, callback and common setter | `catalogs.hpp`; `tests/resource_properties.cpp`, `resource_collections.cpp`, `contracts/catalog.cpp` | Native edits outside managed/reflected paths are not automatically observed; owner-aware declarations and explicit audits are available. |
| §5: dependency DAG and explicit intra-list cycle collection | `catalogs.hpp`; `tests/catalog_graph.cpp`, `reflected_catalog.cpp`, `sparse_cycles.cpp`, `catalog_mutations.cpp`, `build_contracts/` | Preserve exact edge visitor contract; benchmark changes if optimizing. No requirement for a particular collector or acyclic-only mode. |
| §6: startup backend injection and five-tier override resolution | `editor.hpp`, `src/{ncurses,qt,imgui}.cpp`; `tests/editor_overrides.cpp`, `editor_transactions.cpp`, `editor_navigation.cpp`, `editor_collections.cpp`, `build_contracts/editor_formats.cpp` | Verify actual Qt/ImGui SDKs and extend controls where representative application needs justify it. Full graph deletion/native side-effect transactions are not established. |
| §7: paired format codecs, per-class profiles, graph identity, unknown data and typed placeholders | `formats.hpp`, `serialization.hpp`, `graph.hpp`; `tests/compatibility.cpp`, `unknown.cpp`, `unknown_classes.cpp`, `unknown_inference.cpp`, `address_identity.cpp`, `graph_mutations.cpp`, `build_contracts/` | Best-effort graph rollback continues after a throwing restoration (`tests/graph_rollback.cpp`); structural-scan-capable formats now narrow all instances of one serialized class together (`tests/unknown_inference.cpp`). Shared graph-scoped unknown class/property definitions, absent-field counts, missing required metadata and ranked whole-population candidate suggestions are implemented (`tests/unknown_definitions.cpp`, `tests/metadata_contract/main.cpp`). Consumer framed binary recovery and opaque-only capability gating tested (`tests/unknown_framed.cpp`). Opt-in whole-population graph promotion and typed editing with byte-preserving undo implemented; initial named-field owning-tree fallback and re-export with consistent base/hints (`tree.hpp`, `tests/merge_text/`). Owning-tree/forest population aggregation, diagnostics and opt-in promotion reuse graph recovery. Class-wide base discovery in capable named-field trees and final-location embedded population aggregation in trees and graphs are implemented (`tests/merge_text/`, ALife). Instance-level typed reflection integrates promoted values with editor and scripting; direct-object reads now also aggregate their ordinary embedded population transactionally; consumer-supplied inferred metadata capture and validation implemented; broader preservation and authoritative reconstruction remain. Independent staged graph envelope and alternate identities are tested; paired context-aware graph construction/body, individual-field framing and file-local resource dictionaries have focused fixtures. Generated native unknown/runtime bridges and scoped method lists now replace explicit bridge declarations in ordinary examples (R04); header-visible inherited method contracts compose automatically, incompatible ordinary native factories fail compilation, and missing explicitly named permissive exceptional factories fail linking; strict-only reflection remains independent. Dynamic descriptor selection is validated at use. Format-dependent recovery, custom-codec inference and cross-format fidelity remain limited. |
| §8: extensible wire codecs | `formats.hpp`; `tests/formats.cpp`, `build_contracts/` | Codec mechanism present; actual network protocol and synchronization deferred. |
| §9: authoritative runtime classes and optional scripting | `scripting.hpp`, `duktape.hpp`, `src/duktape.cpp`; `tests/scripting.cpp`, `duktape.cpp`, `contracts/presentation.cpp` | Native bridge remains experimental; generic-field CRUD, read-only binding, session-local conversion pairs, synchronous typed callables and optional Duktape named-global calls are implemented. Append-only runtime class registration and on-demand graph reconstruction work with compiled bridge members ([guide](runtime-classes.md)). `CRuntimeValue` owns one aligned native value; inferred required-key diagnostics exist. Initial authoritative runtime class/object family, multi-property layouts, ordinary reflected addressing and default-format persistence now work (runtime_layouts.cpp). Native override signatures, required/optional bindings, inherited runtime dispatch and host-installed Duktape method behavior are implemented (`runtime_dispatch.cpp`, `runtime_layouts.cpp`, `duktape.cpp`). Engine-neutral class declarations, host-selected type/bridge factories, typed consumer metadata and optional Duktape script-side registration are implemented (`script_class_declarations.hpp`, `script_class_declarations.cpp`, `duktape.cpp`). Instance-scoped typed reflection for promoted fields works in the engine-neutral session; consumer-supplied inferred metadata capture is implemented; Duktape retained global-function snapshots and expiry checks are implemented; arbitrary function-value marshaling and broader engine lifetime contracts remain outstanding. Do not select an engine for the core. |
| §10: localization key, startup pack, separate origins and invariant saves | `localization.hpp`, `filesystem_catalog.hpp`; `tests/localization.cpp`, `filesystem_catalog.cpp`, `contracts/presentation.cpp` | Application selects language and resources for extraction; no automatic archive traversal or concurrent pack updates. |
| §11–12: C++20, toolkit-neutral core, MIT, TDD and acceptance tests | `Makefile`, `CMakeLists.txt`, `LICENSE`, `tests/source_consumer/`, `tests/make_launcher/`, [testing guide](testing.md) | Additional platform and actual SDK verification; link-selected provider, stateless string and PMR adapters implemented (`memory.hpp`, `tests/memory/`), with allocator-aware string and PMR-vector codecs, localization storage, provider-backed reflection/catalog names and preserved opaque text; remaining ordinary storage and temporary strings, arbitrary non-PMR stateful-allocator policies, native type-erased allocations and unsupported SDK hooks must not be mistaken for provider coverage; no real-time/thread-safe guarantee. |

### §13: Semantic defaults and packed descriptors

Implemented in `reflection.hpp`, `bitfield.hpp`, `editor.hpp`, `scripting.hpp`
and the optional Duktape adapter. Named parameter defaults are independent of
validated semantic defaults; legacy method registration generates required
argument names. `CEnumeratedType` also supports integral storage, and
`CBitfieldType` supports Boolean/signed/unsigned/enum fields with readable
structured and compact integral persistence. See [semantic types](semantic-types.md),
`tests/semantic_defaults.cpp`, `tests/javascript_conformance/`, and ALife's status property.
Remaining: context-dependent defaults where needed, broader native default
construction, dynamic classes, and specialized GUI controls. Arbitrary
noncopyable member defaults are a documented limitation, not a completion gate.

### §14: POD-like native objects and property presentation

| Requirement | Current evidence / next obligation |
|---|---|
| Purpose-built, normally default/copy-constructible and copy-assignable CObjects | `reflection.hpp` preserves lifetime identity during native assignment; ALife checks its concrete classes and exercises assignment of resource-bearing objects, prototypes and graph roots. No equality comparison or deep cloning requirement. |
| Registered private members | Existing typed macro access permits intentional access; add explicit regression coverage as needed. |
| Normal / non-editable / hidden properties | Implemented in `CProperty`, shared editor enforcement and presentation tests. SDK-specific controls still require verification. |
| Composite property editor | Implemented explicit class-level registry, ordered participating fields, optional custom control and transaction-based editing. ALife position demonstrates hidden fields. |
| Optional derived enumeration label | Implemented deterministic ASCII-derived label in `CName`; explicit labels and collision checks preserved. |

### §15: Consumer-defined metadata (authoritative portion implemented)

The mandatory linked `application_metadata_schema()` provider and explicit empty schema, validated typed descriptor metadata, registration-time enforcement, native startup diagnostics, internal descriptor exemptions and typed C++ snapshot projection are implemented. See [consumer metadata](metadata-contract.md) and `tests/metadata_contract/`. Inferred graph/tree definitions report missing required keys and support consumer-supplied capture and validation of serialized metadata evidence. Optional defaults, inheritance, persistence and object-dependent provider construction remain unresolved. No prescribed application vocabulary.

## 2. Priorities for continued development

### Owner-approved sequence (2026-12-08)

This sequence governs the next development phases for LO6RS and embedded
ILCPL. It supersedes earlier proposed priority orders, not the outstanding
requirements themselves. Work in small, independently green TDD increments;
repair CI regressions before advancing. Complete the active phase before
shifting the main development effort to the next one. Necessary prerequisites
and correctness fixes may be addressed along the way. The public-documentation
scope review is complete before phase 2; retain the distinction between generic
library documentation and application-specific research.

| Phase | Main focus | Exit criterion |
|---|---|---|
| 1 | Shared bit/byte reflected execution (initial fixture implemented) | At least one real reflected class uses independently configured bit and byte property encodings in one continuous bounded stream. Verify actual bytes, reconstruction, alignment/extent, invalid values, truncation and transactional failure. Integrate into prepared operations rather than a parallel toy serializer. |
| 2 | Application-defined serialization types (registry implemented) | After the public-documentation scope review, expose `DefaultSerializationTypes` (provisional name) with Text, Binary and Wire on the serialization base abstraction. Dispatch takes an `unsigned int` mode, normally supplied by an enum; application enums use additional numeric IDs in the same registry. Map mode IDs to configurations. Preserve explicit configuration APIs and existing format bytes. |
| 3 | Virtual per-class selection (root/direct and opt-in native Text traversal implemented) | A CObject subclass can override the requested-mode dispatcher/selection hook, delegate to inherited behavior, choose an alternative arbitrary configured plan, or explicitly reject a mode (for example an image asset rejecting Text). Verify inheritance, both I/O directions, unknown/runtime bridges, nested boundaries and rollback. |
| 4 | Initial branch coverage (numerical gate suspended, 2026-12-08) | Retain the new regression tests and existing CI reports. The GCC branch-record percentage is not a reliable source-level decision metric; the owner approved proceeding without further coverage-tool development. Do not claim the former 20% target was met. |
| 5 | Documentation comprehensibility (active) | Review current guides and public API documentation for accurate serialization coverage, navigability, examples, terminology and natural prose; regenerate reference, check links and exercise examples. Neither claim human authorship nor insert gratuitous AI-authorship commentary. |
| 6 | Source comprehensibility | Repeat the earlier cognitive-clarity pass on the mature codebase. Review C++ files above approximately 200–250 lines for cohesive responsibilities, split when useful, and align source organization with the documentation. Keep genuinely cohesive files intact; preserve public/persistent contracts and test coverage. |
| 7 | Progressive behavioral qualification (numerical target deferred) | Add meaningful normal, error, boundary, ownership and transactional tests alongside features and refactoring. A validated source-level coverage metric and the former above-80% target remain deferred, not a release gate on the existing GCC records. |

The detailed [serialization checklist](development/serialization-roadmap.md)
tracks the remaining format work. Complete the practical integration needed
for phases 1–3; the initial phase-1 fixture is implemented for direct objects.
Broader mixed-format integration remains on the checklist; defer unrelated
new component families or speculative format extensions. Remaining partial-schema recovery, provenance, storage, negotiated
Wire, historical assets and ALife obligations stay visible in that checklist;
this ordering is not a declaration that they are implemented or a waiver of
release acceptance. Schedule additional feature work explicitly rather than
letting it postpone the coverage and clarity phases indefinitely.

#### Current clarity progress

Documentation clarity remains active. Six bounded tranches introduce
compiled named-mode, portable-profile and runtime-schema examples, clarify
the distinct physical, semantic and compatibility layers, and extract
prepared Text/Wire execution, reflected physical declarations and physical
class metadata encoding into cohesive headers. ILCPL now separates its
prepared invocation seam and common call machinery from free-function
registration; the native-function guide explains validation and lifetime
responsibilities for each interface. Binary static reader-knowledge planning
is now separate from actual document sessions, and the compiled example
distinguishes declared prerequisites from verification of a real file. Keep
the remaining Binary session lifetime and operation boundary cohesive. See the
[current source cohesion review](development/source-cohesion-review-2026-12-08.md).
The existing public include paths remain valid. Neither clarity phase is
complete; do not infer phase completion from the size of an individual file.
Application-specific reader projects are separate from the core roadmap;
independent consumer acceptance remains a general library requirement.

#### Ordered structural layouts — active feature development

A concrete independent consumer requirement exposed the gap between semantic
properties and physical codec bindings. The owner approved adapting an
ordered-record contribution into the core library. Continue clarity review
alongside features rather than making all file-length reviews a prerequisite.
The [ordered record layer](record-layouts.md) initially supports trusted native
field/accessor bindings, independent scalar/optional/sequence/nested values,
existing counted and marker-delimited collection codecs, dependent extents,
immutable field-plan snapshots and shared bounded byte transport. This does
not change the existing default document formats.

Use the following bounded increments in order of dependency. Each exit criterion
requires normal/error/boundary tests and an updated discoverable guide. Review
source cohesion alongside each feature; do not split solely to meet a line count.

| Integration increment | Status and exit criterion |
|---|---|
| Qualify and adapt typed ordered record contribution | Implemented: original golden bytes and public convenience methods retained |
| Independent optional, sequence and nested value composition | Implemented: scalar and nested values reuse existing counted/marked collection boundary codecs |
| Recursive typed structural definitions | Initial implementation: declare once, define with self/mutual references, freeze and retain the set; shared context and depth bounds, no graph identity or inferred recursive schema. Initial direct reflected shared-owning fields and native vectors are supported, including contextual native profiles; other ownership shapes and graph references remain open. |
| Named nullable structural slots | Initial R13 composition: independent presence/name/body and sequence codecs, exact duplicate policy, native dependent count, direct reflected parallel name/nullable shared vectors, including exclusive contextual profiles. Further storage, unflagged named arrays, catalog translation and portable evidence remain open. |
| Layout-local values and derived physical metadata | Initial implementation: typed local identity, one earlier dependency per field, derived write values, private nested frames, checked ordering, tested length/count golden bytes; multiple dependencies and preserved physical evidence remain open |
| Reflected property bindings | Direct scalar and value-only compound binding implemented for native and context-local runtime properties, with exact class and complete field checks, semantic validation, managed setters and rollback. Derived locals and cross-property checks implemented. Explicit native inline bodies and vectors now supported; ordinary native Text traversal integration is opt-in; other profiles and compound families remain open. |
| Application-controlled class selection | Exact-class application overrides of named direct plans implemented, including trusted reflected structural layouts, ordinary-plan bypass and contextual descriptor lifetime. Explicit structural child selection is implemented at preparation; opt-in native Text document traversal selection now supports direct, tree and inline-graph operations. |
| General structural operations and dependency model | Extend as demanded by fixtures: multiple dependencies, checked extents, conditional fields/choices, derived versus retained metadata and nested bindings. Distinguish semantic storage, local storage and preserved evidence; no arbitrary expression interpreter required. |
| Portable structural declarations and prepared profile integration | Store typed component IDs, stable field/local identifiers and explicit dependency relations as reflected data; prepare via the allowlisted registry, reject wrong types/missing/cyclic dependencies, prove snapshot immutability and bootstrap round trips with exact bytes. |
| Generalized mixed bit/byte execution | Use the existing shared cursor, explicit alignment/extent/padding and per-value bindings; qualify a mixed structural fixture with malformed/truncated data, rollback and byte-exact goldens. |
| Nested format selection and compatibility | Select bounded child plans explicitly, reuse mode policy and asset context where applicable, preserve independent framing and rollback; extend to tree/graph only when identity/ownership semantics are defined and tested. |
| External knowledge and storage | Analyze structural prerequisites and retained versus derived evidence; integrate existing external dictionaries, buffers, provider/transaction contracts; demonstrate required/optional data and missing/mismatched input cases. |
| Independent consumer acceptance and release qualification | Exercise actual independent consumers and representative assets, stabilize opt-in profiles and migrations, qualify performance, installed packages, all compiler/SDK lanes and meaningful sanitizers before declaring a supported format or release. |

Keep the [ordered record guide](record-layouts.md), [API reference](reference.md),
[component map](stream-formats.md#component-source-locations) and executable
examples synchronized at each increment. Use the native record layer and the
existing reflected document layer as consumers of the same reusable physical
representations; do not introduce a second semantic type system.

The separate consumer application owns its historical grammar, conventions and
asset-specific interpretation; LO6RS owns the generic mechanisms. No claim of
a complete historical format implementation is made. Existing phase 4 coverage
machinery stays deferred.

### Consumer-driven format composition follow-up

Prioritize external proof-of-concept failures as evidence of missing reusable
contracts, not as reasons to special-case consumer classes. See the
[consumer extension worklist](development/consumer-format-feedback.md).
The initial implementation covers unity-safe public reflection macros,
multiple typed dependencies, semantic header fields as dependencies,
physically interleaved reflected fixed arrays and reusable transforming
frames. Follow-up qualification must exercise effective contextual field
resolution in structural layouts, explicit schema selection, ordered
repeated-field grammar and independent original/decoded representation
preservation. An independent [ordered line grammar](ordered-line-grammar.md)
now provides bounded lexical occurrences and exact replay; direct contextual
semantic bindings support explicitly ordered typed fields, repeated wire labels
and nullable values. Fixed-tag nested typed blocks and explicit nullable
child blocks now compose through the same lexical grammar and prepared values.
Explicit approved tag/class/layout tables add uniquely owned polymorphic
children to native record plans, including count-dependent lists,
count-free sequences in exact byte extents or named blocks, and explicit
null slots. The active asset transaction and contextual definition govern
construction; there is no implicit fallback.
Initial [external ordered schema selection](record-layouts.md#external-ordered-schema-selection-experimental)
resolves a scoped selector through an approved provider, checks the supplied
schema evidence and pins a compatible prepared record before body I/O. Generic
schema compilation, contextual layout evidence, ownership-bearing reflected
parent bindings, optional occurrence lookahead and semantic replay of retained
lexical evidence remain open. Do not switch shims
automatically, invent unsupported schema knowledge or make compression/game-specific
semantics core dependencies.

The [derived serialization consumer assessment](development/derived-serialization-feedback.md)
adds bounded reversible byte pipelines, modular delta, optional strict zlib-backed
DEFLATE, reversible fixed-width array rearrangement, fixed-width inclusive
lengths, computed bounded digest fields and checked borrowed byte regions.
These extend the existing stream/record vocabulary, not native default formats.
Next qualify real downstream use, coordinated multi-source cursors, retained
physical fragments with typed dependencies, and deferred derived metadata.
Keep contextual ownership, portable plans and supplementary document integration
on the existing roadmap; no new release deferral is implied.

### Historical object composition follow-up (R12–R19)

See the [historical object consumer assessment](development/historical-object-consumer-feedback.md)
for all eight requirements, preliminary feasibility and detailed acceptance.
Prioritize independent object edges and mixed scalar/string codecs (R12/R14),
then named nullable collections and recursive contextual class bodies (R13/R16)
with R06 schema evidence. Follow with dynamic grammar and resource-name
resolution (R15/R18), checked aggregates and indexed validation (R19, R05/R07),
and parallel contextual nested editor projections (R17). Reuse existing public
facilities; qualify ownership, rollback, exclusive shims and bounds before
expanding support. A neutral synthetic historical-format integration fixture
is a complementary acceptance milestone, not a new release gate. R01–R11 and
all existing release obligations remain in force. The
[mixed representation checkpoint](development/mixed-representation-handoff.md)
qualifies the R14 mandatory-NUL string and neutral mixed record composition,
plus bounded explicit R06 selected-region evidence. The
[binary object checkpoint](development/binary-object-handoff.md) adds R12 name/null
dispatch and private unique exact bodies in native staging records. The
[owned record checkpoint](development/owned-record-handoff.md) qualifies
initial recursive shared-owning reflected parent fields and native vectors,
including approved polymorphism, direct contextual profiles, identity refusal
and replacement rollback. Broader ownership shapes, graph references, schema
evidence and full historical acceptance remain open.

### Packed heterogeneous streams (R20–R25, December 11)

The [consolidated requirements](development/packed-stream-requirements.md) are
normative; R01–R19 remain in force. P0: mixed bit/byte records and intra-field
conditional extents (R20), frozen numeric dispatch and EOF streams (R21), lazy
resource remapping and reset epochs (R22), external facts controlling layout
(R23), fixed/compact bounded integers (R24). General biased/scaled quantization
is P1; R25 governs usability and integration qualification throughout. Prefer
public composition and consumer-local state to title-specific core machinery.
The initial [packed record guide](packed-records.md) and neutral tests implement
and qualify selected P0 subsets. See the [assessment](development/packed-stream-assessment.md)
for remaining scope and full CI qualification; no new R26 or default Wire change.

### Owner-approved class representation and value-class migration (2026-12-08)

Class representation is separate from semantic class identity. An application
can override class-provided defaults for any authoritative class without
changing its definition. Initial direct dispatch now resolves an exact-class
application override before the class's virtual selector and ordinary mode
fallback. No implicit inherited override is applied. Preserve immutable
prepared plans, exact context-local identity and existing unconfigured formats.
This direction supersedes treating specialized geometry or image descriptors
as permanent requirements. Continue in small independently green increments:

| Increment | Exit criterion |
|---|---|
| A. Direct class policy and reflected structural values (initial implemented) | Native and runtime scalar layouts use the same descriptor checks; application policy takes precedence, can explicitly select ordinary mode, and supports independent registries and rollback. |
| B. Compound reflected bindings (initial value-only implementation) | Reuse typed sequence/optional/byte-buffer values and existing `CType` retention/validation; support reflected layout-local values and cross-property checks. Reject unsupported ownership before publication. Explicit inline CObject bodies have initial support in C. Consumer feedback now has initial value-only fixed-array whole and interleaved element bindings, multi-local/semantic-header dependencies and independently bounded typed framing. Variants, associative storage, portable dependency expressions and contextual structural layouts remain open. |
| C. Nested class representation (native Text and bounded Binary/Wire traversal integration) | Known exact native inline bodies and vectors can use a prepared structural selection, shared bounded transport and outer publication; strict native Text direct/tree/inline-graph traversal supports automatic selection. Bare positional Binary, byte-oriented Wire and qualified dictionary Binary documents now support opt-in bounded selected embedded bodies in direct objects, trees, forests and ordinary table graphs. Dictionary schema descriptions include selected physical record layouts; selected independently addressable graph definitions, nonstandard graph envelopes, additional record description components, non-native Text profiles and asset/compatibility services remain open. Distinguish an inline/self-delimiting body representation from a complete document plan. Resolve application and class default policy before child values; preserve framing, shared resource budgets, text indentation, configured dictionary services, graph identity and rollback. Explicitly reject unsupported shapes rather than inserting an independent envelope silently. |
| D. Geometry and color migration (all five reflected classes available) | Adapt point, line, rectangle, polygon and color to reflected objects using public generic structural mechanisms. Capture and preserve Text, packed Binary and Wire value bodies (initial golden fixtures added), then qualify configured default document bytes, dictionaries and nested arrays (initial frozen historical acceptance passes for all five classes). Preserve property-specific constraints, defaults, presentation/editor and scripting capabilities; benchmark inline object storage overhead and retain lightweight native structures where needed. |
| E. Application-owned image/frame (concrete extraction implemented) | Generic `CByteBuffer` lives in its own header. Ordinary reflected frame and structural frame examples demonstrate blobs and cross-property validation. ALife owns the former packed image value and codec in `examples/alife/model/image.hpp`. Explicit descriptor layout evidence retains `image-v1`; the core image headers are removed. Retain historical application codecs and qualify full simulation, installed consumers and release builds. |
| F. Portable and generalized execution | Portable reflected layout declarations, stable dependency IDs, bit/byte composition, external knowledge, multi-buffer placement, migration and independent consumer acceptance as above. |

**Owner priority, December 9:** accelerate actual compound class migration rather
than defer it until all generic serialization features are complete. `CColor`
is now an ordinary reflected class with a custom default body and application
override support. Existing array-shaped properties have a transitional
`legacy_color_type()` descriptor. `CPoint<T>`, `CLine<T>` and `CRectangle<T>`
now provide actual reflected geometry
with preserved compact defaults. Lines and rectangles prepare their endpoint
bodies using the caller's registry. ALife's waypoint uses `CPoint<int>` through
`legacy_point_type()` with its original property constraints and value body.
The native `CPoint2<T>`, `CLine2<T>` and `CRect<T>` remain available. Initial
`CVirtualList` unification and the initial `CVirtualMap`/`CMap` hierarchy are
implemented. `CPolygon<T>` is now a reflected object containing
`CVariableList<CPoint<T>>`, with old compact default bodies and independent
registry-selected vertex representations. ALife's persisted polygons now use
reflected storage through a transitional indexed view, retaining existing
property constraints and default bytes. Native Text nested class selection
is now implemented as an opt-in policy. Prioritize qualification and remaining Binary/Wire selection
with preserved dictionary, identity and lexical services before bridge
retirement. No claim of complete automatic nested selection or full geometry
bridge retirement. The separate reader application stays out of scope.

**December 9: initial bounded Binary/Wire nested selection.** The ordinary
bare positional Binary and byte-oriented Wire direct plans may now use
`binaryInlineContext(mode)` to select exact embedded structural bodies.
Selected bodies are byte-length bounded; ordinary fields retain configured
services and historical defaults are unchanged. Qualified embedded dictionary
Binary now describes the selected standalone record shape in its class
dictionary and reconciles it before decoding. An operation-local schema cache
checks actual value selection against the class prototype or exact override.
Tree, forest and ordinary table graph traversal now use the same bounded
embedded-body policy and preserve the enclosing identity/ownership and
class authorization contracts. Roots and indirect definitions remain
ordinary reflected bodies. Next qualify retirement of the transitional
geometry bridges and generalized preservation, expanding record
description components as needed. See [bounded embedded bodies](named-serialization.md#opt-in-bounded-binary-and-wire-embedded-bodies).

**Owner clarification, December 9: application authority over input.**
Decodability is not authorization. Application policy is final; LO6RS must
never decide to relax the input mode. A ceiling is only permission for the
application to request a transition. When the application selects a permissive
mode or a narrower explicit policy, no redundant approval is required for the
operations it already permits. The earlier mandatory schema callback/veto
interpretation is superseded. Missing/reordered known dictionary fields are
permitted by an explicit permissive mode or the narrower known-field option;
otherwise the existing one-shot callback may authorize their reconciliation.
Additional-field/type recovery is governed by its existing policy. External
version aliases still need layout evidence from the application; permissive
mode does not infer a decoder. Exact matches need no decision. Generalize
this contract across physical formats and recovery/translation paths without
silently changing historical bytes. See [application authority](asset-contexts.md#application-authority-over-binary-mismatches).

**December 9: application-owned image extraction.** The explicit
`CBinaryLayoutCapability` gives native descriptors an optional stable physical
schema declaration. Application configuration overrides take precedence; a
declaration describes the codec, not permission to reconcile mismatches.
`image-v1` remains an exact historical wire tag and opaque replay evidence,
not an inference from semantic `TypeKind::IMAGE` or native image storage.
ALife and the image/allocation-failure tests now consume the application-owned
header. The public umbrella exposes generic byte storage, not `CImage`.
This is an intentional source migration while retaining the existing image
codec, limits and validation. Full ALife and cross-platform qualification remain
necessary. Continue explicit legacy geometry isolation, generalized application
authority and supplementary metadata carriers, without changing old default
formats. See [image migration](semantic-types.md#migrating-the-former-core-image-implementation).

**Owner priority, December 9: historical geometry acceptance before bridge retirement.**
The [legacy geometry guide](legacy-geometry.md) and fixture suite establish
actual pre-migration LO6RS bytes from `de1906c`: twelve direct/tree/graph
fixtures across Text, packed Binary, Wire and dictionary Binary plus fifteen
individual geometry bodies. All five modern reflected classes reconstruct
through explicitly selected historical field profiles without using the old
point/color bridge as their native CType. The separate structural-body tests
use generic record layouts with property-local bounds. Dynamic and retained
child metadata cannot silently disappear on legacy write/replacement. Keep
useful native descriptors for lightweight storage and qualification. ALife polygon storage migration and
explicit historical profiles use 36 additional frozen complete-document
fixtures. Executable-local native property constraints now validate ALife
coordinate bounds independently of legacy metadata/physical layout checks;
exact snapshot rollback handles failed editor operations. Independent physical field and interaction bindings now allow all ALife
geometry properties to use canonical reflected CTypes while retaining the
historical default schema, indexed editing and rich-script arrays. Borrowed
embedded children reached through constrained properties are read-only in the
editor; checked parent edits retain validation. The legacy adapters remain
until their replacements are qualified, and still reject unsupported metadata.
The transitional point/color factories, polygon view and historical projections
now live outside the installed public headers, in the example-owned geometry
helper. ALife and independent fixtures use them to qualify the reusable field
and interaction contracts. Keep only meaningful historical qualification; no
permanent obsolete format API or default codec is implied.
The historical field adapter is not automatic nested class dispatch; no claim of
arbitrary historical asset formats or completed bridge retirement.

**Owner preservation requirement, December 9:** determine whether the selected
composed representation retains dynamic properties; if additional properties
exist and the representation cannot retain them, fail. Do not silently omit
them or fall back to a different layout. The initial prepared body contract
(`metadataCoverage()`) distinguishes fixed fields from ordinary tagged dynamic
sections, and reports conditional retained-data replay. Fixed bodies share a
common rejection guard, including inline values and the legacy color bridge.
Continue the geometry migrations using this contract. Generalize capability
analysis as new structural components, portable declarations, and explicit
alternative/supplementary representations are implemented; any alternative
must have a corresponding unambiguous reader. This is preservation analysis,
not a revival of numerical code-coverage infrastructure.

**Owner-approved supplementary representation, December 9:** optional Text
`+ { ... }` suffix after the complete primary value, omitted for an empty
dynamic bag. Initial `CTextDynamicExtension` and `textDynamicExtension()`
are implemented for native sequence-framed structural layouts and the default
Text color/point/line/rectangle bodies. The actual component contributes
metadata coverage; decoding stages typed entries with the primary fields.
No change to undecorated Text bytes or compact Binary/Wire bodies. Next qualify
the remaining Binary/Wire nested selection and bridge retirement; broader lexical
and portable declaration support remain open. For Binary/Wire investigate a
serialization-local collector carrying unrepresented child dynamic entries to
an explicitly supporting enclosing body/document or supplementary buffer.
Use stable structural paths or serialized identity, reconstruct within the
same transaction, reject invalid/ambiguous targets, and never mutate live
objects or silently omit data. Root objects without a capable carrier reject.
No Binary/Wire supplementary encoding has been selected or implemented.

**Owner Text grammar clarification, December 9:** support `CLine((-3, 4) -
(1, -2))` with `+ { "Label" = string("..."); }` after any complete decorated
body. Keep class identification separate from body selection. Definite-type
embedded values accept omitted or exactly matching class names; new polymorphic
definitions need unambiguous class identifiers for factory dispatch. Existing
identity references and nulls retain their distinct representation. Initial
native Text punctuation framing, typed-call suffixes, exact embedded class-name
envelopes (including native vectors) and standalone canonical factory definitions
are implemented as explicit choices. The [compiled example](record-layouts.md#punctuation-delimited-text-bodies-and-object-identification)
reproduces the specialized line syntax. No old defaults or canonical class
identities were changed. General ordinary reflected Text dynamic syntax,
application-wide short-name vocabulary for polymorphic factory dispatch,
configured grammar composition and shared tree/graph integration remain open.
Do not make every class write its own parser or guess between body grammars.

**Development checkpoint policy:** work in roughly six small, independently
green commits per increment, preserve the complete history in a clone-verified
bundle and update the continuation prompt. Do not artificially split changes
or commit failing tests just to reach a quota.

**Collection and descriptor consolidation:** native vector/array and native
`std::map`/`std::unordered_map` reflection already exist (including editor
operations and serialization); do not confuse this with a LO6RS-native map
hierarchy. Initial `CVirtualList` now covers `CFixedList`, `CVariableList`, named `CList`
and resource lists via `CListBase`. Positional list descriptors reuse native
array/vector semantics and bytes; names and stable IDs stay on the named
specialization. Exact native CObject list structural bindings and complete Text list bodies
are implemented. Remaining list work includes arbitrary scalar/fixed-list
bindings, exact portable storage reconstruction and broader consumer
qualification. `CVirtualMap`/`CMap` now reuse native ordered map codecs,
semantic constraints, editor/scripting capabilities and graph traversal.
Hash/insertion-order wrappers and custom structural map bodies remain possible
extensions rather than prerequisites. Reflected polygons use the new list
infrastructure.
See the [collection guide](collections.md) for the implemented contracts.
Keep native container adapters. A common collection base is optional, not a
prerequisite. Review `Type` suffixes: reserve the suffix for actual CType
implementations in LO6RS; review `CDynamicPropertyType`, `CSchemaType` and the
vector-specific `CSequenceType` naming with compatibility for serialized
identities. ILCPL has its own naming system. Implement and test these changes
in bounded increments alongside the actual value-class migration.

#### Design direction for phases 2–3

See the [serialization design](serialization-design-2026-12-07.md#named-serialization-types-and-virtual-dispatch-2026-12-08)
for the runtime dispatch contract and open API decisions. The dispatch mode
parameter and registry key are `unsigned int`. A built-in enum names the three
standard modes; applications define their own enums with nonconflicting numeric
IDs. There is no separate enum-domain key or requirement to extend the built-in
enum. Reject accidental registration collisions and unknown IDs; document the
reserved values and registry ownership. Scoped enums may use an explicit checked
conversion or convenience overload. Runtime virtual selection remains fundamental;
compile-time helpers must not remove polymorphic substitution. The implemented registry reserves 0 (Text), 1 (Binary), and 2 (Wire). The
root/direct selection hook and opt-in native Text nested selection are
implemented; general Binary/Wire nested selection and reader document-plan
discovery remain on the integration checklist.

#### Coverage scheduling — owner decision, December 8

The owner approved moving on to the documentation and source clarity phases
without further coverage machinery. Retain the regression tests from all six
recovery tranches and continue test-first work. Keep the existing GCC reports
as diagnostics, not numerical phase exit criteria. Do not replace their
instrumentation, aggregate differently or add a new gate in this phase.
The former 20% and 80% objectives are deferred pending a trustworthy metric;
no claim is made that either threshold was achieved. Continue application
acceptance and release qualification on their own behavioral evidence.

#### Release-readiness priorities to review

The following are proposed explicit checks, not extra feature prerequisites:

- Exercise a small independently configured application end to end, alongside
  ALife, with owned fixtures, reference outputs and replay/round-trip checks.
- Establish documented format versions and migration boundaries; select default
  profiles only after qualification, and define API/ABI stability expectations.
- Test malformed input, budget exhaustion, transaction rollback and lifetime
  contracts with sanitizer and fuzz workloads; document the trust boundary.
- Verify the full compiler/SDK matrix and installed-package consumers, dependency
  licenses, clean builds and reproducible release instructions. Keep performance
  and normal test runtime budgets visible.

The general release gates in [the release plan](release-plan.md) still apply.
Avoid turning deferred research or speculative codecs into prerequisites.

#### Coverage measurement and safeguards

The [historical coverage recovery report](development/coverage-recovery.md)
retains the local GCC measurements and regression evidence. The full report
supplied on December 8 records LO6RS 92.58% lines and 11.32% non-throw branch
records; ILCPL 93.91% lines and 7.20% non-throw branch records. The report
explicitly counts repeated translation-unit and template records. In a
controlled inline-function experiment, a two-outcome decision tested through
every translation unit scored 50% with two units and 12.5% with eight; Clang
source coverage reported 100%. Duplicate discarded definitions can therefore
lower the GCC metric without introducing an untested decision. This does not
imply that every uncovered record is spurious. Rather, false indications of
untested source behavior overwhelm the useful signal, making the aggregate
GCC branch-record percentage effectively meaningless as a test-quality metric
for LO6RS and ILCPL. Some records are irrelevant to source-level decisions;
others cannot be exercised by any valid test. Retain individual diagnostics
for investigation, not the aggregate percentage as a quality target.

The existing [coverage workload](testing.md#coverage-and-serialization-fuzzing)
and publication job remain unchanged apart from the badge presentation. README
badges display line coverage only and link to the detailed diagnostic reports.
Prioritize meaningful normal/error cases, boundary behavior, rollback,
lifetime and cross-component interaction. Keep normal test runtime near 45 seconds. Never suppress warnings,
disable tests or manipulate a denominator to improve a score. A future decision
to adopt different instrumentation requires separate validation and owner review.

### Earlier development priorities (historical context)

The older priorities below remain requirements traceability and historical
context, not an instruction to reopen completed increments or supersede the
owner-approved sequence above.

The understandability pass now has a dedicated [progress ledger](development/understandability-progress.md).
Checkpoint 17 qualified the selected Duktape, Node/V8 and local Lua runtime
paths, including cross-language replay, and introduced optional Markdown
reference tooling. Checkpoint 18 improves introductory guides and separates
current status from historical evidence. The full release matrix and actual
Doxygen extraction remain outstanding. This does not change the requirements
or close the external historical-format workstream.

The following earlier suggested priorities are retained for traceability rather than as the current schedule:

The [stable-release plan and design review](release-plan.md) organizes these obligations into proposed release gates and short owner-review batches. It does not supersede the governing design or silently defer any requirement.

0. **Merge-friendly default serialization and ALife migration (earlier focus).** See [normative §7](design-decisions-2026-11-25.md#merge-friendly-default-text-and-polymorphic-persistence-2026-11-27) and [implementation/acceptance plan](text-format-revision.md). Count-free indented `CText` (formerly `MergeText`), polymorphic tree API, first-encounter inline graph framing, named semantic enum persistence and the six migrated ALife assets are implemented. Complete migration regression qualification; extend unresolved tree recovery, tree-merge and write-time graph identity coverage, independent structural format composition and explicit legacy enum migration tests. Keep JavaScript optional and do not maintain old-format normal ALife I/O.
1. **Metadata, undefined data recovery and runtime-defined classes (continue after/alongside format dependencies).** The first native slice registers a missing reflected class on demand during graph loading, tested across independent processes and all codecs. The next milestones are:
   - Early linked consumer metadata contract and authoritative registration validation implemented (§15); missing required keys now reported on graph recovery descriptors. Consumer-supplied inferred metadata capture and validation now implemented; additional external grammar evidence needed.
   - Isolated scalar/string overrides and composition characterized in the independent source consumer; consumer framed binary recovery and opaque-only variant now tested. Independent sectioned layout and alternate identity fixture now implemented (§7); independent framed unknown records and staged graph-specific construction/body and field payload hooks are now tested. Broader external grammar composition and exact historical fixtures remain open.
   - Class-wide native-parent narrowing implemented for structural-scan-capable formats (§7). Shared graph-scoped class-qualified definitions are now populated; owning-tree and embedded recovery now share this machinery; direct-object recovery also uses the shared finalizer within its rollback boundary; preserve placeholder build contracts and identity.
   - Provider-backed single-value storage and opt-in coordinated promotion now support typed edits, undo/redo, byte replay, copying, assignment and lifetime. [Canonical fallback values](fallback-values.md) now unify recovered scalar and approved compound storage while retaining the original semantic descriptors and wire evidence. Instance-level typed reflection now includes promoted fields in ordinary editor/script access; add built-in or consumer format ranking policy as needed, and determine live inferred schema evolution. No changes to positional Binary/Wire solely to force unsupported inference. See [unknown recovery](unknown-recovery.md).
   - Initial separate authoritative `CRuntimeDefinedClass`/`CRuntimeDefinedObject` family (§9) now supports explicit layouts, defaults, construction, copy/assignment, validation, editing and independent-process persistence. Script-supplied types and resource retention are exercised; extend to context-dependent construction and further retention/failure cases where required. Reuse lower-level machinery, not an inferred/defined mode switch.
   - Engine-neutral class-specific native virtual dispatch and required/optional method binding are implemented; host-registered runtime classes can dispatch to JavaScript through the optional adapter. Trusted script-declared authoritative schemas now work through the same engine-neutral declaration API; ALife now demonstrates mixed native/runtime creatures, optional JavaScript callable execution, ordinary runtime edits and missing-definition recovery with deterministic replay. Integrated runtime resource retention and inferred metadata capture have evidence; Duktape retained closure snapshots and script-originated generated dispatch with strict persistence now have executable evidence; ALife uses retained callable handles. ALife now loads independently authored JavaScript species and script-defined inheritance using the generated native bridges. Broader engine-lifetime, embedded-object access and anonymous function-value contracts remain outstanding.

   These slices may be interleaved where a test establishes a shared storage dependency. No JavaScript engine is required for the metadata, recovery or native runtime-layout tests. See [runtime classes](runtime-classes.md) for the existing experimental API and [design §15 acceptance obligations](design-decisions-2026-11-25.md#acceptance-obligations-for-the-revised-design) for the detailed red-test inventory.
2. **Property presentation and composite editing.** Initial §14 policies, explicit class-level controls, ALife X/Y composite and derived enum labels implemented. Extend specialized widgets based on application needs and actual SDK tests.
3. **Representative real application.** Exercise resource discovery, nested custom value types, ordinary shared objects, unknown fields/classes, specialized editing and persistence together. Existing `examples/catalog.cpp` and `examples/graph.cpp` are small executable acceptance examples. The new [file-backed scene tool](scene-tool.md) (`examples/scene.cpp`, `tests/scene/acceptance.cmake`) exercises these facilities together across independent process invocations, including unknown-class editing and asset index changes. The [ALife example](../examples/alife/README.md) (`examples/alife/`) adds an evolving population, seeded heterogeneous level assets, inline level trees, self-contained address32 DAG checkpoints and deterministic cross-process replay through all three codecs. It demonstrates ordinary native gameplay, named retaining wall/living prototypes with typed dependencies, independent instance state, paused coordinate-selected reflected editing, independent gameplay seeds, metadata snapshots, a synthetic compatibility profile, context-aware language packs and separate extraction, dynamic prototype retirement, composite position editing, custom native cell bookmarks, optional allocation-provider profiling, consumer metadata, two runtime creature layouts with virtual movement behavior, engine-free and optional JavaScript providers, and lossless recovery-only Text re-export. A substantial graphical application with actual asset decoding remains outstanding. Extend through concrete failing behavioral tests. In particular, exercise embedded-object identity only for a real stable-address use case; expand engine-neutral callable support toward runtime classes and native dispatch only with explicit storage and lifetime contracts. Bounded mutation smoke, Clang fuzz target and GCC coverage instrumentation/reporting are available; expand campaigns and full regression runs alongside feature work.
4. **Format extensibility and later historical acceptance.** An active, independent engineering obligation: retain useful Text/Binary/Wire defaults; demonstrate isolated overrides, compatible composition, alternate identifiers/framing and sectioned or offset-based formats in consumer code. See [§7 format acceptance obligations](design-decisions-2026-11-25.md#format-extensibility-acceptance-obligations-7). Develop these tests independently of any consumer grammar, alongside recovery work; a capable format supports opaque capture, while a known-schema-only format may safely reject unknown data. Later obtain representative, lawfully accessible historical files and verified format knowledge for a consumer-side integration. Treat necessary core changes as generic extension gaps rather than adding consumer-specific logic. Do not replace the defaults with guessed historical grammar.
   Current stream composition work: [default document profiles, shared boundary
   contracts, Text syntax/collection layouts and public graph envelopes](stream-formats.md)
   are implemented, as are bounded direct-object and forest operations. Next
   generalize arbitrary lexical grammar, schema providers and
   headers (fixed-extent component implemented), preserve opaque dictionary/identity
   provenance (known-class direct/tree/forest/graph implemented; missing classes,
   typed recovery and custom provenance open),
   and qualify all defaults.
5. **Verification on actual target toolchains.** Maintain matching full configurations in Release and Debug; exercise Qt and ImGui with real SDKs, extend the verified native Apple Clang Debug baseline to other configurations, and exercise MSVC/Windows and native 32-bit builds. Investigate failures, not just test counts. Document the platform-specific adapters and commands after verification.
6. **Correctness-driven extension.** Test native value composition, ownership and editor lifetime edge cases as use cases arise. Preserve exact unknown-field spans in capable formats and explicitly reject unframed unknown data; distinguish this from whole-document or cross-format fidelity. Keep custom format selection, native member access, and the independent resource-retention model intact.

## 3. External blockers and completion criteria

| Blocker | What is needed to remove it | Evidence of completion |
|---|---|---|
| External-format integration (not a blocker for generic format work) | Representative historical files, verified format knowledge and permission where necessary; deliberately withheld during initial design | Consumer-side golden reads and meaningful re-exports against real fixtures; clearly state supported versions/types. |
| Qt / ImGui | Installed development SDKs and a usable host/event-loop environment | Compile/link adapter with actual SDK; pass integration tests and test relevant editing interactions. |
| Windows and 32-bit (native macOS Debug now verified) | Access to corresponding toolchains and execution environments | Build and run actual platform inventories; report missing tests and ABI issues rather than extrapolating from Linux. |

See [current status](status.md) and [verification history](verification-history.md) for the exact revisions and scope of full Debug and optimized Linux runs. Measured code coverage remains **verification work**, not a blocked architectural feature; GCC instrumentation and report tooling are available. Sanitizer and mutation tests do not establish security of arbitrary untrusted files or scripts.

## 4. Unresolved semantics — ask only when they matter

| Question | Current behavior / boundary |
|---|---|
| May a deleted resource name be reused? | Yes, reinstates the original slot by canonical human/resource name. Never assign the slot to a different canonical name. R02 resolved. |
| Unicode normalization / case folding | Default resource order is bytewise lexical by human name; lookup uses exact keys (legacy programmatic alias domain temporarily retained). No locale/normalization policy has been established. |
| Composite editor registration | Initial class-level control declares participating properties, allows hidden fields and rejects non-editable ones. More elaborate presentation and override ordering can be driven by real backends. |
| General object deletion in editors | Ordinary list removal releases that list's ownership. Broader deletion across reference graphs or rewriting other owners is not specified. |
| Format extension interfaces | Existing compile-time tags/codecs and profiles are the starting point; composition and structural discovery/reconstruction hooks must be established through consumer acceptance tests. Defaults remain supported; no runtime plugin ABI required. |
| Opaque data across codecs and schema versions | Currently requires the originating compatible format/schema. Structural generic values do not by themselves identify native type semantics or hidden references. Cross-format conversion is undecided. |
| Inferred schema scope and recovery | Prefer per-read provisional definitions; how to reconcile later files, rank equally plausible candidates, or replace already published objects is not finalized. Rereading preserved data with a valid authoritative definition is required. |
| Consumer metadata options | Required/optional typed keys and early enforcement are agreed. Optional defaults, inheritance/overrides, extension-key policy, metadata persistence, exact provider API and internal descriptor exemption policy need implementation-driven decisions. |
| Runtime class lifecycle | Initial slot-per-property layout and custom-type lifecycle are established; context-dependent defaults, broader script function-value marshaling and lifetime policies, class redefinition/unloading and reentrancy remain open; retained Duktape named-function snapshots are implemented; no runtime synthesis of arbitrary native vtables. |
| Final copyright notice and dependency licenses | MIT is present with provisional attribution `LO6RS contributors`; final attribution and third-party compatibility audit remain publication tasks. |

## 5. Deferred, optional and rejected directions

- **Low-priority CI status badge:** investigate a custom status badge that distinguishes actual failure, cancellation, timeout, success, running and unknown states using GitHub Actions status data. Cancellation is incomplete qualification, not proof of a code failure; neither cancellation nor timeout should be represented as a pass. Ensure status publication works even when the main workflow is cancelled and does not confuse stale or superseded runs with the current revision. Do not add a full CI build or displace the near-term engineering priorities for this convenience feature.
- **Low-priority local multi-compiler CI prequalification:** provide an optional GNU Make target for incremental developer prequalification on a persistent workstation, covering GCC, Clang and MSVC (using Wine for MSVC on non-Windows hosts). Reuse CI compiler settings, strict diagnostics, feature configurations and applicable tests; preserve separate build directories and incremental caches, report unavailable tools or SDKs explicitly, and retain genuine Windows and Apple Clang CI qualification. This is an owner-approved deferred design goal, not a substitute for external CI or a new release gate. No implementation or toolchain installation is prioritized now.

- **Deferred naming review:** reconsider `lo6rs::memory` as the namespace for native facilities with application-controlled allocation and deallocation. Choose a name that distinguishes these facilities from the semantic type system; do not rename the namespace as part of the MSVC CI work.

- **Deferred by agreement:** long-term script-engine selection, arbitrary native-class/vtable generation (not a requirement), class unloading/hot replacement policy, networking synchronization, replication and mapping negotiation; concurrent resource access and real-time audio handoff. Authoritative runtime-defined classes and explicitly extensible native-to-script dispatch are active roadmap items, not deferred indefinitely. Synchronous callables, explicit host trampolines and initial authoritative runtime layouts already exist; host-installed runtime method dispatch and engine-neutral script-declared class definitions are implemented; Duktape retained named-function snapshots have a tested ownership and expiry contract; broader engine and function-value policies remain open.
- **Out of current scope:** arbitrary noncopyable reflected member values, generic exclusive-ownership undo, and universal C++ reflection. Preserve support for noncopyable resource payloads. Revisit only when justified by an application.
- **Optional implementation techniques:** file-local string tables for resource names, optimized cycle candidate tracking or adaptive sparse/dense collectors, further filesystem/archive helpers, richer specialized UI controls. They are not independent acceptance requirements unless a use case establishes one.
- **Rejected as current requirements:** persistent resource index manifests, in-place resource renaming, automatic loading on retaining an index, automatic eviction on release, partially initialized resource shells, coordinated rollback of successful prerequisite loads, and a canonical production network protocol at this stage. Actual recursive dereference during initialization is rejected; circular retaining references remain supported.

## 6. Keeping this document current

For each behavior change, update the relevant usage guide, status and this map as necessary, and add regression tests that protect the agreed contract rather than internal structures. Record new architectural decisions in the design specification with their scope and preserve prior commits. An experimental implementation belongs in current status only with its limitations and verification level. See [testing.md](testing.md) for the test policy and [verification-history.md](verification-history.md) for earlier evidence.

### Associative-property follow-up (2026-11-28)

Ordered and unordered maps, including supported PMR maps, now have native
semantic descriptors, deterministic paired-entry codecs, keyed editor mutations
and mapped-value retention/discovery/recovery. Key navigation and specialized
GUI controls remain open; exact external grammar is unverified.

### Image-property follow-up (2026-11-28)

Independent owned `CImage`/`CByteBuffer` values, provider-backed storage, bounded
bulk encodings, strided import and ordinary editing are implemented. Historical
specialized image codecs, specialized preview UI and named palette integration remain
unverified; no SDL dependency is imposed.

C.4 geometry and safe C-string semantic values are implemented; historical
codec evidence and specialized presentation remain independent obligations.

C.4 intentional dynamic property support now uses an explicit title-wide type
vocabulary and owned typed instance bag; graph/tree and direct-object reads,
ordinary reflection, editor history and retention participate. Historical
physical syntax is not established.

Gate B/C metadata capture: inferred descriptor evidence can now be supplied
by a read-scoped consumer hook, validated against the linked schema and
projected with raw bytes and diagnostics. Independent physical envelope
parsing/re-emission is the consumer's responsibility, not automatic default
format metadata persistence.

### Documentation and design traceability follow-up (2026-11-28)

The [file-by-file audit](documentation-audit-2026-11-28.md) identifies several
undertracked obligations. §7 conservative **lossless** candidate inference now
requires format-specific equivalence and exact decimal witnesses for built-in
Text floating candidates (see [unknown recovery](unknown-recovery.md)). Continue
§1 enforceable borrowed-resource lifetime, independent combined format framing
and mapping evidence, and §9 script-originated generated native dispatch with
persistent function lifetime. These are refinements of agreed scope; the
unresolved ranking, borrowing, metadata and context-default policies need
concrete use cases and owner review rather than invented defaults. Full
reconciled engine-free Debug passed 173/173, and 11 executable documentation
tests passed; other qualification remains open.

### Resource and callable lifetime follow-up (2026-11-28)

`CResourceBorrow<List>` provides scoped external retention across explicit purge
and source-index mutation; load failure rolls back its count. Legacy raw native
references and catalog shutdown retain explicit caller preconditions. Ordinary
applications and filesystem discovery now use canonical name registration and
lookup; internal `CName`/legacy alias storage remains transitional. Duktape
`retainGlobalCallable` roots the actual closure, releases the last native
handle's root on the owning thread, and rejects invocation after engine expiry.
The JavaScript class-declaration fixture uses the generated native derivative and
strict reconstruction in all ordinary formats; optional ALife uses retained
behavior handles. See [catalogs](catalogs.md), [scripting](scripting.md), and
[verification history](verification-history.md). Broader engine reentrancy,
strict/permissive isolation, historical format acceptance, metadata policy and
platform qualification are not closed by these slices.

### Application-driven stabilization (2026-11-28)

While authentic historical external fixtures are unavailable, the owner wants
ALife to push the library's limits through concrete innovative features.
Use integrated gameplay, reflection/editing, persistence, ownership and
reconstruction cases to expose real problems; write focused regressions before
changing the core. Prefer bounded opt-in scenarios that preserve existing
samples and stable contracts. The cooperative-colony scenario exercises native
inheritance, maps of weak graph references, deterministic replay and resource
retention. Genetic creatures and the three-world experiment now exercise embedded
reflected genomes, resource maps and archive history, inheritance/mutation,
world isolation and cross-format replay. A table-graph embedded-alias regression
was exposed and corrected. The ecology scenario now exercises actual semantic
points/polygons, RGBA, optional waypoints, raw entity aliases and packed flags
in food supply and steering; it checks world ownership before graph detachment.
The mutable trail world now exercises per-generation indexed image mutation,
bounded byte histories, nested fixed arrays, numeric/enum policies and nullable
labels. Its separate dynamic title mode demonstrates learned preferences, and
exposed a dynamic editor reset defect that was fixed. The JavaScript species mode now accepts a trusted external script declaring a native genetic descendant and a second script-derived class; separate-process replay and schema changes without recompilation are verified. The embedded native Genome is not directly script-readable through the current ordinary value conversion contract. Candidate follow-ups are safe embedded-object views, script-defined terrain and runtime-defined heritable traits. These are acceptance
strategies, not new release gates or a substitute for independent historical
format evidence. Existing R01–R04, serialization semantics and outstanding
release requirements remain in force.

### Second-engine acceptance (2026-11-28)

Node-hosted V8 is implemented alongside Duktape. Both exercise a common
JavaScript conformance suite and ALife cross-process, cross-engine replay.
The core contract is unchanged. Safe embedded-object views, external
on-demand script definitions, more general callable marshaling and broader
lifetime/error/platform qualification remain open. A different scripting
language is a useful further acceptance experiment, not a new mandatory
engine dependency or publication requirement.

The Lua class probe has progressed to an optional experimental adapter and
ALife species acceptance. Cross-language replay uses equivalent logical
schemas rather than serializing source or closures. Normal SDK compilation,
Lua allocation-failure qualification, comprehensive language conformance and
lazy class loading remain open. See [scripting](scripting.md#lua-54-experimental)
and the historical [research record](research/lua-integration-probe-2026-11-28.md).

### Reproductive ecology acceptance (2026-11-28)

ALife's opt-in reproductive world combines two mutable mating-signal images,
reflected diploid allele arrays, named reproductive strategy and mating-type
enums, fixed arrays of weak living-parent references, historical IDs, and
recombination/rare strategy transitions. Acceptance checks cross-format parent
identity, foreign aliases, editing/undo, energy conservation, cooldown,
mutation and deterministic continuation. No new core mechanism was needed.
This extends application-driven stabilization, without changing release gates
or replacing independent historical compatibility tests.

### Exception migration checkpoint (sprint 21)

Result-native enumeration conversion, runtime definition validation and staged
runtime class publication are implemented and locally tested. Static registration,
remaining capability consumers and complete object/graph transactions still
require migration. Full-core actual compiler-exception-disabled builds remain
blocked; no release gate is satisfied by this partial checkpoint alone. See
[sprint 21](design-migration/sprint-21.md).

### Exception migration checkpoint (sprint 22)

Result-native resource names, ordinary named references, retaining catalog
operations and retaining index replacement are locally qualified. Existing
built-in retained-resource codecs delegate to checked operations. Static
metadata and capability contracts, retained resource descriptor/collection and
managed setter consumers, document services and object/graph transactions
remain. Actual full-core compiler-exception-disabled compilation still fails.
See [sprint 22](design-migration/sprint-22.md).

### Exception migration checkpoint (sprint 23)

The owner-directed normal-class initialization correction is a prerequisite to
further reflection migration. Static/virtual accessor names, early identity
publication and registry/catalog accessor storage are implemented; the special
self-reflection hooks and other persistent references remain. The full-core
exception-disabled probe still fails. See [sprint 23](design-migration/sprint-23.md).

### Sprint 29 exception migration checkpoint

See [sprint 29](design-migration/sprint-29.md): native reconstruction preflight
and inline graph acquisition advanced; foundational linkage, complete graph
transactions and actual full-core compiler-exception independence remain open.
No acceptance or CI gate is waived.

### Sprint 30 exception migration checkpoint

See [sprint 30](design-migration/sprint-30.md): fixed fundamental metadata
object allocation, native graph class resolution and Binary class-reference
reads, positional graph acquisition and suffix framing. The full disabled
core gate and foundational linkage decision remain outstanding; no roadmap
acceptance requirement is waived.

### Sprint 31 exception migration checkpoint

See [sprint 31](design-migration/sprint-31.md): configured graph envelope read
contracts, graph population preparation and migrated snapshot rollback now
carry native results. Complete
reflected-body, recovery and publication contracts remain transitional; the
full compiler-disabled gate is unchanged. Q11.06 remains open, and no
roadmap or private consumer acceptance requirement is waived.
