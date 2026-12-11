# Documentation and comprehensibility review — December 10, 2026

## Active direction

The owner requested one final important development increment, followed by a
pause for documentation and comprehensibility. The named-slot feature commit
`3e869f1a` is that boundary. Resume feature work only on the owner's direction.
This is a review and stabilization period, not a change to the agreed scope,
release criteria, semantics, or priorities. Read the [current goals and roadmap](current-goals-and-roadmap.md)
and [named-slot handoff](named-record-slots-handoff.md) for the retained feature
work. No numerical coverage targets or new coverage machinery are implied.

## Initial findings and completed navigation improvements

Source inspection of the current guides found the following concrete issues:

| Finding | Initial disposition |
|---|---|
| The ordered-record guide was 1,542 lines / 82,713 bytes and introduced recursion and owning records before the first complete native record. | Reordered existing sections to present the basic example first and added a recommended reading path. Existing headings, anchors and compiled program contents are retained. |
| The index still described structural reflection as value-only despite the explicit owning APIs. | Corrected the description and linked the new focused named-slot guide. |
| The status and release-plan introductions still described direct contextual owning parents as wholly open. | Updated them to distinguish the qualified direct native shared subset from remaining storage, graph, and consumer acceptance. |
| The stream-format guide was 2,706 lines / 166,101 bytes, the serialization guide 1,071 lines / 86,187 bytes, and the semantic-types guide 971 lines / 53,111 bytes. | Review the readers' tasks and prerequisites before moving content. Size is evidence for inspection, not a mechanical splitting threshold. |
| The reflected record adapter was 1,182 lines and handles eligibility, staging, validation, contextual fields, metadata, native ownership and multiple entry points. | Trace its contracts and responsibilities in the source pass. Do not split cohesive code or rename APIs solely to meet a line-count target. |

The new [named-slot tutorial](../named-record-slots.md) is deliberately a
separate focused guide. It includes a complete, compiled example, error
behavior, independent name/class discriminators, and explicit limitations.
The first documentation-only pass does not claim that the rest of the library
or generated API reference has been audited.

## December 11 pass: first-use and conceptual navigation

Starting from `114cfa68`, this pass changes handwritten documentation only.
The new [persistence decision guide](../persistence-guide.md) distinguishes
five independent choices: reconstruction topology, byte encoding, selection
policy, semantic compatibility and reader knowledge/preservation. The README,
index, architecture, quick start and serialization guide link to it.

| Finding | Disposition |
|---|---|
| Source consumer required ncurses in the first CMake example. | Core-only complete project first; optional adapter instructions remain separate. |
| Installed consumer instructions assumed a target and provider TU already existed. | Complete independent CMake project using the exact Door example and core-only install commands. |
| The core compiler requirements (RTTI/exceptions and MSVC any backend) were not visible at the README's first build step. | Explicit requirements and links to the current build contract; no new configuration support. |
| Serialization intro said explicit reflected binding was unavailable; stream guide implied all nested selection was still future work. | Document actual explicit field bindings and qualified opt-in nested modes without generalizing beyond them. |
| Semantic type guide started with capability dispatch internals; stream guide started with bit cursors; editor guide started with compatibility contexts. | Common usage and default profiles first; advanced sections follow. Existing heading names and example blocks preserved. |
| Status guide led with historical checkpoint detail, and its capability table omitted the direct owning/named-slot subset. | Capability table first, historical detail retained, scoped row and cross-links added. |
| Definition metadata, instance dynamic properties and retained read evidence can all be called metadata. | Explicit vocabulary table and separate definitions in architecture. |

### Findings requiring later owner consideration

These are naming and public-contract observations, not changes in behavior:

- `CDynamicPropertyType` (`reflection/dynamic_properties.hpp`) is a tag/descriptor
  entry, not a CType. `schema::CSchemaType` (`schema_definitions.hpp`) is a
  portable reflected declaration, not a CType. Both predate the Type suffix
  direction. Consider descriptive names in a later approved migration, taking
  the latter's persistent identity and compatibility into account.
