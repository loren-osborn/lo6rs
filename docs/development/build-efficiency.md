# Development build efficiency checkpoint — December 12, 2026

The early checkpoints below record the goals as they stood at the time. The
current owner targets are 45 minutes for full CI, then 10 minutes, as recorded
in [near-term engineering priorities](near-term-engineering-priorities.md).

Baseline: `695550b89dbe2cde38e320ad469e9307bca8d9e7` (latest delivered
roadmap checkpoint, descending from owner-supplied `2d7237b8`). Build/test
infrastructure only; no class-info, RTTI, exception, SDK ABI, or serialization
implementation change. Build/test efficiency has current priority, not a
fixed full-CI wall-clock deadline. The earlier `23b8a911` experiment was
reapplied to this baseline and remeasured rather than assumed to be qualified.

## Changes and safety boundaries (first checkpoint)

- Reuse a test-owned default allocator object only for matching compile
  contexts; incompatible custom format, SDK, sanitizer, language, ABI,
  analysis tool, or PCH settings retain separate compilation.
  `LO6RS_REUSE_TEST_ALLOCATOR=OFF` restores per-target compilation. Application
  providers and deliberate missing/duplicate-provider contracts are unchanged.
- Reuse the identical configured-binary schema fixture across three test
  executables with matching compilation settings. Each executable retains its
  own test process and all independent header probes. Opt out with
  `LO6RS_REUSE_BINARY_TEST_FIXTURE=OFF`.
- Discover Python once in LO6RS and share the result with embedded ILCPL.
  Standalone ILCPL and isolated developer-module fixtures retain independent
  discovery. Explicitly required SDK tools still require discovery.
- Ordinary CI lanes use two CTest slots. Negative compilation/linking and
  nested native/configuration builds remain exclusive, as do time-sensitive
  terminal/GUI tests. Coverage and sanitizer lanes stay serial. Local Make
  defaults remain serial; opt into `make test TEST_JOBS=2` or direct CTest.
- Optional `LO6RS_TEST_PCH=ON` selects compatible Clang umbrella-header
  behavioral targets, not header probes, negative compilation, applications,
  or sources with preceding macros or source-specific compile settings.
  A first-include check and configure dependency protect this boundary.
  PCH remains OFF by default, including CI; only targeted Linux Clang
  qualification has been performed. A source edit may incur reconfiguration
  overhead in the experimental mode.
- A configure-only regression contract checks object and PCH eligibility,
  including differing definitions, flags, links, include paths, PIC, language
  settings, launchers, visibility, PCH, source-local flags and the opt-out.

## Local evidence

Clang 17, Ninja, Debug `-O0 -g0`, standard any, two build jobs, strict warnings,
examples/benchmarks/optional SDKs off. The compilation database includes excluded
negative targets. The baseline and optimized fresh CMake configurations were
run in separate trees. These are single local measurements, not an estimate
of full CI turnaround. The environment has a 4 GiB cgroup memory limit and
four CPU cores of cgroup quota.

| Measurement | Baseline | Optimized |
|---|---:|---:|
| Compilation database entries (PCH off) | 747 | 605 |
| Default allocator source entries | 175 | 35 |
| Configured-binary schema fixture source entries | 3 | 1 |
| Fresh configuration, wall seconds | 16.92 | 4.23 |
| Clean six-target stream/encoding compilation, wall seconds | 10.39 | 8.40 |
| CTest inventory | 369 | 370 |

The six-target comparison measures allocator/discovery changes before schema
fixture reuse; it excludes configuration time. All 369 preexisting CTest
names remain. One configure-only eligibility test was added. PCH-on and
PCH-off inventories are identical.

### Precompiled header experiment

Three actual object compilations with the same Clang flags were measured
sequentially, first ordinary, then with a single shared umbrella PCH. The
first measurement overlapped some lightweight tooling checks. Treat this as
an exploratory sample, not a statistically controlled benchmark.

| Translation unit | Ordinary wall seconds | PCH wall seconds |
|---|---:|---:|
| Native cast reflection | 15.110 | 9.336 |
| Type capabilities | 12.234 | 6.722 |
| Semantic defaults | 17.432 | 10.817 |
| One-time PCH creation | — | 6.661 |
| Total including PCH creation | 44.776 | 33.536 |

The CMake implementation identified 28 eligible targets in this configuration.
The actual CMake PCH build of these three executables took 23.35 wall seconds
with two jobs, including PCH creation and linking. All three behavioral tests
and the configure-only eligibility test passed. Do not compare the parallel
CMake timing directly to the sequential compiler experiment.

### Test scheduling

The same 19 targeted native, tooling, shared fixture and linker contract tests
passed with one CTest slot (18.60 wall seconds) and two (10.48 wall seconds).
This warm-tree serial-then-parallel comparison is not a controlled full-suite
benchmark. CTest may change test order using its historical timings; the
subset contains proportionally more parallelizable tooling than full CI.
The full matrix still needs verification, including SDK-specific behavior.

The previous complete CI logs demonstrate that the expensive independent
source and installed consumer builds contribute about 46–59% of CTest time
in several GCC/Clang lanes. Keep their independent build/install assertions
and narrow-header contracts intact. They are compiler workloads, not simply
runtime tests; do not use a global PCH or skip a fresh build to disguise them.

## Verification and next work

Local strict Clang checks passed for the six stream/encoding targets, both
binary-schema/resource-mapping targets sharing the schema fixture, allocator
provider and missing/duplicate-provider linker contracts, tool tests and three
PCH executables. Two GCC 14.2 gcov-instrumented test executables and the
eligibility contract also passed; `gcov-dump-14` confirmed that their shared
allocator object accumulated two runs in one `.gcda` file. Full coverage
report generation remains unqualified. The complete configured-binary
executable, full SDK matrix,
MSVC/AppleClang, all sanitizers, Doxygen regeneration, and full CI remain
unqualified. No complete suite or full-build timing is claimed.

Next investigate reusable compiler caches for repeat local/CI runs (including
fresh consumer builds without relaxing their isolation), larger compile-time
profiles and transitive header costs, and additional PCH configurations only
when measured. Profile cold/warm and incremental cases separately. Preserve
warning and sanitizer policies, full test inventory, coverage diagnostics,
and compiler/SDK breadth. Retain the original comparable 45-second test
execution aspiration; no full CI wall-clock target is set.


## Second build-efficiency checkpoint

Starting from `b0bd4eee`, extend rather than replace the first optimization:

- The frozen merge-text format has its own shared default allocator provider.
  Select it only when the full test compile context matches; other formats,
  adapters and customized settings retain separate providers. The existing
  allocator opt-out still applies to both groups. Extend its configure-only
  regression to test correct selection and rejection of other formats and
  include paths.
- Extend the opt-in Clang PCH experiment with a separate frozen-format
  anchor. The ordinary and merge-text PCH are never interchangeable. Generated
  probes, negative tests, application providers and incompatible target or
  source settings remain excluded. PCH still defaults off.
