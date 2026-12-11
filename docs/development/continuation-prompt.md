# Continuation prompt — LO6RS

**Current owner instruction (December 11):** restore the agreed no-RTTI,
structured-result architecture before further feature development. Start from
current verified main and [portability restoration](portability-restoration.md).
Native cast queries are implemented; next consolidate native semantic/format
identity, remove remaining compiler casts and type-erasure dependencies, then
migrate failure reporting and qualify the full compiler matrix. Do not confuse
narrow disabled-runtime tests with full-core support. Preserve R01–R25 and all
other requirements, the pre-alpha policy and comprehensibility review.

**Prior owner instruction (December 11):** resume scoped feature work for
[R20–R25](packed-stream-requirements.md). Begin with the
[packed-stream implementation assessment](packed-stream-assessment.md) and
current Git HEAD. Preserve R01–R19, the pre-alpha policy, readable interfaces,
and release gates. Do not merge overlapping experimental patches blindly.

**Previous owner instruction (December 10): documentation and comprehensibility
review before more features.** Start with [the review plan](documentation-review.md)
and [the named-slot handoff](named-record-slots-handoff.md). Review and improve
user-facing guides, examples, terminology, source cohesion and API reference.
The owner has now expressly authorized the R20–R25 work above. Preserve every
requirement and release gate; distinguish current behavior from planned behavior.

