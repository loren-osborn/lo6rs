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

| Milestone | Exit criterion | CP 20 position |
|---|---|---|
| A — Persistence | Caller options, document owners and current location are distinguishable; existing representation decisions and shared traversal are easy to trace. No incompatible serialization changes. | Explicit graph and compiled-format scopes; plan validated before configured graph transport; remaining audit of write-side identity policy, format composition and context copying. |
| B — Focused architectural cleanup | Recovery stages and rollback boundaries identifiable, declarations and diagnostics readable, cohesive remaining files individually reviewed. | Open; do not reopen substantive type-system design. |
| C — Documentation | Audit all substantive current guides and public-interface contracts, run executable examples, check links, generate and review GitHub-readable API reference. | Handwritten onboarding and navigation improved; deeper technical audit and actual Doxygen extraction open. |
| D — Qualification | Full current engine-free Debug and Release tests, available optional engines, source/installed consumers, compatibility witnesses, representative sanitizers and allocation-failure tests; measure test runtime and record platform gaps. | Targeted evidence only; full run and available SDK qualification still required. |
| E — Closure | Final fresh-reader review, fix or explicitly defer material findings, clean verified full bundle and evidence. | Open. |

## CP 20 cohesion decisions

The new `graph/read_session.hpp` (338 lines) is a single transaction owner.
Its phase methods share the population, identities, snapshots and Context;
separating those methods into unrelated components would obscure ownership and
rollback. Keep it together unless a later recovery/rollback extraction removes
a genuinely shared responsibility. `binary/document.hpp` (378 lines) retains
its public compiled profile and the physical operation scope, since each entry
shares validation, transport and provenance. `configured_stream.hpp` (347 lines)
contains both the native stream profile and the common document facade; a
future split at that boundary could be justified by independent inclusion or
navigation needs, but is not needed just to shorten this file. These are three
reviewed cohesive files, not a claim that all files over 200 lines have been
reviewed.

## How to work through the remaining items

1. Complete the narrow persistence audit of actual state ownership, format
   precedence and read/write paths. Do not change public Context copies to
   shared mutable maps for convenience. Record where those copies cost work.
2. Trace recovery from capture through proof and typed access; share native
   snapshots/restoration only where transactional contracts genuinely agree.
   Keep graph-cycle cleanup and retained editor history distinct.
3. Review runtime declaration parsing, canonical resource naming/migration,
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
