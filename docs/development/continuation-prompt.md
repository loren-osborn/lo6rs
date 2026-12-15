# Continuation prompt — LO6RS

**Latest owner direction (December 14):** prioritize mandatory exception removal
using the [agreed design migration](../design-migration/decisions.md); monitor
CI performance rather than repeatedly diverting to speculative optimizations.
Root compatibility mapper owns global state; layered child mappers stage
changes for application-approved publication. Prefer constructing replacement
objects/graphs. Named configurable stream block dispatch, with application
policy for automatic versus deferred execution, is a roadmap requirement, not
an interruption of this migration. Request fresh CI logs when owner pushes.
Owner now recommends starting with the highest concentration of `try`/`catch` boundaries, then active `throw` diagnostics.
See [exception migration sprint 35](../design-migration/sprint-35.md) and
the [remaining blocker inventory](exception-migration-blockers.md) for the
current implementation and qualification.
Use the [fresh exception-migration continuation prompt](exception-migration-continuation.md)
for the next engineering handoff.

**Owner follow-up (December 13):** record the low-priority GNU Make target for
local multi-compiler CI prequalification (GCC, Clang, MSVC via Wine on
non-Windows hosts) in the [roadmap](../roadmap.md). Continue build efficiency
first and compiler exception independence in parallel. Optional API throwing
conveniences remain controlled by `LO6RS_ENABLE_EXCEPTIONS` (default off).
The owner bundle `aa067df0` preserves `6e112c73` and adds formatting/reference
updates; do not treat it as externally green without new CI evidence.

**Current owner direction (December 13):** follow the [near-term engineering priorities](near-term-engineering-priorities.md): restore green CI, prioritize build and test efficiency in current development, and continue foundational RTTI/exception independence in parallel. Retain the original 45-second comparable behavioral test-execution aspiration; the owner now sets 45 minutes as an interim full-CI target and 10 minutes as the longer-term target. Repurpose existing CI jobs rather than add full builds for feature combinations. See [build efficiency](build-efficiency.md) for the latest local measurements, compiler-cache rollout and remaining qualification.

**Latest CI status and next experiments (December 13):** owner-confirmed green
`c00835f1` (`logs_132712581781.zip`). MSVC Release main build improved from
108m17s to 60m31s; GCC Debug coverage is now the critical path, 114m51s total
(98m59.85s build, ~7m06s tests, ~8m08s reporting). The latest development
bundle is a descendant, not yet full-CI qualified. It includes typed variant
results, GCC Debug/Release/coverage unity rollout (MSVC Release retained),
bounded two-worker gcov reporting and an opt-in `-g1` coverage experiment.
Local four-suite GCC coverage compilation fell 81.62 to 47.48 seconds;
all 6720 measured LO6RS source lines remain, 2389 to 2394 covered, none lost.
Serial and parallel gcov reports are byte-identical on the pilot; full SDK
coverage equivalence remains unqualified. Reduced debug info saves memory but
not demonstrated elapsed time; default remains `-g2`. Coverage instrumentation
and branch reporting are retained. No new CI jobs or timeout changes.
Review [build efficiency](build-efficiency.md) for actual measurements and
opt-outs. First evaluate fresh CI results, then qualify coverage-aware caching,
probe instrumentation scope, memory-aware build parallelism, and report costs.
Do not assume ccache coverage correctness or remove probe instrumentation
without comparing exact source-line sets. Keep independent lanes and strict
warnings, SDKs, sanitizers, negative contracts, source/installed consumers and
format/Doxygen gates. Keep the no-known-red policy and mark unqualified WIP.

**December 13 coverage follow-up:** exact report comparison tooling now checks
source-line identities and branch evidence. A four-suite GCC probe experiment
on `661e83e5` retained the complete parsed report but did not reduce compilation
time (48.22 to 50.38 seconds). The experimental flag changes were not adopted;
all independent probes remain instrumented. Coverage tooling passes 31 tests.
See [build efficiency](build-efficiency.md) for the measurements and the
remaining cache and full-report qualification. No new external CI result.

**December 13 stream/checksum consolidation:** a reviewed eighth cohort adds
four independent behavioral suites to existing consolidation-enabled lanes.
GCC coverage pilot 16.52 to 10.82 seconds; all 1377 measured and 1013 covered
LO6RS source lines identical, six probes independent and instrumented.
Four Clang separate tests and five GCC consolidated invocations pass.
See [build efficiency](build-efficiency.md); no full-CI speedup claim.

**December 13 scalar follow-up:** native Binary/Wire scalar read and write
operations now share a result-first implementation, including signed and IEEE
floating values. Both legacy formats delegate. Clang targeted CTest 14/14;
GCC/Clang standalone enabled and disabled compiler-feature modes plus disabled
ASan/UBSan pass. Two new isolated header probes supplement the previous 226;
no existing tests or coverage instrumentation removed. See
[portability restoration](portability-restoration.md). Full-core compiler
independence and exact-candidate external CI remain unqualified; no change to
immutable results, recovery authority, allocator/bootstrap or rollback policy.