- `CSequenceType<T,A,Semantic>` describes native `std::vector` storage and can
  carry semantic kinds. It is an actual CType, but its name is broader than
  its storage contract. Review `CVectorType` as a naming proposal; preserve
  source compatibility and the existing serialized vocabulary if changed.
- RTTI and exceptions are current LO6RS requirements. ILCPL's independent
  configurations do not imply that the whole LO6RS core supports their removal.
- The three large guides remain substantial. Review individual tasks and
  dependencies in the advanced workflows before any further section movement;
  no automatic line-count limit or source-file split is proposed.

### Local verification of this pass

- Strict Clang 17 Debug (optional adapters off): 12/12 selected executable
  documentation examples passed, including Door, Actor, Asset, stream
  boundaries/profiles, named modes, nested Text, portable profile, named slots,
  reflected color, virtual lists and virtual maps (CTest: 0.05 s).
- Extracted the exact Door program and both complete CMake consumer examples
  from the Markdown. Independent source-embedded Clang 17 and installed-package
  GCC 14.2 builds passed with `-Wall -Wextra -Wpedantic -Werror`. Both printed
  the documented tree and exited successfully after reflected editing checks.
- All 37 marker-delimited C++ blocks in the handwritten guides compare equal
  to the starting checkpoint. This is a source comparison, not a claim that
  all 37 were recompiled. Naming/style/reference tooling unit tests: 27/27.
- Local file destinations and Markdown heading anchors in the changed guides
  were checked with a limited heading-slug checker; no unresolved links found.
  External links, generated reference freshness and all SDK/CI configurations
  were not qualified. The pinned clang-format and Doxygen binaries are not
  installed. No source, test implementation, fixture, build configuration,
  generated reference or serialization format changes were made.

The current review sequence below remains the governing worklist. The next
pass should concentrate on advanced workflow navigation, error and ownership
contracts, the public header map and the exact declaration/source consistency.
Do not resume feature implementation without owner direction.

## December 11 pass: advanced programming workflows

Starting from `2f2e6dc2`, this pass adds the [advanced programming workflow](../advanced-workflows.md)
and reorganizes detailed guides around application tasks. It does not add
library features or modify persistent names, formats, source or fixture bytes.
The only non-Markdown change registers one new compiled documentation example.

| Finding | Disposition |
|---|---|
| A developer must assemble custom-format prerequisites across the record, stream, named-mode, schema and recovery guides. | New workflow path from independent bytes through physical composition, storage/identity, policy, reader knowledge, rollback and consumer qualification. |
| The old polymorphic-record conclusion still described recursive owning parent publication as unimplemented, and the record overview conflated open general integration with implemented explicit composition. | Document the qualified native shared-owning subset, explicit inline bodies, bounded mixed execution and opt-in embedded dispatch; keep unqualified shapes and portable grammar work open. |
| Consecutive codecs and explicitly framed transformed payloads had an overly broad common-stream description. | Clarify shared operation identity/budget versus separately staged physical payloads, and explicit Text grammar separators. |
| The byte transformation guide began with an optional zlib fragment, not a runnable core program. | Add a complete dependency-free sample: exact three-byte semantic payload, delta, Base64, encoded-length prefix and tail. Test exact bytes, every truncation, malformed Base64, short/oversized payloads, invalid element count, extra bytes, boundary and semantic edit. Retain the existing optional compression fragment. |
| Reader knowledge, semantic compatibility, grammar recursion, class mode selection and graph ownership can be mistaken for one registry or contract. | Separate tables and scope statements; explain the application-selected exclusive shim, finite approved polymorphic alternatives, depth accounting, conservative replacement and external-evidence limits. |
| Stream component history interrupted current API descriptions; serialization source maps interrupted usage; scripting verification interrupted common operations. | Move historical verification and implementation maps behind usage material; add meaningful component-family headings. Preserve existing heading anchors and all existing complete example blocks. |
| The source map duplicated binary object selection and still described the reflected layout as value-only plus inline. | Clarify explicit ownership/pair binding and its separate eligibility checks; link external selector, supplementary inventory, binary embedded dispatcher and asset transaction to their actual headers. |