The December 11 first-use pass adds `docs/persistence-guide.md`, complete
source/installed consumer instructions, vocabulary and reordered advanced
sections. See the review plan for completed findings and naming observations.
The subsequent advanced pass adds [advanced programming workflows](../advanced-workflows.md),
a compiled core-only transformed-frame example, clarified ownership/transaction
contracts and updated source maps. All 37 registered documentation CTest
invocations pass; the review plan records exact scope. Continue the deeper
source comprehensibility, public API/header map and reference review next,
without introducing new features or changing persistent names.
The owner then authorized interface-layer refactoring. The [interface pass](documentation-review.md#december-11-pass-interface-comprehensibility)
organizes the public reflected-layout contract and introduces named class
policy operations. The subsequent owner-approved [pre-alpha policy](pre-alpha-policy.md)
removes obsolete forwarding overloads, aliases and installed historical geometry
adapters, and renames the prepared facade to `CPreparedSerializationPlan`.
See the [one-page migration note](../pre-alpha-migration.md). Do not add old
names back as aliases. Current default bytes are unchanged in this pass; useful
historical fixtures are qualification evidence, not a release compatibility
promise. Continue the [source-grounded next interface worklist](interface-next.md):
the completed initial [options/execution separation](../serialization-options.md),
then plan/mode vocabulary, remaining
counted-Text and historical resource-domain isolation, descriptor and collection
interfaces, then reference qualification. Preserve ownership, error and reader-knowledge contracts alongside the newly authorized R20–R25 work.

Continue LO6RS development from the **main HEAD of the attached Git bundle**.
Treat it as the authoritative baseline. Verify the bundle, clone `main`, check
its exact revision and ancestry, and preserve all commits; do not replay older
patches or restart from a prior green CI revision. The owner confirmed that
`684d0a2df764f3164387606e9a30e09aa968de13` passed external CI. The newer derived
serialization checkpoint `f299f098533c223063403160ec5871ce262cd7ea` has recorded
focused qualification only; do not claim its entire CI matrix is green.
The subsequent mixed representation increment started at `5bcb49e1`; see
`docs/development/mixed-representation-handoff.md` for exact scoped verification.
The later owner bundle `d3378057` includes formatting/reference and logo commits.
See `docs/development/binary-object-handoff.md` for the next R12 qualification.
Reuse `record_binary_object()` and `asUniqueValue()` for private exact
factory-owned staging; use the newer explicit shared-owning bindings for
qualified reflected parent fields.
R14's mandatory-NUL string and neutral mixed record composition and R06's
explicit bounded selected-region evidence are implemented. Do not reimplement
these features; use them when integrating R12/R13/R16. Broader ownership-bearing reflected parents, portable recursive declarations,
automatic schema stamps, later metadata dependencies and coordinated cursors
remain open.

The recursive record checkpoint follows `b3d4b4bd`. See
`docs/development/recursive-record-handoff.md`. Reuse `CRecursiveRecordValues`
for self/mutual typed structural declarations rather than expanding plans by
nesting depth. The subsequent [owned record checkpoint](owned-record-handoff.md)
adds explicit `sharedObject()`, `sharedObjects()`, `asSharedValue<T>()`,
`record_nullable_shared()` and `record_binary_shared_object<T>()` composition.
Use these for direct native shared-owning fields, including contextual native
profiles. Extend the remaining ownership shapes and consumer qualification
without relaxing the alias/cycle, ownership, metadata, context or rollback
contracts. The owner clarified that ZaxReadTest
is an active integration/acceptance driver for LO6RS, not a consumer that
should wait until LO6RS is finished. Use whole-asset attempts in its separate
repository to drive generic regression tests and corrections; leave historical
class definitions and game-specific physical knowledge in that repository.

First read `docs/development/current-goals-and-roadmap.md`, `docs/roadmap.md`,
`docs/release-plan.md`, `docs/design-decisions-2026-11-25.md`,
`docs/serialization-design-2026-12-07.md`, `docs/asset-contexts.md`,
`docs/development/consumer-format-feedback.md`,
`docs/development/derived-serialization-feedback.md`,
`docs/development/historical-object-consumer-feedback.md`,
`docs/development/derived-serialization-handoff.md`,
`docs/development/serialization-roadmap.md` and
`docs/development/supplementary-metadata.md`. Use the most recent owner-approved
clarifications when historical handoffs disagree. Keep every agreed project
requirement and release gate traceable. The consumer's R01–R19 priorities
are not an independent change of release scope.

Address any newly supplied CI failures before adding features. Then continue
small, independently green TDD increments, prioritizing the remaining safe ownership-bearing reflected parent bindings
and the contextual transaction contract. Reuse existing
polymorphic nested-record and count-free collection codecs; do not remove the
value-only guard without qualifying typed ownership, alias/cycle rejection,
replacement, late-failure cleanup, omitted state and context rollback. If a
prerequisite needs design work, advance a well-defined independent R05–R07
increment (staged dependent metadata/checksum coverage or coordinated bounded
cursors) while explicitly keeping remaining ownership blockers open. Verify the
latest R01–R19 functionality with the separate ZaxReadTest consumer as its
code/authorized fixtures are available. Keep game-specific details out of core.

Treat R12–R19 as independent consumer requests and reuse existing public APIs
first. Compile-test supported compositions and classify gaps before extending
core. Prioritize R12 (independent exact/nullable polymorphic/class/graph edges)
and R14 (mixed scalar/string encodings), then R13 (named nullable slots and
independent element codecs) and R16 (recursive contextual class bodies with
explicit inherited/custom placement and R06 schema evidence). Follow with R15
(context-selected dynamic grammar), R18 (catalog-scoped resource names), and
R19 (checked aggregate/indexed relationships using R05/R07). Advance R17
(typed nested editor projections and contextual metadata) alongside safe
contextual transactions. Keep all detailed acceptance cases in the addendum
traceable. Qualify a neutral synthetic historical-format integration fixture
using public APIs, independent expected bytes, semantic edits and rollback;
this is a complementary milestone, not a new mandatory release gate. Do not
copy private consumer data or historical class declarations into core.

The application is the final authority on valid input. An already selected
permissive mode authorizes its documented recoveries without redundant approval;
only the application can authorize a mode or context change. A selected
per-class shim **exclusively replaces** the native definition in that context,
for persistence AND editing, including inherited/nested fields. No fallback to
native or automatic context escalation, even in permissive mode. Keep native
reflection separate from contextual description, semantic types, physical plans,
interaction and native invocation. Retain meaningful independent default and historical wire
contracts unless a change is explicitly approved.

Continue the existing retained physical-fragment/provenance and supplementary
metadata work, geometry bridge qualification, portable structural declarations,
reader-knowledge and negotiated Wire checklist, contextual mapped/synthetic
editing, consumer acceptance and final 0.1.0 release work in dependency order.
Do not conflate canonical semantic re-encoding with byte-exact preservation.
Original unchanged fragments may be replayed only with valid provenance and
unchanged dependencies; relevant edits must invalidate/regenerate or reject.
No new release gate or deferral without owner agreement. Keep the original
C++20/dependency-light, resource retention, reflection, runtime/ILCPL, optional
adapters, editing/localization and build goals intact. Respect current documented
RTTI/exception support boundaries; do not claim untested configurations.

Use failing tests first where practical, meaningful success/error/boundary,
nonseekable, lifetime, limits and rollback tests, strict compiler settings,
independent known-answer fixtures, and no known-red commits. Do not weaken
warnings, assertions, tests, fixture checksums or formatting/documentation
requirements. Run focused Clang/GCC tests and relevant sanitizers and application
acceptance; qualify optional zlib separately from the no-zlib configuration.
Preserve the 45-second comparable serial test-runtime goal; numerical coverage
gates are deferred by owner decision, not achieved. No unnecessary renaming,
large speculative framework or historical asset data in the public repository.

At completion, update the goals/status and detailed roadmap/worklists, add
consumer-facing examples and error documentation, record exact tests and
limitations, commit only the locally green increment, and export a complete
new main Git bundle, incremental patch and verification logs. Verify the bundle
and independent clone, report the exact HEAD and next priorities, and distinguish
focused local testing from exact-candidate external CI. Do not push to GitHub.
