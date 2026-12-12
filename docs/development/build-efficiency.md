# Development build efficiency checkpoint — December 12, 2026

Baseline: `695550b89dbe2cde38e320ad469e9307bca8d9e7` (latest delivered
roadmap checkpoint, descending from owner-supplied `2d7237b8`). Build/test
infrastructure only; no class-info, RTTI, exception, SDK ABI, or serialization
implementation change. Build/test efficiency has current priority, not a
fixed full-CI wall-clock deadline. The earlier `23b8a911` experiment was
reapplied to this baseline and remeasured rather than assumed to be qualified.

## Changes and safety boundaries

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
