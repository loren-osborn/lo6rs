# Cognitive clarity refactor: completion and closeout

> Historical record: native identifiers in older examples and quoted findings refer to the source revision being discussed. For current C++ spellings, see the [shared coding standard](coding-style.md) and current API guides. Persistent file and script names are unchanged by the C++ naming migration.

This records the bounded finish plan for the existing implementation, starting
from checkpoint 19 (`d533229`), and its final implementation/documentation
closeout. The principal clarity work is complete within the agreed scope;
qualification evidence and deferred design are explicitly separate.
It is distinct from the [0.1 release plan](../release-plan.md)
and the [historical design review](design-review-checkpoint-18.md). See the
[progress ledger](understandability-progress.md) for measured evidence, not
just intended work.

## Contents

- [Scope](#scope)
- [Deferred design work](#deferred-design-work)
- [Completion milestones](#completion-milestones)
- [CP 21 implementation review decisions](#cp-21-implementation-review-decisions)
- [Final fresh-reader review](#final-fresh-reader-review)
- [Disposition of design review findings](#disposition-of-design-review-findings)
- [Before and after](#before-and-after)
- [Qualification and tooling gaps](#qualification-and-tooling-gaps)

## Scope

- Preserve the C++20 header-only core, optional adapters, extension contracts,
  all existing behavior and physical format compatibility. Fix newly proven
  defects with failing tests first; do not commit red tests.
- The normal 500-line source limit is satisfied. Review each remaining file
  above the preferred 200-line target for cohesion; keep cohesive files and
  recombine artificial fragments where that improves comprehension. This is
  not a quota for splitting files.
- Keep caller-visible Context value-copy behavior, external identities,
  consumer-owned state and synchronous hooks intact. Prefer internal lifetime
  boundaries to a new public framework.

## Deferred design work

The owner explicitly wants to participate in designing a future type system.
Do not substantively redesign `CType` during this refactor. Record proposals
for qualifiers, generic type constructors, realization/binding, native and
semantic structure, and a common property/subfield description for a separate
owner-led design discussion. Comments and clearly isolated correctness fixes
are still in scope. Native-independent canonical schema definitions and
metadata self-reflection are not prerequisites for cognitive clarity.

Do not introduce hashing or external dictionary formats in this project.
The owner's provisional preference is CRC32 by default for detecting accidental
mismatches, with consumer-selectable digest/checksum implementations. The
primary anticipated use is verification against expected data, not content
addressing. CRC32 cannot authenticate data or resist intentional collisions;
algorithm choice, variant, framing and interchange contracts remain future
design decisions. SHA-256 and BLAKE3 may be reconsidered if the requirements
change. Nothing in this notebook changes current formats or commits to a hash
implementation.

A new first-encounter graph reader, arbitrary new topology/identity
combinations and additional format capabilities are also deferred; clarify
and consolidate supported mechanisms without implementing new variants.

## Completion milestones

| Milestone | Exit criterion | CP 21 position |
|---|---|---|
| A — Persistence | Caller options, document owners and current location are distinguishable; existing representation decisions and shared traversal are easy to trace. No incompatible serialization changes. | Implementation review complete; retain existing context value semantics and physical identity contracts. Final regression and fresh-reader review remain. |
| B — Focused architectural cleanup | Recovery stages and rollback boundaries identifiable, declarations and diagnostics readable, cohesive remaining files individually reviewed. | Principal cleanup and individual 64-file cohesion review complete. Final review may identify local fixes; do not reopen substantive type-system design. |
| C — Documentation | Audit all substantive current guides and public-interface contracts, run executable examples, check links, generate and review GitHub-readable API reference. | Handwritten onboarding, persistence/recovery/script guides and navigation improved; finish technical and public-interface contract audit and actual Doxygen extraction. |
| D — Qualification | Full current engine-free Debug and Release tests, available optional engines, source/installed consumers, compatibility witnesses, representative sanitizers and allocation-failure tests; measure test runtime and record platform gaps. | Focused final-source regressions and exact witnesses; complete final Debug/Release and available SDK qualification still required. |
| E — Closure | Final fresh-reader review, fix or explicitly defer material findings, clean verified full bundle and evidence. | Open at CP 21; see final review below. |

## CP 21 implementation review decisions

The [source cohesion review](source-cohesion-review.md) records an individual
responsibility-based disposition for each of the 64 C/C++ files above 200 lines.
No additional size-driven splitting is required. The graph reconstruction
transaction, compiled Binary profile and stream facade remain cohesive.

- The physical operation owns its borrowing Context and services. Recursive
  locations continue to copy the public Context value, including identity maps:
  avoiding those copies by sharing mutable maps would change the consumer
  contract. Keep direct external bindings and callback lifetime rules explicit.
- Graph read/write use the same normalized envelope/identity plan. The inline
  numeric allocator reserves existing IDs and chooses unused 32-bit identities;
  positional table IDs, custom envelope allocators and original opaque graph
  re-export have their own physical contracts. Share discovery and relationship
  traversal, not unrelated wire encodings. Tree formats with explicit IDs can
  use their own format state. New combinations remain future design work.
- Compiled stream and Binary operations keep physical session ownership and
  configuration validation separate from native reflection. The existing
  component precedence and extension hooks remain; no replacement facade or
  second representation framework is needed for this project's exit.
- Recovery now names its collection, metadata, inference and publication stages;
  native snapshot mechanics are shared while editor history and graph-cycle
  rollback remain separate policies. Script declarations use named records.
  Native and runtime default constructors share descriptor validation.
- Resource catalogs already use canonical names for ordinary persistence and
  retain explicit legacy-name migration. Keep these interfaces and tombstone
  behavior rather than changing identity or removing compatibility during a
  readability pass. The separate CType discussion is not an implementation task.

A and B are substantially complete at the implementation level. Reopen them
only for a concrete correctness or comprehension issue found during final
review or qualification, not to pursue further generalization.

## Final fresh-reader review

The final review uses the committed CP 21 implementation, with subsequent
comment-only header changes. The objective is to trace each ordinary use or
extension from the README or index to the governing contract, declaration and
behavioral evidence without understanding unrelated subsystems first. It is a
navigation and contract review, not a proof of every possible program or a
security audit. Historical research, normative design decisions and earlier
verification records retain their separate authority.

| Developer task | Reading path and source authority | Evidence / boundary |
|---|---|---|
| First native object | [Quick start](../quickstart.md#start-with-a-native-object), [architecture](../architecture.md), [class macros](../../include/lo6rs/reflection/macros.hpp) | Executable Door example; native assignment is distinct from validated editing. |
| Integrate with an application | [Build](../build.md), [allocation](../memory.md), [metadata](../metadata-contract.md) | Exactly one allocator and metadata provider; consumer tests check narrow headers, independent targets and linking. |
| Describe a value | [Semantic types](../semantic-types.md), [runtime storage](../runtime-values.md), [type interface](../../include/lo6rs/reflection/type.hpp) | Existing descriptor families and capabilities; native layout and semantic constraints remain independent. General type expressions are future design. |
| Define a class or extend virtual behavior | [Runtime classes](../runtime-classes.md), [class registry](../../include/lo6rs/reflection/registry.hpp), [bridge macros](../../include/lo6rs/reflection/macros.hpp) | Native and runtime definitions are immutable after publication, with checked construction. Exceptional manual bridges are separate. |
| Choose a persistence operation | [Serialization selection](../serialization.md#choose-a-document-operation), [Context contract](../serialization.md#context-options-document-services-and-location) | Caller-owned destination, owning root or retained graph population; strict and permissive entry points stay explicit. |
| Define or change an encoding | [Format composition](../stream-formats.md#component-vocabulary), [Binary map](../configured-binary.md#implementation-map), [common facade](../../include/lo6rs/configured_stream.hpp) | Native codec inventory and compiled profiles coexist; existing packed Binary is not silently redirected. Paired hooks, framing and provenance remain part of the contract. |
| Preserve unknown data | [Recovery pipeline](../unknown-recovery.md#recovery-pipeline-and-failure-boundaries), [population finalization](../../include/lo6rs/serialization/population.hpp) | Capture, collect, prove, promote and publish; no unproved type or cross-format fidelity promise. |
| Load and retain resources | [Catalogs](../catalogs.md), [typed indices](../../include/lo6rs/resources/index.hpp), [file discovery](../../include/lo6rs/virtual_filesystem.hpp) | Retention is independent of residency; canonical names, explicit legacy migration, managed setter and purge contracts remain. |
| Edit or script live objects | [Editing](../editor-scripting.md), [scripting](../scripting.md), [declaration reader](../../include/lo6rs/script_class_declarations.hpp) | Borrowed lifetimes, checked transactions and optional history; trusted synchronous engines, no general sandbox. |
| Inspect the implementation | [Source layout](source-layout.md), [API contracts](../reference.md#source-linked-api-contracts), [cohesion review](source-cohesion-review.md), [testing](../testing.md) | Contract-first navigation, explicit extension boundaries and behavioral/negative tests. |
| Study an integrated application | [ALife guide](../../examples/alife/README.md), [developer guide](../../examples/alife/DEVELOPMENT.md) | Distinct persistent model, simulation, persistence, hosts and presentation; acceptance application, not a second engine. |

The final documentation pass corrects active format wording, makes the
native-versus-compiled entry-point decision explicit, clarifies descriptor
immutability and edits to known fields in recovered Binary documents, and
adds a source-linked API contract index with 22 entries. Fourteen headers
receive Doxygen-compatible comments about non-obvious ownership, registration,
extension and macro contracts. No C++ declarations or executable statements
are changed in this pass. Existing examples are preserved. The long-form
serialization and ALife guides retain their contents navigation rather than
being divided solely by document length.

## Disposition of design review findings

The numbering follows the [checkpoint 18 review](design-review-checkpoint-18.md).
These are scope decisions for cognitive clarity, not permission to discard
future library requirements.

| Finding | Closeout disposition |
|---|---|
| 1. Options/state/location | Scoped physical and graph-read owners, named Context boundaries; keep consumer-visible value copies. |
| 2. Format composition | Validated compiled profiles and normalized graph plan; documented distinction between native codec inventory, components and facade. |
| 3. Topology/identities/ownership | Shared encounter and edge mechanisms; independent physical identity and scheduling contracts documented. New topology/identity combinations deferred. |
| 4. Publication | Publication guards, stable descriptor identity, native/runtime factory-result validation, tested rejection. |
| 5. CType capabilities | Describe the existing semantic/native layers; do not redesign the hierarchy before the owner's design discussion. |
| 6. Recovery vs authoritative definitions | Explicit pipeline, metadata evidence, typed candidate proof and separate read-scoped population. |
| 7. Mutations | Shared native property snapshots, separate editor history, direct-object rollback and graph-cycle cleanup. |
| 8. Resource names | Keep canonical ordinary persistence and explicit legacy-name migration; no incompatible alias removal. |
| 9. Lifetimes | Explicit owner and borrowed-service contracts in user guides and source comments. |
| 10. Script declarations | Named records; preserve wire protocol, authorization and validation order, engine-neutral session. |
| 11. Generated bridges | Teach ordinary native classes first, then exceptional virtual bridge requirements; document macro scope and parameters. |
| 12. Metadata | Read-only snapshot, immutable definition and linked provider boundaries; full self-reflection deferred. |
| 13. Dependencies | Focused header families, source map and retained meaningful umbrellas; independent include/consumer checks remain. |
| 14. Diagnostics | Existing checked continuations, explicit preflight/rollback and allocation/factory rejection contracts retained; no suppression or weakening. |
| 15. Documentation | Task-oriented index, executable quick start, technical guide updates, current-versus-historical status and source-linked reference. Generated reference checked in and reviewed at `33082e4`; converter limitations documented. |

No additional architecture or size-driven refactoring is proposed for these
findings. Reopen a component only for a concrete defect, a new requirement,
or an observed comprehension problem, rather than another general pass.

## Before and after

Tracked human-maintained C/C++ sources under `include`, `src`, `tests`,
`examples` and `benchmarks`; physical line counts (not a complexity metric).
The two historical research experiment sources are not part of this inventory.

| Metric | Starting revision `c72e91e` | Final source |
|---|---:|---:|
| C/C++ files | 192 | 470 |
| Total physical lines | 44,589 | 50,608 |
| Median lines per file | 116.5 | 89 |
| Files above preferred 200 lines | 54 | 64 |
| Files above 500 lines | 18 | 0 |
| Largest file | 5,537 | 454 |

The additional files have named subsystem, fixture or ownership responsibilities.
The total line count is not a reduction target. Each of the 64 files above 200
lines has an individual documented disposition. The final comment edits create
no new files over that threshold. Measurements use the checked-in formatting
because a compatible clang-format executable is unavailable; a future actual
format run may change physical counts.

## Qualification and tooling gaps

The final engine-free Debug build succeeded; all 235 registered entries
are accounted for (223 passed, 12 configured skips, zero failures). Enabled
Node/V8 conformance, all 15 executable documentation programs, both
independent consumers and all 18 byte witnesses passed. See the latest
[verification record](understandability-progress.md#checkpoint-22--final-cognitive-clarity-closeout)
for exact final-source results, including configuration and timing limits. The implementation/documentation scope is closed;
this is not a claim that all release qualification has completed. Missing-tool
checks, any unrun build/test configurations and unverified platforms remain
explicit verification tasks, not reasons to reopen the architecture. The owner
subsequently formatted the source at `5bb15d6` and checked in the generated API
reference at `33082e4`. The final documentation review found no missing local
link targets or duplicate explicit member anchors. The narrow converter
follow-up removes trailing whitespace, improves parameter spacing and warns
about reused IDs. Standalone concept pages and public/internal index organization
are optional future improvements, not closure requirements. Actual regeneration
with the final rendering adjustments remains to be confirmed using Doxygen;
the checked-in pages were updated locally without the original XML. Follow the [release plan](../release-plan.md)
for the separate 0.1.0 release requirements.

When the necessary local tools are available, run `make format`, `make test`,
and `make doxygen-markdown`, review the generated pages, and commit any
formatting/reference changes normally. Keep all existing tests and physical
fixtures. Do not mark unexecuted cases as passed. See [build configuration](../build.md)
and [reference generation](../reference.md#regenerate-and-review).