- Introduce bounded persistent ccache reuse on the three ordinary Linux
  CI lanes, with separate cache keys for OS, architecture, compiler, build
  configuration and SDK profile. Cache only compiler outputs, with content
  checking and preprocessor mode, without sloppiness. Do not cache coverage,
  sanitizer, MSVC or AppleClang lanes in this initial rollout. The workflow
  can proceed uncached if optional installation/restore fails, and the owner
  can set `LO6RS_DISABLE_COMPILER_CACHE=1` to disable the CI experiment.
- Both independent consumer projects preserve their fresh directories,
  package/install checks and compile contexts; forward the parent launcher
  into them and check its configured value. Test argument lists with spaces,
  actual compilation and rejection, explicit empty launcher, and mismatch.
  Compile/link rejection tests bypass ccache. `make test JOBS=N` applies the
  same build parallelism to nested CTest builds.
- Preserve Ninja timing records for the main, installed-consumer and
  source-consumer builds in the ordinary build-job diagnostic artifacts,
  together with ccache statistics. Compare critical-path time, total work,
  cache restore/save time, hit rates and memory before expanding the rollout.

Local Clang 17/Ninja core-only Debug `-O0 -g0`, strict warnings, two build
jobs: PCH-off compilation entries decreased from 605 to 595 (allocator
source entries 35 to 25). Compared with the first checkpoint's baseline of
747 entries, the cumulative reduction is 20.3%; this is a compilation count,
not a whole-build timing estimate. One CTest launcher regression is added;
all previous test names remain. The PCH-enabled configure identifies 29
ordinary and 9 frozen-format behavioral targets, versus 28 ordinary targets
before. Clean builds of `lo6rs_unknown_tests`, `lo6rs_unknown_classes_tests`
and `lo6rs_graph_rollback_tests`, using the new shared provider in both builds,
took 27.86 seconds without PCH and 21.68 seconds with PCH (22.2% less elapsed
wall time). This includes PCH creation and linking, and all three tests passed
both ways. These are single local samples, not controlled full-CI benchmarks.

The environment has no installed ccache; package repository DNS resolution
failed. Do not claim real cache hit rates or warm-build speedup from this
checkpoint. The launcher integration is tested with a real pass-through
compiler invocation, not a cache simulation; the initial Linux cache rollout
requires actual CI validation. The installed and source consumers both passed
with that multi-argument launcher. The small launcher contract passed with
Clang/Ninja and GCC/Unix Makefiles. Full CI, optional SDK and Doxygen
qualification remain outstanding. Do not confuse reduced work counts or the
PCH experiment with a change to the core's RTTI/exception requirements.

Additional local verification: all nine frozen-format PCH behavioral targets
and the newly eligible unity-registration target passed, as did both allocator
and launcher contracts (12/12). Four strict negative diagnostic contracts
passed. The PCH-off inventory and final PCH-on inventory both have 371 entries,
one more than before. Disabling allocator reuse restores per-target
compilation in both contexts, with no frozen-format provider target. The
five selected documentation/eligibility/launcher CTest entries passed.
The timing records and all build/test logs accompany the development handoff.
GCC 14.2 coverage-instrumented builds of the two frozen-format unknown-object
test executables passed (4/4 including the two CMake contracts); gcov-dump
reports two runs accumulated in the new shared allocator's `.gcda` file.
This does not qualify complete coverage report generation.

The timing TSV files preserve Ninja command durations, not a globally ordered
wall-clock timeline: nested and later build invocations may restart their
relative timestamps. Use separate workflow step elapsed times for CI wall
clock. The consumer runners still inherit the global compiler flags and the
selected configuration as before; local custom configuration-specific flag
forwarding is a separate parity improvement to investigate. No new full build
job, disabled-feature migration, test execution deadline or CI time target
is introduced in this checkpoint.
The final consumer repeat using the production forwarding/check helper passed
both full fresh consumer projects, the GNU Make launcher and launcher contract
(4/4). It used one nested compiler job while other verification ran; those
elapsed times are not comparable with the earlier two-job sample.


## Third build-efficiency checkpoint: Clang Release PCH and rejection tests