### Contract review and remaining findings

- `CReflectedRecordLayout` exposes several fundamentally different publication
  boundaries: bounded direct replacement, framed Text prefix operations,
  exact inline staged values, private factory ownership and supplementary
  inventory replacement. The new workflow and reference maps separate those
  entry points; the upcoming source review should trace their common staging
  logic and evaluate whether the public surface can be explained or organized
  more coherently without changing these semantics.
- `read_asset_document()` rolls back context publication on propagated failure,
  not external effects of the callback. Its bounded stream is not an implicit
  exact-extent check. Keep exact body framing and result ownership explicit.
- `metadataCoverage()` is body-level, while `readerKnowledge()` is a structural
  prerequisite analysis for supported Binary plans. Neither proves arbitrary
  executable callbacks, total resource consumption, or complete graph fidelity.
- The current document/example inventory includes fragments as well as marked
  complete programs. The full marked-program run does not qualify every code
  fragment, optional adapter, or API reference entry. The deeper source pass
  must still assess header isolation, public responsibility boundaries, naming,
  test correspondence and generated reference freshness.

### Local verification of the advanced pass

Strict Clang 17 Debug, optional adapters off: all 37 registered documentation
CTest invocations passed (0.12 s). The 37 pre-existing marked C++ blocks
remain byte-identical; the new example brings the source-block count to 38.
The new exact program passed independent strict Clang 17 and GCC 14.2 builds.
Naming/style/reference tooling unit tests passed 27/27, public type-name audit
passed. Local file/heading checks cover the edited handwritten guides. Full
external CI, installed-package requalification, SDK/sanitizer runs, external
links and pinned generated Doxygen/formatting qualification were not run here.
No library source, existing test implementation, serialized fixture, dependency
or warning-policy changes. Feature development remains paused. Next: the
source comprehensibility and declaration/API reference review, not a new feature.

## December 11 pass: interface comprehensibility

Historical checkpoint: the subsequent pre-alpha cleanup below supersedes the
forwarding-overload and source-compatibility decisions in this section.

The owner explicitly authorized source and interface refactoring during the
review. Continue from `fb595af6`. This pass concentrates on reflected record
construction, the selection registry and common bounded execution. Feature
work stays paused, and persistent identifiers and default formats are unchanged.

| Observed interface problem | Refactoring |
|---|---|
| `CReflectedRecordLayout` required reading roughly 570 lines before its main public operations. Its implementation mixed binding declarations, validation and execution. | Present the documented public declaration before private staging and validation machinery, with inline definitions after the class. Group construction/inspection, framing, values, embedded and owning properties, dependencies, reuse and execution. Retain a single cohesive header and the header-only build. |
| Native and contextual layout constructors were distinguished only by a second argument. | Add `forClass<T>()` and `forContextualClass<T>(context)` / `forContextualClass(cls, context)` named factories. Keep descriptor constructors for existing and runtime-defined consumers; the same effective-definition checks apply. |
| `registerClassMode()` overloaded three materially different policies. Replacement had no directly named ordinary-snapshot operation. | Prefer `registerClassLayout`, `registerClassDocument`, and `registerOrdinaryClassMode` plus corresponding replacements. Keep the old overloads as forwarding entry points. `replaceOrdinaryClassMode` refreshes the selected snapshot in one operation; it does not follow future ordinary-mode replacements. |
| Embedded vector binding repeated the semantic storage/element test for unadorned versus Text class-name representations. | Share `bindVector` and name the identical native construction/copy and allocator constraints. Keep Text grammar validation and envelope choice explicit. |
| Ordinary and supplemented direct reads duplicated exact-extent primary decoding. | Share `readExactRecord`; each caller still performs its own preflight, transaction and metadata handling. |
| The record guide's contextual and native limitation statements were stale. | Document the qualified direct native owning tree subset and explicit Text/supplementary metadata mechanisms; retain unsupported shapes and context boundaries. Update the examples to demonstrate the new policy names. |

