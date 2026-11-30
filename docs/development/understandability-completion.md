# Cognitive clarity refactor: completion plan

This is the bounded finish plan for the existing implementation, starting
from checkpoint 19 (`d533229`). It is distinct from the [0.1 release plan](../release-plan.md)
and the [historical design review](design-review-checkpoint-18.md). See the
[progress ledger](understandability-progress.md) for measured evidence, not
just intended work.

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
| E — Closure | Final fresh-reader review, fix or explicitly defer material findings, clean verified full bundle and evidence. | Open. |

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

## How to work through the remaining items

1. The completed narrow persistence audit covers actual state ownership, format
   precedence and read/write paths. Do not change public Context copies to
   shared mutable maps for convenience. Record where those copies cost work.
2. The completed recovery review traces capture through proof and typed access; share native
   snapshots/restoration only where transactional contracts genuinely agree.
   Keep graph-cycle cleanup and retained editor history distinct.
3. The completed implementation review covers runtime declaration parsing, canonical resource naming/migration,
   factory checks, important diagnostics and remaining source/header cohesion.
   Avoid adding features or redesigning the existing `CType` hierarchy.
4. Audit the current guides against executable contracts, not archived status
   claims. Keep historical evidence labeled. Generate reference Markdown
   with `make doxygen-markdown` when Doxygen is available, inspect the result
   and test navigation; fixture conversion alone is not actual generation.
5. Run the complete regression early enough to expose accumulated failures,
   and again against the finished repository. Record actual compiler, SDK,
   build mode, skips and timings. The established runtime objective is 45 s;
   measure execution separately from compilation and report any integration
   tests that compile consumers. Do not claim an untested platform is qualified.

A checkpoint may implement multiple parts of a milestone, but a milestone is
complete only when its exit criterion is satisfied. The finish line is an
understandable, verifiable version of the existing library, not every possible
future capability.