Starting from `4eee698c`, enable the tested PCH approach in the existing Linux
Clang Release/core and Apple Clang ARM64 Release/core CI lanes. The local CMake
option still defaults OFF. `LO6RS_DISABLE_TEST_PCH=1` is a CI repository-variable
opt-out; GCC keeps strict compiler caching, and Linux Clang can return to its
cache rollout with the PCH opt-out. Do not combine the initial PCH rollout with
ccache: its documented PCH support requires `pch_defines,time_macros` sloppiness
(see https://ccache.dev/manual/4.7.5.html#_precompiled_headers). No such relaxation
is authorized. Other compilers, SDK, sanitizer and coverage configurations are
unchanged; no new CI jobs.

- Mark generated independent header probes in their common registration helper
  and apply source-local `SKIP_PRECOMPILE_HEADERS`. A mixed target can use a
  matching PCH for its explicitly selected umbrella-first behavioral sources
  only if all registered probes are protected. Arbitrary skipped sources,
  unprotected probes, and probe-only targets remain ineligible. Keep the
  ordinary and frozen-format PCH anchors separate. Extend the configure-only
  eligibility contract to test these boundaries. Clang 17 Release core-only
  configuration has 32 ordinary and 10 frozen-format targets (42 total), versus
  38 at the second checkpoint. Audit all 221 independent header-probe compile
  commands: none receives `-include-pch`. No negative target receives it.
- Eight behavioral executables compiled, linked and passed with strict Clang 17
  Release `-O3 -DNDEBUG` (including the four newly eligible targets and their
  probes). The selected 54-command build took 159.11 elapsed seconds, including
  both PCH anchors and all those probes. No comparable Release PCH-off full
  build was measured. Do not treat this as an estimated CI speedup.
- In standalone single-config Ninja builds only, allow a single-source
  compile-only rejection target to overlap independent tests. One common
  CTest resource lock prevents simultaneous native-tree builds, and the
  invocation has `--parallel 1`. Other negative targets, link and nested-build
  contracts remain RUN_SERIAL. Sanitizer and coverage CTest still use one slot.
  `LO6RS_OVERLAP_NEGATIVE_COMPILES=OFF` restores previous exclusive scheduling.
  The configure-only contract verifies kind, source count, generator, standalone
  and opt-out conditions and actual CTest properties. No diagnostic relaxation.
  The opt-out and enabled configurations have identical 371-entry CTest
  inventories; 25 single-source rejection tests share the resource lock when
  enabled. A warm Debug tree, two CTest slots and the same 20 selected native,
  tooling and negative tests passed with exclusive scheduling in 42.29 seconds
  and with the lock in 34.69 seconds (18.0% less elapsed time). Historical CTest
  timing data was cleared before both runs. This is a subset measurement, not
  an estimate of full-CI speedup.
- Narrow the negative bridge factory fixture's includes from the complete
  library to reflection, plus tree reading only in the variants that read a
  tree. The factory/property/reader expressions and expected diagnostics are
  unchanged. Three direct Clang 17 Debug `-O0 -g0` strict compiler runs measured
  combined user+system CPU seconds as follows (single samples; Release PCH
  verification overlapped some samples; not whole-CTest elapsed time):

  | Variant | Umbrella | Narrow |
  |---|---:|---:|
  | Missing generated factory | 11.14 | 3.16 |
  | Nonrecoverable target | 11.90 | 5.49 |
  | Missing custom factory | 13.62 | 7.67 |
  | Total | 36.66 | 16.32 |

  All produced the intended diagnostic; the direct link experiment omitted
  providers, so verify the actual CMake negative link target as well. The
  reduction is 55.5% CPU time for this fixture, not for the test suite.

The remaining cold-build opportunity includes the independent header probes and
expensive template instantiations. Preserve their compilation in separate
translation units. The selected Release build spent about 81.66 summed Ninja
command-seconds on probes out of 316.56 total command-seconds; this is not a
wall-clock critical-path decomposition. Profile the expensive reflection and
schema TUs before restructuring public dependencies. Maintain current priority
on build/test efficiency and keep the compiler-feature restoration requirement.

Final local qualification: the actual three narrowed factory CTest contracts
and the eligibility/scheduling fixture passed on both strict Clang 17 and GCC
14.2 Debug core-only Ninja builds (4/4 each), including the actual missing
factory link target with its real provider objects. The PCH-on and PCH-off
core-only inventories both contain the same 371 names. A separate Clang 17
Release configuration with the CI examples/benchmarks and strict SDK-option
settings also identifies 42 eligible targets, with all 221 generated header
probe commands remaining PCH-free. This verifies configuration, not a complete
CI build. Full CI, Apple Clang, MSVC, SDK configurations, pinned clang-format
and Doxygen regeneration remain unqualified. Actual compiler-cache hit rates
remain unmeasured in this environment. The native runtime feature migration
is unchanged.

## Fourth build-efficiency checkpoint: narrow test dependencies

Start from `c99a744d`. Keep the test cases, independent translation units,
archive anchor, failure diagnostics, coverage policy, and CI matrix intact.
No public library implementation or PCH/caching policy is changed here.

- The cross-TU registration/codec fixture no longer imports object
  serialization into definition-only translation units. The graph bridge
  fixture requires reflection, not a graph reader; its actual positive
  consumer still imports and exercises graph and tree reconstruction.
- The five resource rejection fixtures import only their required list,
  dependency-order, index, or callback interfaces. The generated-placeholder
  positive link fixture imports reflection instead of serialization.
- Four drivers (configured binary, stream components, sectioned graph and
  merge text) share a lightweight `cases.hpp` with their fixture TUs. They
  no longer parse the complete serialization fixture just to call the test
  scenarios. The primitive codec contract uses the existing format include
  and explicitly checks that native `CObject` remains incomplete.
- The optional-engine configuration contract checks each test's own output
  from its existing verbose CTest batch instead of running all ten skip
  tests again. Check the precise executed marker and numbered output, not
  command display or another test's diagnostics; regression checks cover
  missing markers, colliding test numbers, and misleading command text.
  Fresh SDK discovery, strict/relaxed configuration, AUTO/OFF transitions,
  and explicit skip and diagnostic requirements remain unchanged.

Local Clang 17/Ninja strict Debug `-O0 -g0`, two build jobs, PCH and cache off,
core-only, separate before/after trees. Single samples, not full-CI estimates:

| Measurement | Before | After |
|---|---:|---:|
| Two cross-TU executables and archive, clean build (s) | 27.37 | 19.98 |
| Nine positive/negative cross-TU and resource CTest contracts (s) | 26.56 | 18.28 |
| Four test driver objects, Ninja command interval (s) | 21.693 | 0.691 |
| Primitive codec and placeholder-link executables, clean build (s) | 12.49 | 3.77 |
| Optional SDK configuration contract (CTest wall s) | 38.09 | 35.54 |

The driver measurement excludes reconfiguration; the after invocation also
reconfigured after the source edit (4.80 seconds total including configure).
The two codec/placeholder build timings include the needed default provider
and linking. These distinct workloads are not additive estimates of full
build or CI time. Clang passed all nine cross-TU/resource contracts, both
codec/placeholder tests, and the complete optional SDK contract, before and
after. All four driver objects compile, and `nm -C -u` confirms that every
original scenario call is retained. The core CTest inventories have the
same 371 names. Full CI turnaround on the preceding PCH/cache rollout is
still unmeasured; do not extrapolate the subset improvements to that matrix.

Next profile the expensive reflection/schema headers and independent probes,
particularly `text_runtime_schema.hpp`. Keep their actual independent
compilation: blanket PCH, combining probes, or suppressing diagnostics would
invalidate their contracts. Consider targeted PCH for compatible multi-TU
behavioral fixtures only after measuring setup cost and preserving narrow
header tests. Continue foundational RTTI/exception work without introducing
new full CI jobs. No fixed 45-minute CI goal has been established.

GCC 14.2 strict Debug qualification passed all 12 selected CTest entries,
including the full sectioned-graph executable and the actual negative
compile/link targets. A separate Clang link check confirms the expected
unresolved `CCodec<CCustom, CWire>::read` symbol, not an unrelated missing
provider. The other three driver executables were not fully rebuilt in this
pass; their individual driver objects and scenario references were verified.
Full CI, SDK-enabled builds, MSVC, AppleClang, pinned formatting and Doxygen
regeneration remain unverified.

## Fifth build-efficiency checkpoint: fixture-local PCH and schema dependencies

Start from `5da9c9fb`. The existing Clang-only `LO6RS_TEST_PCH` switch now
also selects four large multi-translation-unit behavioral fixtures. Each
precompiles its own fixture header in its actual target compile context.
There is no cross-format or cross-target reuse of these fixture PCHs.
Only sources beginning with the exact local fixture include are eligible.
Source-local compile overrides, another directory's same-named fixture,
preceding macros, unprotected independent probes, missing drivers and small
suites all reject eligibility. The lightweight drivers, independent header
probes, and allocator compilation remain PCH-free. The existing CI Clang
Release rollout and local opt-in policy remain unchanged.

Paired fresh builds, Clang 17/Ninja strict Debug `-O0 -g0`, two build jobs,
core-only, including precompilation, independent probes and linking:

| Suite | PCH sources | Before (s) | After (s) |
|---|---:|---:|---:|
| Merge Text | 7 | 53.49 | 28.90 |
| Sectioned graph | 3 | 27.45 | 21.88 |
| Stream components | 7 | 58.47 | 37.45 |
| Configured Binary | 7 | 96.39 | 76.47 |
| Total | 24 | 235.80 | 164.70 |

All four complete executables passed CTest before and after. The combined
wall time decreased 30.2%. The samples are single runs, with some concurrent
header-profiling work; they do not establish an end-to-end CI speedup. All
371 core CTest names are retained. An audit of the compilation database
confirms all 221 original header probe commands remain PCH-free and exactly
24 behavioral sources use the new fixture PCHs. The expanded eligibility
contract passed.

Header profiling: replacing the general record-plan dispatcher used by the
Text runtime schema envelope with a narrower compiled-format path did not
reduce measured compiler CPU time (14.43 s versus 14.48 s). That experiment
was discarded. Clang's time trace attributes much of the cost to frontend
work, including template instantiations. Prefer demonstrable dependency
reductions to speculative header rearrangement.

The accepted dependency change extracts the existing checked descriptor cast
and its concept, unchanged, into `reflection/descriptor_cast.hpp`. Portable
schema headers import this narrow interface rather than all self-reflection
registration definitions. `self_reflection.hpp` still exports the cast, so
its existing direct consumers are unaffected. Schema clients that relied on
the transitive bootstrap include must now explicitly include
`self_reflection.hpp` where they initialize/register descriptor metaclasses.
All in-repository bootstrap callers and the example are updated. This does
not change native identity, descriptor registration or casting semantics.

| Independent Text runtime schema probe | Before | After |
|---|---:|---:|
| Compiler CPU (s) | 14.43 | 12.93 |
| Wall (s) | 14.46 | 12.97 |
| Peak RSS (KiB) | 829828 | 669312 |

Single exploratory Clang 17 samples with time tracing enabled and other
build activity present: 10.4% lower CPU and 19.3% lower peak RSS, not a
whole-program result. Clients that explicitly include the bootstrap in the
same TU may see no gain. Four complete strict Debug Clang executables
(self reflection, schema definitions, asset catalogs, and Text schema
configuration) passed. GCC 14 independently compiled all four narrow
header probes with strict diagnostics in syntax-only mode. The probes
require the registration builder to remain incomplete, preventing silent
reintroduction of the expensive include. The one new standalone descriptor
cast probe increases the core-only compile inventory from 595 to 596 entries
and the independent probe count from 221 to 222; CTest retains 371 entries.

This checkpoint reduces build time, including compilation performed during
qualification, not the already-built behavioral tests' execution time.
No CI lanes, coverage or warning policies were removed or changed. Full CI,
new fixture PCHs in Release and on AppleClang, full GCC runtime qualification,
MSVC, optional SDKs, pinned formatting and Doxygen regeneration remain
unverified. No claims about actual cache hit rates or total CI duration are
made. Keep profiling public-header/template costs and the fresh independent
consumer builds, which dominate much of CTest's wall time in the existing
CI logs. Foundational RTTI and exception restoration requirements remain
unchanged.

## Sixth build-efficiency checkpoint: MSVC Release preparation

Base: `5879aa5f`, the previously delivered optimization bundle, which
is a descendant of the `5a8408ac` revision in the owner's timed-out MSVC
Release log. The prior job completed the main build and warning check but
exhausted the 120-minute job limit during the fresh source-consumer test.
No new full CI jobs or changes to the job timeout are introduced here.

### Narrow reflection test dependencies

`tests/name_validation.cpp`, `tests/type_capabilities.cpp`,
`tests/unity_registration.cpp`, and `tests/class_publication.cpp` now import
only the relevant native descriptor, registration, list, and catalog
headers instead of `lo6rs/lo6rs.hpp`. Their actual test code is unchanged.
These four test sources intentionally cease to be umbrella-PCH candidates:
parsing less code helps non-PCH compilers and keeps their narrow dependencies
independent. The ordinary and frozen-format PCH anchors and private fixture
PCHs remain otherwise unchanged. No public header or library behavior changes.

Clang 17/Ninja strict Release (`-O3 -DNDEBUG`), two jobs, core only,
standard any, PCH and cache off: build the four complete executables,
including the shared providers and linking. The first exploratory pair
partially overlapped. The clean sequential repeat below is a stronger
comparison, but is still just one paired sample. The CPU column is the sum
of user and system time reported by GNU time, not the wall time.

| Measurement | Before (s) | After (s) | Reduction |
|---|---:|---:|---:|
| First sample wall | 35.66 | 10.61 | 70.2% |
| First sample CPU | 70.47 | 20.37 | 71.1% |
| Sequential repeat wall | 36.14 | 10.77 | 70.2% |
| Sequential repeat CPU | 71.78 | 20.95 | 70.8% |

All four tests passed in both samples, before and after. GCC 14.2 strict
Debug also built and passed all four revised tests. Clang 17 strict Release
with Boost.Any 1.83 built and passed the same four tests and the new tooling
test. This is a backend compatibility check, not MSVC or Boost 1.92
qualification. The smaller headers should help non-PCH compilers as well;
actual MSVC Release savings are not measured. PCH-enabled configurations
retain all 222 independent header probes, explicitly without PCH, and these
four narrow tests also have PCH-free compile commands. All 371 original
core CTest entries remain; the new build-job policy test brings the count
to 372. PCH on/off inventories match. No full PCH-enabled build is claimed.

### Bounded MSVC Release parallelism experiment

The existing main-build limit is two. Only the MSVC Release CI lane may
now select three, if the runner reports at least four logical processors
and at least 12 GiB of available physical memory immediately before the
main build. Cap the selection at three, even on larger runners. The choice
is logged, and detection/selection failure falls back to the existing
limit of two. Set the GitHub repository variable
`LO6RS_DISABLE_ADAPTIVE_MSVC_JOBS=1` to retain the original behavior without
editing the workflow. The ordinary and nested CTest build limits, coverage,
sanitizers, other lanes, flags, test gates, and job timeout remain unchanged.
The 12 GiB threshold is a deliberately conservative initial heuristic, not
a measured MSVC memory bound or a guarantee against resource exhaustion.
There is no PowerShell or MSVC execution environment here; the actual Windows
resource query and build speed/peak memory need CI verification. The Python
policy tests pass, including boundary, invalid-input and CLI cases. The
workflow YAML parses, retains all nine ordinary compiler lanes, and keeps the
120-minute job timeout. If the runner selects two, this experiment provides
no extra parallelism on that run. A timeout increase remains a separate
possible qualification aid, not a speed optimization.

### Handoff

Reproducible command scripts, build logs, test logs, measurements, and
inventories accompany this report. Full CI, actual MSVC and Apple Clang,
SDK-enabled builds, pinned formatter and Doxygen regeneration remain
unverified. Do not claim a whole-matrix improvement from the selected local
measurements. Preserve disabled RTTI/exception requirements and all tests.

## Consolidated behavioral executables and bounded unity compilation

Starting from `2487a7e1` (the latest delivered result-ownership checkpoint,
following green owner revision `e6d40ced`), implement the first reviewed
cohort of eight ordinary behavioral sources. Preserve the original CTest names
and execute one named test per fresh process. Scope fixture definitions and
undefine source-local test macros so unity translation units cannot collide.
The linked executable contains the static initialization of the entire cohort;
only tests compatible with that shared registry state are eligible. Do not
combine tests requiring exclusive registration/provider state or independent
translation units. Keep header probes explicitly excluded from unity builds.

Use `LO6RS_TEST_CONSOLIDATION=ON` and `LO6RS_TEST_UNITY_BATCH_SIZE=4` (two
behavioral translation units), or batch size `1` for consolidation without
unity. The standalone default remains separate executables; the initial CI
experiment is restricted to MSVC Release and can be disabled with repository
variable `LO6RS_DISABLE_TEST_CONSOLIDATION=1`. Other lanes preserve independent
compilation. The consolidated cohort is not precompiled, even when other
eligible targets use the existing PCH option. See [testing](../testing.md).

Paired local strict Clang 17 Release (`-O3 -DNDEBUG`), Ninja, two build jobs,
standard Any, core-only, PCH/cache off, fresh build directories, including
providers and linking, excluding configuration:

| Measurement | Separate | Consolidated, batch 4 |
|---|---:|---:|
| Behavioral translation units | 8 | 2 |
| Executables | 8 | 1 |
| Elapsed build seconds | 160.65 | 75.25 |
| Combined user and system CPU seconds | 320.06 | 125.60 |
| Maximum child RSS, KiB | 799420 | 922640 |
| Original selected CTest entries passed | 8 | 8 |

These are single measurements, not full-CI predictions. GCC syntax checks
ran on an additional core during the unity build; the elapsed result is not a
fully isolated benchmark. The 53.2% elapsed reduction and 60.8% compiler/build
CPU reduction justify a bounded CI experiment, not a blanket unity switch.
Peak child memory increased. Both GCC 14 strict unity translation-unit syntax
checks passed; the new dispatch rejection contract passed under Clang for
missing, unknown and extra arguments. The final Clang reconfigure and rerun
passed all nine selected tests. The core inventory retained all 380 existing
CTest entries, added one dispatch contract and retained 222 separate header
probes. Batch size 1 with PCH enabled configured successfully; invalid batch
size 0 was rejected. Full standalone rebuild of the revised eight sources,
GCC linking/runtime, MSVC, AppleClang, SDKs, PCH/Unity combination timings,
full CI, pinned formatting and Doxygen regeneration remain unqualified.

Next compare MSVC timings and memory, then extend reviewed cohorts or vary
batch size. Preserve ordinary independent builds in other existing CI lanes.
The full-CI targets are now 45 minutes interim and 10 minutes long term;
behavioral test execution remains a separate goal. No timeout is changed by
this experiment.

### Second consolidation cohort

Add a separate `lo6rs_consolidated_catalog_tests` runner for associative
values, contextual overrides, formats, asset catalogs, catalog loading,
candidate tracking, mutations and cross-catalog loading. The original runner
remains unchanged in scope. Both runners use the same generator and dispatch
contract, with a real cohort member followed by an extra argument for the
extra-argument rejection case. Localized fixtures with distinct compile
flags, header probes, format/provider contracts and separate consumer builds
remain excluded. Namespace isolation preserves wire class names; explicit
successful returns preserve the original `main` fallthrough behavior.

Paired local Clang 17 Release (`-O3 -DNDEBUG`), Ninja, two build jobs,
standard Any, core-only, PCH/cache off, fresh build directories, including
providers and linking, excluding configuration:

| Measurement (second cohort only) | Separate | Consolidated, batch 4 |
|---|---:|---:|
| Behavioral translation units | 8 | 2 |
| Executables | 8 | 1 |
| Elapsed build seconds | 157.34 | 140.10 |
| Combined user and system CPU seconds | 309.35 | 232.82 |
| Maximum child RSS, KiB | 1151488 | 1242912 |
| Original selected CTest entries passed | 8 | 8 |

Single samples with independent syntax checks/configuration on spare cores;
not isolated full-CI timings. Elapsed time fell 11.0%, CPU time 24.7%, and
peak child RSS increased 7.9%. The two unity commands took about 90.6 and
139.7 seconds respectively. The asset-schema-heavy batch is a significant
critical-path bottleneck; investigate splitting/rebalancing before increasing
batch size. This cohort saves less wall time than the first one. Do not
assume a uniform improvement across suites or compiler families.

Both dispatcher contracts and all sixteen behavioral invocations passed;
the original eight were rerun using the previously built first runner after
reconfiguration. All eight newly adapted sources passed strict Clang
standalone syntax checks, and both revised unity batches passed GCC 14 strict
syntax checks with Boost.Any. The first Clang unity attempt exposed six missing
explicit returns, fixed before commit and excluded from the successful-build
measurements. Consolidated inventory contains all 380 ordinary CTest entries
plus two dispatcher contracts, and both modes retain all 222 independent
header probes. Batch size 1 and consolidation OFF configure successfully.
Only the existing MSVC Release CI lane enables this by default, subject to
its existing opt-out; no changes to CI scheduling, flags or timeout. MSVC,
Apple Clang, SDK-enabled builds, full CI, revised standalone linking/runtime,
pinned formatting and Doxygen regeneration remain unqualified.

### Rebalance the catalog cohort

The preceding separate-source timings showed that `asset_catalogs` was the
longest source, while `formats` was also substantial. Move `formats` into
batch zero and `catalog_loading` into batch one, leaving the asset fixture
with three smaller sources. This changes only the grouping order, not the
runner inventory, class names or test assertions. In a fresh Clang 17 Release
build with the same two-job configuration, the rebalanced catalog runner
built in 110.10 seconds (194.49 combined user/system CPU seconds), compared
with 140.10 seconds (232.82 CPU seconds) for the preceding grouping. All
nine CTest entries passed. These are single measurements from separate runs
with some qualification activity on spare cores, not MSVC or full-CI timings.

### Registry-compatible editing, transaction and presentation cohorts

Extend consolidation by eight behavioral sources using three executables:
`lo6rs_consolidated_editing_tests` (dynamic properties, graph mutations,
list editing), `lo6rs_consolidated_transaction_tests` (editor navigation,
editor transactions, serialization limits), and
`lo6rs_consolidated_presentation_tests` (smart objects, editor presentation).
The original class names and assertions are unchanged. The initial attempt
at one eight-source runner compiled and linked but failed before `main`:
several fixtures eagerly registered the same serialized names (`Leaf`,
`Node`, `Derived` and associated unknown-class names). C++ namespace
isolation and independent CTest processes cannot solve eager registrations
within a single executable. Splitting the executable cohorts, rather than
renaming wire identifiers or weakening registration, resolves the conflict.
The rejected experiment is not included in any commit.

Fresh local Clang 17 Release builds, standard Any, Ninja, two build jobs,
core-only, PCH and cache off; configuration excluded, providers and links
included. Independent qualification work ran on spare cores in both runs.

| Measurement (eight additional suites) | Separate | Consolidated (3 runners) |
|---|---:|---:|
| Behavioral translation units | 8 | 3 |
| Executables | 8 | 3 |
| Elapsed build seconds | 192.32 | 118.89 |
| Combined user and system CPU seconds | 374.85 | 181.33 |
| Original selected CTest entries passed | 8 | 8 |

Single samples show a 38.2% elapsed reduction and a 51.6% CPU reduction,
not a prediction of full CI. All eleven split-runner CTest entries passed,
including the three dispatcher contracts. All three final unity batches
and both rebalanced catalog batches passed GCC 14 strict syntax checks
with Boost.Any. All eight adapted sources passed independent strict Clang
syntax checks. The unchanged first runner's nine entries were rerun using
its previous executable; both documentation tooling entries passed.
The final default-size consolidation configuration retains all 380 original
CTest entries, adds five dispatch contracts in total and retains all 222
independent header probes. Consolidation OFF retains precisely the original
380 names; batch size 1 with PCH ON configures with eight separate new
behavioral translation units and no PCH applied to these runners. Full
standalone rebuilds of the adapted sources, GCC linking/runtime, MSVC,
Apple Clang, optional SDKs, full CI, pinned formatting and Doxygen
regeneration remain unqualified. The existing MSVC Release-only rollout,
job count and timeout remain unchanged. At batch size four, 24 reviewed
behavioral sources use seven behavioral unity translation units and five
executables, rather than 24 independent ones. Continue selecting cohorts
by registry compatibility as well as header overlap and compiler workload.

### Unity compilation inside existing multi-TU behavioral executables

Reuse the existing consolidation opt-in for four suites that already have
isolated executable boundaries and shared fixtures. Explicitly group only
reviewed behavioral case implementations: configured Binary (7 sources),
stream components (6), sectioned graph (3) and merge Text (6). At batch size
four these 22 sources become seven unity translation units. Fixture
registration implementations (including the independently shared Binary
fixture), lightweight drivers, allocator/metadata providers and generated
header probes stay independent. The target-local configured format does not
change. No executable or CTest name changes are required. The helper rejects
non-owned, duplicated, generated, wrong-directory, macro-prefixed or
source-flag-specific cases, leaving the suite ungrouped. The existing allocator
reuse/configuration contract now checks this eligibility and source isolation.
Batch size one and consolidation OFF retain separate source compilation.

Paired fresh local builds of the complete Merge Text and Sectioned Graph
targets, Clang 17 Release (`-O3 -DNDEBUG`), Ninja, two build jobs, standard
Any, no PCH/cache. Both timings include linking and support objects. The
unity measurement additionally includes approximately eight seconds of CMake
reconfiguration after fixing a fixture linkage diagnostic. Independent
qualification work ran on spare cores; these are single samples, not full-CI
measurements.

| Measurement (two complete executables) | Separate | Fixture unity |
|---|---:|---:|
| Behavioral translation units | 9 | 3 |
| Elapsed build seconds | 246.15 | 115.92 |
| Combined user/system CPU seconds | 486.78 | 210.22 |
| Peak child RSS, KiB | 825768 | 825736 |
| CTest entries passed | 2 | 2 |

Elapsed time fell 52.9%, CPU time 56.8%; peak child RSS was essentially
unchanged. The sectioned-graph dictionary fixture initially triggered GCC
`-Wsubobject-linkage` in unity mode because an externally linked reflected
class used a resource-index template argument with internal linkage. Its
accessor now has external linkage in a dedicated namespace; the catalog,
serialized class names, assertions and other fixture behavior are unchanged.
The warning was not suppressed. All seven final fixture unity batches passed
strict GCC 14 syntax checks with Boost.Any (not actual MSVC qualification).
Configured Binary and stream components passed complete behavioral smoke
runs, using the generated compiler commands at `-O0` and separately linked
support/behavioral objects. Those smoke links omit the independent probe
objects; their full Release CMake builds were not completed. The interrupted
additional build is not a failing test or a successful qualification.

All 380 original CTest names and five existing dispatcher contracts remain
registered with consolidation ON; OFF retains exactly 380. All 222
independent header probe compiler commands remain PCH-free and non-unity.
Compared with the previous consolidated configuration, the core-only
compilation database falls from 594 to 579 entries (PCH off). PCH plus
fixture unity configures with all seven fixture batches receiving their own
suite-local PCH, but this combined mode was not built. The original CI rollout
remains MSVC Release only; no job, timeout, library implementation, test
assertion or diagnostic-policy change. Full CI, MSVC, Apple Clang, optional
SDKs, full Release builds of the two probe-heavy suites, pinned formatting and
Doxygen regeneration remain outstanding.

### Sixth consolidation cohort and shared runner allocator

Owner-submitted baseline `c00835f1` includes the prior fixture unity work and
regenerated formatting/reference documentation. Add a sixth runner,
`lo6rs_consolidated_value_tests`, for type capabilities, static enumerations,
lists and resource identity. Their native fixture names are scoped to their
source namespaces; serialized names and assertions are unchanged. Suites that
inspect the complete registry inventory remain separate. At batch size four,
four behavioral translation units and four links become one of each, plus the
lightweight dispatcher translation unit. The existing MSVC Release opt-in and
standalone fallback remain unchanged.

The initial comparison used Clang 17 Release, strict warnings, Ninja and two
build jobs per build, no PCH or compiler launcher. Both builds ran concurrently
for part of the comparison; these are single samples, not controlled sequential
measurements. CPU time includes compilation, linking and build tool overhead.

| Selected workload | Separate | Consolidated |
| --- | ---: | ---: |
| Elapsed clean build | 72.40 s | 51.08 s |
| User + system CPU | 118.52 s | 53.87 s |
| Peak child RSS | 734560 KiB | 807328 KiB |

All four original executables passed. The consolidated runner passed all four
behaviors and the dispatcher contract. Revised individual sources passed
independent strict Clang syntax checks, and the unity batch passed strict GCC
14 syntax checking with Boost.Any. The revised independent executables have
not been linked and run. Peak child RSS rose approximately 10%; do not assume
that arbitrary larger batches are beneficial.

The target-local dispatcher definition previously prevented allocator reuse
between consolidated runners. Introduce a provider carrying that same
compile definition and use the existing exact compile-context comparison.
Do not ignore the dispatcher macro, format settings, or ABI differences.
The allocator opt-out still compiles each target's own provider. The extended
allocator eligibility contract checks matching, mismatching and opt-out
cases under Clang and GCC. The new runner was relinked and retested with the
shared provider.

With consolidation enabled and PCH disabled, the complete core-only compile
inventory decreases from 579 to 573 entries across both changes. The default
allocator source has 30 entries before the two changes and 26 after; compared
with the six-runner configuration before provider sharing (31 entries),
sharing removes five. The core-only test inventory is 386 (all 380 original
entries and six dispatcher contracts); the unconsolidated inventory is still
380. All 222 independent header probes remain independent and PCH-free.
Batch size one and the allocator opt-out were checked by configuration audit.
Documentation tooling passed. Full CI, MSVC, Apple Clang, optional SDKs,
combined PCH/unity, pinned formatting and Doxygen regeneration remain unverified.

### Seventh consolidated runner: virtual lists and maps

The two collection suites now share an optional executable and one behavioral
unity translation unit at batch size four. Their six independent header
probes remain separate and are attached to the consolidated target only when
consolidation is enabled. Preserve the distinct fixture namespaces, original
serialized identifiers, independent CTest invocations, and the opt-out.

A paired Clang 17 Release experiment (two build jobs, no PCH/cache) on the
Text-result checkpoint measured 59.81 s separate versus 59.84 s consolidated;
summed user+system CPU time was 102.79 s versus 79.42 s (22.7% less). The
baseline overlapped unrelated descriptor qualification, so elapsed timings
are not controlled and demonstrate no wall-clock improvement. Peak per-process
RSS rose from 830876 to 904600 KiB. Both original tests and the consolidated
runner's three checks passed. The final integrated descriptor/runner changes
also passed the three checks in Clang Debug and a strict GCC 14 Boost.Any
unity syntax check. The existing 380 CTest names and 222 header probes remain;
consolidation now registers 387 tests including seven dispatcher contracts.
The core-only consolidated compile inventory remains 573: one generated
lightweight driver offsets the eliminated behavioral compiler invocation.
No additional CI lanes or changes to the existing rollout. Full Windows,
Apple Clang, optional SDK, pinned formatting and generated-reference
qualification remain outstanding. Do not extrapolate this cohort's timings
to full CI or infer that its wall time improved.

## Narrow native integer adapters

Following the native output result migration, the transitional fixed-width
and varint wrappers live in `formats/integer_io.hpp`. Binary format/header
and dictionary consumers no longer explicitly include the Text numeric
conversion implementation. Record layouts request the Text token-boundary
contract directly. Text numeric consumers retain their old internal adapter
spelling via `numbers.hpp`; there is no wire-format change. The added
independent integer-header probe retains the unavailable-format guard.
All 387 consolidated-mode CTest names remain unchanged. The independent
header probe count increases from 222 to 223.

Strict Clang Debug integrated tests passed 11 selected CTest entries,
including Binary string dictionaries, section directories, packed records,
the native codec contract, result ownership and documentation tooling.
The generated independent integer-header object and seven affected standalone
GCC header checks passed. No complete CI timing or qualification is claimed.

Five alternating strict Clang 17 syntax-only samples per header and revision,
without PCH/caching, compare the immediate result-output parent with the
include separation. Median wall seconds / peak RSS KiB:

| Independent include | Before | After |
|---|---:|---:|
| `binary/header.hpp` | 1.24 / 97504 | 0.98 / 84704 |
| `formats/binary.hpp` | 1.79 / 136184 | 1.71 / 127064 |

The first reduction is useful; the second is small and timing ranges overlap.
Single-sample record-layout/dictionary probes showed mixed timing. These are
header-level measurements, not a complete-build speedup. The full CI,
MSVC/Apple Clang, optional SDKs, pinned formatting and Doxygen regeneration
remain unverified. Two exact inline-object RTTI checks remain unchanged;
complete exception independence and reflected errors are still outstanding.

## December 13: extend unity to GCC, including instrumented builds

The owner confirmed the full `c00835f1` CI run green. Source:
`logs_132712581781.zip`. MSVC Release main build step 60m31.05s versus
108m17s in the previous successful `e6d40ced` run (44.1% observed reduction;
not a controlled same-runner measurement). GCC Debug coverage is now the
critical path: 98m59.85s main build, 7m05.99s workload, 8m07.61s report;
114m51s displayed entire job. Instrumented compilation dominates, not gcov
report generation. The main coverage build used two jobs and the original
unconsolidated executable layout. Preserve the 45-minute interim and
10-minute eventual full-CI objectives, and the 45-second separate behavioral
runtime aspiration. Do not add full jobs or weaken the test/coverage gates.

Enable the already reviewed consolidation cohorts (batch size four) on GCC
Debug, GCC Release and the coverage job, retaining MSVC Release. Linux Clang,
Apple Clang and MSVC Debug still qualify the independent translation units.
The global `LO6RS_DISABLE_TEST_CONSOLIDATION=1` repository variable opts out;
`LO6RS_DISABLE_COVERAGE_TEST_CONSOLIDATION=1` opts out only on coverage.
No tests or independent probes removed, no compiler flags or coverage filtering
relaxed by this rollout. A coverage-specific issue can be isolated without
undoing ordinary GCC improvements.

Paired fresh, core-only GCC 14.2 Debug coverage builds of the same four
value/resource suites at the typed-result checkpoint, Ninja, two jobs,
no PCH or cache. The separate build overlapped unrelated Clang qualification
briefly; these are single samples, not controlled full-CI timing claims.

| Metric | Separate | Consolidated |
|---|---:|---:|
| Elapsed seconds | 81.62 | 47.48 |
| User + system CPU seconds | 131.17 | 49.68 |
| Maximum child RSS KiB | 1752516 | 2045284 |
| Behavioral CTest entries passed | 4 | 4 |
| Dispatcher contract passed | n/a | 1 |
| Measured LO6RS source lines | 6720 | 6720 |
| Covered lines | 2389 | 2394 |

The source-line denominator is identical. Exactly five lines change from
uncovered to covered; none are lost and no measured lines disappear or are
added. They are `reflection/native_type.hpp:85`,
`reflection/object_base.hpp:83,84`, `reflection/type.hpp:80`, and
`reflection/type_capability_bindings.hpp:369`, i.e. native cast dispatch
machinery. The coverage collector reports observed executed source lines,
not unique semantic behaviors; co-located static initialization and template
emission may change hits. Preserve the raw report comparison. Branch record
totals are explicitly not comparable: 40473 separate versus 16343 consolidated,
reflecting the different TU/template inventory. Do not treat the changed
percentage as an improvement in tested correctness. The full SDK/matrix
coverage line comparison remains outstanding; use the coverage-only opt-out
if a regression requires independent investigation. In the local configuration
386 original-mode CTest entries become 393 (seven dispatcher contracts),
605 compile commands become 577, and all 226 independent probes retain
coverage flags and remain PCH/unity-free. The expanded inventory includes
six new typed-result invariant tests from this increment and the previously
added foundational probes. Full GCC SDK, MSVC, Apple Clang, full CI, pinned
formatting and generated reference qualification remain outstanding.

### Bounded parallel gcov reporting

Run two independent gcov report workers with private temporary directories;
merge in sorted notes-file order and bound outstanding parsed reports to the
worker count. No branch or line counting changes, and failures still abort
reporting. The CLI defaults to one worker; CI uses two, with
`LO6RS_DISABLE_PARALLEL_COVERAGE_REPORT=1` as a serial fallback. All 25 Python
report/publication tests pass, including same-basename object isolation,
serial/parallel equality and worker-failure propagation. On the actual
separate four-suite coverage data the serial and two-worker JSON files are
byte-identical; one sample took 5.14 versus 3.48 seconds (CPU 5.12 versus
4.70 seconds, peak RSS about 298 MiB). This is not a full coverage report
benchmark. No branch-statistics removal, caching, probe de-instrumentation
or build parallelism increase was attempted: maintain coverage fidelity until
separately measured. The 99-minute instrumented compile remains the priority.

### Reduced debug-information experiment

`LO6RS_COVERAGE_DEBUG_LEVEL` accepts 1 or 2 (default 2, equivalent to the old
`-g`). Only the standalone GCC coverage build is affected; `--coverage -O0`
and final coverage linking are unchanged. Invalid levels fail configuration.
The repository variable `LO6RS_COVERAGE_MINIMAL_DEBUG=1` selects level 1 for
CI experimentation; do not enable it by default yet.

In the same fresh four-suite consolidated coverage build at level 1, all five
CTest entries pass and the entire parsed gcov report (source-line and branch
records, including per-file details) equals the level-2 report exactly.
Elapsed time was 49.85s rather than 47.48s, CPU 52.39s rather than 49.68s;
peak child RSS fell from 2045284 to 1685312 KiB (17.6%), and the executable
from 32633640 to 22951872 bytes (29.7%). These are single samples and do
not establish a speedup. Minimal debug information trades local variable and
other debugging detail for smaller objects and lower memory. It may help a
later memory-aware concurrency experiment. Keep the existing two build jobs
and serial coverage workload until those changes are independently qualified.

## Exact coverage comparison and independent probe experiment (December 13)

Starting revision: `661e83e5b4bc9328407105bb117f53292e505296`. Add
`tools/scripts/coverage-compare.py` to qualify experiments against like-for-like
reports. It checks individual source-line identities, coverage state, complete
per-file and project branch counts and object-report totals. Its default policy
requires equality of the complete parsed report. For a single-project report:

```sh
python -B -S tools/scripts/coverage-compare.py before.json after.json --project lo6rs
```

Omit `--project` for combined project reports. `--require lines` explicitly
allows differences outside the measured and covered source-line sets;
`--require no-line-loss` additionally allows newly covered lines, not lost or
added measured lines. Both expose branch and object-report changes. Exit 0
means the selected comparison succeeded, 1 means it differed, and 2 indicates
invalid input. Neither relaxed mode is a publication gate or proof of behavioral
equivalence. Require identical source revision, test selection, intended
compiler settings and execution before interpreting these comparisons. Verify
cache hits and restored `.gcno` files separately; the comparator cannot prove
cache provenance. All 31 coverage tooling tests pass (including six new
comparison tests); the existing reporting and badge policy is unchanged.

Local GCC 14 Debug, two jobs, core-only, consolidated, `-g2`, four selected
executables: `lo6rs_bit_cursor_tests`, `lo6rs_bit_stream_tests`,
`lo6rs_binary_string_dictionary_tests`, `lo6rs_resource_mapping_validation_tests`.
Each configuration compiled/linked with 15 commands and passed all four CTest
entries. Independently compiled probes stayed in their targets. An initial
attempt to append `-fno-profile-arcs -fno-test-coverage` to `--coverage` did not
remove instrumentation: GCC's driver expands `--coverage` after those flags.
The corrected experiment used explicit positive compile flags (retaining
`--coverage` for linking) and negative flags only on probe sources, confirmed
by the disappearance of the four probe `.gcno` files.

| Measure | Instrumented probes | Uninstrumented probes |
|---|---:|---:|
| Build wall time (s) | 48.22 | 50.38 |
| Build CPU time (s) | 87.67 | 94.15 |
| Peak RSS (KiB) | 1931028 | 1930820 |
| `.gcno` files | 11 | 7 |
| Measured LO6RS lines | 10727 | 10727 |
| Covered LO6RS lines | 4951 | 4951 |
| Branch records hit / total | 4453 / 35273 | 4453 / 35273 |
| Reporting / executed objects | 7 / 7 | 7 / 7 |

The full parsed LO6RS reports are identical, including non-throw, throw and
unclassified branch records and every per-line branch record. There was no
observed speedup. **Do not adopt this experiment:** all probes remain
instrumented, including in coverage CI. This is one local four-suite sample,
not full coverage equivalence, not a measurement of the later scalar changes,
and not an estimate of full-matrix savings. Cache qualification was not run
because ccache is unavailable in the local environment. Next use actual CI
logs, compare complete cold/hit cache reports including `.gcno` restoration,
and investigate memory-aware job selection and narrower compilation inputs.


### Eighth reviewed cohort: stream transforms and checksums (December 13)

Starting from owner bundle `aa067df0` (format/reference updates after
`6e112c73`), consolidate the four independent behavioral suites for digest,
selected-region checksum, byte transforms and transform framing. Their fixtures
have no reflected class registration. Each suite retains its historical CTest
name and fresh process; the existing consolidation opt-outs still work.
Six independently compiled, instrumented header probes are retained. A new
dispatcher contract verifies rejection of invalid invocation arguments.

A clean GCC 14.2 Debug `-g2` coverage pilot (Ninja, two jobs, optional SDKs
requested off) compared the same four suites, with the previous seven cohorts
and fixture unity settings enabled in both configurations. The full configured
CTest inventory in this environment increased from 421 to 422, with no names
removed. The new cohort passed all four behavioral tests and the dispatcher;
strict Clang 17 Debug separate executables passed the same four tests.

| Measure | Separate | Consolidated |
|---|---:|---:|
| Build wall seconds | 16.52 | 10.82 |
| Build CPU seconds | 32.41 | 21.37 |
| Peak RSS (KiB) | 486764 | 519976 |
| Measured LO6RS lines | 1377 | 1377 |
| Covered LO6RS lines | 1013 | 1013 |
| Branch records hit / total | 981 / 3210 | 749 / 2214 |
| Independent header probes | 6 | 6 |

The report comparator confirms identical measured and covered line identities,
not merely percentages. Branch records vary with translation-unit counts;
none are suppressed in reporting. This one pilot demonstrates 34.5% less wall
time and about 6.8% higher per-process peak RSS; do not extrapolate to full CI.
Keep the cohort in existing consolidation-enabled configurations, with the
ordinary separate lanes and opt-outs intact. Full coverage/matrix, actual MSVC,
Apple Clang, SDK and pinned-format/reference qualification remain outstanding.

### Sprint 09 qualification boundary

Only targeted local compiler/mode and integration tests were run. The new
erased collection table dispatches existing result implementations; it adds
no full CI jobs or test executables. No new owner CI logs are available, and
there is no measured full-CI speedup or regression result. Preserve the
45-minute interim and 10-minute long-term CI targets and comparable behavioral
test runtime target of 45 seconds. Re-evaluate actual bottlenecks when the
owner supplies the next CI logs.

## Configuration isolation (sprint 28)

Use shared CMake presets and managed standalone directories instead of changing
compiler, exception/RTTI modes or instrumentation in an existing cache. See
[build configuration](../build.md#shared-cmake-presets-recommended) and
[IDE setup](../ide-setup.md). Provider and PCH reuse remains conditional on
matching target-local compilation settings; full exception-disabled compilation
remains a separate implementation gate.

## Sprint 30 qualification boundary

Selected record tests used distinct passive Clang and actual-disabled GCC
managed preset trees. Full external CI timings are not available, so no new
CI speedup or full-green claim is made. See [sprint 30](../design-migration/sprint-30.md).