**December 13 lexical result follow-up:** Text optional/required names, name
output and canonical decimal graph identity now have independent result-first
APIs, with legacy internal adapters delegating. No change to identity policy,
physical grammar, recovery authority or immutable ownership. Clang targeted
CTest 16/16, strict GCC/Clang enabled/disabled standalone suites and disabled
ASan/UBSan pass. Four new mode-specific independent header probes supplement
existing checks. See [portability restoration](portability-restoration.md) and
[error handling](../error-handling.md). Full exception independence remains
open; prioritize compound staging, explicit transactional restore/commit,
allocator policy and metadata early publication. Optional API throwing wrappers
remain governed by `LO6RS_ENABLE_EXCEPTIONS`, off by default. No new external
CI result; do not relax exact-object checks or coverage gates.

**Latest owner direction (December 13):** `CValueOrError<T, Err = CError>`
is an immutable typed outcome. Its private `std::variant<T, CFailure>` holds
an inline success or shared `const Err` with immutable per-result context.
`Err` must publicly derive from CError or be CError. `CResult<T, Err>` remains
an alias. Publish exclusively owned errors through `failure()`; share the
original typed error through `propagateFailure(child, frame)` without consuming
or modifying either outcome. `getValue()`/`getError()` return const borrows,
`value()` returns a checked const lvalue reference, and `shareError()` copies
an immutable diagnostic owner. Use result `context()`/`describeError()` for
full propagated context; the original error retains its own context. No public
variant, assignment or `takeError()`. Copy construction follows T's semantics;
whole-result moves may move a successful payload but preserve failures. Keep
move-only success inspectable, not extractable. Optional `valueOrThrow()` copies
success and shares failure; internal legacy bridge may move its local temporary.
Do not treat shallow const as deep const for pointer payloads. Local
64-bit scalar results now occupy 40 bytes instead of 16; string results remain
40 bytes. Reassess representation and performance without relaxing immutability.
See portability restoration for the targeted 15/15 Clang CTest checks, four
GCC/Clang modes, and disabled-feature sanitizers. Exact-candidate full CI
remains unverified.
The direct object/diagnostic header cycle has been removed; CError still
needs a reflected base and an allocation/bootstrap policy. Native primitive,
Text, Binary/Wire output, strings and opaque edits already use owned results.
See [error handling](../error-handling.md) and [portability restoration](portability-restoration.md).
The final CNativeType versus extensible CNativeTypeBase split removes descriptor
RTTI; exact inline-object checks now use declared native identity and only
use `typeid` when compiler RTTI is already available. Core umbrella syntax
has passed GCC and Clang with RTTI disabled and exceptions enabled; the
existing reflected integration test is a no-RTTI gate for qualified non-MSVC
standard-any builds. An undeclared dynamic subclass through a declared base
reference cannot always be detected without RTTI. Causal errors and composed
exception carriers now exist; CError still needs its reflected CObject base
and diagnostic serialization. Metadata vocabulary construction/lookup now
has result APIs; full CType validation and class publication still require
migration. Continue complete result-first call chains, preserve application
compatibility authority, and establish explicit nonthrowing rollback/commit
contracts. Full compiler-exception independence and external matrix
qualification remain incomplete.

**Previous owner instruction (December 11):** restore the agreed no-RTTI,
structured-result architecture before further feature development. Start from
current verified main and [portability restoration](portability-restoration.md).
Native cast queries now use a LO6RS-owned native class token, generated by
ordinary reflection declarations, separate from ILCPL value/callable identity.
Five non-CObject compiler casts and the private runtime-storage interface cast
are replaced with explicit capability operations. A configuration header
separates compiler capabilities and optional wrappers; opt-in RTTI debug
checks validate successful unambiguous declared native casts. Next resolve
complete-object address/offset semantics, inventory and migrate remaining
native/format/editor/resource identities by responsibility, and redesign
checked type-erased storage. The recursive-record registry already uses ILCPL
value identity. See the second-increment verification record in portability
restoration for exact historical test scope; the latest candidate has not passed full CI. Preserve exact descriptor behavior and do not
replace exact type checks with ancestry. Then make structured-result operations
primary, with optional convenience wrappers over those operations, and qualify
the full compiler matrix. Do not replace recoverable failure with termination,
assertions or silent failure. Do not confuse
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

## Active architecture design review

See [design migration review](../design-migration/README.md) for the permanent question register and owner decision log. Review unresolved design choices before the large-scale error and class-information migration.

## Current exception migration handoff

Use [the dedicated sprint 15 continuation](exception-migration-continuation.md)
for active development and the [sprint report](../design-migration/sprint-15.md)
for exact qualifications. This older broader handoff remains the record of
consumer, release and CI requirements; its earlier implementation status
is historical.

Sprint 30 handoff: see [current exception migration prompt](exception-migration-continuation.md)
and [sprint 30 evidence](../design-migration/sprint-30.md). The original
requirements above remain authoritative; current sequencing and qualification
are in the active prompt.
