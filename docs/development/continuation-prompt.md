# Continuation prompt — LO6RS

Continue LO6RS development from the **main HEAD of the attached Git bundle**.
Treat it as the authoritative baseline. Verify the bundle, clone `main`, check
its exact revision and ancestry, and preserve all commits; do not replay older
patches or restart from a prior green CI revision. The owner confirmed that
`684d0a2df764f3164387606e9a30e09aa968de13` passed external CI. The newer derived
serialization checkpoint `f299f098533c223063403160ec5871ce262cd7ea` has recorded
focused qualification only; do not claim its entire CI matrix is green.

First read `docs/development/current-goals-and-roadmap.md`, `docs/roadmap.md`,
`docs/release-plan.md`, `docs/design-decisions-2026-11-25.md`,
`docs/serialization-design-2026-12-07.md`, `docs/asset-contexts.md`,
`docs/development/consumer-format-feedback.md`,
`docs/development/derived-serialization-feedback.md`,
`docs/development/derived-serialization-handoff.md`,
`docs/development/serialization-roadmap.md` and
`docs/development/supplementary-metadata.md`. Use the most recent owner-approved
clarifications when historical handoffs disagree. Keep every agreed project
requirement and release gate traceable. The consumer's R01–R11 priorities
are not an independent change of release scope.

Address any newly supplied CI failures before adding features. Then continue
small, independently green TDD increments, prioritizing safe ownership-bearing
reflected parent bindings and the contextual transaction contract. Reuse existing
polymorphic nested-record and count-free collection codecs; do not remove the
value-only guard without qualifying typed ownership, alias/cycle rejection,
replacement, late-failure cleanup, omitted state and context rollback. If a
prerequisite needs design work, advance a well-defined independent R05–R07
increment (staged dependent metadata/checksum coverage or coordinated bounded
cursors) while explicitly keeping the ownership blocker open. Verify the
latest R01–R07 functionality with the separate ZaxReadTest consumer when its
code/authorized fixtures are available. Keep game-specific details out of core.

The application is the final authority on valid input. An already selected
permissive mode authorizes its documented recoveries without redundant approval;
only the application can authorize a mode or context change. A selected
per-class shim **exclusively replaces** the native definition in that context,
for persistence AND editing, including inherited/nested fields. No fallback to
native or automatic context escalation, even in permissive mode. Keep native
reflection separate from contextual description, semantic types, physical plans,
interaction and native invocation. Preserve all default and historical wire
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
