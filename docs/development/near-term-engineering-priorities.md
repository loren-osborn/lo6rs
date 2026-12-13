# Near-term engineering priorities — December 13, 2026

This owner direction governs sequencing until superseded. Preserve all existing
functional requirements and release gates; defer discretionary feature expansion.

## 1. Restore and maintain green CI

The owner confirmed green CI at `c00835f1`. MSVC Release main build fell
from 108m17s to 60m31s across the last two green runs; the coverage job now
dominates at 114m51s (main build 98m59.85s). Subsequent changes still need
qualification. Do not claim green from local
checks or earlier runs. Fix known failures first, preserve strict diagnostics,
TDD and the no-known-red policy. Keep independent changes in separate commits;
continue locally verified independent work while CI runs. Coordinate pushes to
avoid cancelling expensive runs unnecessarily. Clearly identify unqualified WIP.

## 2. Restore foundational compiler-feature independence

LO6RS must default to compiler RTTI off, compiler exceptions off and throwing
convenience wrappers off. This restores an original requirement, not a new
feature. Complete native identity and exact-type semantics, then migrate to
structured result-first operations with optional throwing wrappers over the
same implementation. Preserve diagnostics, rollback and valid error handling.
See [portability restoration](portability-restoration.md).

### CI allocation (target, not current capability)

Do not add another full build merely to qualify compiler-feature settings.
Repurpose the existing jobs progressively as the implementation becomes ready.
Most full builds should disable both compiler features and wrappers. Retain
approximately one existing full build per compiler family (GCC, Linux Clang,
Apple Clang and MSVC) with RTTI, exceptions and throwing wrappers enabled to
exercise the optional workflow, including success and failure translation and
RTTI interoperability. Exact job selection remains open; preserve platform,
architecture, SDK, sanitizer, optimized and coverage qualification. Do not
switch a full job to a known-broken configuration prematurely.

The six valid combinations of compiler RTTI, compiler exceptions and wrapper
support remain API/configuration contracts, not six full builds per compiler.
Use lightweight configuration and targeted compilation/execution tests for
mixed combinations and rejection of invalid combinations. Extend those tests
as necessary to verify real operations, not merely preprocessor definitions.
Do not claim full-library support based solely on a configuration probe.
Keep feature flags consistent across translation units and consumers, including
ILCPL and optional SDK boundaries. Verify actual compiler flags and wrapper
behavior before declaring the migration complete.

## 3. Reduce build and CI turnaround

Build and test efficiency is the current development emphasis, ahead of the
remaining portability implementation for now. Continue both priorities; do not
abandon the original compiler-feature requirements. The owner has now
established a temporary 45-minute full-CI wall-clock objective and a longer-term 10-minute objective. These are engineering goals,
not timeouts or permission to weaken qualification. Retain the original
45-second comparable behavioral test-execution aspiration separately. Never
omit tests or relax quality gates to improve timings. Measure clean and incremental builds,
configuration, compilation, linking, test execution and CI critical-path wall
time independently. Compare like-for-like configurations and record runner resources and cache state.

Prioritize redundant compilation, transitive header costs, reusable allocator
objects, compatible test consolidation, compiler caching, precompiled headers
where beneficial, memory-aware parallelism and redundant nested configurations.
The earlier experimental optimization checkpoint `23b8a911` has been
reapplied and locally remeasured against the current development baseline;
full matrix qualification remains outstanding. See
[build efficiency](build-efficiency.md) for evidence and next experiments.
The next rollout uses reviewed unity cohorts on ordinary GCC and GCC coverage,
with a coverage-specific opt-out. Compare covered/uncovered source-line sets
before accepting instrumentation changes; branch record totals vary with TUs.
Preserve test inventory and semantics, warning strictness, coverage diagnostics,
sanitizers and platform/SDK breadth. Optimize in parallel
with portability work, using independent commits and reproducible measurements.

## Deferred developer convenience

The owner requests a low-priority GNU Make target for local incremental
multi-compiler CI prequalification (GCC, Clang and MSVC using Wine on
non-Windows hosts). See the [roadmap](../roadmap.md). Do not prioritize this
over build efficiency or compiler exception independence; actual external CI
remains the qualification authority.

## Completion and handoff

Track actual CI results and outstanding portability configurations, measured
build/test timings and regressions in the existing roadmap and continuation
records. Resume discretionary feature expansion after these foundational
priorities are sufficiently resolved by owner agreement. No calendar deadline
or exact enabled-job allocation is established by this decision.