The public [layout task map](../record-layouts.md#layout-construction-and-execution-at-a-glance)
and [class policy decision table](../named-serialization.md#application-overrides-of-class-defaults)
are authoritative introductions. Neither the existing class's virtual hook nor
class identity, profile visibility, type validation, ownership, metadata
coverage, array bounds, or transaction rules are relaxed. Old and new public
spellings use the same implementation. No new serialization building blocks or
consumer-specific behavior have been added. The one-step ordinary snapshot
replacement is a convenience around existing selection semantics.

### Remaining interface review findings

- `CContext` (`formats/context.hpp`) combines application limits, policy,
  catalog/profile selection, authorization callbacks, traversal services and
  internal active-operation state. Its aggregate initialization and the
  lifetimes of its borrowed service pointers are deliberate existing contracts.
  Review the application-facing options separately from execution-only state;
  avoid moving or privatizing fields until designated initialization, nested
  copies, context rollback, and third-party callback usage are audited. A
  small task-specific options entry point may be preferable to another broad
  facade, but no new context API is decided in this pass.
- `CCompiledDocumentFormat` (`configured_stream.hpp`) is a variant of compiled
  Text/Wire, compiled Binary and a prepared structural body. The class name
  alone does not communicate the last choice; `directOnly()` and `inlineLayout()`
  express the distinction today. Review whether a clearer umbrella name and
  plan-category query would help, considering forward declarations and public
  compatibility. No rename or extra alias is introduced without that review.
- Preserve the earlier Type suffix findings; do not rename persistent class
  identities or descriptors during an unrelated refactor. Continue the wider
  native collection, resource, editor and scripting entry-point audit.
- Keep format-specific low-level operations available to advanced callers.
  Do not collapse distinct ownership, framing or transaction boundaries merely
  to reduce the number of methods. Document optional advanced mechanisms near
  their respective tasks, rather than require every consumer to learn them.

### Local verification of the interface pass

Strict Clang 17 Debug (`-O0 -g0`, warnings fatal, optional adapters off):
23/23 selected CTest invocations passed (1.52 s), comprising 13 core suites
and 10 documentation programs. They include named-mode and dispatch,
reflected and contextual records, supplementary and fixed-body metadata,
Binary/Text embedded dispatch, recursive/owning/named slots, external schema
and ordered-object values. All nine intentionally updated marked programs
were among the compiled examples; the other 29 complete source blocks were
unchanged. New assertions exercise missing and duplicate modes, incomplete
layout rejection, atomic replacement failure, exact bytes, bounded reads,
snapshot independence, explicit ordinary replacement, restoration of virtual
selection and old overload compatibility. Contextual factories reject missing
profiles and managed fields, and preserve omitted native state. Independent
strict GCC 14.2 expanded reflected-record regression passed. The exact revised
reflected-record documentation program also passed in an independent installed
package GCC project with a separate, repeated-header inclusion TU. A duplicate
default argument during declaration relocation was corrected before successful
compilation; final signature-only whitespace normalization was checked and the
installed consumer compiled the final headers. The GCC long-double ABI note is
informational. All 65 frozen historical fixture checksums match. Naming,
style-sync and reference tooling unit tests 27/27, public name audit and style
sync passed. Local Markdown links/heading destinations checked; no unresolved
links or removed existing headings. Full external CI, sanitizer/SDK tests,
full documentation rebuild, pinned clang-format and regenerated Doxygen
reference remain unqualified. No warning relaxation, fixture change, persistent
name change or new dependency. The review remains active.

## Review sequence

1. **First-use experience.** Follow the README and [quick start](../quickstart.md)
   as a new consumer. Build and link an installed consumer with the correct
   allocator/metadata providers; test a small reflected object, an ordinary
   serialization round trip and property editing. Ensure the minimum CMake,
   compiler, provider and optional-dependency requirements are discoverable.
2. **Conceptual model and naming.** Explain CObject, CClassInfo, CProperty,
   CType, native invocation/ILCPL, value lists/maps, resource retention and
   dynamic/runtime/retained metadata in dependency order. Check native versus
   semantic types, Type suffix direction, ownership terminology, index/name
   contracts and historical compatibility descriptors. Log API inconsistencies
   for owner review rather than silently change persistent identities.
3. **Persistence by task.** Give readers a clear choice of native direct/tree/
   graph document, named application mode, ordered structural body, contextual
   shim, and portable component profile. Separate semantic property definition,
   physical value codec, layout and document policy. Distinguish default native
   behavior from experimental opt-in mechanisms. Show what identity and
   information each representation preserves, and when it must reject.
4. **Advanced workflows.** Audit recursive, nullable and polymorphic bodies,
   dependent metadata, mixed bit/byte operations, external reader knowledge,
   supplementary data, resource names, runtime classes, editor and scripting
   integrations. Provide small complete programs before exhaustive component
   inventories. Document limitations, failure/rollback behavior, bounds and
   nonseekable I/O explicitly.
5. **Source and reference.** Map public entry points to implementation and tests;
   verify header isolation, responsibilities, naming, ownership and errors.
   Consolidate duplicated explanations, not necessary distinctions. Add
   explanatory comments or propose scoped refactoring when they reduce actual
   conceptual burden. Regenerate pinned Doxygen reference and verify its
   freshness when the required tools are available. Keep internal and historical
   documents distinct from current public guides.
6. **Independent validation.** Compile published examples exactly as written,
   test malformed input and rollback, verify installed-package use, internal
   links/anchors and guide inventories. Run strict tests relevant to any changes,
   preserve existing fixtures, and record full CI, SDK and sanitizer status
   accurately. Make a short remaining-findings list for owner review.

## Exit criteria for this review phase

- A new developer can follow a short, task-oriented path from build/install to
  a reflected object and then select a persistence/editing/resource workflow.
- The key architecture choices and error/ownership contracts are understandable
  without reading implementation files or historical development logs.
- Every advertised public feature is connected to a current example or tested
  contract; unsupported or experimental scope is explicit. Plans are never
  presented as implemented merely because a roadmap mentions them.
- Examples compile, links and anchors work, and the source/reference map agrees
  with actual declarations. Pinned formatting/reference checks and external
  CI are reported as passed only if run successfully.
- Findings that would require breaking or substantive API changes are separated
  from the documentation cleanup for owner review. The owner decides when to
  resume the existing feature roadmap.

## December 11 pass: pre-alpha source and format boundaries

Starting from `efebf505`, apply the owner's [pre-alpha policy](pre-alpha-policy.md)
and concise [migration note](../pre-alpha-migration.md). No release has occurred;
API clarity takes precedence over obsolete source compatibility. Remove the
five forwarding class-policy overloads, `MergeText` and `BinaryStringRole`.
Rename the prepared facade to `CPreparedSerializationPlan` without an alias;
this describes its document and structural-body alternatives. Update live
callers, retaining the historical fixture generators at their original API.

Move the geometry qualification helper out of installed headers and into
`examples/support/lo6rs_example/legacy_geometry.hpp`. Its ALife and fixture
consumers still exercise independent field/interaction bindings. The compiled
historical geometry tutorial now defines its projection using public
`CSerializedField::adapt()` directly. The generic contextual class/profile
machinery remains part of the actual library. Historical bytes are evidence
of expressive power, not a blanket obligation to preserve obsolete defaults
or dedicated implementations. All current default bytes remain unchanged in
this increment. The wider counted Text and resource-name-domain cleanup
requires deliberate extraction/qualification, not a blind deletion of useful
components or tests.

The [next interface worklist](interface-next.md) audits the 51 public data
members of `CContext`, distinguishes caller options from operation-scoped
state, identifies actual legacy-format coupling and the descriptor naming
issues, and proposes the next sequence with explicit test obligations.
Do not maintain old aliases during future approved refactors. The generated
API reference is not yet refreshed; use the handwritten guides and headers.
Feature work remains paused.

### Qualification of the pre-alpha cleanup

- Strict Clang 17 Debug (optional adapters disabled): 22/22 selected CTest
  invocations passed (0.66 s), including all migrated class-policy tests,
  prepared stream/portable profiles, geometry and property constraints,
  nested Text/Binary, metadata coverage, old counted/default Text, the ALife
  model contract and five complete documentation examples. Repeated header
  probes built. A dependent `requires` regression in the reflected-layout
  suite asserts the five old class-policy overloads are unavailable.
- A separate strict Clang syntax probe accepts the replacement API, with
  unchanged default numeric mode IDs and `CText` identity. Its obsolete-call
  TU reports all five missing members and all three missing type names. A
  separate include probe rejects the removed `lo6rs/legacy_geometry.hpp`.
  No old-call overload accidentally resolves to a different operation.
- Fresh installed-package GCC 14.2 consumer compiles and executes the exact
  revised historical geometry guide with a second repeated-header TU. The
  example-owned helper and old header are absent from the installation.
  An initial test-harness `__has_include` use outside a preprocessing
  directive was corrected; the final build and run pass.
- All 65 SHA-256 historical fixture entries match. No fixture or historical
  generator was rewritten. Naming/style/reference tooling unit tests 27/27
  and the public type-name audit pass. The edited Markdown links and heading
  anchors were checked with a limited local checker; no unresolved local
  destinations or removed headings.
- No claim of full external CI, full ALife CLI/simulation, separate consumer
  migration, optional SDKs, sanitizer or pinned formatter/Doxygen qualification.
  The generated reference predates this pass. Fresh source installations are
  required because ordinary incremental installation need not remove old files.

## December 11 pass: serialization options and execution context

Starting at `e443e3cc`, move the 51 public context fields into named caller
input groups and private operation storage. `CSerializationOptions` is the
ordinary application input; `CContext` remains the synchronous codec/callback
contract, with no public data members. `limits`, `policy`, `knowledge` and
`bindings` group the previous settings without changing defaults. The host
state and identity encoding are explicit accessors. The conversion from
options to context is intentionally one-way; no old public field aliases.
The external binding carrier is also used by traversal in the operation-local
copy. This is an initial separation, not an assertion that all active services
have independently lifetime-checked handles. Library detail access is not an
application extension API.

Independent inherited documents construct fresh options from selected semantic
inputs and explicitly share an active asset-read transaction. Isolated documents
accept separate options only, reject external bindings and the same asset
context, and clamp every limit. New tests check old-member compile rejection,
field/observer/session isolation, temporary scope construction rejection,
expired transaction mutation/reentry rejection, and preservation of parent
rollback. The new [options guide](../serialization-options.md) includes a
complete tree example that checks class authorization, read boundaries and
reuse of caller configuration. The [migration note](../pre-alpha-migration.md#context-and-options)
records mechanical changes. Existing defaults and historical fixture bytes
are unchanged. Continue the remaining [interface worklist](interface-next.md),
not feature development.

### Qualification of the options/context pass

- Strict Clang 17 Debug, optional adapters disabled: 17/17 initial selected
  CTest invocations (0.78 s), then 3/3 final targeted invocations (0.05 s),
  with two repeated tests; 18 distinct passing tests. The final tests include
  the additional negative context cases, migrated ALife model and new compiled
  options guide. A standalone options header probe built successfully.
  Five additional ALife persistence, recovery and test translation units pass
  Clang syntax checks with the actual CMake compile flags.
- Strict GCC 14.2 compiles and runs the exact new documentation example.
  The 65 historical fixture SHA-256 entries, 27/27 tooling unit checks and
  public type naming audit pass. Local guide link/heading audit also passes.
  This does not constitute exhaustive replay
  of the historical fixtures or a complete compiler/adapter matrix.
- The context member migration is broad. Full suite rebuild, full ALife
  runtime qualification, separate consumer migration, SDKs, sanitizers and
  pinned formatter/Doxygen checks remain outstanding. Generated reference
  files still describe older revisions. Do not claim a fully green matrix.
