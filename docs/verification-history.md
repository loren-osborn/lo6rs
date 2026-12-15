# Historical development and verification records

> Historical record: native identifiers in older examples and quoted findings refer to the source revision being discussed. For current C++ spellings, see the [shared coding standard](development/coding-style.md) and current API guides. Persistent file and script names are unchanged by the C++ naming migration.

> **Archive, not current instructions or current behavior.** These records describe the configurations and implementation at the named historical checkpoints. Later decisions supersede earlier behavior (notably eager leases and coordinated loading rollback). See [current testing instructions](testing.md), [current status](status.md), and [development direction](roadmap.md).

## Generated override policy diagnostics (2026-12-12)

Starting at `982fd355`, the MSVC Debug core job compiled successfully but
failed `reject_generated_boolean_policy` and `reject_generated_invalid_policy`:
invalid tokens produced malformed generated C++ and parser-recovery warning
C4183. Resolve the policy token before emitting the override and reject
unrecognized tokens with a named static assertion. Required overrides still
omit the unknown fallback body. Add equivalent inheritable-list negative
contracts and selector checks for aliases, Boolean and numeric tokens. The
strict warning classifier remains unchanged and explicitly rejects C4183.

Local strict Clang 17 Debug: 12 selected CTest passes, including generated
bridges, runtime dispatch, split inherited bridges and negative contracts;
GCC 14.2 Debug: nine selected negative/classifier CTest passes and strict
syntax compilation of the positive generated bridge fixture. Public naming
check and `git diff --check` pass. The actual MSVC rerun, full matrix, pinned
formatter and generated-reference refresh remain outstanding.

## Packed heterogeneous streams, initial R20–R25 (2026-12-11)

Starting at `877d1ad1`, add bounded fixed/compact low-prefix integers,
explicitly byte-ended mixed bit/byte records, earlier-field and external
context-dependent widths, retained padding properties, frozen numeric
variant tables and bounded EOF streams. Lazy remapping remains a neutral
consumer-side qualification fixture. Strict Clang selected CTest 16/16
(0.64 s), narrow codec Clang/GCC with RTTI/exceptions disabled and narrow
ASan/UBSan pass, 65 fixture checksums and 27 tooling tests pass. See the
[assessment](development/packed-stream-assessment.md) and [guide](packed-records.md).
General P1 quantization, owning numeric alternatives, actual catalog and
consumer integration, reflected no-RTTI/no-exceptions support and full
required CI remain unqualified. This is a scoped implementation checkpoint,
not completion of all requirements or a full green matrix claim.

## Serialization options and operation context (2026-12-11)

Starting at `e443e3cc`, introduce reusable caller options and private context
execution storage. Fresh inherited/isolated document state replaces reset-list
construction; the inherited asset transaction remains explicit. Old public
context fields are removed. Strict Clang 17 selected 17/17 CTest (0.78 s),
then final context/model/options example 3/3 (0.05 s; 18 distinct tests).
Standalone options header probe, strict GCC 14.2 exact new example, 65 frozen
fixture checksums, 27/27 tooling unit tests and naming audit pass. See the
[options guide](serialization-options.md), [migration](pre-alpha-migration.md#context-and-options)
and [review record](development/documentation-review.md#december-11-pass-serialization-options-and-execution-context).
Full matrix, complete ALife runtime and separate consumer qualification,
SDKs, sanitizers and pinned formatter/reference regeneration remain open.
Feature work remains paused.

## Pre-alpha interface and historical adapter cleanup (2026-12-11)

Starting at `efebf505`, remove five obsolete class-policy overloads, two old
source aliases and rename the prepared facade to `CPreparedSerializationPlan`
(no forwarding alias). Move historical geometry helpers to example-owned
support. A replacement syntax probe passes; all eight obsolete calls/type
uses and the obsolete include fail compilation with specific diagnostics.
The library's general compatibility machinery is unchanged. Strict Clang
selected CTest 22/22 (0.66 s), including actual ALife model qualification and
five executable guides. Fresh installed GCC 14.2 historical projection example
and repeated-header second TU pass after correcting a probe-only use of
`__has_include`. All 65 historical fixture checksums unchanged; tooling unit
checks 27/27 pass. See the [pre-alpha migration note](pre-alpha-migration.md),
[review findings](development/documentation-review.md#december-11-pass-pre-alpha-source-and-format-boundaries)
and [next interface worklist](development/interface-next.md). No full external
CI, full ALife simulation, separate consumer, SDK, sanitizer or pinned
formatter/Doxygen qualification. Feature work remains paused.

## Reflected serialization interface review (2026-12-11)

Starting from `fb595af6`, reorganized the reflected layout declaration and
inline implementation, consolidated vector eligibility and exact extent reads,
and introduced explicit class registration/replacement names with compatible
forwarding overloads. Added typed native/contextual layout construction.
No format, fixture, persisted class name or dependency changes. Strict Clang
17 selected 23/23 CTest (1.52 s), 13 core suites plus 10 documentation examples;
all nine updated complete programs compiled. Strict GCC 14.2 reflected-record
regression and independent installed-package exact example with separate
repeated-header TU passed. All 65 frozen fixture checksums and 27/27 tooling
unit tests pass. The relocation's initial duplicate default argument was
corrected before committing. Pinned formatter/Doxygen, full CI, sanitizer,
optional SDKs and exhaustive documentation rebuild remain unqualified.
See the [interface review](development/documentation-review.md#december-11-pass-interface-comprehensibility).

## Advanced programming documentation review (2026-12-11)

From `2f2e6dc2`, handwritten guide and source-map corrections plus one
new documentation-example registration. All 37 registered Clang 17 Debug
CTest documentation invocations passed (0.12 s), with strict warnings and
optional adapters off. All 37 prior marked code blocks are unchanged; the
new core-only framed byte record also passed strict independent Clang 17
and GCC 14.2 builds. Naming/style/reference tooling unit tests passed 27/27.
No library implementation, existing test implementation, dependency, format
or fixture changes. No full CI, SDK, sanitizer, installed-package re-run or
pinned Doxygen/formatting qualification. See the [review record](development/documentation-review.md#december-11-pass-advanced-programming-workflows).

## First-use documentation review (2026-12-11)

Documentation-only pass from `114cfa68`: the first-use source and installed
consumer instructions, conceptual vocabulary, persistence decision guide,
reading order and status inventory were reviewed. Strict Clang 17 selected
compiled examples 12/12 passed (0.05 s). Both independent consumer projects
were extracted from the published Markdown and executed successfully (source
Clang 17, installed GCC 14.2, fatal common warnings). All 37 marked C++ example
blocks remain byte-identical to the baseline, and naming/style/reference
unit tests passed 27/27. Local destination/heading checks passed on edited
guides. No full CI, SDK/sanitizer matrix or pinned Doxygen regeneration;
no source or format changes. See the [active review](development/documentation-review.md#december-11-pass-first-use-and-conceptual-navigation).

## Named nullable structural slots (2026-12-10)

Feature `3e869f1a` follows `a515439b`. Strict Clang selected CTest 9/9
passed (0.76 s), including the new compiled example and independent header
probe. Strict GCC 14.2 new suite passed; Python naming/style/reference tests
27/27 and public-name/style audits passed. See the [handoff](development/named-record-slots-handoff.md)
for scope and explicit unqualified lanes. The owner then paused features for
[documentation review](development/documentation-review.md); no release gate or
native default format changed.

## Owner-confirmed CI and derived serialization checkpoint (2026-12-10)

The owner reports `684d0a2df764f3164387606e9a30e09aa968de13` green in external
CI. No individual new job logs or configuration inventory supplied with this
confirmation. This supersedes the earlier current-green baseline references,
not the historical results themselves. The subsequent baseline
`f299f098533c223063403160ec5871ce262cd7ea` includes polymorphic child selection,
count-free sequences and derived serialization additions. Its saved focused
verification logs show 6/6 selected Clang CTest entries with zlib enabled and
3/3 selected core/checksum CTest entries with zlib disabled. Its [handoff](development/derived-serialization-handoff.md)
records the remaining GCC, sanitizer, fixtures and qualification boundaries.
The present documentation-only reconciliation does not rerun the software
matrix. See [current goals and roadmap](development/current-goals-and-roadmap.md).

## ALife geometry migration and collection replacement (2026-12-09)

Recovered the last delivered `4eda1436` bundle after the interrupted working
environment reset. The five reconstructed implementation commits through
`998030f6` preserve all recovered history but have new hashes. Thirty-six
pre-migration ALife documents were independently regenerated twice against
`4eda1436` and frozen. Modern polygon storage through a historical indexed
view and explicit `legacy_geometry` profiles reproduce all 36 documents.
Independent editor tests retain coordinate bounds, insertion and undo.
The new read-replacement guard composes through value collections to reject
unsupported legacy metadata even on empty incoming values. The test failed
before the fix and passed afterward; a valid replacement may still correct
an old invalid coordinate. Existing default bytes remain unchanged.

Fresh qualification in the recovered workspace: strict Clang 17 selected
CTest 15/15 (0.47 s), including full configured Binary regression, native ALife
model and simulation contracts, native and LO6RS collections, editor,
compatibility, nested Text and two compiled examples. Strict GCC 14.2 focused
legacy geometry suite passed. All four changed ALife CLI/scenario/test source
files passed strict syntax checks. Naming/style/reference tooling 27/27,
public type-name audit, independent header probes and both historical fixture
SHA-256 manifests (63 files) passed. Debug is `-O0 -g0`, with warnings and
assertions unchanged. Full external CI, the complete ALife CLI acceptance
suite, sanitizers, optional SDKs, installed-package qualification and pinned
clang-format/Doxygen remain outstanding. The original interrupted build logs
and unexported commit identities were not recovered; these are newly run tests.

## Frozen legacy geometry acceptance (2026-12-09)

From `a8a1dbaf` through `e6700ee0`, historical geometry compatibility is
qualified against 27 immutable fixtures produced with `de1906c` and verified
by repeated generator execution and SHA-256. The new `legacy_geometry_field()`
explicit profile adapter uses the old field CType and normal document schema
while keeping modern ordinary reflected native properties. Complete direct,
tree and single-root graph fixtures pass Text, packed Binary, Wire and
dictionary Binary; individual bodies pass independently composed structural
layouts with child-specific coordinate bounds. Tests include truncation,
wrong profiles, metadata refusal and rollback, empty optional/vector/polygon,
and explicit modern-format upgrades. Initial test corrections: preserve native
Text trailing whitespace convention, dependent-template qualifiers, project-
prefixed test macro. No change to ordinary document execution or default bytes.
Strict Clang 17 selected CTest 35/35 (0.49 s), nine compiled examples; strict
GCC 14.2 expanded compatibility suite, independent header probe, naming audit
and naming/style/reference tooling 27/27. Full external CI, full configured
Binary regression rebuild, full ALife, sanitizers, optional SDKs, installed
package and pinned formatting/generated reference checks not run.

## Opt-in nested native Text bodies (2026-12-09)

Starting at `4c865e40`, five feature commits through `e16c523a` integrate
selected exact framed structural bodies into strict native Text direct,
owning-tree and inline-graph operations, including native and LO6RS
collections, dynamic suffixes, class checks, shared graph identities,
nonseekable boundaries, and transactional failure cases. Default document
profiles remain unchanged. A final qualification/documentation commit
preserves narrow physical graph headers and adds a compiled usage example.

Final qualification: strict Clang 17 Debug `-O0 -g0` selected CTest 32/32
(0.28 s), including eight compiled examples and graph preflight, rollback,
merge, limits, tree sections and legacy geometry/collection regressions.
GCC 14.2 focused nested Text regression passed with strict warnings. Header
isolation probes passed; the wider rebuild caught and corrected an unwanted
reflection dependency in the dispatch header. The standalone example needed
its allocator and metadata provider declarations; corrected and rerun.
Public type-name audit, naming/style/reference tool tests (27/27) and 8,888
relative documentation file destinations passed. The initial tree-section
fixture incorrectly repeated an embedded identity and was corrected to use
an independent root. Full external CI, full ALife, optional SDKs, sanitizers,
installed-package requalification, and pinned clang-format 23.1.1/Doxygen
1.18.0 remain outstanding. No strict warnings, assertions or coverage policy
were relaxed.

## Native maps and reflected polygons (2026-12-09)

Starting at `4f875a15`, five feature/test commits through `633e45e8` introduce
`CVirtualMap`, `CMap`, reflected map descriptors, positional inline object
lists and reflected `CPolygon<T>`. Test-first builds reject absent APIs;
each implementation checkpoint passes its focused regression. The final
strict Clang 17 selected CTest rebuild passes 21/21 (0.14 s), including seven
compiled documentation examples. Map regression checks typed constraints,
duplicate keys, editor undo, scripting, exact native bytes, truncation and
limits, and native/configured graph shared identity and dynamic metadata.
List/polygon regression checks exact Text identity, count bounds, snapshots,
metadata refusal, old undecorated bodies, alternate point codecs and explicit
full-reflection round-trip. Strict GCC 14.2 passes the three new suites and an
independent installed-package consumer (repeated public headers, map of points,
polygon direct round-trip). Header probes and naming/style/reference tool
unit tests 27/27 pass. An expanded build timed out initially and passed on
resumption. Local Debug uses `-O0 -g0`; warning and assertion policy unchanged.
No default-format or legacy ALife schema change, new dependency, numerical
coverage machinery or claim of full external CI, sanitizer, full ALife,
optional SDKs, pinned formatter or generated-reference qualification.

## Specialized Text bodies and exact class identity (2026-12-09)

Starting from `2a9f2c5c`, the five implementation/test commits through
`b84c5c5a` add native punctuation framing, typed-call dynamic suffixes,
optional exact class names, required canonical standalone factory definitions
and embedded native-vector envelopes. Test-first builds rejected the missing
APIs; each feature commit passed its focused suite. The full selected strict
Clang 17 regression passed 14/14 (0.11 s), including the new structural Text
suite, prior metadata, geometry, modes, dispatch, list and record suites and
four compiled examples. Tests cover the specialized decorated line golden,
negative/floating scalars, malformed and truncated inputs, byte and collection
limits, snapshots, mismatching embedded identities, unknown/disallowed factory
classes before construction, nested vector rollback and consecutive nonseekable
reads. Strict GCC 14.2 structural Text suite passed after correcting a missing
mandatory metadata provider in the standalone harness. Header probes, public
type-name audit and naming/style/reference tooling tests 27/27 passed.
Debug remains `-O0 -g0` locally, warnings/assertions unchanged. No default or
canonical identity change, no Binary/Wire extension, and no full external CI,
installed-package, sanitizer, SDK or pinned format/Doxygen qualification.

## Optional native Text metadata extension (2026-12-09)

Recovered the completed `a4912207` virtual-list checkpoint from its library
bundle, verified the history and cloned it cleanly. The test-first suffix,
Text component and reflected layout builds rejected the absent API before
implementation; the default geometry coverage test rejected the old policy.
The five implementation/test commits through `4a28ab0` pass the focused
strict Clang 17 selection, 12/12 (0.09 s), including stream and reflected
records, modes/dispatch, metadata coverage, dynamic properties, geometry,
virtual lists and published color/geometry/inline examples. Strict GCC 14.2
expanded extension test passed with fatal-warning policy. New tests check
exact undecorated bytes, typed suffixes, nested endpoints, unknown/duplicate/
colliding keys, constraints, truncated extents, limits, no implicit fallback,
nonseekable consecutive bodies, snapshot isolation and managed rollback.
Header probes and Python naming/style/reference tests 27/27 passed. A Debug
build timed out generating debug information; local reconfiguration used
`-O0 -g0`, preserving strict warnings and assertions. No full external CI,
optional SDK, sanitizer, installed-package or pinned formatter/Doxygen
qualification. No change to compact Binary/Wire bytes or coverage machinery.

## Reflected points and compound geometry (2026-12-09)

Starting at `9d44865`, `1e76d05` adds reflected points, lines and rectangles
and migrates the ALife waypoint. The point test first failed because the
new header was absent; duplicate class override registration in the new
test was corrected to remove the earlier entry explicitly. A standalone
Clang link probe omitted the mandatory metadata provider; the configured
CMake targets provide it. Final strict Clang selected CTest 3/3 (0.04 s):
geometry regression, ALife model contract and compiled reflected-geometry
example. Strict GCC 14.2 expanded geometry regression and independent
installed-package example/repeated-header probe passed. Changed ALife
ecology scenario/test and steering TUs compiled. Existing geometry golden
fixtures and new reflected bodies, constraints, truncation, overflow,
metadata refusal and explicit preserving round-trips passed. Public name
check and naming/style/reference unit tests 27/27 pass. No full external CI,
full simulation, optional SDK or sanitizer qualification; pinned formatting
and generated-reference freshness outstanding. No default format change.

## Object-body metadata preservation (2026-12-09)

Starting from `248c6c4`, `3408616` introduces body-level preservation queries
and centralizes the existing compact/legacy rejection checks. The added
ordinary emission check verifies the canonical registered dynamic descriptor.
New regressions exercise default and custom compact colors, explicit full
reflection, typed dynamic-property reconstruction, malformed tag rollback,
packed Binary, explicit inline objects/collections, ordinary tree and graph
round-trips, generic metadata rejection and legacy descriptor refusal without
partial document output. Strict Clang 17 CTest 7/7 (0.04 s), including the
published color example and existing geometry/dynamic/dispatch/record suites;
strict GCC 14.2 metadata test passes using configured fatal warning flags (an
existing long-double ABI note is informational). Header probe and 27 Python
naming/style/reference tests pass. No claim of full compiler matrix, SDK,
installed-package, sanitizer or regenerated-reference qualification. The
pinned formatter and Doxygen are unavailable. No format or coverage
instrumentation change.

## Explicit inline structural bodies and deprecated image header (2026-12-09)

Starting from `948876b`, `1057303` relocates the legacy image implementation
without changing its contents. Both old and deprecated include paths pass,
and existing image and geometry suites remain green. `36e592c` introduces
explicit exact-class inline structural body snapshots. New tests cover
application precedence, snapshot isolation, golden nested bytes, every
truncated prefix, outer rollback, metadata-preserving refusal and depth/byte
limits. The first API test failed to compile before implementation, and a
retained-metadata regression failed before the guard was added. An overly
broad managed setter demonstrated the existing restoration limitation;
restoring the old value must not corrupt other restored properties. The
final test uses a setter that meets that contract.

Strict Clang 17 selected CTest 9/9 (0.07 s), including the actual inline
program, existing scalar and compound examples, native/reflected layouts,
mode and dispatch, images and geometry. GCC 14.2 direct expanded test and
standalone example pass with `-Wall -Wextra -Wpedantic -Werror` (the test also
uses `-Wunreachable-code`). An additional `-Wshadow` probe, outside the
configured project warning policy, fails on an unchanged parameter in
`reflection/method.hpp`; no warning policy or unrelated code was changed.
Independent installed-package Clang consumer and repeated header inclusion
pass. Naming/style/reference unit tests 27/27 and public type-name audit
pass. Pinned format/Doxygen regeneration, full CI, optional SDKs and
sanitizer testing remain outstanding. No default format or coverage
machinery changed.

## ILCPL integration local closeout (2026-12-05)

Starting from the owner-formatted and Doxygen-regenerated `de5713c3`, the
neutral boundary and shared-engine regressions qualify LO6RS's ILCPL
application-adapter path. The full Linux Clang 17 Debug (`-O0 -g0`) build
included examples, benchmarks, Node 22.16.0, Duktape Debian 2.7 ABI mode,
Lua 5.4.7 runtime (temporary local ABI declarations), and ncurses Debian
ABI mode. Qt, ImGui and PhysicsFS were not enabled. Full CTest: 283 passes,
one PhysicsFS skip, zero failures across 284 entries (316.18 seconds).
All 40 ILCPL tests passed, including no-exceptions/no-RTTI and independent
build/install contracts. LO6RS source/install consumers, ALife three-engine
replay and the new neutral boundary tests passed. The additional installed-
header GCC 14.2 and Clang ASan/UBSan checks passed; 81 Python CI utility tests
passed with two skips. Two stale ALife metadata accesses from the naming
migration were corrected to compile the engine-enabled examples. Both naming
guards passed. No generated reference files changed in this checkpoint.
The standalone ILCPL Duktape/Lua reference bindings, full external SDK/compiler
matrix, coverage and pinned formatting/reference regeneration are separate
remaining tasks.

## Configured version-envelope acceptance (2026-12-07)

On the provisional `2e25a06` relocation baseline, the existing asset-document
transaction was exercised with two synthetic historical class layouts and a
single fixed compiled Binary plan. The full asset-context test executable
passed under Linux Clang 17 and GCC 14.2 using the configured strict warning
flags (including the new compiler-specific control-flow diagnostics), with
`-g0` for the direct compilation and the test's ordinary memory and empty
metadata providers. A first Clang iteration also passed through CMake/CTest.
The test and handwritten documentation are the only changes; no public
headers or wire encodings changed. The committed API reference checks passed
for both projects without regeneration. Broader CMake builds were interrupted;
full CI, additional SDKs, sanitizers and pinned clang-format/Doxygen were not
qualified in this increment. The underlying relocation CI remains pending.

## Initial green checkpoints

Representative green checkpoints (see `git log --oneline`):

| Commit | Capability driven by tests |
|---|---|
| 446a1ee | Member reflection, bounds, dual names, automatic class registration |
| 5076109 | Three stream formats and historical names |
| 3fc39f4 | Arrays, custom codecs and cooperative references |
| ae0cbb5 | Native callable registration and invocation |
| a2ca2f2 | Typed lists and stable indices |
| 2c391e1 | Resource DAG, failure rollback and deferred eviction |
| cc518e2 | Editor semantics and injected headless backend |
| 41c7e5f / 61e8e09 | Script conversion and actual JavaScript |
| a5f2c9c | Nested profiles, adapters and staged reading |
| 8ec8aaa | Cross-TU static initialization, static archive and negative builds |
| 7c7fe6e | Catalog/retention integration |
| 2c142ee / 63c53ac | Editor commands, class factories, ncurses PTY |
| 832ac3f / 923751b | Const and reference semantics; optional and enum composition |
| 73a6dba | Registry list views |
| 40b44eb | Golden encodings, malformed input and randomized scalar tests |
| 7397f74 | Refactor build/test configuration |
| 4559061 | Integrated demo, including testable legacy output |

## Second development pass

New failing tests drove the following green checkpoints after the original `efd3205` baseline. The engine-neutral collection and Duktape array changes were consolidated into one checkpoint because the intermediate variant expansion required an adapter update; that intermediate non-building optional configuration is not retained in the delivered branch. The earlier 22 commits are unchanged.

| Commit | New capability |
|---|---|
| eaa80c4 | Owned graph, dynamic class, cycles and shared references |
| 72b7188 | Recursive collection edits and structured values, including actual JavaScript arrays |
| f571fef | Const-reference navigation and reflected metadata projection |
| 204c23a | Historical class identifiers and post-migration validation |
| a85bbf3 | Generic list mutation, typed reference choices and reflected-state duplication |
| ed8a55c | Weak interning, nested native pointers and negative serialization contract |
| 9d8591e | Resource diagnostic snapshots and exact count comparisons |
| 697fc7d | Explicit overload aliases and resource metadata projection |
| b7e908b | Unescaped readable graph bodies and bounded nonseekable graph I/O |
| 9f1952d | Inline validation and rollback after throwing editor assignments |

The new suites `graph`, `composition`, `metadata` and `list_editing` test positive and rejected cases. The native-pointer negative build contract verifies that raw addresses cannot be serialized without a codec. Existing compatibility, types, methods, resource, and Duktape suites also gained checks. Targeted red failures were observed before the corresponding implementation changes. Some optional SDK-dependent changes cannot be verified here, as before. The complete graph example is also an executable acceptance test.

### Second-pass verification

Verified implementation tree at `b05e00c` (the following commit records these results only):

| Configuration | CTest result |
|---|---|
| GCC 14.2, Duktape and ncurses enabled using the available Debian runtimes | 26/26 passed |
| Clang 17 Debug, `-fsanitize=address,undefined -fno-omit-frame-pointer`, same optional adapters | 26/26 passed |
| Independently cloned candidate bundle, GCC 14.2 Release, IPO/LTO, function/data sections and linker garbage collection, dependency-free default configuration | 23/23 passed |

The Release build emitted unused-variable/parameter warnings in `ResourceManager::rollback_add` where assertions compile out. No Qt/ImGui SDK, macOS or Windows verification is claimed. The candidate bundle passed `git bundle verify` and `git fsck --full`. The final bundle contains the same tested implementation and this documentation-only verification record.

## Third development pass: agreed November 25 specification

The preceding 35-commit repository was preserved. The following green/refactor checkpoints implement the revised design. The listed checkpoints had targeted tests observed red before implementation (or a regression/refactoring test before the correction); full-suite runs occurred at major integration milestones, not at every individual checkpoint. The unknown-class checkpoint was amended after a fixture declaration-order build error, so the known nonbuilding version is not retained in the delivered history.

| Commit | New capability |
|---|---|
| `a106b3a` | Static/dynamic resource catalogs, hash lookup, non-loading typed retention, manual purge and cycles |
| `82b70ba` | Managed scalar resource properties and common native/reflected setter |
| `41f4698` | Reflected shared/weak object pointers and shared graph ownership |
| `a6e9bd0` | Five-tier editor overrides and backend edit entry points |
| `3c3c201` | Unknown fields, structured preservation, delegation and generic editing |
| `aa023b4` | Typed unknown-class placeholders and opaque graph round trips |
| `c101f72` | Localization keys, language packs and source provenance |
| `52bd4a6` | Permanent class catalog implementing common resource-list interface |
| `54ce4df` | Compile-time dependency failures, checked counters, randomized cycle/reference model |
| `02f73eb` | Split-TU out-of-line placeholder factory enforcement, including LTO |
| `f5022de` | Collections of nonassignable retaining indices, including array/vector/optional editing |
| `1b04996` | Reflected edge discovery and resource diagnostics |
| `3ae80e0` | Registered read-only master catalog with topological ordering |
| `edaedfa` | Integrated catalog example, revised guides and MIT license |

### Third-pass verification

The final implementation and example are at `edaedfa`. The subsequent commit records these verification results only.

| Configuration | Result |
|---|---|
| GCC 14.2 Debug, available Duktape/ncurses Debian runtimes | 43/43 complete regression tests passed; final catalog demo separately passed 1/1 after its CMake target was added (44 distinct CTest entries) |
| Clang 17 Debug, AddressSanitizer and UndefinedBehaviorSanitizer, leak detection, dependency-free configuration | 40/40 complete regression tests passed; final catalog demo separately passed 1/1 (41 distinct CTest entries) |
| Clean clone of candidate bundle, GCC 14.2 Release, IPO/LTO, function/data sections and linker garbage collection | 5/5 targeted tests passed: catalog demo, split-TU placeholder, four-format/static archive contract, missing codec link failure and missing placeholder link failure |

The new tests include exact resource count invariants after 1,000 randomized cycle/catalog operations, reverse traversal across a diamond dependency graph, reflected owned-edge discovery, no-loading array/vector/optional round trips and undo, sentinel arithmetic, illegal compile-time dependencies, shared/weak identity, four unknown-property policies, typed abstract-base placeholders, opaque graph identity, editor override precedence and localization extraction files. The split-TU placeholder contract was also manually compiled with optimized dead-code elimination before the final runs. The candidate bundle was verified and independently cloned, with `git fsck --full` successful. No claim of exhaustive safety or cross-platform verification: Qt/ImGui SDKs, macOS and Windows remain unavailable here. No network, scripting expansion or concurrency implementation is claimed.

## Compiler coverage parity follow-up

The third-pass Clang run omitted three optional integration tests because its CMake configuration differed from GCC's, not because those tests had failed. Compiler comparisons must use identical adapter and example settings and compare the actual registered test names, not just the pass percentage. For the Debian Linux runtime-only environment, configure both fresh trees with:

```sh
cmake -S . -B build-gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_TESTING=ON -DLORRS_BUILD_EXAMPLES=ON \
  -DLORRS_WITH_DUKTAPE=ON -DLORRS_DUKTAPE_DEBIAN_ABI=ON \
  -DLORRS_WITH_NCURSES=ON -DLORRS_NCURSES_DEBIAN_ABI=ON
cmake -S . -B build-clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DBUILD_TESTING=ON -DLORRS_BUILD_EXAMPLES=ON \
  -DLORRS_WITH_DUKTAPE=ON -DLORRS_DUKTAPE_DEBIAN_ABI=ON \
  -DLORRS_WITH_NCURSES=ON -DLORRS_NCURSES_DEBIAN_ABI=ON
cmake --build build-gcc --parallel 2
cmake --build build-clang --parallel 2
ctest --test-dir build-gcc --output-on-failure
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir build-clang --output-on-failure
```

Use the normal SDKs (omit the Debian ABI flags) when available. To check coverage parity independently of CTest's pass/fail results:

```sh
python3 - build-gcc build-clang <<'PY'
import json, subprocess, sys

def inventory(build):
    data = json.loads(subprocess.check_output(
        ['ctest', '--test-dir', build, '--show-only=json-v1']))
    for test in data['tests']:
        if any(p['name'] == 'DISABLED' and p['value']
               for p in test.get('properties', [])):
            raise SystemExit(f"Disabled test in {build}: {test['name']}")
    return {test['name'] for test in data['tests']}

a, b = map(inventory, sys.argv[1:])
required = {'lorrs_duktape_tests', 'lorrs_demo_javascript', 'lorrs_ncurses_pty'}
if a != b or not required <= a:
    raise SystemExit(f"Coverage mismatch: {a ^ b}; missing adapters: {required - a}")
print(f"Identical test inventories: {len(a)} entries")
PY
```

The ncurses integration test requires Python on Unix when both `BUILD_TESTING` and `LORRS_WITH_NCURSES` are enabled. Missing Python now fails configuration rather than silently dropping that test. A deliberate configuration with `-DCMAKE_DISABLE_FIND_PACKAGE_Python3=TRUE` and the ncurses backend enabled reproduced the old silent omission (41 tests instead of 42 in the ncurses-only configuration), then failed as intended after the fix. This does not change the ability to build the adapter without tests.

### Verified results

Both fresh Debug build trees used the installed Duktape 2.7 and ncursesw 6 Debian runtimes, with examples enabled. The actual CTest inventories matched exactly: 44 named tests, including all three optional runtime integration entries, with no disabled tests. The complete CTest runs produced:

| Configuration | Result |
|---|---|
| GCC 14.2 Debug | 44/44 passed |
| Clang 17 Debug, ASan/UBSan, leak detection, halt on undefined behavior | 44/44 passed |

The Duktape test, JavaScript demo and ncurses PTY test all passed in both builds without changing or weakening their assertions. Clang's three adapter entries also passed again after reconfiguration with the stricter Python dependency. Configuring an ncurses build with `BUILD_TESTING=OFF` and Python discovery disabled still succeeds, as expected. No implementation or existing test source was changed in this follow-up.

Qt and Dear ImGui remain explicitly unverified: enabling each adapter separately fails configuration because Qt Widgets development configuration files and `imgui.h`, respectively, are absent. An attempt to refresh the Debian package index could not resolve the package server. These are SDK availability blockers, not passing or skipped adapter tests. Neither Apple Clang/macOS nor MSVC/Windows was available for native testing. The preceding optimized-linkage results are unchanged; the parity results above refer to Debug builds.

### Latest development pass

The subsequent resource/serialization hardening pass adds staged cyclic loading, a 3,000-operation model-based candidate-queue test, serialization limit regressions, structural unknown-base inference, an independent installed-package consumer and a negative-build diagnostic classifier. The complete Debug builds used the same adapter flags and inventory comparison above:

| Configuration | Result |
|---|---|
| GCC 14.2 Debug | 50/50 passed (23.74 s CTest elapsed) |
| Clang 17 Debug, `-fsanitize=address,undefined -fno-omit-frame-pointer -g1`, `ASAN_OPTIONS=detect_leaks=1`, `UBSAN_OPTIONS=halt_on_error=1` | 50/50 passed (26.81 s CTest elapsed) |

Both inventories contained the same 50 names, including Duktape, the JavaScript demo, ncurses PTY, installed consumer and all compile/link rejection contracts. No test was disabled. The installation test uses a disposable prefix and builds a separate CMake project with the corresponding compiler and flags. Negative build contracts reject compiler crashes, abnormal exits and resource exhaustion even if the expected diagnostic appears elsewhere in the output; the diagnostic classifier has its own regression test. An intermediate Clang build experienced a frontend crash while development edits were ongoing; subsequent complete frozen-source builds and both full final suites succeeded. No compiler failure was accepted as a negative-test success.

New implementation slices were driven by targeted failing tests followed by passing tests; the diagnostic-classifier regression additionally used a deliberate removal of the crash guard to demonstrate failure. Documentation, benchmark and behavior-preserving refactoring commits do not require artificial failing tests. See the Git history for checkpoints. See [performance.md](performance.md) for the standalone sparse-purge benchmark and its workload caveats. The Qt and ImGui SDK, macOS, Windows and historical file-fixture limitations remain unchanged. These final results are Debug configurations, not new full optimized Release verification.

### Sparse cycles, editor navigation and bounded serialization pass

The sparse resident-cycle collector, contained-object navigation, symmetric serialization limits and unknown-class authorization, and nested collection mutation were implemented through targeted red–green cycles. The new deterministic graph mutation test (1,500 inputs), dynamic catalog reachability oracle (2,500 operations), and real ncurses nested-collection PTY scenario are characterization tests; they passed against the implemented behavior without manufacturing failing states. The original scalar PTY scenario is retained.

| Configuration | Result |
|---|---|
| GCC 14.2 Debug | 56/56 passed (27.75 s CTest elapsed) |
| Clang 17 Debug, ASan/UBSan, leak detection, halt on undefined behavior | 56/56 passed (33.08 s CTest elapsed) |

Both complete runs used Duktape and ncurses enabled, examples and installed consumer enabled, and the same 56 CTest names, checked through `ctest --show-only=json-v1`; no entries were disabled. These are full regression runs in the development build trees, not a new Release or native macOS/Windows verification. Qt and Dear ImGui development SDKs remain unavailable, including after attempts to download the official ImGui release. See [performance.md](performance.md) for the actual cycle purge comparison, including the dense-case tradeoff.

### Cross-catalog loading, compound editing and static enum declarations

The cross-catalog transaction, compound editor history, history retention release, setter reentrancy guard and compile-time enum declaration slices were exercised through targeted red–green tests. The dependent-first rollback destruction assertion is additional characterization coverage. Both final complete builds succeeded on the frozen implementation at `4948f73`:

| Configuration | Result |
|---|---|
| GCC 14.2 Debug | 64/64 passed (35.46 s CTest elapsed) |
| Clang 17 Debug, ASan/UBSan, leak detection, halt on undefined behavior | 64/64 passed (40.12 s CTest elapsed) |

The inventories match exactly, with Duktape, ncurses, examples, installed consumer and intentional compile/link rejection contracts included; no tests are disabled. These are Linux Debug development-tree results, not a new full Release or native macOS/Windows run. Qt and Dear ImGui development headers remain unavailable. Cross-catalog rollback is limited to newly staged resources, and compound editor rollback to recorded reflected edits; arbitrary application callback side effects are not transactional. The historical file-fixture limitation remains.

### Resource-name identity, independent prerequisite caching and 32-bit object tokens

The revised cross-catalog failure test was observed failing against the old all-or-nothing load coordinator and passed after removing it. Same-catalog staged cyclic cleanup remains covered by the existing tests. The address-mode test initially failed compilation for the absent API, then passed after implementation. The resource identity test is characterization coverage for the existing name-based codecs: discovery order changes across catalog lifetimes, creating a different name does not change existing references, missing names fail, and no payload is loaded by serialization. The address-mode tests cover synthetic collisions, zero and wraparound, shared/raw/weak references, unknown class placeholders and opaque references to otherwise unreachable nodes, extending an original graph without changing existing tokens, duplicate/zero/missing identities, invalid counts, and the exact four-byte packed binary reference. A separately compiled cyclic graph fixture produced identical default-mode bytes in all three formats at the previous checkpoint (`fa46d5e`) and the current implementation.

Both complete builds at `aa8dc92` used Duktape and ncurses enabled, including the available Debian ABI fallbacks, examples, and the installed consumer. The test inventories were compared using CTest's JSON output: all 66 names match, and no test is disabled.

| Configuration | Result |
|---|---|
| GCC 14.2 Debug (`-O0 -g1`) | 66/66 passed (44.73 s CTest elapsed) |
| Clang 17 Debug (`-O0`, ASan/UBSan, `-g1`, leak detection and halt on UB) | 66/66 passed (52.07 s CTest elapsed) |

These are fresh Linux Debug builds; a native 32-bit compilation probe (`g++ -m32`) failed because the environment lacks the 32-bit C++ standard library headers. Synthetic address folding is verified, but native 32-bit execution, macOS, Windows, and the unavailable Qt/ImGui SDKs remain unverified. The address mode is not a claim of historical external file compatibility. Deleted-name reuse behavior is unchanged pending a final policy decision. The same-catalog staged loader still conservatively discards pending groups on failure, even if the particular group is not cyclic; completed prerequisite catalogs are never automatically rolled back.

## Independent resource loading correction

The staged-loading test was superseded, not disabled: its former API intentionally exposed unfinished shells and grouped even successful same-catalog prerequisite loads into a transaction. The replacement `lorrs_catalog_loading_tests` was observed failing against `0a74a32` (a successfully loaded prerequisite was discarded after the dependent failed), then passing after the one-phase loader correction. It also checks lazy circular retention, actual recursive dereference rejection, local RAII reference cleanup, retry, null loader results, handled failures, no publication of unfinished payloads, mutation/purge restrictions and independently cached prerequisites. Cross-catalog and sparse-cycle regressions were adapted to the one-phase contract; no unrelated tests were disabled. Both compiler builds were reconfigured and rebuilt incrementally from the previous verified build trees with the same adapter flags and test inventory.

| Configuration | Result |
|---|---:|
| GCC 14.2 Linux Debug | 66/66 |
| Clang 17 Linux Debug (`-fsanitize=address,undefined -fno-omit-frame-pointer`) | 66/66 |

Both registered inventories contain 66 identical names, no disabled tests, Duktape, both ncurses PTY scenarios, the installed consumer and all deliberate compile/link rejection checks. No sanitizer errors were found in the Clang CTest log. This supersedes the earlier staged loading and rollback descriptions in the historical verification entries. True circular initialization is not supported; retain indices and defer dereferencing until initialization completes. Qt/ImGui SDK, native 32-bit, macOS, Windows, and historical external-format verification remain outstanding. No new full optimized build was performed in this correction.

## Dependency publication, graph preflight, generic editing and filesystem discovery

The dependency-publication test first exposed a GCC thread-local template guard redefinition; after moving the active setter stack into a function-local thread-local, the runtime test reproduced the forbidden-reference publication bug and passed after validation was added. The graph constructor counter reproduced premature construction; the generic editor test reproduced the unsupported membership command; and the filesystem test initially failed to compile because its discovery API did not exist. All four slices passed after implementation. The localized-file extraction test is additional characterization coverage. Temporary filesystem test directories are isolated between concurrent runs.

The final source at `a17d8f2` was rebuilt and the complete inventories compared using CTest JSON output. Both include the available Duktape and ncurses adapters (Debian ABI fallbacks), both PTY tests, examples, the installed consumer, the filesystem catalog suite and intentional compile/link rejection checks. No entries are disabled.

| Configuration | Result |
|---|---|
| GCC 14.2 Linux Debug (`-O0 -g1`) | 67/67 passed (43.89 s CTest elapsed) |
| Clang 17 Linux Debug (`-O0`, ASan/UBSan, leak detection, halt on UB) | 67/67 passed (53.44 s CTest elapsed) |

No sanitizer diagnostics were reported. These are incremental development-tree rebuilds, not a new full Release verification. Qt/ImGui development headers and historical external fixtures are still unavailable; native 32-bit, macOS and Windows execution remain unverified. Reflected publication validation cannot police arbitrary native writes; the explicit resident audit covers reflected edges only. See [status.md](status.md) for the remaining requirements, optional improvements and deferred decisions.

## Named-field layout, nested opaque graph export, configured readable editing

The expanded unknown-field layout test, inline opaque-reference graph test, and alternate-readable-format editor test were each observed failing against the previous implementation and then passing with the fixes. The custom point/inline-object editor and shared collection ownership tests are additional characterization coverage. The complete builds used the available Duktape and ncurses adapters (Debian ABI fallbacks), both PTY integration tests, examples, the installed consumer, and deliberate compile/link rejection tests. The two new editor configuration tests include an application with two alternative readable codecs and no Text, and a binary-only application. No tests were disabled. The final matching CTest inventories were verified after rebuilding the expanded characterization tests at `38326fd`.

| Configuration | Result |
|---|---|
| GCC 14.2 Linux Debug (`-O0 -g1`) | 69/69 passed (30.20 s CTest elapsed) |
| Clang 17 Linux Debug (`-O0 -g1`, ASan/UBSan, leak detection, halt on UB) | 69/69 passed (35.24 s CTest elapsed) |

No sanitizer diagnostics were reported. These are Linux Debug development-tree builds, not a new full optimized or native-platform verification. Qt and ImGui SDKs, native 32-bit, macOS, Windows, and historical external fixtures remain unavailable for verification. Named layout preservation is not a claim of byte-exact whole-document formatting or cross-format opaque conversion.

## Contract-expansion checkpoint (`cb14f98`)

### Contract-expansion verification

Both existing Linux Debug configurations were incrementally built against the
unchanged library source; all four new executables were compiled and linked by
each compiler. Full CTest runs, not merely the new contract subset, passed:

| Configuration | New contract tests | Complete inventory |
|---|---:|---:|
| GCC 14.2 | 193/193 | 262/262 |
| Clang 17, ASan/UBSan, leak detection | 193/193 | 262/262 |

Both configurations include Duktape and both ncurses PTY integration tests.
The inventories were compared by exact name: all 69 previous entries remain,
193 were added, and neither configuration has disabled entries. No library
source changes were necessary. The new tests passed on their first complete
run; no artificial red states or new feature implementation are claimed.
Qt/ImGui SDK, native Apple Clang/MSVC and native 32-bit verification remain
outstanding. No new full Release run or measured code-coverage percentage is
claimed.

## 2026-11-26: source embedding and GNU Make build-system pass

- Baseline: `d45eba6`, 105 commits, 262 registered tests. The new independent source-consumer fixture initially failed on the old standalone defaults (embedded consumers unintentionally built LORRS tests/examples). Optional adapters previously emitted separate library artifacts.
- GNU Make now delegates to CMake inside `build/` for configuration, builds, tests, listing, cleaning and optional header installation. Both resource benchmarks are CMake targets behind `LORRS_BUILD_BENCHMARKS`, with optional correctness-only smoke tests.
- Core remains header-only; all four adapters provide source files to consumers via CMake interface targets. Host-specific format configuration, localization setting, compile options and external dependencies reach adapter translation units. Source consumers no longer implicitly request LORRS's tests, examples or install rules. Test-only static archive fixtures remain intentional build-contract tests.
- The new source-consumer integration test builds and executes two application targets (default format set and binary-only format set). It checks ordinary global C++ replacement allocation/deallocation in core and Duktape, actual per-consumer adapter compiler commands on Make/Ninja, no LORRS library artifacts even under `BUILD_SHARED_LIBS=ON`, and no unwanted installation. This is not verification of arbitrary allocator APIs, aligned allocation replacements or allocation inside third-party SDKs.
- The GNU Make integration test exercises the actual launcher with an isolated CMake project, configuration forwarding, test and installation commands, path guards and clean preserving its cache. A fresh build through the launcher also compiled all three real core demonstrations, and the catalog demo ran successfully.
- Full matched incremental Debug verification: GCC 14.2 **264/264**, Clang 17 with ASan/UBSan and leak detection **264/264**; no disabled entries, exact inventory comparison, Duktape and both ncurses PTY tests included. Rebuilt changed adapter targets and reused previously built unaffected core targets; not a fresh full build. Final configuration rerun after the benchmark targets and stronger source-consumer checks: GCC 264/264 (45.20 s), Clang 264/264 (52.48 s). Both opt-in GCC Release benchmark smoke tests and an independent core-only source consumer passed in a fresh `build/benchmarks` profile. No full Release or native platform verification. Qt/ImGui build declarations were converted but the actual SDKs remain unavailable.
- The build guide, design specification, README, testing guide, performance guide, roadmap and current status record the supported model and its limits. No library behavior or existing test was weakened.

## Link-selected allocation provider

- Baseline: `7be6e4e`, 106 commits, 264 registered tests. Implementation: `a6cecbc`.
- Introduced an invariant C++20 allocation protocol with source locations and exactly one ordinary externally linked provider, plus the explicit default-provider macro. No weak linkage, runtime registration or compile-time tracking flag. Added standard-conforming allocator adapters and migrated principal owned storage, reflected factories, shared control blocks and Duktape heap callbacks. Remaining native, type-erased and SDK allocation boundaries are documented rather than claimed intercepted.
- TDD included missing-provider API and custom allocator sequence support, and an over-aligned throwing-constructor regression: a sized aligned class delete alone did not free the allocation on either compiler. The final scalar aligned allocation path retains a size prefix and uses unsized aligned deletion. Targeted tests exercised exact allocation/deallocation pairing and controlled failure injection; all previous tests remain registered.
- Added 21 CTest entries: 17 allocator behavior cases, two links of the same caller object to alternate providers, and two deliberate missing/duplicate provider linkage failures. The existing independent source consumer also exercises a pre-main custom provider and Duktape heap attribution.
- Fresh Linux Debug configurations: GCC 14.2 (`-g0`) **285/285**, 45.08 s; Clang 17 (`-gline-tables-only -fsanitize=address,undefined -fno-omit-frame-pointer`, `ASAN_OPTIONS=detect_leaks=1`, `UBSAN_OPTIONS=halt_on_error=1`) **285/285**, 51.30 s. Both enabled Duktape and ncurses (Debian ABI options) and retained identical named test inventories with no disabled entries. No full Release or native macOS/Windows/32-bit run; Qt/ImGui SDKs remain unavailable.
- Both documented quickstart programs and the default/custom provider example compiled and ran on both compilers. One caller object was reused for both provider links. A controlled `-O2 -flto` probe (Clang with LLD) reported the distinctive allocation-site filename and line under the diagnostic provider, while `strings` did not find that filename in the default-provider executable. This does not guarantee whole-library removal of source metadata or zero production overhead.
- New [memory management guide](memory.md) specifies allocation pairing, first use, lifetime, aligned allocation, error behavior, native/SDK boundaries and consumer integration. Updated the build, design, testing, status and roadmap documentation.

## Full optimized regression of the allocation-provider checkpoint

- Tested revision: `9aafedf` (the allocation-provider implementation and documentation checkpoint, 108 commits). No source or test changes were needed for this verification.
- Configured fresh Linux Release trees using Ninja and `-DCMAKE_BUILD_TYPE=Release`, with GCC 14.2 and Clang 17, Duktape and ncurses enabled using the existing Debian ABI options. The actual Release compiler flags included `-O3 -DNDEBUG`; no LTO or sanitizers were added to these runs.
- Compared all four inventories (the existing Debug and new Release trees for both compilers) by exact CTest name and disabled flags: each contains the same 285 tests, none disabled.
- Complete `ctest --test-dir <build> --output-on-failure -j2` runs passed: GCC **285/285** (59.03 s), Clang **285/285** (49.08 s). Both included independent installed/source consumers, Duktape, both ncurses PTY tests, examples, allocation contracts and intentional negative compile/link tests.
- Release compilation emitted the previously documented assertion-only unused variable/parameter warnings in `ResourceManager::rollback_add`; no test failures occurred. Qt/ImGui SDKs, native Apple Clang/MSVC and native 32-bit verification remain unavailable. No code coverage or whole-library LTO metadata-elimination claim is made.
- [Memory management](memory.md) now explains potential PMR interoperability separately from the shipped stateless allocator interface. No PMR implementation or new allocation-coverage claim is made.


## Provider-backed PMR resource and allocator-aware strings

- Baseline `d5bf8a4`, 109 commits, 285 test entries. Added `memory::resource()` (process-lifetime PMR forwarding, no global default mutation) and stateless `memory::String`. The allocation provider signatures and link-time selection are unchanged. Both managed string types have native-equivalent built-in encodings and delegate to existing native string codecs for custom formats, including explicit specializations. Reflection-created PMR string snapshots choose the linked provider, assignment retains the destination resource, and the scripting bridge accepts both string types.
- Localized source/context and stored language-pack translations now use the provider. LocalizedString constructor accepts views; source/context accessors return managed string types, a documented source-level API change. Public ordinary string results and remaining native/opaque string storage are not claimed provider-backed. PMR sequence reflection beyond scalar strings remains limited.
- Red–green evidence: initial compile failure for missing PMR resource and managed string APIs; long localization buffers not tracked; custom reflected validation bypassed by an early snapshot path; an explicitly specialized native string codec produced a different encoding in the early implementation. All corrected.
- Added 29 named CTest cases in `tests/memory/pmr.cpp`; existing same-caller linkage fixture additionally constructs a pre-main PMR string. Exact allocation pairing, provider ownership of buffer addresses (not exact allocator-call counts), late static teardown, nested propagation, error cleanup, string equivalence, custom codec behavior, reflected validation/editing, localization and scripting. All 285 previous entries remain registered.
- Complete incremental Debug builds and regressions on Linux: GCC 14.2 **314/314** (55.65 s), Clang 17 ASan/UBSan with leak detection **314/314** (53.73 s). Identical inventories, no disabled entries; Duktape, both ncurses PTY tests, consumers and negative build tests included. Both new memory-guide examples compiled and ran on both compilers. Qt/ImGui and native macOS/Windows/32-bit verification remain unavailable. Release verification of this revision recorded separately when completed.

- Implementation checkpoint `aa822b2`: complete incremental Linux Release builds with `-O3 -DNDEBUG` and Duktape/ncurses enabled, followed by full CTest runs. GCC 14.2 **314/314** (59.93 s); Clang 17 **314/314** (66.86 s). No source/test changes were necessary after the Debug checkpoint. Compared all four exact inventories: 314 distinct names each, no disabled entries, all prior 285 tests retained. The Release builds emitted the previously known legacy `ResourceManager::rollback_add` assertion-only variable/parameter warnings. No new whole-library LTO claim or native platform/graphical SDK verification.

## PMR completion checkpoint before renaming

Two focused provider-ownership regressions for `CName` and opaque token spelling failed against `ea0e1fe`, and the PMR-vector reflection/codec regression initially failed to compile because the descriptor required an always-equal allocator. Provider-backed names, opaque metadata and standard PMR vectors now work, with the original provider signatures and serialized representations unchanged. All 34 targeted PMR cases passed with GCC and Clang ASan/UBSan; eight additional affected GCC integration executables (metadata, catalogs, unknown fields/classes, editor, static enums, filesystem catalogs and graphs) also passed. This is a targeted checkpoint, not a new full regression count; the previous full matched 314-test results are recorded above. Remaining ordinary allocation boundaries are documented in `memory.md`.

## Renaming to LO6RS

After the PMR completion checkpoint `bd5514a`, the project adopted the full name List-Oriented Rich Resource Reflection, Retention, Revision, and Reconstruction System for C++ (LORRRRRRS), using LO6RS and `lo6rs` in code. The rename is a separate mechanical change to symbols, header paths, CMake/package/target names, examples and current documentation. Earlier records above retain the historical spelling and test names.

- Rename checkpoint `ff0b09b`: all 127 non-documentation files were audited against exact identifier substitutions from the PMR checkpoint, and 101 relative current-documentation links resolved. No unrelated functional changes were included. Built-in programmatic names may require migration; see [build.md](build.md#migrating-from-the-pre-release-lorrs-name).
- Fresh Ninja builds with Duktape and ncurses enabled, Linux GCC 14.2 Debug (`-g0`): **319/319**, 48.43 s; Clang 17 Debug (ASan/UBSan, leak detection, halt-on-error): **319/319**, 63.66 s. Both optimized Release builds (`-O3 -DNDEBUG`) also passed: GCC **319/319**, 53.04 s; Clang **319/319**, 49.77 s. All four exact inventories match, with all 314 earlier test names retained after rename normalization, five new PMR contracts and no disabled entries. Release retains the previously documented assertion-only warnings in the legacy resource manager.
- Four standalone quickstart and memory-guide examples compiled and ran under both compilers. Native macOS/Windows/32-bit and graphical SDK verification remain unavailable. The PMR provider contract is unchanged apart from the rename; remaining native/SDK allocation boundaries are explicitly documented.


## Eager-lease API removal (`15bdeda`)

- Fresh GCC 14.2 Debug Ninja build (`-g0`), with Duktape and ncurses enabled using the Debian ABI options and Python available: **320/320 CTest entries passed** (89.89 s). No compiler warnings were observed in the ordinary build log.
- Exact same-configuration inventories before and after both contained 320 distinct enabled entries; the only replacement is `lo6rs_resources_tests` → `lo6rs_catalog_retention_tests`.
- Standalone Clang 17 ASan/UBSan with leak detection and UBSan halt-on-error: both new/migrated `catalog_retention` and `metadata` test executables passed. This was a targeted run, not a full Clang matrix.
- Clean installed-package consumer and source consumer passed; the removed `resources.hpp` is absent from the clean install. The old and migrated demo's `--legacy` Text output compared byte-for-byte equal. Duktape, both ncurses PTY tests, GNU Make launcher and optional formatter-tool tests passed.
- No fresh Release, native Apple Clang/MSVC, Qt/ImGui or benchmark results are claimed. The formatter remains unavailable; repository-wide source normalization has not been performed.

## Integrated scene and correctness checkpoint (2026-11-26)

At `73b230d`, GCC 14.2 Debug (`-O0 -g0`) with Duktape/ncurses Debian ABI options passed 323/323 CTest entries (87.46 seconds for CTest, excluding compilation); no existing baseline test name was removed. The added entries were `lo6rs_name_validation_tests`, `lo6rs_graph_rollback_tests` and `lo6rs_scene_acceptance`. Clang 17 standalone ASan/UBSan and leak detection passed those same three suites. Both correctness tests reproduced failures before their fixes. This is not a new full Release, full Clang or platform/SDK verification checkpoint.

## ALife example checkpoint

Added ALife (now at `examples/alife/`) as a dependency-free representative application. Targeted
GCC 14.2 Debug and Release CMake builds passed `lo6rs_alife_acceptance` and
`lo6rs_make_launcher`. A separate optimized Clang 17 build with ASan, UBSan and
leak detection passed the same ALife acceptance script, including the golden
baseline/checkpoint comparisons and independent-process continuation tests. The
actual `make alife` target and the new singular-example formatting-hook test
also passed. All three committed checkpoints contain both species after 400
steps; both species remain after 500. No core implementation headers changed.
The dependency-free inventory registers 320 tests; the entire suite was not
built or rerun, and the full formatting-tools invocation did not finish within
its allotted time. The canonical formatter, optional SDKs and other platforms
were not verified in this round.

## ALife tree/graph, prototypes and interactive play checkpoint

The revised demo writes standalone inline level trees and self-contained saves
with an embedded original tree, a mutable world, address32 identities, shared
terrain aliases and weak creature references. Named wall and living prototypes
exercise retaining indices and cross-catalog dependencies. Interactive play
uses the existing editor session with application validation and serialized
access to LO6RS under a mutex. No core headers or public library interfaces
changed. The six example fixtures were regenerated for the new schema.

Fresh targeted CMake/GNU Make builds and the final acceptance script passed:

- GCC 14.2 Debug: `lo6rs_alife_acceptance` (15.88 s).
- GCC 14.2 Release via `make alife BUILD_DIR=build/alife-release CONFIG=Release`:
  `lo6rs_alife_acceptance` and `lo6rs_make_launcher` (2/2, 6.38 s total).
- Clang 17, `-O1 -g0 -fsanitize=address,undefined -fno-omit-frame-pointer`,
  `ASAN_OPTIONS=detect_leaks=1:halt_on_error=1` and
  `UBSAN_OPTIONS=halt_on_error=1`: `lo6rs_alife_acceptance` (21.22 s).

The acceptance suite covers actual independent-process load/resume for all three
codecs without the original levels, canonical replay equivalence, address32
alias identity, original-tree extraction, shifted prototype indices, named
prototype editing, dependency retention and purge, selective wall traversal,
destruction, and live pause/edit/save with rejected invalid edits and undo/redo.
All three representative generation-400 populations remain viable. The test
inventory was not expanded; the existing ALife acceptance test was extended.
The full library regression matrix, native macOS/Windows builds, thread sanitizer
and repository-wide clang-format normalization were not rerun or established.

## ALife gameplay target graph

Fresh GCC 14.2 Debug ALife build and `lo6rs_alife_acceptance` passed. Added shared creature/food target and reciprocal weak-reference tests in Text, Binary and Wire, reference editing/undo/redo, lifetime checks, both readable document shapes and wrong-mode rejection. Regenerated all three generation-400 checkpoints; all sustain both species and replay identically through generation 500 across the three codecs. Level fixtures unchanged. Only the affected ALife suite was rerun; no core library changes.

## ALife explicit seeds and additional library exercises

Fresh GCC 14.2 Debug (`-O0 -g0`) and Release builds passed the expanded
`lo6rs_alife_acceptance` suite (23.38 s and 6.54 s respectively). Release was
built via `make alife BUILD_DIR=build/release CONFIG=Release CMAKE_ARGS='-G Ninja'`.
The acceptance suite covers the pinned xorshift32 sequence and invalid state or
bounds, independently selected gameplay seeds, same-seed replay and split
continuation, interactive seeded stepping, unchanged original levels and all six
existing golden fixtures, read-only metadata and explicit catalog residency,
alternate terrain profiles across Text/Binary/Wire, and context-aware external
language packs with source fallback, malformed-input rejection and invariant
saved game state. All previous ALife acceptance checks remain. The configured
Debug inventory contains 320 tests; only the ALife acceptance entry was run in
these configurations. No core implementation or default persistence schema
changes, full library regression run, new sanitizer run, or native platform
verification in this checkpoint. Canonical clang-format normalization remains
outstanding.

## Engine-neutral scripting extensions and ALife allocation profiling

The scripting checkpoint (`75a9bd3`) adds generic field enumeration, read,
creation, replacement and erasure; session-local custom value conversions;
explicit read-only bindings; and an optional Duktape adapter borrowing a
host-configured session. Opaque field operations share serialization helpers
with the editor. The allocation checkpoint (`f9a9240`) gives ALife a counting
link-selected provider and optional stderr reporting. No sample fixtures or
persistence schemas changed. The core remains independent of a JavaScript engine.

Fresh GCC 14.2 Debug (`-O0 -g0`) with the optional Duktape Debian ABI adapter:
69 affected CTest entries passed (32 scripting, editor, unknown-data and
presentation tests; 36 alternate-format/binary-only and PMR tests; one complete
ALife acceptance suite, 21.25 s). The configured inventory is 323 entries;
this is not a full regression run. Clang 17 Debug ASan/UBSan with leak detection:
both scripting extension and Duktape integration tests passed. The standalone
engine-neutral scripting test and ALife link no JavaScript engine library.

ALife's seed-default generation-400 maze run reported 18,838 successful provider
allocations, 1,959,798 cumulative requested bytes, 178,954 peak live requested
bytes and 22,658 live requested bytes at command exit before static teardown.
These are one measured run, not performance thresholds, whole-process memory,
or proof of leak freedom. Acceptance verifies counter balance and canonical
save equivalence against the existing fixtures. The self-test exercises aligned,
zero-byte, shared-control-block and PMR allocations.

No new historical format, script-class registration, native-to-script virtual
method dispatch, general callback architecture, complete allocator coverage or
sandbox guarantee. Qt/ImGui, macOS, Windows, 32-bit, full compiler regression
matrices and canonical clang-format remain outside this checkpoint.

A dependency-free GCC 14.2 Release build through `make alife
BUILD_DIR=build/profile-release CONFIG=Release CMAKE_ARGS='-G Ninja'` also
passed the full ALife acceptance entry (6.79 s).

## 2026-11-26 — Semantic defaults, named parameters and bitfields

The specification distinguishes a semantic preset from a zero representation,
native construction and independent optional parameter values. The new
`lo6rs_semantic_defaults_tests` suite covers scalar/array/PMR presets, descriptor
identity, live member offsets, named and optional parameters (including preserved
reference identity with omitted arguments), integral and native enums, signed and
unsigned packed fields through full-width boundary cases, reserved bits,
malformed declarations and streams, all three codecs, editor history/default
insertion, metadata and engine-neutral scripting. The real Duktape adapter tests
cover independent method defaults and named/whole packed-field access.

- GCC 14.2 Debug, optional Duktape enabled via the tested Debian ABI: 71/71
  selected reflection, method, enum, metadata, scripting, editor, composition,
  graph/address-identity, compatibility, serialization-limit and memory/PMR
  CTest entries passed. Both installed-provider link executables were built and
  tested; alternate-readable and binary-only editor configurations passed.
- GCC Debug `lo6rs_alife_acceptance`: passed (23.66 seconds); all existing
  cross-process persistence checks and new packed-status editing, reset,
  independent method-default and controlled gameplay checks passed. The original
  three level files are unchanged. New generation-400 saves match the old
  canonical game state after mechanically adding the normal status preset to
  prior Text fixtures in a separate diagnostic comparison; the default gameplay
  trajectories are unchanged. That comparison is not a supported migration tool.
- Clang 17, direct targeted build of `tests/semantic_defaults.cpp` plus the
  default provider with ASan/UBSan and leak detection: passed.
- Configured Debug inventory: 324 entries (one added). 72 entries were run
  successfully across the selected library tests and ALife acceptance; this is
  not a full-inventory rerun. Release, native macOS/Windows, GUI SDK and 32-bit
  configurations were not rerun here. Canonical clang-format remains unavailable.

## 2026-11-26 — Native copy assignment convention

The corrected §14 convention specifies default/copy construction and copy
assignment, not equality comparison. A new ALife compile-time check covers its
13 concrete application classes; runtime checks instantiate resource-bearing
assignment, copy of independent inline values, and shallow shared/weak graph
references. Before the fixes, compiling these tests failed for `Creature`,
`Wall`, and `WallType` (the last attempted to assign nonassignable vector
items). After implementing checked setters and replacement collection copying,
a fresh GCC 14.2 Debug build (`-O0 -g0`, no optional SDKs) and standalone
`self-test` passed. The complete `lo6rs_alife_acceptance` CTest entry passed
(24.44 s), including the three unchanged level fixtures, all three unchanged
canonical save fixtures and deterministic replay through every codec. No core
headers, library APIs, gameplay rules or save schema changed. The full library
regression inventory, Release and sanitizer configurations were not rerun;
canonical clang-format was unavailable.

## 2026-11-27 — Property presentation, callable bridge and ALife exercises

Implementation checkpoint `2957e9c` adds three property presentation policies,
explicit class-level composite controls, derived ASCII display labels, typed
engine-neutral synchronous callable invocation and the optional Duktape
named-global adapter. ALife exercises checked composite editing, dynamic
prototype retirement, origin-separated localization extraction and custom
native `CellPosition` codecs through independent bookmark documents. Its
existing level and saved-game fixtures are unchanged.

- Fresh GCC 14.2 Debug configuration (`-g`, Duktape and ncurses enabled
  using their Debian ABI options): **328/328 CTest entries passed** (134.42 s).
  Includes ALife CLI and golden fixtures, new presentation/callback and
  mutation tests, both ncurses PTY tests, formatter tooling, GNU Make launcher,
  installed and source consumers, and negative compile/link contracts.
- GCC 14.2 Release (`-O3 -DNDEBUG`), Duktape enabled, ncurses disabled:
  all four selected entries passed (presentation/composites, deterministic
  serialization mutations, Duktape and ALife acceptance). After adding
  bookmarks, the ALife acceptance entry passed again (9.09 s). A subsequent
  full Release build with ncurses enabled was stopped before completion;
  it is not evidence of a complete optimized regression run.
- Clang 17 Debug with ASan/UBSan, leak detection and halt-on-error:
  the two selected presentation and Duktape executables passed (2/2).
- Optional Clang libFuzzer target with ASan/UBSan completed 10,000 iterations
  (26 s) on the bounded serialization fixture, with no reported sanitizer
  violation. The deterministic mutation smoke accepted and rejected inputs
  as expected. This is not a security audit or exhaustive fuzz campaign.
- GCC gcov, two focused executables (presentation and serialization mutation
  smoke), four executed object reports: 870/1,278 source lines (68.1%) and
  3,118/10,745 branch records (29.0%) over 11 header paths (one with no
  executable lines). The report merges lines but counts branch records per
  translation unit/instantiation. Unexecuted or unbuilt units are excluded;
  this is not a whole-library coverage percentage.
- Automatic runtime script classes, runtime native property storage,
  automatic native virtual bridge generation and scripted-instance
  persistence remain outstanding. Native virtual invocation through an
  explicit host-defined override is covered by the Duktape test.
- The canonical clang-format executable, Qt/ImGui SDKs and non-Linux target
  environments remain unavailable. No full Clang matrix was attempted.


## Streamlined tests and formatter compatibility (`89b6165`)

- User-supplied Apple Clang 21 Debug build: 324/324 original CTest entries,
  155.50 s serial, including 41.84 s ALife, 15.62 s formatting tools,
  46.06 s negative compile/link contracts and 18.08 s clean consumer builds.
  The 18 warnings all concerned the conditional bitfield lambda capture.
- Linux GCC 14.2 Debug, Duktape and ncurses enabled: **139/139** revised
  CTest entries passed in **68.27 s serial** after an incremental rebuild.
  The four behavioral batches executed all 193 original named scenarios
  (90/29/51/23); ALife took 21.77 s and formatter tooling 3.29 s.
  The actual compiler/linker rejection and clean consumer checks remain.
  This is not a matched hardware/cold-build speed comparison with the Mac.
  The 45-second complete-suite target was not met.
- Clang 17 syntax checks of semantic defaults, serialization fuzzing and
  ALife passed with unused lambda captures treated as errors. Independent
  Clang ALife acceptance also passed. No new full Clang, Release or sanitizer
  matrix was run.
- All 18 formatter integration scenarios passed with deterministic test
  doubles, including simulated clang-format 23.1.1, optional exact version
  selection, discovery of suffixed executables and existing hook semantics.
  Real clang-format and native macOS verification remain outstanding.
- The optional isolated behavioral registration is retained. Direct runner
  probes accepted a known individual case and rejected incomplete and unknown
  batches. No existing ALife sample fixtures were changed.

## Further serial test optimization (`027c1de`)

- User-supplied Apple Clang 21 Debug log: 135/135 tests passed in
  142.41 s serial, with no reported compilation warnings. Formatting
  also completed successfully before the user's formatting commit.
- Linux GCC 14.2 Debug: complete 135/135 CTest inventory passed in
  55.04 s serial after a full build. Optional Duktape/ncurses tests
  were not included in this configuration. This is not a controlled
  comparison against macOS; the 45-second target remains unmet.
- Static enum rejection checks use the lightweight label header;
  compile-only failures no longer build executable targets. Allocator
  linkage checks reuse the positive caller object. ALife CLI tests
  consume native-test checkpoints and preserve nine resume comparisons.
  Formatter integration uses a shell test double; all 18 cases pass.
- No fresh Apple Clang, Release or sanitizer matrix was run.

## First late-bound class reconstruction slice (2026-11-27)

- Baseline supplied by the project owner: native Apple Clang 21 Debug at
  `7b4e3dd` passed 135/135 configured entries in 126.41 s serial, with no
  reported compiler warnings. Clean build plus test took 337 s. The subsequent
  successful real clang-format run produced formatting-only commit `4002a60`,
  the parent of this development slice. No post-formatting Mac rerun was supplied.
- TDD red: with the runtime registration and callback declaration present, the
  independent producer generated the files, but the fresh consumer failed
  `requests == 1 && !registered(test.id)` because the graph reader did not invoke
  the callback. Green: graph class resolution now requests missing definitions
  and repeats lookup before constructing instances.
- Fresh GCC 14.2 Debug focused build: six of six CTest entries passed
  (`lo6rs_graph_tests`, `lo6rs_unknown_classes_tests`,
  `lo6rs_unknown_inference_tests`, `lo6rs_class_catalog_tests`,
  `lo6rs_graph_rollback_tests`, `lo6rs_runtime_classes_tests`). The last focused
  run took 0.03 s, with the new cross-process test taking 0.02 s; these are not
  whole-suite timings. Final new test build produced no warnings.
- Clang 17 ASan/UBSan with leak detection and halt-on-UB: the complete new
  producer/consumer test passed (1/1 CTest entry), with no sanitizer diagnostics.
- The independent processes exercise all three codecs and both identity modes;
  hand-authored fixtures also cover absent root classes and related definitions
  supplied by a later callback. Existing strict and opaque policies, class
  authorization, semantic validation, alias identity, editor undo and original
  graph byte re-export are exercised. No existing test or fixture was removed.
- No full regression, Release or new native macOS run was performed for this
  slice. Real clang-format was unavailable in the development environment;
  the changes pass `git diff --check`. Runtime-owned property storage, general
  runtime assignment, script-defined classes and script virtual dispatch remain
  outstanding. See [runtime-classes.md](runtime-classes.md).

## Consumer metadata, format characterization and class-wide inference (`e4c64ee`)

- TDD: the initial metadata contract test required new declaration APIs; the
  implementation then passed cross-TU startup and authoritative registration
  tests. The class-wide inference red test failed because the second instance
  of the same unresolved class retained a broad placeholder; propagation and
  iterative rescanning made it pass. Hand-authored records cover transitive
  inference, incompatible siblings, independent class names and root constraints.
- Linux GCC 14.2 Debug: full build and **142/142** configured CTest entries
  passed in **68.31 s serial**, with no reported compilation warnings.
  Duktape, ncurses, Qt and ImGui were disabled. Both clean consumer builds,
  all previous negative contracts and the six new metadata CTest entries
  passed. ALife acceptance took 18.60 s; no sample fixtures changed.
- Clang 17: final metadata and inference test executables passed with
  `-O0 -g0 -Wall -Wextra -Wpedantic -fsanitize=address,undefined
  -fno-omit-frame-pointer`, `ASAN_OPTIONS=detect_leaks=1` and
  `UBSAN_OPTIONS=halt_on_error=1`, without reported sanitizer errors.
- GCC optimized `-O2 -DNDEBUG`: metadata behavior and positive, missing and
  duplicate provider linkage checks passed. The complete standalone example
  from the metadata guide also compiled and ran.
- The independent source consumer validates isolated signed-32-bit big-endian
  and NUL-string overrides and their composition against hand-authored bytes,
  with nested values, truncation, bounds and embedded-NUL rejection. No core
  format changes or default fixture changes were needed. Structural format
  extensions, shared inferred property definitions, original-byte preservation,
  inferred metadata diagnostics and runtime-owned storage remain outstanding.
- No full current Release, Clang, optional-adapter or native macOS regression
  was run. Real clang-format was unavailable; formatting integration tests
  and `git diff --check` passed. The 45-second serial target remains unmet;
  these timings are not controlled performance comparisons.

## Shared recovery definitions and ranked inference (`2b678df`)

- Baseline: project-owner formatting-only commit `64d24a2`, following the
  consumer metadata and class-wide inference checkpoint.
- TDD red: with the shared recovery API and a no-op finalizer, the new test
  failed the expected two unknown-class population count. Collecting definitions
  made the population assertions pass. The candidate-selection test then failed
  the expected floating-point suggestion until whole-population decoding was
  implemented. Independent opaque values, absent fields, copied instances,
  graph-independent descriptor lifetime, dual naming domains and required-key
  diagnostics are covered.
- The synthetic framed binary format is implemented in consumer test code;
  hand-authored records exercise binary-safe opaque retention, identical
  re-export, candidate decoding, typed reference discovery, malformed input,
  and independent opt-out of discovery and inference capabilities. The default
  file encodings and fixtures are unchanged.
- Clang 17 ASan/UBSan: both final new recovery executables passed with
  `-O0 -g0 -Wall -Wextra -Wpedantic -fsanitize=address,undefined
  -fno-omit-frame-pointer`, leak detection and halt-on-UB enabled. No reported
  compiler warnings or sanitizer diagnostics.
- Final Linux GCC 14.2 Debug focused rebuild: **15/15** CTest entries passed
  in **0.16 s** serial test execution (not including compilation). Includes
  recovery, graph, rollback/mutation, late-bound class, editor-format, limit
  and metadata startup regression tests. No reported compiler warnings.
- Both independent consumer builds passed (installed package and source;
  19.98 s combined). The standalone unknown-recovery guide example compiled
  and ran. Checked 94 local documentation link destinations, none missing.
- These descriptors are read-scoped evidence, not live reflected properties.
  Candidate ranking is consumer-supplied and opt-in; no coordinated typed
  promotion, direct/inline population aggregation or serialized metadata
  capture is claimed. No full current regression, Release, macOS or optional
  adapter matrix was run. Real clang-format was unavailable; `git diff --check`
  passed. The previous full-suite 45-second target remains unverified here.


## Runtime-owned values and promotion (2026-11-27)

Implementation `7f97be9`, directly extending `e4fb7cb`. Observed a compile-red
for the missing runtime holder and a behavioral red for a candidate that had
no attached typed value. Final GCC 14.2 Debug CMake build had no reported
warnings; all eight selected CTest entries passed in 0.05 s serial:
`semantic_defaults`, `graph`, `unknown`, `unknown_definitions`,
`editor_transactions`, `runtime_classes`, `unknown_framed`, `runtime_values`.
The tracking provider checked matched size/alignment and outstanding allocation
counts on failure. Clang 17 `-O1 -g -fsanitize=address,undefined
-fno-omit-frame-pointer` with `ASAN_OPTIONS=detect_leaks=1` passed the three
changed behavioral executables (`runtime_values`, `unknown_definitions`,
`unknown_framed`). Both standalone documentation examples compiled and ran;
165 local Markdown file/heading links resolved. `git diff --check` passed.
No default format encoding or existing serialized fixture was changed.
Existing tests were extended, not removed. This was a focused run, not a full Debug/Release, optional SDK,
independent consumer CMake or native macOS regression. Actual clang-format
was unavailable; formatting was kept consistent manually.

## Authoritative runtime layouts (2026-11-27)

Implementation `80f123c`, based on `a83779c`. The new acceptance test was
written first; compilation failed against the original headers for the missing
`CRuntimeDefinedClass` and `CRuntimeDefined` APIs. The first native runtime
layout implementation passed the separate producer/consumer test; the expanded
test then failed on the absent metadata storage marker (`found`) before the
marker was implemented. Final GCC 14.2 Debug focused run: 13/13 CTest entries,
0.10 seconds serial execution (excluding build). Clang 17 ASan/UBSan with leak
detection: both producer and consumer passed. Independently compiled and ran
the new guide's complete example with Clang C++20. All 172 checked local
documentation link paths existed. No warnings reported in the final targeted
builds. `git diff --check` passed. No real clang-format binary available; full
regression, optional adapters, full optimized and macOS configurations not
rerun. Existing default-format fixtures unchanged. This is not a claim of
completed inferred-property reflection, JavaScript schemas or dispatch.

## Authoritative runtime method dispatch (2026-11-27)

Implementation `5219ed7`, directly extending `b9314d0`. Wrote the runtime
method acceptance test before implementation and observed compile-red for the
absent opt-in/implementation/dispatch APIs. The first dispatch test then passed.
Expanded it for required binding and metadata inspection (compile-red for the
missing required flag/query), then for explicit optional native fallback
(compile-red for the missing implementation query). Each passed after the
corresponding implementation. The existing separate-process runtime layout test
now selects native virtual behavior through registered implementations instead
of branching on logical class name; strict and unknown fallback, authoritative
reread, aliases and all three default-format byte re-exports still pass.

Final focused GCC 14.2 Debug: **9/9** CTest entries, 0.07 seconds excluding
compilation (`runtime_dispatch`, `methods`, `semantic_defaults`, `scripting`,
`scripting_extensions`, `metadata`, `name_validation`, `runtime_classes`,
`runtime_layouts`). Separate optional Duktape 2.7 Debian ABI configuration:
**1/1**, 0.01 seconds, including two host-registered runtime classes using
actual JavaScript behavior on the same compiled bridge, read-only receivers,
invalid values, script exceptions and checked engine/session expiry. Clang 17
ASan/UBSan with leak detection passed the new dispatch suite (before final
whitespace-only test formatting); the complete documentation example compiled
and executed with Clang C++20. No warnings reported in the final focused
builds, sanitizer build or example. All 72 checked local links/headings in the
revised guides resolved. `git diff --check` passed. Existing format encodings
and fixtures unchanged. This is focused verification, not a full regression,
Release, native macOS, independent-consumer or GUI SDK run. Actual clang-format
was unavailable. The optional adapter source is unchanged: JavaScript class
schemas and persistent function handles are not yet implemented.

## Engine-neutral script class declarations (2026-11-27)

Implementation `9284e20`, directly extending `7ef313c`. The first
engine-free acceptance test was written before the declaration header/API
existed and failed to compile; it passed after the new host-policy interface
was implemented. The actual JavaScript declaration test was separately
compile-red for absent generic host-call and callable-query adapter APIs,
then green. The extended independent-process suite covers required and
custom metadata, type/default validation, duplicates, unexposed native bases
and types, callable resolution, inheritance, checked session expiry, strict
missing-definition failure, exact opaque Text replay, and authoritative
on-demand reconstruction and byte replay through Text/Binary/Wire.

Final GCC 14.2 Debug: **7/7** focused CTest entries passed (0.15 seconds
excluding compilation): script_class_declarations, runtime_dispatch,
runtime_classes, runtime_layouts, scripting, scripting_extensions and
Duktape 2.7 (optional Debian ABI build). No warnings reported in the final
focused rebuild. The declaration executable has no JS engine dependency
(ldd); the Clang 17 ASan/UBSan independent producer/consumer run likewise
linked no JS engine and passed with leak detection. An initial Clang run
exposed a test fixture portability issue (single nested Array brace
initialization); explicit Value wrapping corrected the fixture and the
final producer and consumer both passed. The Clang ASan/UBSan Duktape
adapter acceptance executable also passed with leak detection; the external
Duktape shared library itself is not sanitizer-instrumented. The actual
JavaScript test covers separate class layouts, native virtual calls,
invalid definitions, unknown host calls and checked engine expiry.

No existing default encodings or golden fixtures changed. The examples in
the scripting guide are excerpts of the tested host/adapter integration.
This is focused verification, not a full regression, Release, native macOS,
independent package-consumer or GUI SDK run. Actual clang-format remains
unavailable in this environment. Engine-owned function handles, arbitrary
script object-literal marshaling and general reentrancy remain outstanding.

## ALife runtime behavior and recovery integration (2026-11-27)

Implementation `9a51d46` extends `3298dd4`. The independent-process
`examples/alife/runtime_acceptance.cmake` was written first and ran against
an unchanged engine-free baseline: red at `--runtime behavior-test` (unknown
command). The new command and provider then passed controlled virtual movement,
metadata, defaults, editor undo/redo/reset, invalid-edit rejection, and actual
newborn logical-class/default tests. The first integrated run reached its
last negative CLI cases but failed an overly specific expected diagnostic;
the assertion was corrected to the existing integer parser's actual error.
Expanded coverage verifies mixed populations, strict missing-definition
rejection, class-wide candidate promotion, disallowed unknown names, exact
Text recovery replay, and deterministic 5+7 versus 12 generation continuation
through Text, Binary and Wire. Actual Duktape behavior and resumed checkpoints
match engine-free runtime behavior in canonical exports.

Final GCC 14.2 Debug engine-free: **2/2 ALife CTest entries passed**, original
`lo6rs_alife_acceptance` (18.48 s, including unchanged golden fixtures and
400+100 versus 500 generation replay) and new `lo6rs_alife_runtime_acceptance`
(3.04 s), 21.52 s total. GCC 14.2 Debug with optional Duktape 2.7 Debian ABI
and `-O0 -g0`: **1/1** new runtime acceptance, 3.68 s. Clang 17 Debug
ASan/UBSan (`-O0 -g0`, frame pointers, leak detection and UBSan halt on error):
**1/1** engine-free runtime acceptance, 9.91 s. No compiler warnings reported
in the final three builds. `ldd` on the default ALife executable shows no JS
engine dependency. The core headers, adapter source in `src/`, and committed
sample files are unchanged. `git diff --check` passed. No full repository
regression, Release, native macOS, actual GUI SDK or independent package tests
were rerun. Actual clang-format remains unavailable. ALife uses a command-scoped
provider and host-originated declaration records; arbitrary script-file loading,
long-lived session scaling and runtime-owned resource retention are not yet
integrated in the application. Recovery is explicitly Text-only and non-simulating.

## Project-owner synchronization and native macOS regression (2026-11-27)

The project owner supplied a complete bundle at `3f6c387`, directly
fast-forwarding `fbe9d8b` through `9230fbf` (corrected C++ logo and added
editable GIMP XCF artwork) and `3f6c387` (17-file real clang-format pass).
Both original commits and artwork are retained. The supplied terminal log
records a clean native macOS Debug build with two build jobs and a serial
CTest run: **149/149 passed in 145.35 s**, with no compiler warnings in the
log. The clean build plus test phase took 7m 11s (16:09:27–16:16:38 PST);
subsequent `make all` finished at 16:16:43. The transcript does not print
the compiler version or full CMake cache, so these are not independently
verified here. The configured inventory contains no Duktape or ncurses
adapter acceptance entries.

The original ALife acceptance passed in 32.18 s, runtime ALife acceptance
in 5.88 s, formatting tools in 16.78 s, independent source consumer in
12.44 s and installed consumer in 6.34 s. These five entries total 73.62 s
of the serial run. The 45-second objective remains unmet; this is a new
149-entry inventory, not a like-for-like comparison with the earlier
135-entry Mac run. No tests were removed or parallelized to obtain this
result. This is owner-supplied evidence, not a new execution on the Linux
development host. Optional adapters, Release and other native platform
matrices are not established by this log.

## Merge-friendly polymorphic persistence checkpoint (2026-11-27)

From `7acd942`, independent tree and graph fixtures drove the new `MergeText` framing and core I/O APIs. Initial reds: missing tree APIs/count-free format, unsupported Binary/Wire self-describing tree, native-code enum bytes instead of the named choice, old ALife level lacking a polymorphic header, and a count-free graph envelope not implemented. These contracts now pass. The two new CTest executables verify hand-authored bytes, heterogeneous classes, nested and empty collections, nonseekable tree reads, malformed/denied/unknown inputs, tree identity rejection, typed graph aliases and weak/raw cycles, forward references, conflicting/duplicate/missing IDs, localized edits, weak snapshot lifetime, allocation of non-reused IDs, staged byte limits, opaque first definitions, and unknown-class promotion/re-export. Named enum and packed enum tests use different native representations in the writer and reader descriptors.

GCC 14.2 Debug, no JS engine: 14 selected CTest entries passed (new tree and graph tests, static enum, semantic defaults, formats, graphs, graph rollback, serialization limits, unknown definitions, independent framed binary recovery, address identity, original ALife, ALife tree/migration, ALife runtime). Seven including the ALife tests took 18.88 s; the other seven 0.05 s, excluding build. The additional no-op independent-process save comparison in the ALife tree test passed (0.71 s for that suite). Both new tests passed with Clang 17 ASan/UBSan and leak detection. No warnings were reported in the selected GCC builds. `ldd` confirms engine-free ALife links no JavaScript runtime. Both frozen legacy file checksums match; all six normal assets regenerated, original 400+100 versus 500 replay and runtime missing-definition recovery passed. `git diff --check` passed. The full regression suite, optional JS/GUI adapter builds, native macOS, release matrix and actual clang-format were not rerun. The global default Text-tag switch is deliberately incomplete, and unknown-class tree recovery remains outstanding; see `text-format-revision.md`.

## Tree-only merge requirement and write-time graph identities (2026-11-27)

From `c93f7e1`, changed the requirements to scope ordinary text merging to
identity-free trees. The new ALife CLI acceptance test ran against the previous
checkpoint and failed with `Normal graph write retained input identities instead
of assigning address-derived tokens`: canonical sequential input was replayed
as an ordinary address32 save. Removed the weak identity snapshot API and all
ALife history bookkeeping. The same test now passes and compares reconstructed
canonical state rather than requiring identical graph bytes. The graph unit
test computes expected tokens from current live addresses on two successive
writes, checks shared aliases, and verifies removed objects expire. Explicit
original-graph export still preserves opaque references and their IDs. The
new tree assertions compare independent property-edit and insertion outputs
against exact localized changes and read/re-export their manually combined
text (not an invocation of a three-way merge tool).

GCC 14.2 Debug, engine-free: eight selected CTest entries passed (MergeText
tree and graph, address identity, framed unknown recovery, graph, and all three
ALife acceptance suites). No reported compiler warnings. The three ALife
suites check the existing levels and canonical save states, generation replay,
explicit migration and unknown runtime recovery. No normal or legacy fixtures
were changed: old graph tokens are valid input lookup keys. `git diff --check`
passed. No full regression, sanitizer, optional adapter, Release, native
32-bit or macOS rerun; real clang-format was unavailable. The historical
verification above records the superseded no-op graph byte-equality contract,
not a current requirement. The address32 encoding remains unchanged (native
32-bit candidate, XOR-folded candidate on wider platforms, collision probing).

## Explicit legacy codec and external-format acceptance direction (2026-11-27)

Starting from `2106e61`, a prospective default-format regression failed at
`f.id == "text" && f.sequence_has_item && f.tree_class_read && f.m_pInlineGraph`.
Inspection revealed remaining counted-format fixtures, including layout and
opaque graph contracts. Rather than switch the global default before those
contracts migrate, this slice isolates the old grammar under the opt-in
`CLegacyText` tag. A second red build failed because `CLegacyText` was not
declared. The green test verifies its distinct descriptor, counted vector bytes
and round-trip, truncated input and rejection of a count-free sample. Existing
`CText` is temporarily a compatibility wrapper; the lexical framing capability
checks compare against the legacy implementation, not that wrapper.

ALife selects the explicit legacy codec for migration and the revised codec for
normal operations and the default editor. The new integrated check confirms
that editor-created opaque data uses the save-format ID and can be undone.
No normal or frozen legacy sample data was modified.

GCC 14.2.0 Debug, CMake, engine-free (`LO6RS_WITH_DUKTAPE=OFF`): the two
merge-format tests and all three ALife acceptance suites passed, 5/5 in
19.11 seconds excluding compilation. The ordinary and runtime integration
suites and frozen Maze migration remained green. `ldd` showed no JS runtime.
The prospective global Text red remains an open requirement; it is not part of
the passing suite. No full regression, optimized build, sanitizer, native
macOS, optional adapter or actual clang-format run was performed. External
source findings are documented separately; no external-format codec or
upstream runtime verification is claimed.

A further five focused regression entries passed in 0.02 seconds: built-in
formats, legacy unknown-field and lexical-layout preservation, address
identity, independent framed binary recovery, and configurable editor formats.
Total selected CTest entries: 10/10. No warnings appeared in these build logs.
`git diff --check` passed.

## Revised Text becomes the ordinary default (2026-11-27)

Starting from `560ff27`, the regression requiring default `CText` to provide
count-free sequences, class-aware tree I/O, inline graph framing and named enum
persistence failed before implementation, then passed. `CText` now names the
revised codec (`text`); `MergeText` is a source alias, not a distinct tag.
The default tuple is Text/Binary/Wire; explicitly configured LegacyText keeps
its counted grammar and legacy layout contract. No automatic format detection.
ALife's original obsolete assertion excluding Text caught the transition and
was replaced with tests of the new default capabilities and unique identity.
Old table/lexical-layout fixtures are explicitly legacy; ordinary graph,
resource, editor, localization and scene fixtures exercise revised Text.
Full enclosing named-field layout preservation remains a LegacyText capability;
new Text preserves opaque values/key spellings but not exact surrounding layout.

GCC 14.2 Debug, CMake, no JavaScript engine: 59 distinct selected CTest entries
passed after rebuild (three format/tree/graph tests; three ALife suites; nine
graph, unknown, localization, resource, editor and independent-framing tests;
44 additional entries including scene, object, recovery, rollback, runtime,
metadata, split-TU and 34 PMR cases). The final three ALife suites passed in
18.34 s before adding an actual Git merge check; the expanded tree suite then
passed in 1.11 s. Git merged two independently edited ALife level documents
produced by reflection, compared identical to the sequential edits, and the
merged document reconstructed and reserialized identically. This is a
characterization test of the existing grammar, not a forced red. The original
unit tree edit/insertion combined-output coverage remains. Git is test-only;
if unavailable, the actual merge check is explicitly skipped. No frozen or
normal sample assets were changed. The extended batch passed 44/44 in 0.28 s.
`git diff --check` passed; no compiler warnings were reported in selected builds.
Full Debug/Release, installed/source consumer, sanitizer, native macOS and
optional-adapter verification remain outstanding. Upstream Git pin/checkout
failed (network/DNS unavailable); no exact external format compatibility is
claimed. All existing review questions remain pending.

## Context-dependent collection prefixes (2026-11-27)

From `ab4655c`, the new independent binary fixture built and failed at
`bytes == expected` before the core hooks were implemented (after adding the
required unknown-placeholder factory to the test type). With contextual item
prefix hooks the test passed. Expanded fixtures independently assemble expected
binary bytes and count-free labelled text, exercise ordinary reflected and raw
collection paths, child field scopes, nested depth and item ordinal, a profile
alias, known-class binary graph reconstruction, wrong labels, truncation at
every binary byte boundary, collection limits, staged tree output and read
rollback. These are synthetic grammar fixtures, not external compatibility.

GCC 14.2.0 Debug, CMake, engine-free: 10/10 rebuilt selected CTest entries passed
in 17.85 seconds (contextual prefixes, formats, limits, compatibility profiles,
polymorphic tree, inline graph, independent framed recovery and all three ALife
suites). `ldd` found no JavaScript runtime for ALife. No compiler warnings in
selected logs, `git diff --check` passed. No real clang-format available. The
custom text fixture is known-schema/tree-only and the custom binary graph is
known-schema; contextual unknown graph scanning itself is not independently
verified. Full verification, macOS, sanitizers, optional adapters, authentic
external fixtures and the remaining structural extensions remain outstanding.

## Bounded multi-root tree sections (2026-11-27)

The new `tree_sections.cpp` contract initially failed compilation because
`encode_tree_section` / `read_tree_section` did not exist. The implementation
reuses single-root tree traversal with aggregate byte and object limits,
checks parser/writer progress, preserves the following payload on nonseekable
streams, rejects truncation/null roots/aliases/incompatible roots, and allows
an empty forest. The synthetic mixed-format example uses a little-endian
length prefix and Text metadata, not actual external-format bytes. Text, Binary
and Wire acceptance, including exact boundary rejection and round-trip
comparison to standalone roots, passed. ALife's integrated test now also
reconstructs an independent level and bookmark from a bounded metadata section
and compares the following binary bytes and original semantic state.

GCC 14.2 Debug, CMake, engine-free: 11/11 rebuilt selected CTest entries
passed in 18.59 seconds: tree sections, contextual sequence, formats, limits,
compatibility, polymorphic tree, inline graph, framed recovery and all three
ALife suites. No compiler warnings in the selected build log; `git diff
--check` passed. Full release verification remains outstanding, as do authentic
external-format fixtures and the remaining structural/recovery/property work.

## Contextual collection counts and implied tree class headers (2026-11-27)

From `770d071`, the new independent `ContextualCount` fixture built and
failed at `counted_out.str() == expected` before implementation, then passed
with paired contextual sequence-opening hooks in both reflected and raw
collection paths. It independently assembles the expected bytes, checks
nested depth, property-specific labels, historical aliases, truncation,
excessive counts, rollback and known-schema binary graph reconstruction.
The existing contextual item-prefix tests remain intact. Graph tables and
string lengths retain their independent ordinary framing.

The independent `ImpliedClass` fixture subsequently built and failed at
`header_out.str() == expected` before the contextual tree header hooks were
implemented, then passed. It exercises an implied declared class, explicit
subclass, null shared and borrowed values, embedded objects, historical
aliases, denied/incompatible classes, invalid markers, truncation and staged
output rejection for non-null borrowed references. The core retains ordinary
resolution and construction; the hooks are tree-only and do not change graph
class framing. Internal tree callback signatures now carry declared class/root
information; these are not public entry points. Both fixtures are synthetic,
not authenticated external formats.

GCC 14.2.0 Debug, CMake, engine-free: 11/11 freshly rebuilt selected CTest
entries passed in 18.46 seconds (compatibility, built-in formats, serialization
limits, tree sections, contextual sequences/headers, polymorphic trees,
inline graphs, independent framed recovery, and all three ALife suites).
No compiler warnings in the selected build logs; `ldd` found no JavaScript
engine dependency for ALife; `git diff --check` passed. No real clang-format
available. No ALife asset or behavior changes in this slice. Full regression,
optimized, sanitizer, optional-adapter and native macOS verification are
outstanding, as are authentic external fixtures, parameterized construction,
specialized bodies, contextual graph headers and nested unknown-tree recovery.
R01–R03 remain pending; no new owner policy approval was inferred.

## Parameterized tree construction (2026-11-27)

The independent ParameterizedTree fixture initially failed at `out.str() ==
expected` (CTest exit 8), then passed with the three paired construction-header
hooks. Coverage includes constructor parameters, staged embedded values, nulls,
authorization, incompatible and null factory results, a missing runtime bridge,
invalid properties, byte budgets, truncation and cleanup. ALife's independent
header profile stores non-default dimensions outside its ordinary property body.
The final selected GCC 14.2 Debug engine-free run passed 13/13 entries in 18.62 s,
including all three ALife suites. No compiler warnings in the selected logs.
These are synthetic fixtures, not authenticated external-format compatibility.
Full release, native macOS, sanitizer and optional adapter checks remain open.

## Specialized tree body framing (2026-11-27)

From `21ae5ec`, the synthetic SpecializedTree exact-byte fixture compiled and
failed at `out.str() == expected` (CTest exit 8) before paired body hooks were
connected to tree traversal. The green fixture and subsequent expanded tests
passed. Coverage includes raw bytes before the ordinary reflected fields and a
trailer after them, nested owned/embedded values, nulls, all truncated prefixes,
invalid trailer and payload, aggregate byte budgets, mandatory single-use
reflected continuation, swallowed duplicate and semantic-validation errors,
failed output staging, reconstruction cleanup and bounded multi-root sections.
ALife's independent asset-header format additionally stores a redundant raw
occupancy preview sized from constructor dimensions and checks it against
reflected terrain, including independent expected bytes and corrupted preview
rejection. The normal persistence format and gameplay are unchanged.

GCC 14.2 Debug, CMake, engine-free: 11/11 rebuilt selected CTest entries passed
in 18.45 seconds (formats, limits, tree sections, parameterized/specialized
trees, contextual sequence, polymorphic tree, inline graph, framed recovery,
and all three ALife suites). No warnings in selected build logs; `ldd` found
no JavaScript engine dependency for ALife; `git diff --check` passed. No real
clang-format available. These are independent synthetic contracts, not an
external-format reader/writer or a first-class image property. Arbitrary
body replacement/interleaving, graph extensions, nested unknown tree recovery,
associative and dynamic properties, and full release verification remain open.
R01–R03 are pending; no new owner policy approval inferred.

## Initial owning-tree unknown-class recovery (2026-11-28)

From `2ae9df3`, extended `tests/merge_text.cpp` and rebuilt before changing
implementation. The new explicit-preserve read failed with `unknown or
rejected tree class: Missing` (exit 1). After adding compatible native
placeholder construction and same-format re-export, the executable passed.
Expanded coverage includes a historical profile resolving the unchanged
re-export to an authoritative class, strict rejection, symmetric allowlists,
truncation, wrong known class, wrong output format, consistent bases across
multiple roots, order-dependent narrowing rejection with an explicit hint
workaround, root hints, missing factories and a configured named-field custom
body format that accepts known classes but rejects unresolved ones. ALife
exercises a missing Maze wall, preserving native position and opaque wall
properties, re-export, and reconstruction with the authoritative class label;
no unresolved terrain is simulated.

GCC 14.2.0, CMake/Ninja Debug (`-O0 -g0`), engine-free: **10/10** freshly
rebuilt selected CTest entries passed in 18.19 s: formats, unknown classes,
unknown definitions, resource identity, tree sections, parameterized trees,
merge text, and all three ALife acceptance suites. No warnings in selected
build logs; `ldd` showed no JavaScript engine dependency; `git diff --check`
passed. clang-format unavailable. No full release/sanitizer/native Mac/adapter
qualification. The built-in resource-name behavior including Wire is retained.
Whole-tree automatic base narrowing and population inference, first-class maps,
images, intentional dynamic properties and external exact-format verification
remain outstanding. R01–R03 still pending. The separate owner source report
is research evidence, not a verified historical codec or new network/XML scope.

## Repair default Text fuzz corpus (2026-11-28)

Owner bundle HEAD `511e682` (formatting after `4a657cd`): the supplied native
macOS clean build succeeded and CTest passed 154/155 entries, including all
three ALife acceptance suites. Only `lo6rs_serialization_fuzz_smoke` failed
with `valid corpus rejected`. This is owner-reported verification of the
pre-fix revision, not a local macOS run.

Red: a fresh GCC 14.2 Linux Debug build of the same revision reproduced exit
1 and `valid corpus rejected`. The exported seed at index 3 (mode 33) and
its address32 counterpart at index 5 (mode 41) renamed a definition but
not the weak and shared aliases for that same inline graph identity. The
parser correctly rejects inconsistent labels. The correction renames exactly
three occurrences of one typed reference, retains the other known node,
checks that the old malformed seeds fail with the identity-conflict diagnostic,
and requires strict mode to reject the valid recovery seeds. The harness now
reports the rejected valid seed index, mode and underlying exception. No
production code or public serialization contract changed.

Green: GCC 14.2 Linux Debug, CMake/Ninja, freshly rebuilt fuzz smoke, graph,
unknown-class and inline-graph tests: 4/4 CTest entries passed (0.73 s).
Clang 17 Linux Debug independently built and passed the fuzz smoke (0.65 s).
The smoke accepts all 14 original valid seeds after repair; one GCC run
reported 1789 accepted and 9643 rejected inputs (including explicit negative
cases, truncations and deterministic mutations). Repeated runs including
corpus export passed; address32 seed bytes and the accepted/rejected split
can vary. No compiler warnings in these build logs; `git diff --check` passed.
No real clang-format, native macOS post-fix rerun, full CTest rerun, sanitizer
or libFuzzer qualification was performed for this repair. The next feature
milestone remains population-aware tree recovery.

## Shared owning-tree population inference (2026-11-28)

Starting point: owner's complete bundle `43641ae`, including formatting
following `f7e5fbc`; owner confirmed the fuzz repair on macOS (no new full
native test log supplied). Red: freshly built `lo6rs_merge_text_tests` failed
at `first && second && first->m_pUnknownClass && first->m_pUnknownDefinitions`
for two unresolved instances in a bounded forest. Green: extracted the existing
population finalizer into an internal shared implementation and retained
owning objects until tree/section reconstruction completes. Tests cover shared
class identity, absent samples, integer-to-double candidate selection across
known instances, suggestion versus promotion, invalid candidate rejection,
single-root and forest reads, exact re-export and promoted edit/undo. The
required-metadata provider test verifies missing class and property keys.
ALife verifies recovery-only wall HP promotion and the absence of missing
required keys under its optional-only provider. An initial ALife assertion
incorrectly expected required keys and failed; corrected and rebuilt.

GCC 14.2.0, Linux CMake/Ninja Debug (`-g`, C++20), engine-free: **11/11**
selected entries passed in 19.07 s (excluding compilation): fuzz smoke,
unknown definitions, bounded sections, parameterized trees, merge text,
merge graph, framed recovery, all three ALife suites, metadata contract.
No warnings in selected build logs; `ldd` shows no JavaScript engine.
`git diff --check` passed. No clang-format executable, complete regression,
sanitizer, optimized, optional adapter or native Mac run for this slice.
Tree population collection is limited to owning objects reconstructed through
ordinary traversal; embedded values, opaque nested objects, automatic
whole-tree base narrowing, ordinary inferred-property reflection and the
external-format acceptance workstream remain open. No research observations
were changed and no pending design-review question was implicitly approved.

## Structural tree discovery and embedded population aggregation (2026-11-28)

Starting point `f1628aa`. Red 1: `lo6rs_merge_text_tests` failed at the
shared definitions check for a directly embedded Leaf and a sequence/optional
Leaf. Green: collect the final native inline values through selected ordinary
properties rather than scratch objects, in both graph and tree finalization.
Red 2: the unhinted broad-root/narrow-child forest failed with
`incompatible or rejected unknown tree class: Missing`. Green: capture
bounded root bytes, scan declared fields and narrow unresolved populations
using a worklist, then replay through the usual factories. Tests cover
root-order independence, iterative inherited constraints, sibling conflicts,
explicit incompatible hints, unknown loader called once per name, untouched
opaque nested values, nonseekable following bytes, byte limits, known-class
profile omissions, legacy graph and inline graph embedded populations,
absent values, mixed owning/inline inference, copied values, typed edits and
undo. ALife's integrated acceptance combines embedded original Level and
owned running Level with different samples of one unknown rating.

GCC 14.2.0 Linux CMake/Ninja Debug (`-g`, C++20), engine-free: **14/14**
selected freshly rebuilt CTest entries passed (19.21 s excluding compilation):
fuzz smoke, unknown classes, serialization limits, unknown inference, unknown
definitions, tree sections, parameterized trees, merge text, merge graph,
framed recovery, three ALife suites and metadata contract. Independent fuzz
smoke: 1788 accepted/9644 rejected on one run. No warnings in selected build
log. `git diff --check` passed. No clang-format available. Full candidate
qualification remains outstanding. The structural scan applies only to
capable named-field formats with ordinary class/collection framing and no
specialized body/constructor; direct `read_object`, arbitrary adapter
destinations, opaque nested data and ordinary inferred reflection remain
open. No new external evidence or pending design-review approval.

## Instance-scoped promoted-property reflection (2026-11-28)

Starting from `8ab3133`. Red: `lo6rs_unknown_definitions_tests` failed at
`fields.size() == 2` before the reflected-property view. Green: native and
present promoted values share instance-level discovery, typed editor and
engine-neutral script access. Tests check exact field names, metadata evidence,
known and inferred fields, copied values, read-only/expired views, invalid
assignment, raw-edit invalidation, collection edits and undo. ALife exercises
ordinary quoted-key wall HP editing and exact recovery re-export after undo.
GCC 14.2 Linux Debug, engine-free: **14/14** selected rebuilt CTest entries
passed (20.03 s); after adding the stream prompt, the freshly rebuilt unknown
definitions test also passed. The selected set covered fuzz smoke, editor
scalar/presentation/collection/transaction, scripting and scripting extensions,
unknown definitions, runtime classes, merge text/graph and three ALife tests.
Duktape 2.7 and ncursesw 6 Debian runtime ABI opt-ins: initial Duktape test red
for explicit typed access; then Duktape tests passed with real JS, read-only
views and method-name collision coverage. Both real ncurses PTY tests passed
after repairing the remaining old counted-Text collection command in the
optional fixture. Final selected adapter run **3/3**, 1.55 s. Qt/ImGui SDKs
not verified. No default encoding changed. No full candidate qualification
or pending policy approval. `git diff --check` passed.

## Transactional direct-object population recovery (2026-11-28)

Starting from `1d81f3f`. Red: the new direct-object case in
`lo6rs_merge_text_tests` lacked shared definitions for embedded samples.
Green: move the common population finalizer into the serialization path;
finalize once inside the direct object's assignment/rollback transaction and
once per larger tree or graph. A throwing candidate policy restores the
previous native values, opaque bytes and prior promoted interpretation.
GCC 14.2 Linux Debug, engine-free: **16/16** freshly rebuilt selected CTest
entries passed (20.38 s), including fuzz smoke, formats, unknown fields,
classes, inference, definitions, framed recovery, limits, graph rollback,
tree sections, merge text/graph, all three ALife suites and metadata contract.
No default format encoding change. Independent raw codec calls and external
reference populations are not implicitly aggregated. `git diff --check` passed.

## Associative properties (2026-11-28)

Starting from `20c4e7d`. Red: the dedicated associative test failed to compile
before codecs/descriptors existed; additional red cases exposed missing map
participation in graph/tree class discovery, and missing transactional key rename.
Green: reflected and raw map codecs, duplicate/invalid entry rejection, deterministic
hash order, editor and script conversion, shared graph references, embedded
population inference, PMR destination preservation and ALife resource counts.
GCC 14.2 Linux Debug engine-free: expanded selected suite **47/47** (16.30 s),
then after key rename **5/5** (16.15 s), including the associative test, fuzz
smoke and all three ALife suites. No claim of native macOS or full post-map suite.
The pre-map committed recovery baseline was **155/155** (61.08 s).

## Owned images and bounded byte buffers (2026-11-28)

Starting from `de0b181`. Red: dedicated image test failed to compile before
`CImage`/`CByteBuffer` descriptors existed. Green: padded multi-byte rows,
indexed palette bounds, RGB565/RGB/RGBA, exact Binary blob bytes, malformed
hex, every truncated prefix, byte budgets, tree/graph roundtrip and editor
replacement/undo. The first expanded run exposed a test-harness mistake:
LegacyText does not support self-describing trees; use direct reflected I/O
for that codec. The test filter also selected an unbuilt editor-format test.
After correcting both, GCC 14.2 Linux Debug engine-free **12/12** selected
entries passed (15.74 s), including fuzz smoke, map, metadata, format,
scripting, tree/graph and all ALife suites. No historical image bytes claimed.

### Geometry and owned C strings (2026-11-28)

New geometric_values fixture failed to compile before implementation, then
passed. Final freshly rebuilt selected Linux GCC Debug run: 8/8, 15.73 s,
including serialization fuzz smoke, images, geometric values, scripting,
editor collections and all three ALife acceptance suites. Native macOS and
full release qualification not performed.

### Intentional title-mode dynamic properties (2026-11-28)

Dedicated test failed to compile before implementation, then passed. Expanded
fresh GCC Debug 14/14 (15.50 s), including fuzz, maps, images, geometry,
reflection/editor/script, graph rollback, runtime classes and four ALife suites.
Added a disabled-title ignore test (red then green), opaque preservation and
failed dynamic owning-cycle cleanup; dedicated test passed again. No exact
external fixture or full release qualification performed.

### Inferred metadata evidence (2026-11-28)

Metadata-contract red compilation before capture API and before projection API;
both green on Linux GCC Debug. Expanded test covers class-qualified tree/graph
capture, valid and invalid required keys, empty optional value, duplicate and
unknown raw bytes, independent custom value codec, read-only projection,
consumer failure and budget rollback. Dedicated test passed; no claim of
historical format verification.

The subsequent selected metadata regression run passed 10/10 in 15.72 s,
including the four ALife acceptance suites and fuzz smoke.

### Independent sectioned graph and runtime turnover (2026-11-28)

Sectioned graph test failed to compile before the extension API, then passed
with an independently specified binary layout, custom IDs, cycles, aliases,
limits, original export provenance and malformed/truncated input rejection.
ALife behavior-test first failed with `tracked creature remained after death`,
then passed after correcting world tracking. It exercises 128 birth/death
waves (256 generations, at least 384 creatures), both runtime definitions,
weak expiration and exact named prototype retention counts. Fresh GCC 14.2
Linux engine-free Debug selected regression: 12/12, 20.06 s, including graph
rollback, identity, unknown recovery, fuzz smoke and all four ALife suites.

### Further Gate B/C structural and recovery fixtures (2026-11-28)

Independent staged graph constructor/body and per-field payload framing,
file-local resource-name dictionaries, revised Text opaque layout capture,
and framed staged-graph recovery with document-context checking have focused
red/green fixtures. The final freshly rebuilt GCC 14.2 Linux engine-free Debug
selection passed 12/12 in 15.77 s (CTest parallel 2), including graph rollback,
unknown-class recovery, inline graph, serialization fuzz smoke and all four
ALife acceptance suites. This is not a full-suite or historical-format
qualification. The explicit unknown placeholder macros remain unchanged;
owner concern and proposed automatic concrete-base factory review are R04.

### Generated native bridge and descriptive method policies (2026-11-28)

The generated bridge fixture failed to compile before bridge generation was
implemented, then passed. The first engine-free GCC Debug integration selection
passed 10/10 (20.00 s); an expanded generated bridge fixture also passed with
Clang. All four ALife suites and ordinary example acceptance tests passed in
the pre-enum integration run. Three original negative compile cases checked
final methods, reference signatures and incomplete abstract contracts.

After the owner's enum clarification, the fixture failed to compile before
`RuntimeOverride` was defined. The final policy names are `required` and
`fallback_allowed`; invalid enum values and raw Boolean arguments each have
negative compile tests. A GCC 14.2 Linux Debug focused run passed 14/14
(25.78 s, CTest parallel 2), including both policy rejections, all four ALife
suites, fuzz smoke, generated bridges, runtime dispatch, split-TU recovery
and the new allocation-failure sweep. The sweep exercised 179 injected
provider allocation failures across five codecs, preserving the destination
and outstanding tracked allocation count after each failure. The current
full CTest inventory is 168; no full new run, native macOS or release
qualification is claimed. The generated bridge implementation does not yet
restore unconditional build-time enforcement for unsupported native pointer
targets, and inherited effective method lists require explicit composition.
A final targeted rebuild and rerun of runtime dispatch, split-TU recovery
and generated-placeholder linking passed 3/3 after adding unused-parameter
annotations to the generated-method test and rebuilding the link fixture.

### Bare X-macro tokens and typed override registration (2026-11-28)

Starting at `7d033b6`, the changed generated-bridge fixture failed to compile
with bare policy tokens before implementation. The registration expansion
now qualifies `RuntimeOverride`; two-stage token-paste dispatch generates a
required override without the unknown fallback body and a fallback-allowed
override with the binding-presence check. Both policy aliases are tested.
A disposable prefix-only version of the old conditional expansion failed the
new unknown-only fallback static assertion, confirming the structural test.
The direct enum-valued registration test failed compilation before adding
`CClassInfo::markRuntimeExtensible(name, RuntimeOverride)`; invalid enum
values then reject without changing the descriptor. The old Boolean overload
forwards to the typed API. No default encoding or method key changed.

Intermediate GCC 14.2 Linux Debug bridge-contract run: 9/9 (8.25 s), including
five negative compile cases. The macro-only integration run passed 13/13
(20.09 s), including graph/tree recovery, fuzz, allocation-failure sweep and
four ALife suites. After the typed API and final structural fixture changes,
the freshly rebuilt GCC 14.2 engine-free Debug selection passed 15/15
(28.92 s, serial CTest), including runtime dispatch, generated bridges,
placeholder linking, split-TU recovery, all five negative compile tests,
serialization fuzz smoke, all four ALife suites and owned-value failure
injection. Clang 17 separately compiled and ran the final generated-bridge
and runtime-dispatch fixtures successfully. No compiler warnings were
reported in the final selected builds. The full 168-test suite, exceptional
factory build-time enforcement and broader release-gate evidence remain
outstanding; no platform/adapter or historical-format qualification is claimed.


### Inherited native bridges and Gates A–D integration (2026-11-28)

Implementation checkpoint `baa6943`, descending from `f95075a`.
Red tests demonstrated the missing header-visible inheritance contract, an
incorrectly accepted unconstructible automatic native bridge, a derived
ordinary descriptor shadowing an inherited dispatch key (exit 8), and an
incorrectly accepted final class's inheritable method list. Green tests cover
both generated bridge families across translation units, inherited-only and
additional derived methods, most-derived qualified native fallback, descriptor
identity, rejected shadowing, incompatible native types and promised custom
factory linkage. The intermediate focused GCC run passed 8/8 (18.60 s).

Final fresh Linux GCC 14.2 C++20 Debug engine-free build (`-O0 -g0`, three
parallel build jobs) succeeded without reported compiler warnings. Full CTest
passed **172/172**, zero failures, 100.37 s (`ctest --test-dir build
--output-on-failure -j3`). Includes the source and installed consumer, fuzz
smoke, four ALife suites, native/generated/runtime reflection, recovery,
allocation, format and negative compile/link contracts. Direct owned-value
failure sweep passed 179 injected allocation failures across five codecs.
The engine-free ALife executable had no JavaScript-engine linkage.

Separate Debug adapter build enabled Duktape and ncurses using the existing
Linux Debian ABI options: Duktape and both ncurses PTY tests passed 3/3
(1.87 s); ALife with Duktape enabled passed 4/4 (20.29 s). Final split-TU
fixture passed independently with Clang 17 and with GCC `-O2 -flto
-ffunction-sections -fdata-sections -Wl,--gc-sections`. The corresponding
optimized negative link test failed as required, specifically for missing
`Base::lo6rs_make_custom_unknown()`; LTO noted serial LTRANS compilation.

The generic Gate A–D executable acceptance and focused API/ownership/provider
and documentation audit are now recorded in `gate-abcd-audit-2026-11-28.md`.
No authenticated external historical compatibility, GUI SDK matrix, native
macOS rerun, full sanitizer or optimized release matrix, final clang-format
normalization or Gate E publication qualification is claimed. R01–R03 remain
pending. The external C.1/C.2/C.5 workstream is still open; the audit does not
waive it or any other agreed requirement.

### Initial Gate E qualification after owner formatting (2026-11-28)

Owner checkpoint `ad79a71` descends from the recorded A–D verification and
is preserved unchanged. Implementation/test checkpoint `1303e09` adds reader
coverage in the serialization harness, not a public grammar or API change.
The added owning-tree seeds were first tested with the original dispatch:
`valid corpus rejected at seed 6 (mode 64): unexpected text delimiter`.
The additional reader modes made the corpus green. Final Clang 17 Linux
`-O0 -g0` smoke: 2,647 accepted and 16,381 rejected inputs, 22 valid seeds,
including strict rejection of unresolved classes and four explicitly rejected
partial second roots (three default formats plus Text recovery). The exact
mutation counts can vary with address-derived graph identity tokens. Both
legacy graph conflict rejection fixtures remain intact. The fuzz fixture
uses generated native bridges, not an explicitly declared placeholder.

A disposable signed-overflow probe compiled with the previous ASan/UBSan
flags reported undefined behavior but exited 0. The same probe with
`-fno-sanitize-recover=undefined` exited 1. The optional libFuzzer target now
sets this flag at compile time; it does not change ordinary consumer flags.
Baseline Clang 17 Linux `-O1 -g0` ASan/UBSan libFuzzer run: 10,000 inputs,
14 s, exit 0 and no sanitizer diagnostics. Intermediate expanded harness:
20,000 inputs, 33 s, exit 0, ASan leak detection and UBSan halt-on-error
explicitly enabled. Both used `-seed=123456 -max_len=16384`. These are
bounded fixture campaigns, not a claim of general hostile-input safety.

GCC 14.2 Linux engine-free Release (`-O2 -DNDEBUG`) freshly built and passed
7/7 selected CTest entries (0.49 s test time): generated bridges, expanded
serialization mutation smoke, serialization limits, graph rollback, bounded
tree sections, sectioned graphs and framed unknown recovery. The smoke took
0.42 s in this selection. This is not the full 172-test matrix. No production
header or wire encoding changed. The 45-second serial goal remains open.

Final fail-fast libFuzzer rebuild at the test checkpoint: Clang 17 Linux
`-O1 -g0`, `-fsanitize=fuzzer,address,undefined`,
`-fno-sanitize-recover=undefined`, `ASAN_OPTIONS=detect_leaks=1`,
`-max_len=16384 -seed=123456 -runs=20000` and 22 fresh valid corpus files.
Completed 20,000 runs in 32 s, exit 0 with no ASan/UBSan/leak diagnostics.
The local Swift Clang 17 runtime archive emitted a GNU linker diagnostic
about `.eh_frame` and omission of `.eh_frame_hdr`; linking and execution
succeeded. This is recorded as a toolchain limitation, not warning-free
qualification. No formatter executable was available for this pass.

The independent installed and source-embedded CMake consumers also passed
2/2 in 27.94 s (GCC 14.2 Release, nested default Release flags, engine-free).
The installed license at `share/licenses/lo6rs/LICENSE` matched the repository
MIT license byte-for-byte. This is a package check, not a completed license
or attribution audit. Across the focused Release and consumer selections,
9 distinct CTest entries passed. Native macOS, full optimized and sanitizer
CTest runs, broader fuzz types/custom codecs, SDK/platform checks, external
historical C.1/C.2/C.5 evidence and final publication/license decisions remain
outstanding. R01–R03 are unchanged and awaiting owner review.

## Recovered branch historical verification (not post-merge evidence)

### Owner review and canonical resource identity (2026-11-27)


From `a876668`, owner decisions R01–R03 are now normative (see release plan).
Two revised tests initially failed at same-name index reinstatement assertions;
then both passed after preserving the canonical name hash entry and staging
replacement entries. The next red test failed at the Binary exact-byte name
comparison. Normal asset codecs now persist canonical names; explicit
`legacy_resource_name_domain` preserves the previous format-selected encoding.
Tests exercise old-name migration, distinct aliases across discovery orders,
zero-count/nonresident revival, duplicate rejection, 100 revival cycles,
exact path spelling, unchanged extent, undo retention and throwing-comparator
rollback. Old dual-name API/storage still exists for migration; class resource
naming is unchanged. ALife exercises new loader data on revived prototype slots.

GCC 14.2 Debug, CMake, engine-free: 11/11 selected entries passed in 18.54 s
(contract.catalog, catalogs, resource properties, class catalog, resource
collections, randomized catalog mutations, resource identity, filesystem
catalog, and all three ALife acceptance suites). Two catalog/identity entries
were rebuilt and rerun after adding the throwing-comparator check: 2/2 passed
in 0.01 s. No compiler warnings in these build logs. ALife `ldd` shows no JS
engine. `git diff --check` passed. No real clang-format available here.

The independent three-level X-macro method-inheritance experiment was red for
local-only override generation and green with composable layers under both
GCC 14.2 and Clang 17 (`-std=c++20 -Wall -Wextra -Wpedantic -Werror`). See
[research](research/automatic-native-derivatives-2026-11-27.md). No Boost
dependency. This does not qualify production derivative generation or
strict/permissive separation. Full regression and release qualification remain
outstanding, including old consumer migration and optional adapters.

## R03 first slice — explicit loader contracts (2026-11-27 Pacific)

TDD: the new strict-only executable failed to link on the original implementation
(`Base::lo6rs_make_unknown` referenced by `UnknownContract<Base*>`). It now
links without an unknown factory and round-trips native and authoritative
runtime-defined classes in Text/Binary/Wire. Split-TU permissive tests exercise
object/tree/forest/graph entry points, and strict loading rejects unresolved
classes and a recovered destination. The explicit missing-placeholder test
still fails linkage as intended. Fresh GCC Debug build, no warnings observed,
CTest 6/6 (23.92 s): strict-only, split unknown, negative missing placeholder,
and all three ALife acceptance suites. ALife `ldd` shows no JS dependency.
Named entry points still use a shared runtime policy implementation; full
recovery code isolation, automatic base enumeration and production derivative
macros are not complete. No external format codec was added. Full regression
and other release qualifications remain pending.

## Reconciled owner decisions and strict loader hardening (2026-11-28)

Merge `7ff3b8c` retains both histories (`4f182a1`, `b531985`) from common
ancestor `2ae9df3`; 21 files conflicted. The later population recovery and
X-macro implementations were retained while canonical resource identities,
revival of tombstoned indices, separate strict/permissive entry points and
recovered research were integrated. Legacy name-domain migration is explicit;
custom resource dictionary hooks receive canonical asset names. Class names
are unaffected. The legacy APIs and shared modal implementation remain for
migration; typed permissive base packs do not yet enumerate the schema
implicitly or establish complete binary isolation.

Regression from recovered tests: graph-origin opaque data could be written as
ordinary tree data (`expected exception: write_nested(opaque_graph.root(),
tree_policy)`). Restoring graph identity provenance and the tree guard made
that test pass. Strict-only consumers link without an exceptional unknown
factory, round-trip native and authoritative runtime-defined classes, including
nested map/optional pointers; explicit unsupported permissive packs still
fail compilation or linkage. The missing custom factory also failed linkage
under GCC `-O2 -DNDEBUG -flto -g0` with the expected undefined reference to
`Base::lo6rs_make_custom_unknown()`.

Follow-up `3f8c500` TDD: direct strict loading into a recovery-only descriptor
without an unresolved name was accepted (test exit 10); reject the descriptor
before consuming any bytes. The same test then passed (exit 0).

Linux GCC 14.2, C++20, Debug `-O0 -g0`, engine-free: final selected CTest
run **20/20 passed (21.90 s, `-j2`)**: strict-only, split-TU unknown,
generated bridges, two negative factory contracts, catalogs, randomized
catalog mutations, resource identity and collections, unknown classes and
framing, merge text/graph, sectioned graph, graph rollback, deterministic
serialization fuzz smoke and all four ALife acceptance suites. The strict
fixture and ALife were rebuilt after the follow-up; some unaffected selected
binaries were built at the merge checkpoint. This is not a clean full 173-entry
regression of the final revision. No fresh sanitizer campaign, full optimized
matrix, optional adapter matrix, macOS run or external oracle was undertaken.
No compatible clang-format was available. Earlier pre-merge evidence remains
historical; no new release qualification or external compatibility claim.

## 2026-11-28 — reconciled full Debug regression and executable documentation audit

Production source `e5eaf4b`, Linux GCC 14.2 C++20 Debug `-O0 -g0`, engine-free,
examples/tests ON, no optional GUI/scripting adapter. Full incremental build
completed with no compiler warning/error found in the build log. All 173
original CTest entries passed, 98.40 s real (`-j2`), including four ALife suites,
scene acceptance, fuzz smoke, independent installed/source consumers and
negative build contracts. This supersedes the earlier selected-only merged
baseline, but does not transfer pre-merge optimized/sanitizer evidence.

The documentation audit adds CMake extraction of 12 complete fenced C++ TUs
in six guides, including a single caller object linked against separate default
and custom providers. All 11 new documentation CTest entries passed (0.04 s)
in a separate matching Ninja Debug configuration; configured total 184. All
published examples' actual C++ source was used. Other fragments are illustrative.
No production library source changed; no single clean combined 184-test run,
optional SDK/engine rerun, native macOS, Windows, 32-bit, full optimized,
sanitizer, formatter or external-format qualification was undertaken.
See [documentation and design audit](documentation-audit-2026-11-28.md).

Baseline obsolete runtime-method example reproduced the compile-time
`automatic native bridge requires a compatible unknown factory; supply a method
list or declare custom bridges` error. Its replacement builds/runs. After final
prose and CRLF-safe extraction updates, all 11 documentation tests passed again
(0.10 s); no generated source needed rebuilding. Relative Markdown link paths
were checked and no missing paths were found.

## Lossless population-inference checkpoint (2026-11-28)

Source commit `1ce962c`, parent `a0713fe`. The first precision regression was
observed red on the unchanged decoder: the population containing `1.25` and
`16777217` suggested binary32 (`float`) instead of binary64 (`double`). The
corrected implementation requires a bounded format-equivalence witness for
all samples, stages exactly the native values that were proved, and keeps
unmatched fields opaque. Text/LegacyText use exact binary-float decimal
witnesses, semantic quoted-string and decimal equivalence, and structural
lexical comparison; ordinary float writing/known-schema reading are unchanged.
Independent formats now explicitly opt in to `candidate_value_equivalent` in
addition to `complete_generic_value`. The framed acceptance fixture verifies
exact byte equivalence, an accepted alternate spelling, rejection of a lossy
spelling, missing-proof gating, and proof veto of even identical bytes. Further
checks cover 64-bit precision boundaries, exact subnormals, signed zero,
nonrepresentable decimal fractions, nested sequences, bounded witnesses,
quoted escapes and coordinated fallback. Existing provider-failure rollback
continues to pass. The consumer-ranked preference order is unchanged.

Verification on this source checkpoint:

- GCC 14.2 C++20 Linux engine-free Debug (`-O0 -g0`), Ninja, two build workers:
  rebuilt 15-test relevant selection. First pass **15/15** (15.79 s). After
  adding the final two fixture refinements, both selected tests passed and
  final **15/15** passed again in **15.28 s** (`ctest -j2`). Includes all four
  ALife suites, unknown class/definition and framed recovery, Text tree/graph,
  associative values, provider-backed runtime values, consumer metadata, the
  runtime-method and unknown-recovery documentation programs, and fuzz smoke.
  No warnings/errors in the successful GCC build logs.
- Expanded deterministic serialization mutation smoke: **19,870** reader
  invocations (2,893 accepted, 16,977 rejected). Candidate inference and
  promotion are enabled in the bounded harness; new valid seeds include
  large integers, high-precision fractions, nested sequences and signed zero.
- Clang 17 Linux libFuzzer with ASan and fail-fast UBSan, leak detection
  enabled, seed `20261128`, `-max_len=4096`, **10,000** runs, 37 seconds,
  exit status 0, no reported sanitizer failure. The existing Clang runtime
  linker diagnostic about `.eh_frame_hdr` recurred; executable linked and ran.

The 184-entry full inventory was not rebuilt/run on this code checkpoint.
The preceding documentation-audit full and documentation runs remain historical
baseline evidence. No native macOS, Windows, SDK/engine adapter, full optimized
or historical-format qualification was performed. A compatible clang-format
was unavailable. No R01–R04, format-compatibility or publication decision changed.

## Scoped resource and retained script callable checkpoint (2026-11-28)

Source checkpoint `c39624c`, descending from `d9407ab` and the reconciled
branch histories. Commits `344c0d4`, `79e647f`, `51a043a`, and `c39624c` add
scoped resource borrows, retained Duktape closures, canonical filesystem
registration and application migration, and ALife retained behavior handles.

TDD: the catalog fixture failed compilation for the missing `borrow` API;
the Duktape fixture failed compilation for missing `retain_global_callable`;
the filesystem fixture failed compilation converting `optional<string>` to
`optional<CName>`. All three subsequently passed. The integrated Duktape test
uses the automatically generated native bridge, verifies rebinding/removal of
globals, actual closure state, finalizer evidence for last-handle root removal,
engine expiry and strict tree reconstruction in all normal formats.

- GCC 14.2 C++20 Linux Debug, `-O0 -g0`, Ninja, two build workers, engine-free:
  18/18 selected CTest entries passed in 15.75 s (`ctest -j2`); nine catalog,
  resource and filesystem tests, all four ALife suites, scene acceptance,
  catalog and ordinary demo round trips (including legacy), and resource
  quick-start documentation test. All selected executable targets rebuilt.
- GCC 14.2 same Debug settings with Duktape 2.7 and ncursesw 6 Debian ABI
  options: 7/7 selected entries passed in 16.58 s (`ctest -j2`), including
  Duktape, both ncurses PTY tests and all four ALife acceptance suites.
- Standalone Clang 17 C++20 Linux `-O1 -g0`, ASan + fail-fast UBSan and
  `ASAN_OPTIONS=detect_leaks=1`: catalog and Duktape tests compiled, linked,
  executed and passed; repeated direct execution also passed. Duktape uses
  the system runtime shared library (not itself sanitizer-instrumented).
- Successful build logs had no reported compiler errors or warnings. No
  full 184-entry rebuild/run, broader optimized matrix, historical format
  validation or additional native macOS/Windows/32-bit/Qt/ImGui qualification
  was performed. No real clang-format executable was available.

The guard's lifetime is bounded by its catalog; arbitrary escaped native raw
references are not checked. The Duktape adapter is for trusted, serialized
owning-thread use: off-thread destruction or failed root cleanup leaves the
root for heap teardown; closure state is not serialized. Ordinary examples
no longer require dual-name asset registration, but shared Name and legacy
alias storage remain. Existing R01–R04 and format semantics are unchanged;
no external format evidence or publication decision was added. The exact
mathematical-decimal vs originating-format round-trip inference policy remains
an open clarification; the existing conservative implementation was retained.

## Cooperative colony: application-driven stabilization (2026-11-28)

Parent checkpoint `dd6dc6d`. Owner requested innovative ALife features as
integrated stress cases while historical external fixtures are unavailable.
Added an opt-in native CooperativeCreature subtype, ordered weak-reference
maps, bounded energy sharing, offspring class preservation and dead-ally
removal. Existing sample schemas and the production library headers are
unchanged. The new acceptance test initially failed to compile (missing
subtype); the first compiled application failed native registration because
Creature's scoped X-list omitted its inherited signature in the descendant.
Migrated the same list to LO6RS_DECLARE_INHERITABLE_METHODS, including a guide
clarification for same-TU inheritance. The small scenario subsequently passed.

Dense test development first mistakenly read a sequential-ID comparison
export through the ordinary address32 reader; the fixture was corrected to
save each codec normally. Fully connected inline Text then exceeded the
128-depth default, followed by the application's 8 MiB byte limit (and an
exploratory 64 MiB allowance). The final test keeps the existing 8 MiB file
limit and the library defaults; ALife explicitly budgets depth as
8 * max_population + 32. It checks atomic rejection under both shallow depth
and dense Text byte constraints. This is a bounded application workaround,
not a correction to Text indentation amplification or a general guarantee
of deep recursion safety. Platform stack sizes remain unqualified.

Final direct engine-free test measured ordinary address32 outputs (bytes):
48 members / 2,256 directed weak edges: Text 3,092,094, Binary 32,423,
Wire 18,987. 140 members / 19,460 edges: Binary 248,715, Wire 156,230.
Address-derived values can vary per execution, so sizes are observations,
not golden byte counts. Each supported case checks every edge against the
world's owning collection, deterministic continuation, expiration after
world destruction and balanced prototype retention. The two-member case
also tests reflected map erase/undo, scalar edit/undo, invalid relationships,
energy transfer, offspring defaults and death despite an external owner.

GCC 14.2 C++20 Linux Debug (`-O0 -g0`), Ninja, rebuilt ALife in both
configurations: all five ALife CTest entries passed engine-free (15.31 s)
and with Duktape/ncurses configuration (15.60 s), two CTest workers each.
The independent CLI demo/create, resume to generation five in Binary and
inspect commands exited successfully. No reported compiler warnings in final
build logs. No full 185-entry engine-free regression, sanitizer/optimized
campaign, native platform or historical format qualification in this slice.
No compatible clang-format was available. No change to agreed R01–R04 or
release scope. Text indentation growth and inherited-list ergonomics are
concrete future stabilization investigations, not new release obligations
by themselves.

## Genetic creatures, branching experiments and graph alias safety (2026-11-28)

Starting from `fc98f50`, added genome inheritance as an opt-in native ALife
subtype and a persistent three-world experiment. The first genome acceptance
was red at compile time (new subtype/schema absent), then passed. Nested
reflected editor navigation, bounded allele edits and invalid-value rollback,
map erase/undo, child value independence and retaining prototype counts are
checked across Text/Binary/Wire. A new experiment archive exposed a production
bug: references to embedded values inside ordinary table graph bodies could
silently produce separate graph nodes. The independent `tests/graph.cpp`
regression failed the expected exception check; the application probe then
failed with `ALife: embedded archive alias accepted by binary`. Core commit
`e273c9c` tracks embedded addresses across table body traversal and rejects
conflicts before the envelope is emitted, in either encounter order. The
unit test checks the configured Text/Binary/Wire/LegacyText formats and a
positive independently addressable object. The integrated probe crosses node
boundaries to an embedded genome map value. Custom handwritten bodies must
honor the same contract; this is not a new embedded-identity encoding.

The experiment contains three worlds (control 0% mutation, mutation 100%,
selected negative thrift with 0% mutation), an embedded value archive, a
weak selected-world link, and internal landmark/terrain identities. A first
positive-thrift branch had no energy effect because standard grazer metabolism
already hits its minimum; the final scenario deliberately selects negative
thrift and asserts its higher metabolic cost. Invalid branch sharing and
negative generation requests reject. Each format verifies canonical semantic
continuation, archive undo and exact resource count balance, distinct mutable
world identities and expiration. No existing saved-class layouts or normal
creature behavior changed. The test-only invalid pointer schema is not part of
normal experiment files. Global prototype catalogs are shared across worlds;
multi-world stepping is not a general transactional operation.

Final engine-free Linux GCC 14.2 C++20 Debug (`-O0 -g0`), Ninja: 15/15
selected CTest entries passed in 15.47 s, two CTest workers, including all
seven ALife suites, graph/merge graph/sectioned graph/rollback/address identity/
graph mutation/unknown framed recovery tests and serialization fuzz smoke.
The affected core test executables and ALife were rebuilt after the header fix;
ALife was rebuilt again for the final phenotype and error-path tests. Clang 17
`-O1 -g0 -fsanitize=address,undefined -fno-sanitize-recover=undefined`, leak
detection enabled: the focused `tests/graph.cpp` executable passed. No reported
sanitizer finding. This was not a full sanitizer run.

Final direct experiment test observed initial save sizes Text 11,723 bytes,
Binary 1,669, Wire 1,036 (address values can change across executions). CLI
experiment-demo and experiment-resume continued Binary -> Wire -> Text ->
Binary to generations 100, 200 and 400. Population counts for control/mutation/
selected respectively: 25/26/8 at 100, 26/24/8 at 200, 24/21/10 at 400. A
separate direct generation-400 run produced an identical displayed state
(including population, RNG and grid) to the split run. The permanent acceptance
uses canonical serialized state, rather than display equality, for its shorter
11-generation replay comparison. No claim of byte-identical ordinary address
IDs across runs.

Final optional Duktape/ncurses configuration rebuilt ALife: all seven ALife
CTest entries passed in 15.44 s (GCC 14.2 Debug, two workers), including the
existing runtime behavior acceptance. New genetic creatures are native, not
script-defined, and the new experiment itself does not exercise a JS closure.
No compiler warnings/errors in the final successful selected build logs. The
configured engine-free test inventory is now 187; the full inventory was not
rebuilt/run. No complete optimized or sanitizer suite, actual Qt/ImGui, native
platform, historical format or release qualification in this iteration.
A compatible clang-format was unavailable. R01–R04 and release scope remain
unchanged.

## 2026-11-28: Ecology property acceptance

Starting at `b45addc`, the new ecology test was written before the scenario
implementation; the first build failed for the missing ecological classes
and demo factory, and the implemented test then passed. FertilityZone and
EcologicalCreature add actual polygon, point, color, optional, raw pointer,
and packed-Boolean gameplay properties. Existing saved classes, default
formats, and library headers are unchanged. The expanded test covers all
three default formats, standalone level trees, graph identity, nested
coordinate/color and packed-field edits and undo, invalid geometry,
world-membership rejection (including a raw-only node in an input graph
before detaching graph ownership), overlapping zones, steering, nutrition,
reproduction, dead companion cleanup, and canonical replay. The application
explicitly bounds area terrain and keeps raw aliases scoped to a live owning
world; this is not a general lifetime-tracked raw pointer mechanism.

GCC 14.2 C++20 Debug (`-O0 -g0`), engine-free: final selected CTest run passed
14/14 in 15.64 s with two workers, including all eight ALife suites,
geometric values, static enums, editor navigation, graph and rollback tests,
and serialization fuzz smoke. The first selected run had three unbuilt
executables (Not Run, not test assertion failures); these were built and
included in the final passing selection. ALife and the three initially
missing targets were rebuilt; unchanged graph/rollback/fuzz binaries were
reused. Optional Duktape/ncurses configuration rebuilt ALife, and all eight
ALife suites passed in 15.42 s. No reported compiler warnings or errors in
the final successful build logs. The configured engine-free inventory is
188; this is not a full inventory or sanitizer run.

Independent CLI demo: Text checkpoint 5792 bytes; after 20 generations
Binary checkpoint 1243 bytes; after another 20 generations Wire checkpoint
2087 bytes. At generation 40, the direct and resumed runs both reported
22 grazers, one hunter, 30 births, RNG 3902301447, and identical canonical
serialized state. The paused inspector edited/undid the food bonus and
companion selection, rejected a self companion, and produced the same
canonical state after saving. The earlier attempted unquoted `null` input
was rejected by the ordinary Text syntax; valid reference selection uses
quoted session labels (or the ordinary reset command). No historical codec,
full Release or native platform qualification is claimed. No compatible
clang-format executable was available. R01–R04 remain unchanged.

## 2026-11-28: Mutable pheromone fields and learned preferences

Starting from `58be14d`, the new trail acceptance test was compiled before
implementation and failed for the missing TrailGame and demo factory. During
implementation an unqualified `advance` on the derived type selected
`std::advance`; the fixture now qualifies the application function. The
first simultaneous engine-free and optional builds also exceeded the host's
4 GiB cgroup memory budget; successful builds were subsequently serialized.
The optional configuration initially passed both new scenarios before the
core editor correction.

The acquired dynamic preference exposed a native-only assumption in
`editor::CSession::reset`: the focused dynamic-property suite exited 139
(segmentation fault) at the new reset regression before the fix. Commit
`916605d` routes reset through the ordinary transactional property view;
registered type defaults, undo/redo, missing-property rejection and const
selection rejection pass. Inferred properties remain non-resettable.
Commit `cdec07a` adds the derived TrailGame and isolated learned-trail title
mode. No existing class layout or default format changes.

Final GCC 14.2 C++20 Debug (`-O0 -g0`), engine-free: selected CTest 18/18
passed in 15.34 s with two workers. All ten ALife suites plus rebuilt image,
dynamic properties, editor, editor presentation, navigation, transactions,
and unknown inference tests passed; the unchanged fuzz smoke executable
was reused. The Duktape-enabled build rebuilt ALife and all ten ALife
acceptance tests passed in 15.22 s. Successful builds had no compiler
warnings or errors. The configured engine-free inventory is 190, not a
full regression result.

Independent CLI: starting Text 8,598 bytes, generation-20 Binary 2,014,
generation-50 Wire 1,589, generation-100 Text 5,541; uninterrupted
generation-100 Binary 1,848 bytes. Direct and resumed canonical Text are
identical. At generations 0/20/50/100, the trail simulation had 2/1/0/0
grazers and the original ecology had 2/5/39/117 grazers. This is an
unbalanced demonstration of behavior, not a validated ecology model.
Full optimized/sanitizer suite, native platforms and historical formats
remain unqualified. No compatible clang-format was available.

The final focused Clang 17 ASan/UBSan dynamic-property executable passed
with leak detection and fail-fast UBSan. The first standalone link omitted
the required empty metadata provider; adding `tests/metadata_contract/empty.cpp`
matched the CMake target's contract. This was a test invocation correction,
not a library source change or a sanitizer finding.

## 2026-11-28: Independently authored JavaScript species

Starting at `f3e7252`, the new external species command first failed against
the old executable (exit 1, invalid command). The opt-in Duktape host now
exposes the generated GeneticCreature bridge and three semantic factories;
a trusted script declares a runtime parent and child. The acceptance checks
logical descriptor inheritance, inherited property identity and metadata,
shared native bridge RTTI, native virtual movement, array edits/undo/redo,
invalid values, offspring defaults/native genome retention, and all three
formats with deterministic continuation. Fresh processes exercise script
selection, missing/incorrect definitions, alternate names/defaults without
recompilation, rejection of invalid types/defaults/bases, const-receiver
writes and attempts to register classes after startup. The engine-free
mode explicitly rejects the JavaScript option.

GCC 14.2 C++20 Debug (`-O0 -g0`): rebuilt optional ALife, final 12/12
CTest selection in 16.99 s (eleven ALife suites and the existing Duktape
adapter executable). Rebuilt engine-free ALife, 11/11 in 16.95 s. The
engine-free generated bridges and script-class-declarations executables
were also freshly built and passed 2/2 in 0.03 s. The initial wider optional
selection reported two missing, unbuilt core executables; these were not
behavioral test failures and the corresponding targets were built and run
in the engine-free configuration instead. Current configured engine-free
inventory: 191, not a full regression.

A separate changed-script probe using `self.genome.loci.length` instead of
the ordinary scalar/array behavior failed with exit 1 and `Error: type has
no JavaScript conversion`. This is an outstanding embedded-object interop
boundary, not a failure of the successful species scenario. No library
implementation was modified. Full regression, optimized/sanitized ALife,
platform qualification and historical format acceptance were not repeated.

## 2026-11-28: Shared JavaScript conformance and Node-hosted V8

Starting at `3e81651`, the Node adapter implements the existing Session
and callable vocabulary through Node-API v8, with shared JS bootstrap and
conformance source. Initial addon linkage exposed required allocation and
metadata providers; explicit default providers resolved the test linkage.
Node uses its own supplied private realm and evaluator; neither the core
nor persisted class definitions depend on Node. The ALife Node launcher
uses the same species and behavior sources as the Duktape executable.

GCC 14.2 C++20 Linux Debug (`-O0 -g0`), Node.js 22.16.0, Duktape 2.7
Debian ABI option, Node option enabled: rebuilt both adapters and ALife
targets. Selected CTest **16/16 passed** in 16.75 s with two workers,
including eleven Duktape ALife tests, two shared-conformance executions,
Node species/runtime tests and the cross-engine test. A separate verbose
cross-engine repeat passed 1/1 (0.39 s). Both alternating engine orders
matched the 24-generation Duktape control in canonical state after
Text/Binary/Wire reconstruction in fresh processes. No compiler warning
or error appeared in the final successful build log. Full inventory,
optimized/sanitizer, native macOS and independent installed adapter
qualification were not run. Node is a source-only native addon target.
QuickJS SDK unavailable; attempts to download failed. No QuickJS adapter
or historical compatibility evidence added.

Engine-free CMake configuration with both engine options OFF succeeded
and enumerated 191 tests; no fresh full engine-free compilation or test
run was performed in this iteration.

## 2026-11-28: Lua language-independence research

The research-only Lua class probe compiled with GCC 14.2 C++20 Debug
(`-O0 -g0`) against the installed Debian Lua 5.4.7 runtime. Temporary
local ABI declarations outside the repository were necessary because
matching official SDK headers were absent. Red compile: Value rather than
Array passed to the class declaration API; green: corrected argument and
all executable assertions passed. This includes Lua-originated class
definition, generated native dispatch, three strict tree formats, const
validation, retained closure after global removal, and expired runtime
rejection with a live Session. No core change, production Lua adapter,
ALife Lua integration or normal SDK qualification. See
[lua probe](research/lua-integration-probe-2026-11-28.md).

## 2026-11-28: Experimental Lua adapter and three-runtime ALife replay

Starting from `80645ae`, the Lua research probe progressed to a separate
source-built `lo6rs_lua` target, a focused adapter regression, the same ALife
species host, and an independently authored Lua definition of the same
logical species. No engine-neutral core header or serialized layout changed.
TDD starting failure: missing `lo6rs/lua.hpp`. The first adapter compile
required explicit string-view comparison of provider-backed names. The first
CMake link also duplicated the default metadata provider; the corrected
target uses the existing automatic provider and excludes the Lua ALife
executable from it, because that executable has its own providers.

GCC 14.2 Linux C++20 Debug (`-O0 -g0`), local Lua 5.4.7 runtime, Duktape
2.7, Node 22.16.0: rebuilt the Lua adapter and Lua ALife executable; reused
previously built Duktape/Node targets (their conditional source behavior
unchanged). Final selected CTest **20/20 passed** in 15.48 s, two workers.
Includes all eleven existing ALife suites, both previous Node-specific
suites, previous cross-engine replay, three adapter tests, Lua-specific
species/runtime acceptance and three-runtime replay. Both cross-language
orders match uninterrupted Lua canonical state at generation 24, using
fresh processes and Text/Binary/Wire. Lua negative cases reject missing
class definitions, const receiver edits, late publication, invalid defaults
and unexposed bases. Focused adapter tests include property and method
access, constness, dense-array/null semantics, malformed/cyclic/metatable
tables, safe integer limits, packed fields, opaque editing, object expiry,
host errors, shared callable root release, and raw global access.

Clang ASan/UBSan with fail-fast undefined behavior and leak detection:
focused Lua adapter executable passed (Lua shared library itself was not
instrumented). No warnings/errors in the final build logs. Engine-free
configuration with all three options OFF succeeded and enumerated 191
entries; combined configuration enumerated 201. No fresh full suite run.

Lua SDK headers could not be obtained (official download DNS failure).
Local verification used temporary hand-written ABI declarations outside the
repository with Debian Lua 5.4.7 x86-64, as in the earlier probe. The actual
adapter source includes public SDK headers; normal SDK compilation, Lua
allocator/nonlocal allocation failure safety, complete scripting parity,
other platforms, and full release qualification remain open. The Lua engine
uses its own internal allocator, not a provider-backed Lua heap. No new
historical format evidence or owner policy decisions.

## 2026-11-28 evolving trail ecology

From `eaf5049`: new native `EvolvingTrailCreature` subtype, bounded heritable
response and emission, energetic costs, habitat choices and CLI distributions.
The first added CTest failed on the unsupported command before implementation.
The final rebuilt GCC 14.2 Linux Debug Duktape-enabled ALife executable passed
all 12 selected ALife acceptance tests (15.39 s, two workers). The new suite
checks actual raster deposition, trait bounds, inheritance with 0/100%
mutation, editor rollback, three-format replay, and lean-habitat seed 2
coexistence versus seed 1 extinction. Separate CLI tests at generation 600
confirmed identical canonical direct/resumed states for abundant seed 1 and
lean seeds 1 and 2, switching Text → Binary → Wire → Text. Invalid habitat
rejected before writing. No warnings/errors in the final target build.

Exploratory matched-start sweep: 8/8 abundant runs and 7/8 lean runs (seeds
1–8) retained both roles at generation 600 with the ten-hunter cap. Raising
only the hunter cap to 24 yielded extinction in all eight abundant and all
eight lean runs by that checkpoint. The latter sweeps used explicit edits of
both baseline and live level settings in generation-zero Text checkpoints.
These are observations of a simple capped simulation, not ecological claims.
No LO6RS core, old class schema or previously approved policy changed. The
full regression, fresh engine-free, Node/Lua executables, sanitizers and
platform qualification were not rerun in this iteration.

## 2026-11-28 reproductive ecology

Source `326fed2` (parent `77245a8`). New `reproduction-self-test` command
initially rejected as unsupported. Final GCC 14.2 Linux Debug `-O0 -g0`,
freshly rebuilt ALife targets: Duktape-enabled 13/13 selected ALife CTests
(15.54 s); engine-free 13/13 (15.58 s), two CTest workers each. The initial
combined adapter configuration also passed 19/19 ALife selections, reusing
previously built Node/Lua executables; those executables were not rebuilt in
this iteration. Final build logs contain no compiler errors or warnings.
Engine-free inventory 193 and all-engine inventory 203, not complete runs.

Reproduction acceptance covers mating channel bias and secretion, two-parent
recombination, conservation of energy in the reproduction phase, cooldown,
newborn isolation, same-type and isolated obligate mate rejection, forced
clonal-to-facultative and facultative-to-sexual transitions, weak living-parent
identity and external-owner death cleanup, foreign-parent rejection through
persistence, invalid image geometry, allele validation, nested image and allele
editing/undo and deterministic 120-generation replay through Text/Binary/Wire.
Existing save schemas and all core headers unchanged.

Exploratory 600-generation sweep (three seeds per configuration):

| Initial mode | Strategy mutations per million | Both roles survive | Grazer survival | Sexual births (seeds 1,2,3) |
|---|---:|---:|---:|---|
| Clonal | 10 | 3/3 | 3/3 | 0,0,0 |
| Facultative | 10 | 3/3 | 3/3 | 828,889,710 |
| Obligate sexual | 10 | 0/3 | 1/3 | 1276,26,54 |
| Clonal | 10000 | 3/3 | 3/3 | 13,8,0 |

The accelerated clonal seed 1 had 100 clonal, 29 facultative and one obligate
sexual grazer alive at generation 600. Seed 2 had 120 clonal and ten
facultative; seed 3 had 123 clonal and seven facultative. All four seed-2
configurations matched canonical direct versus cross-format (Text/Binary/Wire)
resumed state. An additional engine-free seed-2 clonal run at the nominal
10-per-million rate advanced four 10,000-generation checkpoints. Two strategy
mutations occurred among 184,827 grazer births by generation 40,000; neither
mutant lineage survived to the final checkpoint and there were no sexual
births. The final population was 130 grazers and ten hunters. These are
simplified simulation outcomes, not biological estimates or proof that mating
signals improve fitness in every environment. Sweep and long-run production
code is identical to the final source; final additions were acceptance checks.
No full regression, sanitizers, optimized, Node/Lua rebuild or platform
qualification was performed. No compatible clang-format was available.

## 2026-11-28 founder-brood ecology

Parent checkpoint `6ff8cb9`. A separate reflected `FounderBroodGame` persists
an alternative direct clonal-to-sexual founder mechanism without modifying
prior save layouts or core headers. The initial forced-transition acceptance
failed with `ALife: founder brood must contain two to six offspring` against
existing reproduction logic. The final rebuilt GCC 14.2 Linux engine-free Debug
ALife passed all 13 selected CTests (15.75 s, two workers). The extended
reproduction acceptance exercises all five brood sizes over 32 forced-event
seeds, both mating types, allele variation, energy conservation, unique nearby
positions, parent aliases, persisted world subtype and canonical equivalence
across Text/Binary/Wire. A one-cell placement fixture confirms ordinary clonal
fallback when the full brood cannot fit. The build log contains no errors or
warnings. No fresh optional adapter, sanitizer, full regression or platform
qualification was performed.

Exploratory six-seed sweeps (seeds 1–6, 1500 generations each):

| Nominal transition rate | Successful broods | Actual two-parent births | Runs retaining sexual grazers | Runs retaining both roles |
|---|---:|---:|---:|---:|
| 1000/million | 10 | 1 | 0/6 | 6/6 |
| 5000/million | 71 | 2 | 1/6 | 6/6 |

Seed 2 at both rates matched canonical continuous and resumed simulations
across Text/Binary/Wire. All final populations had 130 grazers and ten hunters.
The surviving sexual grazer in seed 1 at the higher rate does not establish
long-term lineage persistence. The strategy counter counts events, not founder
individuals. These simplified experiments do not establish a biological
transition probability, nor isolate the causes of sexual-lineage loss. The
existing population cap and finite parental energy are plausible constraints;
no survival subsidy, new habitat rules or reverse strategy transitions added.

## Generalized stream boundaries and property collections (2026-11-28)

Parent `d33389a`. See [stream-format composition](stream-formats.md) for the
implemented boundary contracts, reusable payload frames, collection components,
executable documentation example and exact limitations. TDD red/green cycles
covered the missing APIs and malformed component declarations/continuations.
Fresh Clang Debug targeted regression: 15/15; engine-free ALife: 13/13
(23.73 seconds). The new alternate marked-collection/escaped-field Binary
profile passes the same rich-world and level-tree round-trip/40-generation
replay as revision 1. No changes to gameplay. Full/optional/platform
qualification remains outstanding.
Focused ASan/UBSan with leak detection passed; independently compiled
revision-1 Binary golden fixture matched its preceding 313-byte image.

## ALife relocation and optional scripting test availability (2026-11-28)

ALife is now under `examples/alife/`; CMake targets, sample invocations,
formatting/coverage helpers and documentation use the new path. The fixtures
and algorithms are unchanged. A CMake/CTest regression was written first:
forced missing Duktape, Node and Lua dependencies failed configuration before
this change; afterward all eleven dependent tests explicitly skip. Strict
mode separately rejects each unavailable requested adapter. Standalone
request flags remain opt-in; source consumers default to strict dependency
requirements. Native ALife and the engine-free species rejection still run.

Clang 17 Debug on Linux: rebuilt native ALife, 13 passed and 7 skipped;
Duktape (explicit Debian 2.7 ABI) and Node 22/V8 (Node-API 8) adapter suites
both passed. Mixed ALife scripting acceptance and JavaScript demo: 6 passed,
3 Lua-dependent skips (Lua 5.4 development SDK absent). Formatting helper
unit tests: 18 passed. No full library suite, Lua SDK build, other platforms
or new sanitizer run. No serialization components or gameplay changes.

## Composable default document profiles and structural grammar checkpoint

Base: `6b0ce56`. Clang 17, C++20, Debug (`-O0 -g0`), Linux, all optional
scripting engines disabled. New `stream_profiles` TDD tests initially failed
against the prior API; subsequent red tests independently required framed graph
envelopes, shared table envelopes and configured Text syntax. No red commit.

- 16/16 rebuilt targeted CTest suites passed: stream profiles, stream components,
  configured Binary, formats, graph, graph rollback, sectioned graph, merge
  graph, merge text, unknown fields/classes/framing, tree sections, parameterized
  trees and both stream documentation programs (0.14 s).
- 13/13 substantive ALife acceptance suites passed; seven optional scripting
  suites correctly skipped (20.70 s). The reproductive checkpoint now also
  reconstructs through all three public default document profiles, preserving
  canonical state and weak parent aliases. No gameplay changes.
- Focused `stream_profiles.cpp` Clang AddressSanitizer and UndefinedBehaviorSanitizer
  run passed with leak detection enabled.
- Independent compilation of the preceding cyclic graph golden fixture produced
  the same 313-byte revision-1 dictionary Binary document, SHA-256
  `d92536cf462fd926b5d68818e33546d2954cef891173f7269f458dd68506b7bc`.
  The new tests also compare native Text, Wire and packed Binary with their
  configured equivalents, round-trip cyclic and addressed references, exercise
  alternate punctuation, reject truncated framed envelopes and re-export a
  recovered native-grammar Text class exactly.
- Full suite (210 registered), optional SDK-enabled builds, other platforms,
  performance and full sanitizer qualification were not rerun. clang-format
  unavailable. Arbitrary tokenizer/inline graph grammar, arbitrary header and
  schema-provider composition, implicit collection extent, common direct-object
  and tree-section APIs, and dictionary-dependent opaque recovery remain open.
  Historical external bytes not verified.

## Initial 0.1.0 stabilization: bounded document operations

Base `cd08174`. Clean Clang 17.0.0 Linux C++20 Debug (`-g`), with all optional
engine/toolkit adapters disabled. The first full baseline of 210 registered
CTest entries found 197 passed, 2 failed, 11 skipped (131.67 seconds). The
associative script test used ambiguous nested vector brace initialization;
an independent GCC/Clang probe reproduced the difference. Explicit `CValue`
nesting and a flat-array rejection check preserve the intended semantics.
Clang's shortened macro diagnostic also failed the Boolean policy rejection
contract. Token-pasted named policy aliases now give recognizable diagnostics
for invalid tokens on GCC and Clang. Neither test was disabled.

TDD red tests required the missing common bounded forest and direct-object
APIs before implementation. Tests exercise all default profiles plus packed
Binary, empty and multi-root forests, shared dictionary sessions, duplicate
and null roots, forbidden borrowed references, nonseekable input, extent
limits, truncated and trailing data, preservation of the next stream bytes,
pre-commit native property validation, class/mode mismatch and native Text
permissive recovery. Single-root section bytes match the existing tree API;
legacy direct-object bytes are unchanged. The executable documentation was
expanded accordingly. Dictionary Binary has a distinct direct-object flag;
existing graph/tree bytes remain unchanged.

Final full Debug regression: **199 passed, 11 optional scripting skipped,
zero failures**, 210 registered entries, 141.24 seconds (`ctest -j4`). Includes
installed and source consumers, compiler/link rejection tests, native ALife,
and executable documentation. The expanded stream-profile test also passed
independent GCC compilation and execution before the final internal mode-enum
cleanup; final-source Clang ASan/UBSan with leak detection passed. Independent
final-source golden compilation matched the preceding 313-byte dictionary
Binary image, SHA-256
`d92536cf462fd926b5d68818e33546d2954cef891173f7269f458dd68506b7bc`.
No gameplay changes. The full suite exceeds the original 45-second goal,
even with parallel CTest scheduling; nested consumer builds and serial
compiler-rejection checks contribute materially. Full optimized/GCC and
SDK-enabled suites, full sanitizer coverage, other platforms, and performance
qualification remain outstanding. Automatic clang-format unavailable.

The initial public target is now explicitly 0.1.0; the serialization
composition and dictionary-dependent opaque recovery gates remain open.
The recovery plan in configured-binary.md is a proposed implementation
sequence, not delivered functionality. The common facade supports permissive
reconstruction only for the native Text grammar and value representations;
configured Binary and Wire fail closed for this operation.

## 0.1.0 stabilization: Binary provenance and header components

Starting from `506029a`, four red/green slices cover an independent fixed-extent
network-order header (missing public component API), empty auxiliary sections
(writer rejection), known-class tree opaque field recovery (unrecognized field),
and opaque-only graph references (unrecognized field). Final tests include the
public permissive facade, exact fixture replay, known string edits, both graph
identity encodings, missing/mixed retained fields, rejection of raw opaque
editing, malformed headers and truncated documents. No red commits.

Final source, Clang 17 Linux C++20: configured Binary, stream components,
stream profiles, consumer framed recovery and graph rollback suites passed;
configured Binary also passed optimized `-O2 -DNDEBUG -Wall -Wextra -Wpedantic`
and focused ASan/UBSan with leak detection. The extracted stream profiles
documentation example passed. The expanded deterministic mutation harness
completed 26,723 attempts (3,151 accepted, 23,572 rejected), including strict
dictionary Binary direct/tree/graph/forest readers and metadata inspection.
The harness does not yet exercise permissive Binary recovery; dedicated
recovery tests cover that initial slice. An initial manual compilation of
custom-format tests omitted their CMake configuration macros; the correctly
configured reruns passed. `git diff --check` passed.

A full optimized CMake build with optional engines requested was interrupted
by an intermediate compile error while headers were being changed; it is not
qualification evidence. Full final-source Debug/Release, optional adapter,
ALife, broader sanitizer/fuzz campaigns, other platforms and formatting remain
outstanding. No UI or gameplay changes. No 0.1.0 tag or release claim.

## Bounded dictionary Binary recovery after owner formatting

Authoritative baseline `6e74713` (owner formatting, parent `b8eed28`). The
interrupted working copy was not available in the new runtime; tests and
implementation were reconstructed from the supplied full bundle. No history
rewritten or repository-wide formatting applied.

Two TDD red/green cycles: the public bounded permissive direct-object and forest
regression initially failed with `configured binary opaque recovery is not
supported yet`; after implementation a second regression exposed acceptance
of an opaque direct-object external reference when the reader had no binding.
Both now pass. Direct object provenance is installed within the existing
assignment rollback boundary after population finalization. Forest roots share
one provenance (including opaque-free roots), and cross-document provenance
mixing is rejected. Tests cover exact replay, known string edits and restoration,
every truncated direct-object prefix, trailing extent, nonseekable input,
embedded-only recovery, metadata callback failure, empty forests, incompatible
mode and external reference contexts. Unknown direct object/reference shapes
are conservatively rejected; strict direct externally bound references still
work. No change to strict format bytes is intended.

Clean Clang 17 Linux C++20 Debug (`-O0 -g0`), all optional SDK flags OFF:
**28 passed, 7 skipped, zero failed** across 35 selected CTest entries (21.01 s,
`-j2`). Included configured Binary, stream components/profiles, formats,
unknown/framed recovery, graph/rollback, tree sections, serialization limits,
mutation smoke, optional-engine availability contract, existing owned-value
allocation failure sweep, both stream documentation programs and all 13 native
ALife suites. The seven optional ALife scripting tests were skipped. The
expanded mutation harness covered all four strict and permissive default
Binary document readers; the CTest run recorded 3,388 accepted and 28,475
rejected attempts (31,863 total), with valid extra-field recovery seeds required
to reject under strict mode. Focused configured Binary ASan/UBSan with leak
detection passed. The exact published stream-profile program also compiled and
ran independently. `git diff --check` passed. No full Debug/Release inventory,
SDK-enabled scripting regression, broader sanitizer run, native macOS build or
historical external fixtures were qualified in this slice. The prior full
engine-free result at `506029a` remains historical evidence only. No beta/RC
or 0.1.0 release tag was created; missing-class and typed Binary recovery and
remaining format composition/API qualification stay open.

## 2026-11-29 — Associative resource collection portability repair

Base `1f983d9` (owner formatting, after `7c5720b`). The owner supplied an
Apple Clang/libc++ build failure in ALife: implicit `Genome` assignment of
`map<string, vector<LivingRef>>` and instantiation of `CNativeType`'s copy
assignment for `unordered_map<string, LevelRef>` reached the deliberately
deleted `CResourceIndex::operator=`. A container's declared assignment operator
can satisfy an assignment trait without its implementation being valid for the
mapped or nested element type. Clang and GCC with libstdc++ had not exposed the
same paths. The portable red regression failed four assignment-trait assertions
before the implementation. No actual Apple SDK build was available here.

`CNativeType` now constructs replacement ordered/unordered maps using the
destination allocator and swaps them, as for vectors. Its generic decoded
container replacement uses allocator-aware move construction, not element
assignment. The recursive safe-copy-assignment trait accounts for associative
mapped types. ALife `Genome` explicitly stages copies of its loci and
preferences before replacing its native state. No change to `CResourceIndex`'s
nonassignment contract, public format encoding, gameplay or resource-name
identity. Tests exercise nested maps, direct base and compositional descriptor
paths, PMR allocator identity, failed allocation during restore and read,
resource-count balance without loading, and ALife genome replacement/self-copy.

Fresh Clang 17 Linux C++20 Debug (`-O0 -g0`, libstdc++, optional SDKs disabled),
all targets built; full 210-entry CTest inventory: **199 passed, 11 skipped,
zero failures**, 101.47 seconds (`-j3`). Includes all native ALife acceptance,
resource/ownership failure tests, serialization mutation smoke, executable
documentation, installed/source consumers and compile/link rejection tests.
The focused resource regression also passed GCC 14.2/libstdc++ with warnings
enabled, and Clang ASan/UBSan with leak detection. libc++ was unavailable and
package retrieval failed; the original Mac failure needs confirmation with a
fresh native macOS build. Full optimized, optional-engine and other-platform
qualification remain open. No repository-wide formatting was performed.

## Owner macOS portability confirmation and optional scripting diagnostics (2026-11-29)

The owner supplied clean `make clean && make test` output at `1f392e5`
(formatting on top of `428533b`). AppleClang 21.0.0.21000101, Intel macOS,
Debug: all targets in the engine-free configuration built, **199 passed,
11 optional scripting skipped, zero failures** of 210 entries, 228.09 s
serial. This confirms the retained-resource collection portability repair
on the owner's Mac. The log reports installed Duktape 2.7.0, Node 26.13.1_4
and Lua 5.4.9 (not linked because another Lua is linked). No adapter flags
were passed to CMake; the SDKs were installed but the adapters were not
requested. This is not SDK-enabled macOS qualification.

The optional-engine contract was expanded before the implementation; it
failed for missing `-DLO6RS_WITH_DUKTAPE=ON` guidance on the original source.
The green implementation uses shared reason/remediation diagnostics for
configure, strict errors and per-test skip output. The Make launcher repeats
the configuration summary after successful CTest, with no changes to the
opt-in defaults or real test failure handling. Lua discovery explicitly
requests version 5.4, including patch releases. The contract also tests
missing and disabled SDKs, all eleven skip placeholders, multi-engine
reason selection, strict-mode diagnostics and coinstalled Lua 5.4.9/5.5.1
using synthetic configure-only SDK fixtures (not executable libraries).
The Make smoke test verifies visible output, no stale summary and genuine
CTest failure propagation.

Linux Clang 17, CMake/CTest 3.31.6: both updated build-system contract tests
passed (27.83 s total in parallel). Eleven disabled-engine skips were
verified directly. A real mixed configuration with Duktape 2.7 Debian ABI
fallback and Node 22.16.0, plus unavailable Lua development headers, built
and passed the two adapter unit suites; four Lua-dependent tests skipped
with only Lua guidance. No C++ source, serialization or gameplay changes.
Full final-source regression, native macOS with SDKs enabled, and actual
Lua adapter execution were not rerun here.

### Standalone scripting SDK automatic discovery

Following the owner's clarification, standalone builds now default to AUTO for
Duktape, Node/V8 and Lua 5.4; explicit ON/OFF and strict qualification remain.
Ordinary embedded consumers without LO6RS tests keep OFF defaults. The former
fresh-cache contract was red (all three defaults BOOL=OFF); the expanded
configure/CTest contract passed (38.52 s on Linux). It checks automatic missing
SDK skips even with strict mode, simulated SDK availability on reconfiguration,
explicit OFF, strict ON failures, cross-engine diagnostics, and side-by-side Lua
version selection. A fresh native Linux configure auto-discovered Node 22 and
its headers; existing mixed-engine build reconfigured AUTO, Duktape (explicit
Debian ABI fallback) and Node adapter suites passed, Lua SDK absent/skipped.
Native Homebrew prefix discovery is implemented but not executed on macOS here;
configure fixtures are not evidence of a real Lua adapter build. No full
regression or new C++ changes. Existing OFF cache values remain intentional;
reset to AUTO once for pre-existing standalone build trees.

## Repository-wide distclean launcher

Base `ed3e242`. Added `make distclean` (`git clean -fdX`) and
`make distclean-preview` (`git clean -ndX`), guarded to require the Git checkout
root. Ordinary `make clean` retains its existing cache-preserving contract.
The cleanup is intentionally repository-wide, including ignored Git bundles
and local/global ignore rules; nested repositories remain protected by Git's
single-force behavior. Documentation and `make help` warn about bundle removal.
The launcher smoke regression first failed on the missing preview target, then
passed with the implementation. Fresh CMake configure and
`ctest -R '^lo6rs_make_launcher$'` passed 1/1 (0.99 s) on Linux with GNU Make
4.4.1, CMake 3.31.6 and Git 2.47.3. The disposable checkout tests cover preview,
multiple build profiles, bundles, tracked modifications, untracked source,
local/global ignores, nested Git repositories, repeated cleanup, subdirectory
and source-archive rejection. No C++ source or format changes; full native
regression and macOS launcher verification not rerun in this slice.

## Optional virtual filesystem and PhysicsFS integration (2026-11-29)

Starting from `6dbba28`, add the SDK-independent `CVirtualFilesystem` contract,
`discover_virtual_files`, and the optional PhysicsFS 3+ adapter. TDD: the
initial discovery fixture failed because the header was absent; the isolated
PhysicsFS configuration contract initially failed because its skip/target
inventory was absent. Both passed after implementation. Clang 17 Linux C++20
Debug selected CTest: six passed, one explicit PhysicsFS SDK skip, zero failed
(59.33 s), including resource collections, physical directory discovery,
virtual discovery, existing optional scripting configuration, new PhysicsFS
configuration and Make launcher. After strengthening retention, invalid decode,
sealed list and launcher diagnostics coverage, final selected rerun: three
passed, one explicit PhysicsFS skip, zero failed (17.78 s). The final virtual
filesystem suite passed focused ASan/UBSan and leak detection. Synthetic ZIP
fixtures were generated with Python's standard library; Python is not required
to execute the tests. The optional adapter and its test passed a syntax-only
compile against temporary hand-written API declarations, not an installed SDK.

PhysicsFS was unavailable and a source-download attempt failed in this
host. Actual SDK compilation/linkage, archive mount/decompression behavior,
macOS, installed-consumer qualification and the full library regression have
not been run for this change. No stub library is shipped or used as evidence
of real archive support. Standalone `AUTO` enables the test when a suitable
SDK is installed; `ON` requires it; `OFF` disables it. Actual integration
remains unverified until `lo6rs_physfs_tests` runs against a real library.
No change to ALife, core serialization formats, or mandatory SDK dependencies.

## Owner macOS integration and ALife warning repair (2026-11-29)

The owner's supplied build log records formatting commit `c040afd` after
`f5a3a19`, on Intel macOS with AppleClang 21.0.0.21000101. The initial full
CTest run passed 211 tests, with only PhysicsFS skipped (294.64 s). After
installing PhysicsFS, all 212 passed with no skips (241.26 s), including actual
archive integration, Duktape, Node/V8, Lua and cross-language acceptance.
This establishes real SDK integration on that configuration, not universal
platform qualification.

The same log reports `-Wpotentially-evaluated-expression` in the scripted
species test, repeated in the Duktape, Node and Lua builds. Clang 17 Linux
reproduced both diagnostics with that warning promoted to an error. Obtain
the two borrowed raw pointers before `typeid`, retaining the dynamic-type
comparison and existing assertions without disabling diagnostics. No library
behavior, gameplay or SDK configuration changes.

Rebuilt both Duktape-enabled and Node/V8 ALife targets with Clang 17,
C++20 Debug and `-Werror=potentially-evaluated-expression`; both succeeded
without the reported diagnostics. Existing Duktape species, Node species
and cross-engine acceptance tests passed 3/3 in 2.81 s. Duktape used the
explicit Debian 2.7 ABI fallback. Lua development headers unavailable here;
no post-fix native macOS, Lua or full-suite rerun. Owner formatting commit
`c040afd` was reported in the log but not supplied as a bundle; this repair
is based on `f5a3a19` and provided as an applicable Git patch as well as a
full-history bundle to preserve the owner's local commit.

## Doxygen duplicate IDs and bounded formatting convergence

Starting from the owner's supplied bundle at `5bb15d6` (the real macOS
formatting commit, preserved unchanged), fix two developer-tool issues reported
in the owner's terminal log. Doxygen 1.18.0 completed XML extraction, but the
converter rejected a repeated member ID in `CCodec<T, F>`. Two constrained
partial specializations in `formats/value_codecs.hpp` provide the likely
explanation; the raw XML was not supplied. Preserve every reported member and
enum occurrence, with unique page-local anchors and deterministic first-match
links in the preferred owning compound. Keep malformed-ID rejection and
pre-render validation. Do not change the C++ specializations to accommodate
the documentation parser.

The same log showed that three real formatting rewrites were necessary for
`tests/scripting.cpp` before the staged hook accepted it. The shared formatting
script now applies at most five rewriting passes per source file and checks
the final result without writing it. Stable files require one invocation;
nonconvergence reports the affected paths and fails. The staged hook and
`format-check` remain read-only and do not modify the index.

Red/green tests reproduce the reported member ID collision, repeated enum IDs,
three-/five-pass convergence and a nonconverging formatter. All nine converter
and twenty formatting tests pass. The selected CTest formatting, converter and
Make launcher entries pass (3/3). A separate disposable-repository smoke test
using the actual Make launcher and CMake formatting targets confirms five
rewrites plus one read-only check, acceptance by the real staged Git hook,
and failure at the cap with an oscillating formatter. These use synthetic XML
and a deterministic formatter double; real Doxygen/clang-format binaries are
unavailable in this environment. Both actual generation/format commands were
attempted and rejected for missing tools. No C++ source, API or serialized
format changed; no full C++ regression rerun or generated API output is claimed.

## MSVC Release follow-up: clean fixture and exception diagnostics

The owner supplied CI output and a matching full-history bundle at `fd963a7`.
MSVC Release completed compilation, with 224 executed tests passing, 12
optional tests skipped and two failures among 238 entries. The three earlier
compile-rejection contracts and runtime-dispatch test passed. The Make launcher
reached its clean assertion; use a real compiled executable instead of a custom
target byproduct, whose cleanup is generator-dependent. Verify installation,
cleaning while retaining the cache, and rebuilding. The fixture passes locally
with Unix Makefiles and Ninja Multi-Config.

The ordinary runtime-values test still reports Windows status `0xc0000374`
after entering the throwing-copy checks. The diagnostic ASan build instead
reaches a graph rollback assertion, but emitted C4530 because the custom
`CMAKE_CXX_FLAGS` omitted `/EHsc`. Restore the Windows CMake defaults required
for exception unwinding and RTTI. The new diagnostic flag test fails before the
fix and passes afterward (9/9 tooling tests). Add a separate native-library
probe mode and more precise failure checkpoints without changing or weakening
runtime-value semantics. Clang 17 Linux, Release configuration with `-O0
-DNDEBUG`, ASan and nonrecovering UBSan, built the runtime-values target and
passed all four selected CTest entries (2.72 s). The optimized sanitizer build
was interrupted at the local execution limit. No native MSVC execution, full
regression run or pinned formatting verification is claimed. The heap corruption
remains unresolved pending Windows evidence; the sanitizer rollback assertion
must be rechecked with correct unwinding before diagnosing it separately.


## CI repair following the ILCPL integration

The supplied GitHub Actions archive `logs_128734146421.zip` tested
`de5713c3`. All four failed configurations were present and stopped at
compilation, before CTest: GCC Debug and Release with all SDKs and GCC
coverage encountered an obsolete Qt fixture member declaration; Apple Clang
ARM64 Debug with scripting and PhysicsFS encountered two obsolete ALife
metadata field accesses. The latter were already corrected by `dc2dad5b`,
which is the base of this repair. The ImGui fixture had the same member-name
mismatch as Qt, even though its compile had not yet been reached. The shared
SDK-independent editor fixture reproduces the original error before correction
and now checks reflection, constrained editing and history.

The MSVC Debug/Release logs contained 550 narrowing diagnostics each
(C4244/C4267), predominantly `sizeof(T) * CHAR_BIT` assignments into
`optional<unsigned>` in ILCPL, plus 35 Release C4702 diagnostics at the native
boxed assignment continuation. The width helper checks representability at
compile time, and boxed assignment now rejects a non-copyable native value
before attempting an impossible cast, preserving `bad_any_cast`. The
class-publication test takes a pointer to the permanently owned descriptor to
avoid GCC's conservative dangling-reference diagnostic. No warning options
were weakened. The LO6RS Doxyfile's obsolete one-argument macro stub was
corrected to declare the two-argument macro's `GetStaticClassInfo()` member for
Doxygen; actual pinned reference generation remains unverified.

Local GCC 14.2 Debug selected regression: 13/13 passed, including actual
Node, Duktape, Lua, both ncurses tests, neutral boundary, new editor fixture,
class publication, reflection layout, and native ILCPL invocation/overloads
with and without RTTI/exceptions. The corrected ALife script-species source
passed all six strict syntax checks (GCC and Linux Clang, each with Duktape,
Node and Lua). The Duktape, Lua 5.4.7 and ncurses runs use
locally available runtimes with compatibility/temporary ABI declarations.
Focused GCC optimized Release, gcov instrumentation and Boost.Any runs each
passed eight native tests, with no compiler warnings. The instrumented sample
produced both project-specific HTML source reports; these are a limited test
workload, not publishable full CI coverage scores. The historical GCC 4.4
long-double ABI note is informational. All 83 CI utility tests completed with
81 passes and two environment-dependent skips, and both 11-test documentation
tooling suites passed. Qt, Dear ImGui and PhysicsFS development SDKs, native
MSVC and Apple Clang, and the complete Release/coverage matrix remain external
qualification requirements. Do not interpret the local Boost.Any run as an
MSVC compiler warning check. The 40 Doxygen README-link diagnostics refer to
handwritten pages outside the API input inventory; retain the relative links
for local/branch navigation rather than suppress diagnostics or duplicate the
guides. Homebrew's Lua 5.4 formula deprecation requires future SDK policy
review, not an unverified version upgrade. Pinned clang-format/Doxygen are
unavailable here; generated API reference trees remain unchanged.


## Initial ILCPL integration qualification and strict compiler warnings (2026-12-06)

The supplied green CI archive `logs_128763414762.zip` contains all nine
compiler/SDK lanes, GCC Debug coverage, badge publication, pinned formatting
and generated-reference jobs for `57383e4`. The supplied development base
`ca74f64` differs only by the ILCPL logo. The four SDK-required/coverage
profiles contain no skipped tests, and every registered ILCPL test passed.
The green run qualifies the initial Phase D integration described in
[the integration contract](ilcpl-integration.md); standalone binding and
advanced value-transport work remain separately deferred. It is not a claim
that every Phase C feature is implemented.

The original green run has zero compiler warnings in all GCC and Linux/Apple
Clang lanes, including coverage. Both MSVC jobs each contain 34 D9025 driver
warnings: two conflicting `/EH` switches per no-runtime variant. The private
ILCPL developer build now extracts inherited `/EH` and `/GR` switches in its
own directory scope, retains them on ordinary targets, and chooses disabled
runtime flags only for the no-runtime variants. The cache and downstream
usage requirements are unchanged. Both projects default their new strict
warning options to OFF; all ten compiler/coverage lanes opt in. Existing
warning levels are unchanged. The supplemental compiler-log gate rejects the
original two MSVC job logs and accepts all eight other compiler/coverage
job logs. Negative build contracts reject compiler warnings as well as
checking their intended errors; deliberate warning probes are isolated.
The 40 Doxygen README-link diagnostics and the two dependency/toolchain
deprecations (Homebrew Lua, Node publication action) remain separate from
the compiler gate. GCC's long-double ABI note remains informational.

Local strict verification: GCC 14.2 Debug, 630 parent/embedded compile
commands and 39 standalone ILCPL commands all contain `-Werror`. Default
standalone ILCPL omits it in all 37 core test compile commands. All 41
standalone tests passed (including Node, no-runtime and isolated consumers),
the six selected parent integration/classification tests passed, and all 29
negative-compilation/link tests and the installed LO6RS consumer passed.
Compiler-policy probes passed on GCC Debug/Release and Linux Clang Release;
81 Python CI utility tests passed, two environment-dependent cases skipped.
The initial source-consumer attempt exceeded the local memory limit when
Ninja ran multiple C++ compilations, not because of a compiler warning.
The source-consumer retry with `CMAKE_BUILD_PARALLEL_LEVEL=1` passed in
199.24 seconds, including both independent application configurations and the
no-unwanted-installation check. This was a local resource constraint; CI
already bounds nested builds to two parallel jobs. The native MSVC driver
repair and complete strict compiler/SDK matrix need the next GitHub Actions
run for final confirmation. No C++ production source or generated reference
page changed in this maintenance slice; pinned clang-format and Doxygen are
not available in the local environment. The uppercase ILCPL directory was
left in place so relocation can be an independent change after strict green.

## Compile-time CType capabilities and semantic expansion

Main is based on the merged context-bubble checkpoint `c9005544`. This slice
retains the existing common semantic and native storage contracts, but replaces
40 net virtual declarations (69 to 29 including the destructor) with ordinary
concrete operations and a single generated capability-table hook. Concrete
callers can use independent C++20 concepts; the erased facade preserves the
existing specialized-operation behavior. Custom specialized descriptor subclasses
must migrate to the capability provider contract and be rebuilt.

TDD red states were observed for missing numeric capability concepts, missing
concrete packed-field construction, missing line/rectangle/semantic identities,
missing variant descriptors, and the absent original-declaration accessor for
overridden properties. The corresponding positive, invalid-input and rollback
regressions are in `tests/type_capabilities.cpp`, `tests/semantic_expansion.cpp`,
`tests/variant_types.cpp` and `tests/asset_context.cpp`. No failing intermediate
commit is retained.

Local Clang Debug (`-O0 -g0`, core configuration, `-Wall -Wextra -Wpedantic
-Werror`): 30 selected CTest suites passed, including configured Binary,
promoted editing, native dispatch boundaries, reflection/storage layout,
existing types, semantic defaults, associative/geometry/image/localization,
context and catalog isolation, editor and scripting, graph identity, smart
objects, metadata, static enums, resource collections/retention, runtime
classes and runtime-owned values. The final four focused suites (capabilities,
semantic expansion, variants and asset contexts) passed again after adding the
custom descriptor and original-property tests. Independent new header probes
passed. GCC strict syntax compilation passed for the new capability, geometry
and variant regression sources. Python CI utilities: 81 passes and two skips;
public type naming and coding-style synchronization guards passed.

This is selected local verification, not a complete CI/SDK matrix result.
Pinned clang-format and Doxygen are unavailable locally; reference generation
and external strict CI remain to be run. Native variants are intentionally
separate from contextual supplemental storage. Generalized compound overrides,
self-reflected/persistent contextual definitions and historical specialized image codecs
remain outstanding. See [semantic types](semantic-types.md) for the migration,
wire and capability contracts and their limits.

### Continuation: invocation transport and explicit compound overrides

The interrupted committed main at `9d5fce8` was recovered from its verified
bundle. This continuation removes one further virtual declaration and one
invocation-only object capability operation from `CType` (69 to 28 virtual
declarations including the destructor across both checkpoints). Both reference
transport operations now use the native return signature generated by
`CMethod`. Red compile tests established the missing method APIs and contextual
alternate-descriptor registration. A red runtime test exposed the missing
framed Binary compound override path. The corresponding implementations pass
all of those regressions, including invalid wrappers, failed registrations,
reference-bearing alternate rejection, per-object compound and variant
storage, frozen-context validation, typed edit/undo/redo, byte-exact Binary
replay, and malformed/truncated read rollback.

Final Clang 17 Debug core build with `LO6RS_WARNINGS_AS_ERRORS=ON` and
`ILCPL_WARNINGS_AS_ERRORS=ON`: 26/26 selected CTest suites passed, including
configured Binary, capability and semantic-expansion tests, variants,
contextual overrides, asset contexts/catalogs, methods, native boundary,
runtime dispatch, editor/script behavior, unknown inference and definitions,
graphs/smart objects, geometry/defaults/associative types, localization,
reflection layout, runtime values and generated bridges. The added narrow
serialization headers compiled in isolation. GCC 14.2 independently compiled
and ran both the contextual-override and method regressions with
`-Wall -Wextra -Wpedantic -Werror`. The contextual-override suite passed
Clang AddressSanitizer and UndefinedBehaviorSanitizer with leak detection and
halt-on-UB enabled. A standalone concept/header probe compiled with Clang
`-fno-rtti`; this does not qualify the whole library as RTTI-free. The Python
CI utility suite passed 81 cases with two skips. Public type naming and
coding-style synchronization guards passed.

The full external compiler/SDK matrix, pinned clang-format and Doxygen
regeneration remain unqualified. Existing generated reference files and the
ILCPL sublibrary were not changed. Remaining work includes persistent,
self-reflective contextual definitions, automatic compound schema inference,
explicitly safe native constraint relaxation, and historical specialized image codecs.
See [explicit compound overrides](asset-contexts.md#explicit-compound-overrides)
for the new registration, physical-format and lifetime constraints.


## Canonical fallback representation (2026-12-06)

Starting from `68b154c` on main, the promoted recovery and contextual override
paths now retain `CFallbackValue`: four storage alternatives and the exact
semantic descriptor. No native property layout or existing wire encoding is
changed. The compound alternative owns a native value box; unknown physical
layouts still require the existing proof or opaque preservation contract.
The localized text carrier distinguishes literal wire text without changing
the localized-key wire schema. No new virtual declaration was added to CType.

TDD regressions first failed for the missing fallback interface and later for
PMR literal storage. The final focused suite passed GCC and Clang Debug with
`-Wall -Wextra -Wpedantic -Werror` and Clang ASan/UBSan with leak detection.
All 21 selected CTest suites rebuilt and passed under the strict Clang policy,
including Text/Binary contextual recovery, custom-format population inference,
allocator rollback, editor and scripting sessions, localization and variants.
Seven independent-header probes and the guide's standalone example compiled.
Python CI utilities reported 81 passes and two skips; public naming and style
synchronization guards passed. Native MSVC, Apple Clang, optional SDK adapters
and full external CI remain unqualified in this session. Pinned clang-format
and Doxygen regeneration were not available; generated references are unchanged.

## Live descriptor self-reflection foundation

Recovered the completed fallback implementation at `07c70f2` on main.
TDD red cases established the missing live descriptor ancestry/bootstrap,
then the unsafe shared generic identity of distinct numeric descriptors.
The new `self_reflection.hpp` opt-in initialization publishes the actual
CClassInfo, CProperty and CType metaclasses, with a self-referential class
metaclass and exact fixed-width numeric descriptor identities. Tests cover
read-only live inspection, exact uint64 limits/defaults, metaclass-based
checked downcasts, additional concrete descriptor registration and failure
rollback, editor and explicitly exposed script navigation, const ILCPL
handles, context-local descriptor lifetime, and rejected ordinary object I/O.
The lightweight CObject base retains the value-only/no-metadata-provider
contract. The aggregate CContext contract had been unintentionally lost in
the earlier asset transaction change (the pre-existing aggregate assertions
in context_contract and memory/context_binding failed); an opaque copyable
transaction-state subobject restores aggregate construction without exposing
its private state. The original assertions are retained.

Final Clang Debug warnings-as-errors build: 84 selected CTest cases passed
(core reflection, fallback/override/asset-context, runtime classes,
editor/scripting/ILCPL boundary, generated bridges, context and graph
contracts, and allocation-failure/PMR inventory), plus the rebuilt catalog
and configured Binary suites (2/2). GCC independently compiled and passed
the new complete self-reflection regression with
`-Wall -Wextra -Wpedantic -Werror`. The independent value-only consumer linked
without a metadata provider. Updated standalone resource and reflection
header guards passed. A standalone capability/concept probe compiled with
`-fno-rtti`; the complete library is not qualified as RTTI-free. Python CI
utilities passed 81 cases with two skips. Public type naming and style
synchronization guards passed.

The full external compiler/SDK matrix, pinned clang-format and Doxygen
regeneration are unqualified. ILCPL and generated reference files are
unchanged. Live metadata is intentionally inspection-only; persistent schema
reconstruction, remaining concrete descriptor families, method/parameter
metadata and historical specialized image codecs remain future milestones. See
[self-reflection](self-reflection.md) for explicit bootstrap, native layout
changes, registration, lifetime, and security boundaries.

## Callable self-reflection and portable runtime-class declarations

Recovered `b86a3f4` on main. TDD red cases established missing CMethod and
CParameter ancestry/inspection and the missing structural CType methods;
the new schema test originally failed to compile because its public header
was absent. The implementations expose the actual method/parameter objects,
including defaults through the existing copy contract, and additional CType
structural information without adding specialized CType virtual operations.
The schema document transports declarations using ordinary reflected object
serialization. Its allowlisted typed codecs and independent installation
transaction reconstruct inherited runtime classes without publishing partial
batches or restoring executable bindings. Tests cover exact scalar widths,
bounds and defaults, custom compound codecs, unknown/ambiguous/lossy codec
rejection, malformed schema arguments, duplicate and unauthorized class
names/bases, strict/frozen policies, nested-transaction rejection, limits,
context lifetime, loading ordinary instances, and canonical Text/Binary/Wire
schema round trips. See [portable runtime schema](schema-definitions.md).

The selected Clang Debug warnings-as-errors CMake build passed 34/34 CTest
suites, covering the new schema and callable reflection, value-only linking,
methods and native dispatch, editor/scripting, runtime classes, asset contexts
and overrides, generated bridges, fallback values, metadata, graphs,
configured Binary, stream components and other serialization regressions.
The latest schema-only changes also passed the independent Clang strict-warning
regression. GCC independently compiled and passed schema and self-reflection
regressions with `-Wall -Wextra -Wpedantic -Werror`. The Python CI utility
inventory passed 81 cases with two skips; public naming and style synchronization
guards passed. The complete external compiler/SDK matrix, pinned clang-format,
Doxygen regeneration and sanitizers have not been qualified for this pass.
ILCPL and the generated API reference remain unchanged.

The portable document intentionally covers declarations, not every asset-context
service or arbitrary native metadata. Inherited executable overrides and
class/property attributes are not silently copied into it. Nested transactional
schema installation, general compound schema inference and specialized image
codecs remain outstanding. Further self-reflection should follow the
[configurable serialization milestone](stream-formats.md#next-configurable-serialization-milestone)
and representative historical asset requirements.

## Header-driven schema installation savepoint

Recovered `4e5d5a2` on main. The new header/payload regression compiled and
failed before implementation because schema installation rejected an active
asset transaction. It now passes with a private class-only savepoint that
preserves the enclosing state and publishes the completed inventory only into
the active read. Tests cover a caught failure in the second class, duplicate
batch rejection, existing staged class identity, context-copy visibility,
read-start callback installation without recursion, nested frozen rejection,
and a version byte followed by a configured Binary schema and Text tree.
A truncated tree rolls back both the staged definitions and the version-selected
compatibility mode; a successful tree uses the new definitions and commits both.

Clang Debug strict-warning CMake build: all six selected CTest suites passed
(schema definitions, asset context, asset catalogs, contextual overrides,
stream profiles, stream field contract). The expanded schema regression also
compiled and passed independently under GCC with `-Wall -Wextra -Wpedantic
-Werror`. Public type naming and style synchronization guards passed. Existing
wire encodings and ILCPL are unchanged. Full external CI, SDKs, sanitizers,
pinned clang-format and generated Doxygen reference remain unqualified here.
The next milestone is the configurable physical serialization plan, including
stable component identities and declarative header/version selection. See
[header schema integration](schema-definitions.md#installing-a-schema-from-a-document-header)
and [stream formats](stream-formats.md#next-configurable-serialization-milestone).

## Portable physical component profiles

Started from the user-supplied, formatted and documented `be8405e` main
checkpoint. The new physical profile regression initially failed to compile
because the public declaration API did not exist. `CPhysicalProfile` and
`CPhysicalBinding` now provide reflected, serializable data declarations;
`CPhysicalComponentRegistry` resolves stable, typed, immutable component
identities into the existing compiled document formats. Tests compare all
four default profile encodings byte-for-byte against the direct configuration,
compare a customized Binary profile against an equivalent direct plan, and
round-trip declarations through Text, Wire and configured Binary. They also
cover custom Text/Wire profiles, graph identity, registry lifetime, auxiliary
section placement and corruption, missing dependencies, invalid versions,
wrong component families, duplicate slots/IDs, supplemental metadata,
revision and representation constraints, and declaration limits.

Clang Debug CMake build with LO6RS and ILCPL warnings-as-errors: all seven
selected CTest suites passed (physical profiles, stream profiles, stream
components, stream field contract, configured Binary, schema definitions and
asset context). The independent public-header probe compiled. The final new
regression also passed GCC `-Wall -Wextra -Wpedantic -Werror` and Clang
AddressSanitizer/UndefinedBehaviorSanitizer with leak detection and halt-on-UB.
Python CI helpers: 81 passes and two skips. Public type naming and style
synchronization guards passed. The existing production serializers, ILCPL
and previously generated API reference are unchanged. The full external CI/SDK
matrix, pinned clang-format and new Doxygen generation have not been run.

The physical operation audit and stable identity vocabulary are in
[stream formats](stream-formats.md#portable-physical-profile-declarations).
The new data declaration covers component/role bindings and auxiliary section
placement, not all executable configuration knobs. General parameter
records, header-driven version/profile selection, additional physical codecs,
class-dependent positional layouts and historical fixture acceptance remain
outstanding. No changes to default wire encodings are intended.


## Development freeze and corrected version-selection contract

Recovered the verified physical-profile checkpoint `e8116cf`, a direct
descendant of the user's formatted `be8405e` revision. The earlier records
that propose header-driven physical-profile selection are superseded by the
2026-12-06 owner clarification in the design decisions and stream-format
guide. This freeze changes handwritten documentation only; no executable
changes or new test claims. The preceding checkpoint's seven-suite Clang,
focused GCC and sanitizer results apply to the unchanged production and test
sources. Full CI and generated-reference qualification remain outstanding.
See [continuation handoff](development/continuation-handoff.md).

## CI portability repair after the development freeze

Recovered full main history at `9210bb7` (code checkpoint `e8116cf`). The
owner's supplied GitHub Actions log archive `logs_129110208313.zip` tested the
ancestor `be8405e`, not the recovered HEAD. Its GCC Debug and Release full SDK
runs passed 297/297 each, and coverage passed 295/295. Both Linux Clang runs
and both Apple ARM64 runs failed the same two generated-method negative
contracts; MSVC Debug and Release failed compiling the memory-documentation
and metadata callers; formatting passed. Generated API reference failed the
freshness check, including 64 untracked generated pages on that revision.

The original two negative tests reproduced locally under Clang 17 with
warnings-as-errors before the repair. Rejected reference-returning signatures
no longer instantiate temporary value unboxing. Generated local bridge classes
can reach the existing completeness assertion without the secondary Clang
abstract-final-class diagnostic. No test expectation, classifier, warning
option or supported configuration was relaxed. Capability generation now
selects the throwing and noexcept binders explicitly rather than depending on
MSVC function-pointer overload deduction. The opaque context state has an
accessible empty constructor for aggregate initialization; live-state copy,
assignment and data remain private. Regression coverage verifies the original
aggregate and copy contracts and exact capability result/noexcept constraints.

Local Clang 17 Debug with warnings-as-errors: eight runtime CTest suites passed
(context contract, type capabilities, fallback values, generated bridges,
asset context, schema definitions, self-reflection and physical profiles). Six
generated-method negative compilation contracts passed, including the two
original red cases. The metadata caller, documented memory caller and the
selected independent reflection/physical-profile header probes compiled.
GCC 14.2 strict-warning capability regression built and passed. The metadata
caller, documented memory caller and context contract also passed Clang syntax
checks using the local Boost.Any backend. These checks are not MSVC or Apple
Clang qualification. No complete local matrix or new sanitizer run was done.

The pinned clang-format 23.1.1 and Doxygen 1.18.0 were not installed locally.
The generated API reference remains stale; regenerate both trees using the
pinned tools before pushing, stage new pages as well as modified/deleted pages,
and rerun full external CI. Do not advance to the version-notification feature
increment until that baseline is qualified. Neither the physical plan nor the
application-owned compatibility policy was changed by this repair.

## MSVC unreachable-code follow-up (2026-12-07)

The supplied CI archive `logs_129145878783.zip` tested `01bc149`. Both
GCC all-SDK lanes passed 298/298, GCC coverage passed 296/296, and both Linux
Clang lanes (including ASan/UBSan) passed 293/293. Apple ARM64 Debug passed
294/294, and Apple Intel Debug and ARM64 Release passed 293/293. Both generated
API reference trees matched their committed snapshots. MSVC failed during
compilation: Release reported 1,071 C4702 warnings and Debug reported 3,076,
all at five locations in four headers. C2220 was the resulting fatal warning
error, not a separate compilation defect.

Four unconditional compile-time scalar fallback returns now reside in
explicit discarded `else` branches. The remaining native-reader diagnostic
is consistent with the always-rejecting contextual list-index codecs. A
compile-time descriptor-required rejection avoids instantiating the validation
and assignment continuation for bare reads of that storage type. Its
semantic named-list descriptor remains usable in all configured formats.
No warning options, wire representations or existing test expectations were
relaxed. Added coverage exercises exact unsigned 64-bit observed bounds,
unsupported evidence and scalar layouts, and contextual named-list round trips
and bare read/write rejection without stream or catalog mutation.

The repair is based on `fdcf32c`, which preserves the CI-tested commit and
adds only the intervening serialization research documentation. Local Clang
17 strict-warning (`-Wall -Wextra -Wpedantic -Werror`, `-O0`) direct builds and
runtime executions passed asset catalogs, asset context and fallback values;
asset catalogs also passed with the locally available Boost.Any backend.
GCC strict-warning syntax compilation of the asset-context test passed. The
original MSVC diagnostics are the red baseline; native MSVC was not available
for local reproduction. The full local matrix, a new sanitizer run, and
pinned clang-format 23.1.1 and Doxygen 1.18.0 remain unverified. Regenerate
and stage both API reference trees before external CI. Feature development
remains separate from this repair.

### Additional strict control-flow diagnostics

The strict developer-build policy now selects Clang/Apple Clang's
`-Wunreachable-code-aggressive` or GCC's `-Wswitch-unreachable`,
`-Wduplicated-cond`, `-Wduplicated-branches` and `-Wlogical-op`. MSVC `/WX`
remains unchanged. The same private flags apply to ILCPL and the independent
consumer fixtures; exported package targets do not acquire them. The existing
baseline `-Wall -Wextra -Wpedantic` settings were not broadened in this change.

Local Linux Clang 17 and GCC 14.2 Debug configurations (`-O0 -g0`) each
produced 636 compilation database entries containing the requested strict
flags. Both compilers built and passed the five focused LO6RS runtime suites
(physical profiles, generated bridges, type capabilities, asset contexts and
asset catalogs), four ILCPL native function/class suites (including their
no-exceptions/no-RTTI variants), the compiler-policy fixture and the relocated
ILCPL install contract. The new negative probes verify the exact fatal
warning diagnostic for deliberately unreachable Clang returns and all four
GCC warning flags. No C++ implementation changes or warning suppressions were
needed. Committed API reference checks passed; Doxygen was not regenerated.
Both compilers also passed the installed LO6RS consumer contract; the source
consumer configured successfully with all 15 compilation commands using the
intended strict policy for each compiler. The source-consumer builds and
isolated ILCPL source-build contracts were not completed in this increment.
The full 782-step build per compiler, complete test matrix, Apple Clang,
MSVC, optional SDK combinations and pinned formatting remain unverified.

### Embedded ILCPL source relocation

Moved the 192 tracked files in the former top-level ILCPL directory to
`embedded/ilcpl/`. Updated build, CI, coverage, reference validation, style,
formatting and documentation paths without changing public names, C++ source
contents or generated API pages. Updating coverage fixtures before the
collector reproduced three errors; after the path corrections all 83 CI
utility tests completed successfully (two skips), as did 21 formatting-tool
tests and both 11-test documentation-tool suites.

Linux GCC 14.2 and Clang 17 strict Debug builds each passed six standalone
ILCPL tests: smoke, native functions, native functions without exceptions or
RTTI, compiler policy, independent source-build contract and relocated install
contract. Both also passed the embedded ILCPL smoke test and LO6RS native
boundary regression. These are focused checks, not full matrix qualification.
The nested source-build contracts took approximately 75–82 seconds in this
concurrent local run. Pinned clang-format and Doxygen regeneration, the full
build/test matrix, optional SDKs, Apple Clang and MSVC remain unverified.

An advisory Clang 17 `-Weverything -Wno-error -fsyntax-only` probe of the
ILCPL smoke translation unit succeeded with 2,209 warnings, mostly older
C++ compatibility diagnostics. Signedness and switch warnings warrant a
separate audit; no permanent warning-policy change was made for this probe.

### General Base64 payload adaptation

Starting from `1cf7460`, added bounded canonical padded Base64 field
adaptation over independently selected framing, representation and staging
budget contracts for transformed payloads, and stable preconfigured physical
profile IDs. Tests were introduced before the implementation; the initial
missing adapter and the later semantic string budget regression were both
observed failing before correction. Existing default wire formats are
unchanged. The tests cover RFC 4648 vectors, every byte value, malformed and
noncanonical padding, byte limits, complete consumption, independent skipping,
recursive transformation, invalid consumer continuations, configured Text
and packed Binary profile composition, and an independently serialized nested
dictionary Binary graph with shared identity. The test-and-documentation
changes do not qualify historical asset compatibility or external dictionary
transport.

Linux Clang 17 with the strict CMake policy passed the Base64 payload,
physical-profile and stream-field continuation suites, including standalone
header probes (three CTest entries, 0.03 seconds combined). Linux GCC 14.2
with the strict control-flow warnings passed the Base64 payload and final
physical-profile suites and an independent Base64 header compilation probe.
The Base64 payload suite also passed Clang ASan/UBSan. All 32 documentation
converter and reference-check utility tests passed. These are focused local
checks, not the full CI matrix. The pinned clang-format and Doxygen tools
were unavailable, and generated API pages require regeneration and staging.
The preceding external CI run was pending at the start of the increment.


### Strict warning probe and sparse-cycle CI repair

CI run 129337971786 tested `1cf7460`: GCC Release and Debug each passed
298 tests and GCC coverage passed 296; both generated API references matched.
Both MSVC builds compiled successfully but the ILCPL compiler-policy fixture
failed because the deliberately deprecated call emitted no warning in its
lenient target. Linux Clang and both Apple Clang lanes rejected the same
unreachable return in the sparse-cycle test's deliberately throwing loader.

Applied repairs on top of `1449109` to preserve the subsequent Base64 work.
The throwing loader now declares its result type explicitly, removing the
unreachable statement without altering the failure and rollback assertions.
The two MSVC deprecation probes now explicitly enable `/W4` (C4996 is a
level-3 warning), without changing the strict target's `/WX` or other warning
policy. The fixture distinguishes actual fatal and nonfatal deprecation
diagnostics, with regression examples for MSVC C4996/C2220, GCC and Clang,
and rejects source-marker-only evidence and unrelated failures.

Reproduced the sparse-cycle compilation failure under Clang 17 before the
repair. Afterward, strict Clang 17 Debug and GCC 14.2 Release each passed the
six selected CTest suites: sparse cycles, catalog retention, catalog
mutations, Base64 payload, stream field contracts and ILCPL compiler policy.
The sparse-cycle suite also passed Clang ASan/UBSan. No warning suppression,
production code change or disabled test was introduced. The full matrix and
native MSVC verification remain pending. Pinned clang-format and Doxygen
were unavailable; the preceding Base64 public-header changes still require
fresh generated documentation before the next CI submission.

### Cross-catalog throwing-loader CI repair

CI run 129387267773 tested `b1fc76a`. GCC Release and Debug passed all
299 tests; GCC coverage passed all 297. Both MSVC configurations passed
all 292 enabled tests (the existing native runtime diagnostic probe was
still disabled). Formatting and both generated API reference checks passed.
The four supplied Linux and Apple Clang jobs stopped at the same
`-Wunreachable-code-return` diagnostic in `tests/cross_catalog_loading.cpp`.

As in the earlier sparse-cycle repair, declare the deliberately throwing
loader's `std::unique_ptr<CLogged>` return type explicitly instead of
using an unreachable return for type deduction. Preserve the local object
and all cleanup, prerequisite retention, and purge-order assertions.
A source scan found no other immediate same-indentation throw/return
patterns in C++ files under tests, include, src, embedded/ilcpl or examples;
this is a heuristic, not a complete control-flow analysis.

Locally reproduced the diagnostic with strict Clang 17 Debug CMake flags.
After the repair, cross-catalog loading, sparse cycles, catalog mutations
and catalog retention passed CTest (4/4, 0.15 seconds). The repaired suite
also passed strict GCC 14.2 at `-O2` and strict Clang ASan/UBSan at `-O0`.
An optimized sanitizer compilation exceeded the local execution limit.
Both committed-reference comparisons passed; no public headers changed.
Full builds, pinned formatting, fresh Doxygen and external CI at the
new commit were not run locally. No compiler policy or test assertions
were relaxed.


## Bounded bit cursor foundation (2026-12-07)

Starting from `7d9ebdc` (owner reports the latest external CI completed except
for Apple ARM runner capacity cancellation; actual rerun not independently
verified), design-only commit `79ccbb2` records the agreed encoding/framing,
reader-knowledge and negotiated Wire contracts. The following bounded cursor
increment adds only a memory-backed transport primitive and its tests. No
existing format codec or wire bytes changed. Red step: the new test failed
compilation on the missing header before implementation. Strict Clang 17 Debug
CMake/CTest passed bit cursor, Base64 and field-continuation suites; the final
three tests took 0.03 seconds. GCC 14.2 optimized direct test and Clang 17
ASan/UBSan direct test passed with `-fno-exceptions -fno-rtti` and applicable
strict control-flow warnings. CMake includes an independent double-include
header probe with the configured-format include poisoned. Both committed
reference snapshot checks passed *without regeneration*; they do not qualify
new API documentation. No actual Doxygen 1.18.0 or clang-format 23.1.1, full
C++ test matrix, MSVC or Apple Clang validation was performed locally. The new
public header needs generated API reference regeneration and staging.


### Shared bit component and aligned byte bridge (2026-12-07)

Starting from `3e85131`, add fixed-bit boundary contracts, a bounded
unsigned bit codec and a bridge to existing byte continuations. Preserve
existing byte paths and reject bit-only contracts in byte-only compilers.
Red step: the new component suite failed compilation on the missing header.
Focused strict Clang 17 Debug CMake/CTest passed bit cursor, bit components,
Base64 payload and field-continuation suites (4/4, 0.05 seconds). The new
component suite also passed strict GCC 14.2 and Clang 17 ASan/UBSan direct
builds; the independent header probe compiled. The first combined rebuild
was interrupted, and the four selected targets were then rebuilt and tested.
The bridge stages bounded bytes, requires exact consumption, and does not
provide rollback of arbitrary callback effects. Compiled document bit plans,
stream-backed transport and the full compiler matrix remain unqualified.
Pinned clang-format 23.1.1 and Doxygen 1.18.0 were unavailable; public API
reference regeneration and staging remain required before external CI.


### Bit-length-prefixed sequential payloads (2026-12-07)

Starting from `6cbaddb`, add `CBitLengthFrame` and an explicit bit-length
prefix boundary for byte-aligned envelopes. Red step: the new frame test
failed compilation because its header did not exist. Strict Clang 17 Debug
CMake/CTest rebuilt and passed bit cursor, bit component, bit frame, stream
field contract and Base64 payload suites (5/5, 0.04 seconds). The standalone
header probe compiled. Strict GCC 14.2 optimized direct build and Clang 17
ASan/UBSan direct build passed the new frame suite. Tests exercise a
non-seekable stream across multiple I/O chunks, exact extent, independent
skipping, padding validation, failed continuations and Base64 composition.
The frame uses bounded memory staging, not a general stream-backed bit cursor.
Existing default wire representations are unchanged; compiled document bit
execution remains outstanding. Pinned formatting, fresh Doxygen, full C++
matrix and external CI remain unverified; regenerate and stage API reference
pages before external CI.

### Composable framed indices (2026-12-07)

Starting from `024534a`, add `framed_index()` with independent numeric
encoding, scalar framing and bounded transformation. The owner confirms the
prior external CI baseline `7d9ebdc` passed every job, and explicitly requires
both physical bit-packing directions. Existing cursor tests cover both packing
and value significance orders at every bit offset and width. Red step: the
new test failed compilation on the missing factory. Strict Clang 17 Debug
CMake/CTest rebuilt and passed six focused suites (framed index, bit cursor,
bit component, bit frame, Base64 and field continuation). A duplicate generated
header probe path was corrected before successful configuration. The independent
header probe compiled; strict GCC 14.2 optimized and Clang ASan/UBSan direct
builds passed the new suite. Tests cover the quoted Base64 big-endian length,
collection counts, nested frames, both bit-packing directions with a composed
bit count, invalid boundaries, malformed input, overflow and byte budgets.
Both committed reference snapshot checks passed without regeneration. No
changes to default formats or native bindings; full CI, pinned formatting,
fresh Doxygen and reflected recursive configuration remain outstanding.

### Configurable single-byte delimiter framing (2026-12-07)

Starting from `17c8166`, extend the existing terminator implementation with
optional opening markers and configurable one-to-one prefix escape mappings.
Red step: strict Clang compilation of the new test failed on the missing
`delimited_field()` factory. Strict Clang 17 Debug CMake/CTest rebuilt and
passed seven focused suites (delimited field, framed index, bit cursor, bit
component, bit frame, Base64 payload, and field continuation), 0.05 seconds.
The independent fields header probe compiled. Strict GCC 14.2 optimized and
Clang 17 ASan/UBSan direct builds passed the new suite. Golden examples cover
comma escaping, asymmetric delimiters, custom reserved-byte replacements,
all byte values, independent skipping, invalid mappings, malformed input,
limits, failed writers, legacy bytes and Base64/index composition. Both
committed reference snapshot checks passed without regeneration. The rolling
serialization checklist records completed building blocks versus outstanding
integration and deferred research. No existing default format or legacy
framing contract was intentionally changed. Multi-byte/doubling/indentation
framing, recursive reflected configuration, full external CI, pinned formatting
and fresh Doxygen remain outstanding. Regenerate and stage API reference pages
before external CI.

### Strict Unicode scalar and counted-string codecs (2026-12-07)

Starting from `4ee187a`, the initial new test failed compilation on the missing
Unicode header. Strict Clang 17 Debug CMake/CTest rebuilt eight focused suites
(Unicode strings, delimiter, framed index, bit cursor, bit components, bit
frames, Base64 payload and field continuation); all passed in 0.06 seconds.
The independent Unicode header probe compiled. Strict GCC 14.2 optimized and
Clang ASan/UBSan direct builds passed the new Unicode suite. An initial direct
link omitted the test allocator implementation; subsequent direct builds
included it. Tests cover UTF-8 and both UTF-16 byte orders, all three count
units, scalar boundary values, invalid encodings, split declared extents,
limits, consecutive fields, BOM/combining sequence preservation, legacy raw
bytes and composed counts. Both committed API reference checks passed without
regeneration. No default profile or existing byte encoding intentionally
changed. Full matrix, pinned formatting and fresh API generation remain
unverified. Stage generated public API pages before external CI.

### Configurable fixed-width numerical encodings (2026-12-07)

Starting from `483bf5e`, the initial test failed compilation on the missing
numeric header. Strict Clang 17 Debug CMake/CTest rebuilt nine focused suites
(numeric encoding, Unicode strings, delimiter, framed index, bit cursor, bit
components, bit frames, Base64 and field continuations); all passed in 0.05
seconds. The independent numeric header probe compiled. Strict GCC 14.2
optimized and Clang ASan/UBSan direct builds passed the new numerical suite.
The tests exercise every signed bit width, both packing and significance orders,
every starting bit offset, signed extrema and overflow without mutation,
physical byte widths 1–8, both byte orders, checked widening/narrowing,
truncated input and Base64 framing. Both committed reference snapshot checks
passed without regeneration. No existing default encoding was changed. The
design clarifies that plan preparation is ordinary C++ component resolution and
validation, not JIT or generated code. Full external CI, pinned formatting,
fresh Doxygen, arbitrary byte permutations, additional variable-length codecs
and integrated document bit transport remain outstanding. Regenerate and stage
public API reference pages before external CI.

### Canonical variable-length integer encodings (2026-12-07)

Starting from `2c67420`, the new test initially failed to compile because the
variable-integer header did not exist. Strict Clang 17 Debug CMake/CTest built
and passed ten focused suites, including the new standalone header probe,
in 0.06 seconds of test runtime. Strict optimized GCC and Clang ASan/UBSan
also passed the final variable-integer suite. Golden fixtures cover both
base-128 group orders, signed ZigZag and compatibility with legacy LE Wire
integer bytes. Tests exercise native widths, group transitions through bit
63, signed extrema, overflow, truncation, nonminimal encodings, following
field boundaries, Unicode scalar range holes, invalid UTF-8/UTF-16, and
composition with quoted Base64 and counted strings. Both committed API
reference snapshot checks passed without regeneration. No default format
changed. Full matrix, pinned formatting and fresh Doxygen remain unverified;
regenerate and stage the public API pages before external CI. Next prioritize
reflected parameterized component preparation rather than more primitive
codecs.

### Initial reflected component parameters (2026-12-07)

Starting from the owner's formatted and Doxygen-regenerated commit
`c1bad77998c95851874a71c1aed22846f0dd075d`, added tests first; the initial
syntax check failed on missing parameterized-profile and definition classes
(and an incorrect test-only direct configuration factory, subsequently
corrected). Strict Clang 17 Debug CMake built the physical-profile suite and
its independent header probe; CTest passed 1/1 in 0.02 seconds. Strict GCC
14.2 and Clang 17 ASan/UBSan direct builds at `-O0` passed the complete
physical-profile test executable, including the legacy profile tests.
The new cases exercise 24-bit BE/LE integer definitions against directly
configured plans, strict Text/Binary/Wire bootstrap graph round trips,
immutable prepared plans after declaration edits, duplicate and reserved IDs,
null and unsupported definition classes, supplemental fields, width and enum
validation, collection and string limits, wrong-family and Text-compatibility
rejection, and registry isolation after failed preparation. Both committed
API reference snapshot checks passed without regeneration. No existing default
format or legacy profile schema was changed. The new envelope supports a
single typed definition family; recursive composition and host definition
factory registration remain outstanding. Pinned formatting and fresh Doxygen
regeneration for the new header edits, wider regression suites and external
CI remain unverified.

### Trusted recursive component definitions (2026-12-07)

Starting from `e83f54192f7b83a8eddd2de33a16230cf7dae99d`, wrote the recursive
profile tests first; the initial syntax check failed on the missing reflected
composed classes and factory API. An initial strict Clang build identified an
unused bridge-contract constant in the test-only class; using the existing
class-registration macros corrected this without suppressing warnings. The
final strict Clang 17 Debug CMake build included the independent public-header
probe; CTest passed the complete physical-profile suite (1/1, test 0.02 s,
total 0.03 s). Strict GCC 14.2 and Clang 17 ASan/UBSan direct builds at `-O0`
passed the same complete executable. The new tests exercise a fixed-width
integer composed with a profile-local Base64 field and a host-registered
custom outer field, shared and out-of-order definitions, direct-plan byte
comparison, Text/Binary/Wire bootstrap round trips, missing and wrong-family
references, cycles (including self-reference), depth and dependency-ID limits,
repeated references, unsupported classes, null and duplicate factories,
undeclared dependencies and preservation of registry/prepared-plan isolation.
Existing default profile bytes still match direct defaults. Both committed
API reference snapshot checks passed without regeneration. The resolver is
iterative; local depth is limited, but preconfigured host components are
opaque leaves. Trusted callbacks' external side effects are not transactional.
Full reflected codec coverage, broader regression inventory, complete external
CI, pinned formatting and fresh Doxygen remain unverified.

### Reflected index and string composition (2026-12-07)

Starting from `646361fbe980bfafd946407ce390014fea6d5734`, added tests
first; initial Clang syntax compilation failed on the missing reflected
index/string/delimiter definition classes. Strict Clang 17 Debug CMake built
and ran the complete physical-profile test suite including the independent
public-header probe (CTest 1/1, test 0.02 s, total 0.03 s after the expanded
mapping tests). Strict GCC 14.2 and Clang 17 ASan/UBSan direct builds at
`-O0` passed the same complete executable. Tests exercise a fully local
reflected 32-bit network-order index, delimiter/escape table, Base64 field,
framed index and length-prefixed string, compare against direct configuration,
check exact quoted Base64 length bytes with and without comma escape mappings,
read a cyclic object graph, and round-trip both declarations through strict
Text/Binary/Wire bootstrap reads. Invalid byte values, conflicting and oversized
mapping tables, supplemental mapping data, invalid order, wrong-family and
missing dependencies, Text incompatibility and prepared-plan isolation are
covered. Previous default profile byte comparisons continue to pass. Both
committed API reference snapshot checks passed without fresh generation.
No existing default format or legacy profile schema changed. Direct preparation
uses a hard 256-entry mapping bound; other index/string family definitions,
length-framed fields and counted collections remain outstanding. Pinned
formatting, fresh Doxygen, the wider regression inventory and external CI
are unverified for this increment.

### Reflected field lengths and counted collections (2026-12-07)

Starting from `0152023b2370f9329878097a28c5a5943ec099f9`, wrote the Binary
profile acceptance test first; strict Clang syntax compilation failed on
the two absent definition classes. Strict Clang 17 Debug CMake built the
complete physical-profile target, including its independent header probe;
CTest passed 1/1 (test 0.06 s, total 0.07 s). Strict GCC 14.2 and Clang 17
ASan/UBSan direct builds at `-O0` passed the complete executable. A single
local network-order 32-bit index is used for Binary revision-2 index/count
slots and the length-framed field and counted collection definitions.
The tests compare bytes against direct configuration, reconstruct a cyclic
graph and round-trip the reflected declaration through Text, Binary and
static Wire bootstrap formats. They reject missing/wrong-family dependencies
and revision-1 overrides, and verify byte-order changes affect new plans only.
Previous default byte comparisons still pass. Both committed API reference
snapshot checks passed without regeneration. No default format or existing
profile schema changed. This does not generalize dictionary placement or
implement reader-knowledge analysis. Pinned formatting, fresh Doxygen,
wider regression inventory and full external CI remain unverified.

### Reader knowledge and schema fingerprints (2026-12-07)

Starting from `31dea75970f176e1620a267b37e19c083c770937`, four implementation
commits were made separately. Each was preceded by a failing syntax build
for the missing public API and passed focused tests before commitment.
`cf8343b`: initial scoped knowledge closure, evidence separation, optional
steps, missing prerequisites, bootstrap cycles and fidelity tests; strict
Clang and GCC and Clang ASan/UBSan direct builds passed. `8f754fe`:
prepared Binary structural knowledge analysis, embedded versus external
schema, version evidence and reordered custom section prerequisites;
strict Clang CMake physical-profile and knowledge tests passed. `b7bd1ed`:
pluggable digest evidence, CRC-32/ISO-HDLC golden vector, incorrect candidate,
wrong algorithm and custom algorithm collision behavior; strict Clang, GCC,
ASan/UBSan and CMake tests passed. `adfc7c7`: canonical ordered class dictionary,
per-class ancestry and resource mapping fingerprint inputs; strict Clang,
GCC and ASan/UBSan standalone tests passed. Tests include ordering, inheritance,
nested type layouts, malformed identities, bounds, missing versus empty
resource slots and inspected Binary schema comparison across different
physical section configurations.

Final strict Clang 17 Debug CMake build (including independent header probes)
and CTest passed 4/4: reader knowledge, digest, schema fingerprints, complete
physical profiles; total 0.06 s. Strict GCC 14.2 direct builds (optimized
standalone tests, unoptimized physical profiles) and Clang ASan/UBSan passed
all four executable suites. The first GCC physical-profile link omitted the
required empty metadata provider; recompiling with the normal provider passed.
Both committed API reference snapshot checks passed without fresh generation.
No existing default representation or old profile schema changed. Text/Wire
knowledge analysis, actual checksum metadata, canonical dynamic type mapping,
read-event provenance, minimum external prerequisite analysis and live Wire
negotiation remain outstanding. Pinned formatting, fresh Doxygen, wider
regression inventory and full external CI are unverified.

### Binary schema and resource mapping verification (2026-12-07)

Starting from `485c6e4`, five independently tested implementation commits:
`9237219` global embedded dictionary evidence; `1dc6b28` individual embedded
class evidence; `3c35395` external class candidate validation; `43756cd`
reflected digest bindings and sectioned external base; `6484455` external
ordered resource mapping section and custom section knowledge contracts.
The first three and fifth were driven by failing syntax compilation; the
reflected binding test compiled and failed at runtime on the unsupported
binding before implementation. Strict Clang standalone tests passed at each
implementation checkpoint before committing. The final strict Clang 17
Debug CMake build and CTest passed 6/6 (0.07 s total): schema validation,
resource mapping validation, reader knowledge, checksum, schema fingerprints,
and complete physical profiles. Independent header probes passed, including
new headers and targeted unchanged reflection-separation guards. Direct
strict GCC 14.2 and Clang ASan/UBSan at `-O0` passed both new validation
executables (schema validation through the external-class checkpoint and
resource mapping after its implementation). GCC/sanitizer builds of the
expanded physical-profile executable were not rerun this turn. Both
committed reference snapshot checks passed; fresh generation was not run.
Tests exercise revision and algorithm mismatch, corrupt/absent evidence,
embedded versus external layout knowledge, class ordering, direct-object
rollback, reflected bootstrap round trips, and ordered resource mapping
candidate mismatch/missing data. Resource evidence is not yet integrated
with an actual index codec. Existing defaults remain unchanged. Pinned
formatting, fresh Doxygen, full regression inventory and external compiler/SDK
CI remain unverified.

### Independent dictionary provision and encoding (2026-12-07)

Starting from `aec84d5`, five independently tested implementation commits:
`a4453ea` fixed ordered string snapshots, `c04f527` external string mapping
verification and canonical fingerprint, `eb6aebb` independent counted string
entries, `f461a1a` reflected count/entry bindings, `79c3076` fixed external
indexed class dictionaries. The first three and fifth began with failing
strict Clang syntax builds; the reflected binding test failed at runtime
on the missing binding before implementation. Each passed its focused
regression suite before commit. Tests include duplicate and missing entries,
budget limits, exact raw-byte spelling, preselected reordered mappings,
malformed framing and digest evidence, shifted class indices, writer layout
mismatch, both external mappings together, and strict bootstrap round trips.
Final strict Clang 17 Debug CMake build and CTest passed 8/8 (0.19 s total):
configured Binary, Binary schema validation, resource mapping validation,
Binary string dictionary, reader knowledge, checksum, schema fingerprints
and physical profiles, including the associated independent-header probes.
Strict GCC 14.2 and Clang ASan/UBSan direct `-O0` builds of the expanded schema
validation and string dictionary suites passed. The wider suites were not
rerun under GCC or sanitizers. Both committed API reference snapshot checks
passed without regeneration. No existing default format or profile schema
changed. External providers require trusted host selection; actual physical
external files, reflected provider bindings, dynamic vocabulary validation,
indexed resource resolution, and Wire negotiation remain outstanding.
Pinned formatting, fresh Doxygen generation and full external CI remain
unverified.

### Reflected dictionary sources and independent vocabulary evidence (2026-12-07)

Starting at `1ef8ecf`, six small implementation commits: `45d8941` external
provider bindings, `d8230c1` independent embedded class metadata, `0fb9755`
reflected class codecs, `8a99877` canonical dynamic vocabulary fingerprints,
`2a23215` actual vocabulary verification, `e48b7c0` reflected vocabulary policy.
Four new suites/extensions began with missing-API syntax failures; the two
reflected metadata/policy bindings began with missing-binding runtime failures.
Each implementation commit passed its focused strict Clang tests before commit.
Final strict Clang 17 Debug CMake build and CTest passed 8/8 (0.20 s total):
configured Binary, Binary schema validation, resource mapping validation,
Binary string dictionary, reader knowledge, checksum, schema fingerprints,
and physical profiles, including rebuilt relevant independent-header probes.
Strict GCC 14.2 direct `-O0` builds passed the schema fingerprints and schema
validation (including actual dynamic vocabulary verification); Clang ASan/UBSan
passed the expanded schema validation. The broader suites and expanded physical
profiles were not rerun under GCC or sanitizers this turn. Both committed API
reference snapshot checks passed without fresh generation.

Tests cover provider invocation counts and missing registry entries, wrong
component families, reordered candidates, distinct dictionary/object codecs,
canonical layout equality, malformed count/framing, independent dynamic tag
ordering and recursive layouts, missing/excess/corrupt evidence, empty and
populated vocabularies, native property reconstruction, and Text/Binary/static
Wire bootstrap round trips. Dynamic vocabulary validation uses an agreed
sectioned revision > 2 custom profile, not a new header flag; independent class
metadata uses flag 31 and requires embedded classes. The fixed external class
mode with dynamic evidence was not separately exercised with a nonempty
vocabulary. Existing default bytes and profile schemas are unchanged in the
regression coverage. Actual resource index resolution, automatic catalog
installation, external file storage, and Wire negotiation remain outstanding.
Pinned formatting, fresh Doxygen generation and full external CI remain
unverified.

### Verified resource indices and independent physical storage (2026-12-07)

Starting at `4817cc4`, five small implementation commits: `694b72b` immutable
resource mapping snapshots, `d564dc5` native indexed resource/list references,
`ca4ea36` standalone string dictionary storage, `2030cca` standalone class
storage and byte-source adapters, `3693d5d` independently named graph buffers.
Initial missing-API/header syntax tests were confirmed. An unpublished local
resource integration commit was amended after the integrated test exposed a
wrong expected class index in the new byte fixture (inherited CObject occupies
a class slot). The corrected fixture passed before the delivered commit;
no user history was rewritten.

Final strict Clang 17 CMake build and CTest: 7/7 passed (0.20 s total), including
configured Binary, schema validation, resource mapping validation, string
dictionary, section directory, stream components and physical profiles, and
the relevant independent-header probes. Strict GCC 14.2 and Clang ASan/UBSan
standalone builds passed all four targeted suites: resource mapping, schema
validation, string dictionary and section directory. The additional three
integrated suites were not rerun with GCC or sanitizers. Both committed API
reference snapshot checks passed without regeneration.

Tests cover null, absent/duplicate resource identities, mismatching digests,
reordered native and wire slots, exact encoded resource indices, ordinary
named-list references and named fallback; independently encoded string/class
mapping extents, limits, duplicate/truncated data, combined external mappings;
and exact contiguous versus staged graph bytes, reordered and empty sections,
invalid inventories, individual extents and total limits. The indexed mapping
section requires an agreed revision > 3; it resolves against existing native
catalogs, not automatically installed catalogs. Stored dictionary sources are
trusted callbacks. Graph section staging does not provide a multi-file
transaction or constant-memory multi-source reader. Pinned formatting, fresh
Doxygen generation and full external CI remain outstanding.

### Independent section routing, publication and reflected resources (2026-12-07)

Starting at `50803e7`, five implementation commits: `92b81b5`, `fc063aa`,
`d19b78c`, `9bf9a48`, `c457383`. Initial failing missing-API syntax tests
confirmed for each slice. Strict standalone Clang 17 tests passed before each
commit. GCC 14.2 and Clang ASan/UBSan standalone section-directory and physical-
profile suites passed after the final implementation. All tests retained strict
warnings-as-errors. Both committed API snapshot checks passed; no regeneration.

Tests cover exact staged bytes for all four document modes, default and reversed
section order, empty forests, wrong mode and destination rollback; complete
header/extent validation before source callbacks, missing/incorrect source
bytes and budget limits; failure injection at header, each section and commit
with host transaction rollback, and no callbacks for invalid inventories;
borrowed segmented reads crossing empty segments and exact EOF; reflected
resource provider/digest dependencies, three bootstrap formats, provider
sampling, mismatch, revision and family validation, and plan isolation. The
initial forest fixture incorrectly repeated one object identity; distinct
objects corrected the test before commit. No owner history was changed.

Physical routing validates extents but not semantic contents or all header
flags; ordinary decoding performs the remaining checks. The host guarantees
atomic publication, provider allocation bounds and native catalog installation.
No new on-disk manifest, implicit paths or constant-memory external streaming.
Pinned formatting, fresh Doxygen generation and full external CI remain pending.

Final CMake-integrated strict Clang build and CTest passed the complete
configured-Binary, binary section directory and physical-profile suites
(3/3), including their independent header probes. The initial broader
seven-target build was deliberately interrupted after 21 compilation steps
without diagnostics to prioritize these three suites; the other four suites
were not rerun. Optional SDKs were disabled for this focused local build.

### Nested formats and initial Wire negotiation (2026-12-07)

Starting at `c6b80e5`, six independently tested implementation commits:
`8afe204`, `99ff461`, `3d9ee26`, `5d1054a`, `d305aa8`, `267c664`.
Initial missing-API tests confirmed before implementation. Strict standalone
Clang 17 tests passed for each increment. The initial physical-profile build
exceeded its execution limit; a separate retry passed before commit.

The final fresh CMake Debug build (Clang 17, -O0 -g0, strict warnings-as-errors,
optional SDKs disabled) completed all 23 selected build steps and passed five
CTest suites in 0.13 seconds: binary schema validation, wire dictionary,
physical profiles, schema definitions and context contract. Independent header
probes for the new headers passed. GCC 14.2 passed the context-contract and
Wire dictionary suites; Clang ASan/UBSan passed the Binary candidate suite
before the negotiated-provider integration and the final Wire dictionary state
machine suite. The final integrated Binary provider test was verified with
Clang but not separately rerun with GCC or sanitizers. Both committed API
reference checks passed; pinned formatting and fresh Doxygen generation and
complete external CI remain outstanding.

Tests exercise isolated nested physical state, inherited schema rollback,
revision-5 Binary in all document modes, schema evidence and revision rejection,
reflected profile round trips through three bootstrap formats, portable Text
schema inspection and transaction rollback after malformed complete-length
payloads, both dictionary negotiation branches and invalid message rejection,
and actual dependent Binary graph reconstruction with negotiated mappings.
The Text envelope is a portable runtime-schema tree prototype, not a complete
native-schema Text default. The Wire protocol exchanges typed messages only;
message bytes, class synchronization, multiple prerequisites and replay remain
outstanding. No default format was switched. Inherited nested contexts do not
provide independent savepoints, and aggregate resource accounting remains a
host responsibility.

### Serialized Wire negotiation, class synchronization and graph replay (2026-12-07)

Starting at `94da8bb`, five small implementation commits: `8327ab6`, `f526860`,
`83d3c8b`, `5ec9009`, `0aac6e5`. Initial missing-header syntax failures confirmed
for each increment. Strict standalone Clang 17 tests passed before each commit,
including the full binary schema-validation suite for the graph channel. The
final fresh CMake Debug build (Clang 17, -O0 -g0, optional SDKs disabled,
strict warnings-as-errors) completed all 28 selected build steps, including
independent header probes. CTest passed 6/6 in 0.09 seconds: binary schema
validation, wire dictionary, wire message, wire class dictionary, wire session,
wire capture. Strict GCC 14.2 standalone tests passed all five negotiation
suites; Clang ASan/UBSan standalone tests passed the four new message/class/
session/capture suites. The final Binary integration was not rerun under GCC
or sanitizers. The public type-name check and both committed API-reference
checks passed. Pinned formatting, fresh Doxygen and full external CI pending.

Tests include exact framing, truncation at every byte of messages/captures,
invalid kinds, decisions and extents, aggregate/count budgets, no publication
on invalid output, scope and digest errors, inherited property changes,
all four independent branch combinations, session-wide gating, incomplete
or inconsistent replay, and actual cyclic graph frames using reordered
string/class snapshots. The graph test compares payload bytes with the ordinary
external dictionary Binary configuration, reads consecutive frames without
seeking, restores a fresh reader using a separately saved transcript, and
rejects premature access, size errors, truncated/trailing payloads. The first
graph test build had ambiguous test-only `detail` qualification; corrected
before commit. Asset transaction framing uses the existing outer scope, but
no new dedicated schema-installation rollback fixture was added. No existing
format bytes/defaults intentionally changed. No actual network transport or
historical asset fixtures exercised.

## Eight-way reconciliation (2026-12-07)

Starting at `99223fe`, five small implementation commits (`16e9fab`,
`59c8963`, `57612bb`, `54daefa`, `595dbc1`). Focused tests were written
before their new headers existed and failed compilation as expected.
Strict Clang 17 and GCC 14.2 standalone suites passed for snapshots,
batched sessions, physical frames and captures. Clang ASan/UBSan passed
all four. The full Binary schema-validation and native resource-mapping
suites passed strict standalone Clang with the normal metadata/memory
providers. All nine Wire CTest suites (four new and five existing) passed
in 0.82 seconds, with independent header probes and the ordinary
warnings-as-errors Debug configuration, optional SDKs disabled. Public
type-name policy and both committed API-reference checks passed.

The 511-entry fixture converges in three refinement rounds, with two
complete value updates and three surplus-key removal intervals. Tests
cover unsigned-byte order, empty keys and dictionaries, missing pivots,
invalid ranges, phase/sequence/arity errors, bounds,
corrupt patch rejection, exact frame consumption, every truncated frame
and capture prefix, divergent/incomplete replay, real cyclic graph
reconstruction and native resource slot interpretation. The initial
snapshot fixture accidentally changed an entry inside the comparison range
and another non-pivot; corrected before commit. The first standalone
capture link omitted the allocator provider, then passed with the normal
providers. No network latency measurement or external CI run; no native
catalog installation, class adapter, automatic fallback or mixed-strategy
session integration. Pinned formatting and fresh Doxygen outstanding.
The subsequent CMake build of both full Binary integration suites also
completed, including the new adapter header probe; CTest passed 2/2 in
0.05 seconds. Eleven selected CTest suites passed across the two runs.

## Mixed Wire sessions and class reconciliation (2026-12-07)

Starting at `89a7d67`, six independently tested implementation commits
(`2d04f38`, `fcd4577`, `acb9eeb`, `f43ff68`, `a35adfb`, `f22e20f`). Each
increment began with a failing test compilation for its new API. Strict
Clang 17 Debug CMake builds passed all 13 Wire suites (four new, nine
existing; 1.09 seconds) and both full Binary schema and resource mapping
integration suites (0.08 seconds). Independent header probes passed.
Strict standalone GCC 14.2 and Clang ASan/UBSan passed each of the four
new focused suites: reconciled classes, mixed sessions, mixed messages,
mixed recording. The complete Binary schema suite also passed standalone
strict Clang, including the changed-base graph, actual negotiation frames,
exact payload comparison with directly configured Binary and replay of the
recorded graph in a fresh receiver. The native resource integration suite
was rerun under CMake Clang only. Public type-name policy and both committed
API reference snapshot checks passed; no fresh generation claimed.

The tests cover stable parent identity, parent-first remapping independent
of original class indices, one changed base value without retransmission
of unchanged descendants, missing parent, cycles, duplicate inherited
fields, malformed class entry and context bounds, correct-digest invalid
class patch rejected before agreement, all four mixed string/class strategy
combinations with matched or mismatched candidates and resource subject,
provider gating and wrong scope/role, exact sequential physical framing,
every truncated frame/recording prefix, unknown reconciliation scope,
forbidden complete transfer for registered reconciliation scope, malformed
recording extent/count, divergent and incomplete replay, actual cyclic graph
reconstruction. Graph content remains opaque to LWM1 framing; ordinary
graph reconstruction validates it. No real network timing or transport,
external CI, pinned format or fresh Doxygen run. No historical fixture
qualification or implicit default change. Optional SDKs disabled in local
CMake configuration. Full suite and GCC/sanitizer Binary integration were
not rerun. No automatic strategy fallback, fragmentation, reflected Wire
protocol declaration, native catalog installation, or cross-graph transaction.

## Stream-backed bit transport and editable Text framing (2026-12-07)

Starting at `9747e27`, five implementation commits: `8ee8d1b` sequential
stream bit cursors, `b59ed4a` streaming frames and byte bridges, `4633553`
signed and Boolean codec composition, `4479163` line-indented framing,
`61086d9` opt-in editable runtime-schema Text revision 2. Each new API was
first exercised by a failing test compilation. Strict Clang 17 Debug CMake
builds and independent header probes passed the seven selected suites:
bit cursor, bit stream, bit component, bit frame, numeric encoding, indented
field, schema definitions (0.07 seconds total CTest time). Standalone strict
GCC 14.2 and Clang ASan/UBSan passed bit stream, bit frame, numeric encodings,
and indented fields. Original bit cursor also passed standalone strict Clang.
Public type-name policy and both committed API-reference snapshot checks
passed; no fresh reference generation claimed.

The Text integration's first CTest run rejected the proposed 123.75 edit
because the existing semantic range is -2 through 3. The fixture was amended
before committing: retain that edit as a rejection and rollback test, and
use 2.75 as the valid length-changing edit. All seven final suites passed.
No full regression suite, external CI, pinned clang-format, fresh Doxygen,
GCC/sanitizer Text-schema integration, optional SDK qualification or real
historical fixtures were run. No existing default format was intentionally
changed. The bit components do not yet bind native reflected properties;
Text revision 2 is an explicit portable runtime-schema tree prototype.


## Runtime-schema Text graphs (2026-12-07)

Starting at `00e0930`, the new graph APIs were first tested by a failing
strict Clang compilation (missing graph methods). Strict Clang 17 Debug CMake
build, including both schema header probes, passed the schema definitions
and graph CTest suites (0.06 seconds total). Tests reconstruct a cyclic
runtime-defined object using both envelope revisions, inspect declarations,
re-export retained identities byte-for-byte, reject cross-mode reads,
truncation and malformed payloads, and verify context rollback. A standalone
link attempt without the application allocator/metadata providers failed;
the normal CMake provider linkage passed. No external qualification, fresh
Doxygen, pinned formatting, full suite or other compiler run claimed.


## Selected Text class layout evidence (2026-12-07)

Starting at `39b581e`, new tests first failed to compile because revision 3
and the layout inspection API were absent. Strict Clang 17 Debug CMake builds
and the independent double-include header probe passed. Schema definitions
and graph CTest suites passed (0.07 seconds total). Actual native trees and
graphs include an embedded object and parent-first native layouts. Tests reject
changed type signedness, reordered fields, missing embedded class layout,
wrong envelope revision, host-disallowed class, truncated document and small
write budget. A cyclic runtime graph proves transactional installation with
native base shape validation; changing a base field name rejects and rolls
back its runtime declaration. An initial build encountered a Clang lexer crash
while a fixture was being edited; a stable-source rerun passed without warning
suppression or compiler flags changing. No external qualification, pinned
formatting, fresh Doxygen, full suite or other compiler run claimed here.


## Text forest and direct-object modes (2026-12-07)

Starting at `06fc015`, strict Clang 17 Debug compilation first rejected tests
because the new mode APIs were absent. The initial implementation also caught
an accidental local string copy returned as string_view; corrected to a view
of the existing selected name before any successful build or commit. Strict
CMake schema definitions and graph targets (including independent envelope
header probe) and both CTest suites passed (0.07 seconds final). Tests cover
all three revisions, ordered/empty forests, shared identity rejection, limits,
concatenation, wrong mode and direct class, host allowlist, truncation,
transactional runtime declaration success, failed later forest root, malformed
native value and extra direct-body bytes with unchanged destination and context.
No full suite, fresh Doxygen, pinned formatting or external CI qualification.

## Extended selected Text class layouts (2026-12-07)

Starting at `65af4ad`, strict Clang 17 Debug test compilation first failed for
missing `withExtendedClassLayouts()`. The implementation and independent
header probe compiled; the initial build was interrupted before linking,
then linked normally and passed both focused suites. A final strict rebuild
and schema definitions/graph CTest run passed (0.09 seconds). Tests verify
exact uint64_t values beyond double precision, IEEE float bounds/default
words, sorted paired enumeration names and default (including a changed
unused choice), nested sequence scalar constraints, explicitly shape-only
plain numeric descriptors, native tree/graph round trips, forest/direct
operations and cross-revision rejection. The previous rollback and extent
tests also pass. Naming, committed API snapshot and whitespace checks passed.
No fresh Doxygen, pinned formatting, full regression suite, GCC/MSVC/macOS
or external CI qualification. Existing RTTI use remains; no new dependency.

## Scalar and bitfield Text class layouts (2026-12-07)

Starting from owner-supplied `860a526` (pinned formatting and Doxygen commit;
only `main` present), a fresh strict Clang 17 Debug CMake configuration built
schema definitions and graph targets and passed both CTest suites (0.07 s).
New tests first failed to compile for the missing revision 5 selection API.
Implementation, independent envelope header probe, and both focused suites
passed (0.09 s); the expanded final suite passed (0.08 s). Tests cover exact
Boolean/string defaults, C-string byte limits and null versus empty defaults,
bitfield human names and nested Boolean defaults, custom Boolean shape-only
metadata, altered metadata rejection, revision 4 evidence preservation,
cross-revision rejection and all four document modes. Public naming, committed
API snapshot and whitespace checks passed. No fresh pinned formatting or
Doxygen generation after this change, full suite, other compiler/sanitizer
or external CI qualification claimed. Optional integrations were disabled for
this local focused configuration. No warnings suppressed or tests disabled.

## MSVC Debug mixed Wire unreachable-code repair (2026-12-07)

The owner-supplied CI archive `logs_129732588130.zip` tests `860a526`.
MSVC Debug /WX rejects C4702 at lines 36 and 38 of
`stream/wire_mixed_messages.hpp` in the binary schema validation, mixed
message and mixed recording targets. MSVC Release and all other compiler
jobs report passing CTest inventories; no other error was identified in the
archive. Repair applied to descendant `bbed8cf`, preserving Text revision 5.
An explicit constexpr else discards token/extent validation for the transfer
specialization when a reconciliation scope is registered; no warning flags,
wire representation or validation policy changed. Existing rejected-transfer
checks remain; new checks exercise allowed full-transfer frame equality and
invalid reconciliation token rejection on encode and decode. Strict Clang 17
Debug core-only CMake build of the three affected targets, including their
independent header probes, passed; CTest 3/3 passed in 0.11 s. Public naming,
committed API snapshot and whitespace checks passed. No local MSVC, pinned
clang-format or fresh Doxygen; full external CI and revision 5 qualification
remain outstanding. This is a source-level repair of the reported warning,
not confirmation of the Windows CI result.

## Selected Text runtime declarations (2026-12-07)

Starting at `16a3771`, a test-first syntax check rejected the absent
`withSelectedSchema()` API. The strict Clang 17 Debug core-only CMake
schema definitions target (including independent schema and envelope header
probes) built and its CTest suite passed (1/1, 0.07 s). Tests cover unchanged
bytes after adding an unused unsupported runtime descriptor, local ancestor
closure, reconstruction and re-export, rejection of used unsupported
metadata without output, legacy behavior, truncation rollback, cross-revision
rejection, and all four native document modes including an empty forest.
Build attempts were interrupted and one overlapped compilation produced
errors before the stable-source rebuild passed. The separate graph target
was not completed. No MSVC or full matrix claim, fresh pinned formatting or
Doxygen generation. Existing default representations are unchanged.

## Selected Text named resources (2026-12-07)

A new integration test in `asset_catalogs.cpp` checks catalog identity in
class layout metadata, reordered native slots, changed resource contents,
unrelated extra entries, lazy resource residency, byte-identical re-export,
missing names and transactional direct-object failure. The first run
identified missing self-reflection initialization in the fixture; explicit
initialization corrected it. Strict Clang 17 Debug asset catalogs and schema
definitions CTest suites passed together (2/2, 0.09 s). No production resource
codec changes, no resource content hashes, no full external CI or regenerated
API reference claimed.

### Reflected encoding and framing definitions (2026-12-08)

Input `dd869a49d00ce0746dcce6de3ef3d8f2a15eafa2`: complete bundle verified,
owner `860a526` ancestral, only `main`, full Git integrity check. Strict Clang
17 Debug baseline `lo6rs_physical_profiles_tests` passed (0.06 s). Test-first
compile failed on the six absent definition classes. With implementation the
same target (including independent header probe) built under `-Werror` and
`-Wunreachable-code-aggressive`; CTest passed (0.05 s). Coverage includes
byte equivalence to direct compositions, cyclic graph reconstruction,
three bootstrap formats, immutable plans, invalid parameters, dependency
families, representation mismatch and recovery after failed compilation.
Public naming and committed API snapshot checks passed; fresh pinned format
and Doxygen, GCC/MSVC and external full matrix remain outstanding.

### Reflected Text and Binary structural policy selection (2026-12-08)

Test-first missing-definition compile failed as expected (after a timed-out
CMake regeneration). Strict Clang 17 Debug physical-profile suite rebuilt with
its independent header probe, passed (0.06 s). Tests compare reflected Text
syntax and Binary external layout bytes to direct configurations, reconstruct
cyclic graphs, bootstrap both through Text/Binary/static Wire, verify binding
order independence and plan immutability, reject invalid syntax, schema policy,
section inventory, magic, sectioned revision, duplicate version records and
version mismatches. No claims of historical compatibility or external CI.

The broader strict Clang 17 Debug regression run after `094f528` built six
additional targets and their configured independent-header probes. All seven
selected CTest suites passed (0.10 s total): bit components, indented fields,
Unicode strings, numeric encodings, variable integers, stream profiles and
physical profiles. This was not a full-suite, sanitizer or cross-compiler run.

### Supplementary Text layout coverage (December 8)

Starting at `a9d0f91`, strict Clang 17 Debug schema definitions baseline
passed (0.08 s). Test-first compilation failed for the missing policy API;
a subsequent build including the independent envelope header probe and
schema suite passed (0.08 s). Tests exercise both tree and graph, empty
inventory, unavailable unused layout, conflicting used layout, original
exact rejection, unknown named class recovery with observed property
metadata, re-export/reload, strict rejection and host known/unknown
allowlist rules. No full suite, external CI, or pinned generated reference
qualification is claimed. The separate runtime declaration prelude is
still eagerly installed.

### On-demand Text portable declarations (December 8)

Starting at `7439800`, test-first syntax compilation rejected missing
policy APIs. Strict Clang 17 Debug built the schema suite and independent
schema/envelope header probes; initial and expanded CTest runs passed
(final 0.10 s). The fixture reads a forest with a required runtime parent
and child and an unused unsupported codec, reuses installed definitions,
accepts unused declarations without an asset context, reconstructs an
actual cyclic runtime graph, rejects a conflicting existing ancestor,
rejects a missing selected codec in translated mode, and recovers the
unknown class with a host-supplied typed candidate in permissive mode.
Tests verify rollback after authorization of the staged child followed by
a malformed property value, not just a truncated prelude. The previous
eager schema tests and supplementary layout tests pass in the same suite.
Naming, committed API snapshot and whitespace checks pass. Full regression,
sanitizers, external CI, pinned format and fresh Doxygen remain outstanding.

### Host-driven Text layout mismatch events (December 8)

Starting at `8117dbf`, strict Clang 17 Debug schema baseline passed (0.15 s
CTest). An initial CMake regeneration was interrupted; rerun test-first
compilation failed for the missing handler, event and policy APIs. The
strict build including the independent Text envelope header probe passed;
initial schema CTest passed (0.09 s), expanded suite passed (0.10 s). Tests
exercise exact and supplementary tree/graph historical field-name shims,
matching preselected profiles (no event), missing handler, no-op and wrong
shim rejection, compatibility ceiling, context rollback on malformed payload,
direct-object restoration and rollback, embedded object translation, explicit
accept/reject, bypass policy without payload waiver, repeated class use in a
forest and ignored stale unused known layout. No compiler warnings suppressed
or existing tests disabled. Naming, committed API snapshot and whitespace
checks passed. Fresh pinned formatting/Doxygen, full regression, sanitizers,
other compilers and external CI remain outstanding.

### Native event listener foundation (December 8)

Starting from `466ff8a`, the existing strict Clang 17 Debug schema CTest
passed (0.13 s). The new event suite first failed to compile for the
missing header, then built and passed under the same warning policy
(0.01 s CTest) including an independent event header probe. Tests cover
passive/default listeners, virtual dispatch through CObject, ignored
unrelated events, generated unknown and runtime-derived listeners, unchanged
reflected ancestry and no implicit event serialization. A standalone event
header consumer also compiled and ran with `-fno-rtti -fno-exceptions`.
This is not a library-wide RTTI/exceptions-disabled qualification.

### Text mismatch as a native event (December 8)

Starting at `b8f276c`, schema regression compilation failed as intended when
forwarding a layout mismatch to a CObject listener. With the mismatch now
inheriting CEvent, the strict Clang 17 Debug schema suite (including the
independent envelope probe) and event suite passed (2/2, 0.10 s). The real
historical field translation test forwards the borrowed evidence through
CObject, checks its fields and counts delivery across exact/supplementary
reads. Existing rollback, no-op/wrong shim, bypass and repeated-class tests
still pass. No automatic dispatch or new physical representation. The
mismatch event is no longer an aggregate; positional construction retained.

### Reflected Text envelope configuration (December 8)

Starting at `b18d373`, the test-first build failed for the missing config
header. Strict Clang 17 Debug built the new test and independent header
probe. Initial CTest failed because its fixture omitted self-reflection
initialization; corrected fixture and reran. Final CTest: schema definitions,
events and Text schema configuration 3/3 passed (0.11 s). All six revisions
match the directly selected envelope bytes; each round-trips through Text,
Binary and static Wire configuration bootstraps and reconstructs a cyclic
native graph. Tests cover immutable prepared envelopes, supplementary and
on-demand policy round trips, host-provided historical field translation,
allow-mismatch without payload waiver, invalid versions/revisions/enum
values, meaningless layout policy/handler on revision 1 and supplemental
record rejection. Pinned formatting, fresh Doxygen, full regression, other
compiler/sanitizer and external CI qualification remain outstanding. The
CObject native base change requires consumer rebuild; no default promotion.

### Tagged optional Text schema metadata (December 8)

Starting at `207bcc2` (complete bundle independently cloned; owner `860a526`
ancestor), baseline strict Clang 17 Debug schema definitions, events and Text
schema configuration suites passed (3/3, 0.18 s). Test-first build failed on
the missing revision factory and an ambiguous fixture namespace (qualified
before implementation). Rebuilt both affected test executables and their
independent header probes under the unchanged warning flags. Final CTest:
3/3 passed (0.12 s). Tests cover omission of either/both metadata sections,
all four document modes, exact required-layout rejection, supplementary
unknown-class recovery with both sections absent, strict rejection of the
same unknown class, duplicate/reordered/unknown/truncated tags and frames,
nonseekable concatenated records, nonconsuming inspection, and wrong revision
rejection. Reflected preparation and all three bootstrap formats reconstruct
actual cyclic graphs for revisions 1--7. Public naming and committed API
snapshot checks and whitespace checks pass. No fresh pinned formatting,
Doxygen generation, full regression inventory, sanitizer or external CI
qualification in this increment.

### Presence-aware Text metadata inspection (December 8)

Starting at `b9648c1`, test-first compilation failed for the missing public
inspection methods and a range-loop copy warning (fixed without suppression).
Strict Clang 17 Debug rebuilt schema definitions and Text schema configuration
with their independent header probes; final CTest schema definitions, events,
Text schema configuration 3/3 passed (0.34 s). Tests cover all four presence
combinations for each mode on a nonseekable view, explicit empty metadata
versus absent, legacy revisions 1/2/6, aggregate prelude bounds, malformed
prelude and a payload tag with no payload (inspection is not full read).
Actual selected runtime class declaration and value inspected without
installation, reconstructed in a separate context, then read without either
metadata section against existing class knowledge; a fresh translated context
rejects missing required definitions without publication. Existing layout
mismatch, permissive recovery, rollback and bootstrap regressions pass.
Naming, both committed API snapshot checks and whitespace checks pass. No
fresh pinned formatting or Doxygen, other compilers, sanitizer, full suite
or external CI qualification. No physical byte or default change.

### Explicit read-only definition metadata (December 8)

Starting at `f5949cd`, strict Clang 17 Debug baseline schema definitions,
events and Text schema configuration passed 3/3 (0.18 s). Test-first
self-reflection failed with unknown method for the new read-only marker.
After implementation, self-reflection, schema definitions and Text schema
configuration rebuilt with independent header probes and passed 3/3 (0.14 s).
Tests distinguish descriptor immutability from writable instance fields and
detached portable schema records, and reject checked dynamic-property changes
to live class/property descriptors. Existing editor, scripting, ILCPL const
handles, descriptor lifetime and no-I/O checks pass. Public naming, committed
LO6RS/ILCPL API snapshot and whitespace checks pass. No fresh pinned formatting
or Doxygen, sanitizer, full test suite or external CI qualification.

### Independent Text metadata emission (December 8)

Starting at `d4971ee`, test-first schema compilation rejected the missing
`TextSchemaEmission`/`withMetadataEmission()` API. Strict Clang 17 Debug
rebuilt schema definitions and reflected Text schema configuration including
independent envelope/configuration header probes. Final self-reflection,
schema definitions and Text schema configuration CTest passed 3/3 (0.16 s).
All four emission combinations in all four modes match the bytes of the
corresponding manually removed sections and reconstruct known instances
with supplementary coverage in concatenated nonseekable documents. Invalid
policy values and earlier-revision selection reject. Declaration-only output
includes selected runtime ancestry and reconstructs a fresh context; layout-
and payload-only output succeed with a known runtime descriptor lacking a
portable declaration codec. Prior read policies, metadata inspection, mismatch
and rollback tests, and all seven reflected bootstrap revision tests pass.
Public naming, committed LO6RS/ILCPL API snapshot and whitespace checks pass.
No pinned formatting, fresh Doxygen generation, full regression, sanitizer,
other compiler or external CI qualification. No existing default changed.

### Reflected event base (December 8)

Starting with owner bundle `3e2b4de`, complete history verified and fast-forwarded
from `dbe0309`. Cached prior baseline 3/3 (0.19 s); test-first compilation
failed because `CEvent` was not a reflected base. Strict Clang 17 Debug rebuilt
all three suites and independent event/schema/envelope/configuration probes;
final CTest 3/3 (0.15 s). Derived event payload and cyclic self-reference
round-trip in Text, Binary and static Wire, followed by explicit listener
invocation; unknown event bridge is native-compatible. Text mismatch callback
continues historical translation and rollback; its distinct inspection-only
class rejects direct and graph emission in all three formats and has no
factory. Lightweight listener header independently compiles with RTTI and
exceptions disabled (not a library-wide qualification). Public naming,
committed API snapshots and whitespace checks pass. No pinned formatting,
fresh Doxygen generation, full regression, sanitizer, other compiler or
external CI qualification. No new protocol or default change.

### Reflected Text metadata emission configuration (December 8)

Starting at `386efef`, test-first compilation failed for missing
`CTextSchemaConfigurationV2`. Strict Clang 17 Debug rebuilt the configuration
suite and independent header probe; final events, schema definitions and
Text configuration CTest passed 3/3 (0.18 s). All four emission choices
round-trip through Text, Binary and static Wire bootstrap records and produce
exactly the corresponding directly prepared envelope bytes, then reconstruct
a cyclic graph. Prepared copies remain independent; default V2 matches V1
output, earlier revision ALL retains behavior; invalid outer/inner versions,
emission, earlier revision omission and outer/inner supplemental data reject.
Prior suites pass. Public naming, committed API snapshot and whitespace
checks pass. No pinned formatting, fresh Doxygen, full regression, sanitizer
or external compiler/CI qualification. No default promotion.

### Independent IEEE floating representation (December 8)

Starting at `dc5f47c`, the complete bundle and owner ancestry `3e2b4de`
were verified. Test-first strict Clang 17 syntax compilation rejected the
missing `m_pFloatingBits` API. Strict Debug builds rebuilt the physical
profiles, stream profiles and numeric encoding suites and independent
physical-profile/numeric header probes. CTest 3/3 (0.11 s). The tests
exercise a reflected cyclic graph containing binary32, binary64 and ordinary
integer fields, exact negative zero, fixed big-endian and unsigned variable
encoding, quoted Base64 Text, all three independent bootstrap formats,
prepared plan immutability, invalid family/representation and old Binary
revision rejection. Raw codec checks include golden bytes, preserved native
integer encoding, subnormals, infinities and quiet NaN patterns (not semantic
permission), truncation, overflow, invalid width, narrowing without output,
legacy fallback and rejection of unseparated decimal tokens in Binary.
Initial CMake build invocation was interrupted by the short command deadline;
the full subsequent builds completed. No pinned formatting, fresh Doxygen,
full regression, sanitizer, other compiler or external CI qualification.
No format defaults changed.

### Exact floating bit cursor codec (December 8)

Starting at `daf7461`, test-first Clang syntax compilation failed for the
missing `CBitFloatingCodec` template. Strict Clang 17 Debug rebuilt the
numeric encodings and bit cursor/stream/component/frame tests, including
independent header probes. The seven-suite selected CTest run (five rebuilt
suites and two profile executables from the preceding increment) passed 7/7
(0.13 s). Both float widths across offsets 0–7 and all combinations of packing
and significance orders, memory/stream byte equivalence, signed zero,
subnormals and raw nonfinite patterns, golden bytes, skip, extent rejection,
terminal truncation, and a mixed bit/float/aligned-byte/bit sequence passed.
The focused numeric test also compiled and passed strict GCC 14.2 and Clang
17 ASan/UBSan with no recovery, using the ordinary test allocation and empty
metadata providers. These are focused tests, not library-wide sanitizer or
compiler qualification. No new physical revision or default change.

### Preliminary GCC event-test repair (December 8)

The owner reported a GCC CI regression; the new CI logs were not yet available.
Starting at `60a7207`, local GCC 14.2 Debug with the CI strict warning flags
reproduced `-Werror=dangling-reference` at `tests/events.cpp` when binding a
reference to the return of `register_runtime_class(std::move(definition_ptr))`.
The registry takes permanent ownership, so the test now retains the returned
address, following the existing class-publication test convention, and checks
that the constructed runtime object uses that exact descriptor. The original
warning was introduced by `b8f276c`. No production API or warning option changes.
The first two-job local build exhausted the container's 4 GiB memory limit;
serial compilation of the same physical-profile translation unit succeeded.
No change to CI parallelism was made on that evidence alone. The final strict
GCC core Debug build and CTest passed all five selected suites (0.26 s): numeric
encodings, physical profiles, schema definitions, events and Text schema
configuration, including their independent header probes. The compiler-log
warning check and public naming check passed. This is not an all-SDK, Release,
coverage or full external CI result; compare the incoming logs before asserting
that every reported failure is fixed.

### GCC log confirmation and discretionary naming cleanup (December 8)

The supplied `logs_129995287885.zip` is for owner checkpoint `3e2b4de`.
The GCC Debug/Release all-SDK and coverage jobs all fail at the same event
fixture ownership-transfer reference, repaired by `07d14d36`; the preceding
long-double ABI diagnostic is a note. Both MSVC jobs, both Apple Clang jobs,
Linux Clang Release and Linux ASan/UBSan report passing tests in those logs.
The repaired GCC Debug event executable passed again locally. No claim of
external qualification for the repair or later commits.

The owner-approved naming rule is now semantic, not length-based. The
shared policy, advisory clang-tidy configuration and compiler-derived audit
allow optional pointer, Boolean and string designations; `_cstr` is reserved
for real NUL-terminated strings and cannot be inferred mechanically. The
five-character search is only a review heuristic. All 27 naming/style tests
passed (including libclang). The first source tranche removes 518 `p_ptr`
tokens, removes `ptr_ptr` and several redundant Boolean markers, and clarifies
string representations in the PMR codec comparison and diagnostic messages.
It changes 70 C++ source/header files without changing reflected member names,
registered names, literal values or external SDK names. No all-candidate
semantic review is implied: 60 `p_ptr` tokens in six macro/optional-SDK files
and many other short names remain. Strict Clang syntax checks passed on 29
changed translation units, including ALife and the fuzz fixture. Rebuilt
Clang numeric, types, schema and event suites plus ILCPL type-name/overload
suites (ordinary and no-runtime) passed 8/8 on the initial tranche; on the
final tranche types/events and 34 PMR cases passed 36/36 (0.10 s). Fresh
pinned formatting/Doxygen and full cross-platform/SDK qualification remain
outstanding. These results do not replace external CI.

### Independent Boolean byte/text configuration

Missing direct and reflected APIs were demonstrated by test-first Clang
syntax failures. Strict Clang 17 Debug rebuilt the numeric, stream profile
and physical profile targets; all three passed (0.10 s). The new Boolean
header independently compiled with strict warnings; public naming, style
synchronization, both committed API reference snapshots and diff whitespace
checks passed. Golden bytes, nonzero false pattern, invalid/truncated input,
width and duplicate pattern rejection, unchanged ordinary integers and
native defaults, typed dependency/boundary checks, opaque Text provenance
rejection, actual cyclic graph round trips in three formats, profile bootstrap
and immutable preparation are covered. Committed API snapshot checks are
not fresh Doxygen generation. Shared bit-cursor property execution is still
outstanding. No new format defaults or compiler flags.

The same three Boolean numeric and profile targets were subsequently rebuilt
serially in strict GCC 14.2 Debug, including independent header probes;
3/3 CTest suites passed (0.11 s). The long-double diagnostic remains an
informational ABI note. No compiler settings changed. The full optional SDK,
Release, coverage, sanitizer and external CI matrix remain unqualified.

### 2026-12-08 — First prepared mixed bit/byte reflected direct object

From complete checkpoint `9b7a1e1`, added a bounded opt-in direct-object
profile for a reflected class with fixed-bit Boolean patterns and independently
selected byte integer encodings. Test-first compilation failed for the missing
mixed configuration (and a fixture codec spelling, corrected before the green
build). Strict Clang 17 Debug rebuilt bit-frame, stream-profile and
physical-profile suites: 3/3 passed in 0.12 s. Strict GCC 14.2 Debug rebuilt
the stream-profile suite: 1/1 passed in 0.03 s, retaining existing warnings as
errors. Its familiar `long double` ABI informational note is not a warning.
Two golden encodings cover distinct packing, significance, length, padding and
integer choices; also verify nonseekable concatenation, invalid Boolean and
padding, truncation, wrong extent, budget, configuration rejection, unsupported
graph operation and destination rollback. The ordinary profile regression
checks preserve existing bytes. Independent mixed-object header syntax probe
passed with an unavailable custom format inventory guard. Public type naming,
committed reference snapshot checks and Git whitespace checks passed. No full
matrix, fresh Doxygen, pinned formatting, new sanitizer or coverage run claimed.

## Named serialization modes and root/direct dispatch (2026-12-08)

Owner baseline `f41444b` supplied with regenerated formatting and API
reference, with external CI running. Registry `890461d` and the subsequent
virtual selection checkpoint were developed test-first; missing APIs were
rejected before implementation. Strict Clang 17 Debug and GCC 14.2 Debug
both built and passed the two new named-mode suites, including independent
header compilation (0.01 s each). Clang also rebuilt and passed the existing
stream-profile and lightweight-reflection suites (0.03 s). Verified reserved
and application IDs, collision/unknown/invalid-plan failures, explicit
replacement and snapshot lifetime, direct default-byte equivalence, native
inheritance, runtime and unknown bridges, alternate registered and independent
plans, host-selected tree/graph roots, class authorization, explicit nested
payload framing, byte limits, and rollback. Local SDK integrations were
not enabled. No changed default representation, warning suppression or
new dependencies. CObject consumers must rebuild for the new virtual hook.
Fresh pinned formatting/Doxygen generation, full external CI, sanitizer
qualification and comparable coverage measurements remain outstanding.

## Initial coverage recovery (2026-12-08)

GCC 14.2 Debug coverage exposed an inline default-registry declaration
without a definition in lightweight object-header consumers. Narrow-header
red probe reproduced the failure; `e4c1533` repairs it using convenience
overloads. GCC and Clang narrow-header probes pass. `0bb0d97` adds boundary
and error assertions; six strict Clang ILCPL variants and isolated bit-stream
test pass. GCC instrumented workloads: 35/35 native ILCPL (0.10 s after),
11/11 selected LO6RS (0.07 s after). Fixed non-throw denominators yield
38.31% to 38.73% (ILCPL native), 17.06% to 17.12% (selected LO6RS), and
77.58% to 93.94% (isolated bit-stream). See the [coverage recovery report](development/coverage-recovery.md)
for raw counts, line coverage and limitations. Coverage reporter unchanged.
No full CI, optional SDK qualification, pinned formatting, generated API
refresh or new sanitizer run claimed.

### Second coverage recovery tranche — December 8, 2026

`60ef121`: strict Clang 17 Debug passes reader knowledge, asset context and
resource mapping validation (3/3, 0.02 s). GCC 14.2 Debug instrumented selected
workload passes 18/18 (0.49 s). Non-throw coverage is 24787/126944 (19.53%),
raw coverage 25195/163683 (15.39%), lines 10640/14099 (75.47%). The expanded
workload is not comparable directly to the previous eleven-suite denominator.
Isolated reader-knowledge branch records improve 103/109 to 108/109; raw
106/136 to 113/136. Existing reporter tests (21), style synchronization,
public type naming and committed reference checks pass. No production code,
coverage exclusions, default formats or warning policy changed. No new ILCPL
run, full CI, pinned formatting, reference regeneration or sanitizer result
claimed. See [coverage recovery](development/coverage-recovery.md).

### Third coverage recovery tranche — December 8, 2026

`f088d38`: strict Clang 17 and GCC 14.2 Debug pass independent native value
contracts. Expanded instrumented GCC core workload passes 24/24 (0.46 s).
Non-throw coverage 27931/153755 (18.17%), raw 28383/198263 (14.32%), lines
10905/14339 (76.05%); 51 measured/executed object reports. This expands the
previous denominator. The isolated native type header improves 30/153 to
49/153 measured non-throw records. No new ILCPL, full external CI, sanitizer
or fresh reference claim. See [coverage recovery](development/coverage-recovery.md).

### Fourth coverage recovery tranche — December 8, 2026

`1f20ac3`: strict Clang 17 Debug passes the modified reconstruction factory
and resource-property tests (2/2, 0.01 s). GCC 14.2 Debug instrumented
fixed 24-invocation workload passes (0.55 s). Non-throw records increase
27931/153755 to 28262/153755 (18.17% to 18.38%), raw records
28383/198263 to 28716/198263 and lines 10905/14339 to 10908/14339.
The denominators and 51 measured/executed object reports are unchanged.
Coverage reporter (21), public type names (12), style sync (5) and
reference-check (10) regression tests pass, with both reference snapshots
matching the committed trees. No production behavior, new ILCPL run,
full CI, sanitizer qualification or pinned formatting claimed. See
[coverage recovery](development/coverage-recovery.md).

### Fifth coverage recovery tranche — December 8, 2026

`d5d67f3`: strict Clang 17 Debug passes the modified graph rollback suite
(1/1, 0.01 s). GCC 14.2 Debug instrumented fixed 24-invocation workload
passes (0.48 s). Non-throw records increase 28262/153755 to 28475/153755
(18.38% to 18.52%), raw records 28716/198263 to 28933/198263 and lines
10908/14339 to 10932/14339. All denominators and 51 measured/executed
object reports remain unchanged. Coverage reporter (21), public type names
(12), style sync (5), reference check (10), and both committed API snapshot
checks pass. No production behavior, new ILCPL run, complete CI, sanitizer
qualification or pinned formatting claimed. See
[coverage recovery](development/coverage-recovery.md).

### Sixth coverage recovery tranche — December 8, 2026

`cf04b01`: strict Clang 17 Debug passes both modified suites (0.17 s).
GCC 14.2 Debug coverage passes the same 24 invocations (0.46 s), 51
measured/executed object reports. Non-throw records change 28475/153755 to
28550/153894 (18.52% to 18.55%), raw 28933/198263 to 29016/198455, lines
10932/14339 to 10952/14350. New inline/template instantiations increase the
denominators. Coverage reporter (21), public type names (12), style sync (5),
reference checks (10), and both committed reference snapshots pass. No
production behavior, new ILCPL result, full CI, sanitizer qualification,
fresh pinned formatting or generated reference claimed. See [coverage
recovery](development/coverage-recovery.md).

### First documentation clarity tranche — December 8, 2026

Owner starting revision `2ab1e3b`. `5c21d96` defers the misleading numerical
GCC branch-record phase gates and removes the combined README badge display,
leaving the diagnostic CI job and report links intact. `cbac373` adds the
compiled named-mode documentation program and clarifies physical selection
boundaries. Strict Clang 17 Debug passes mode registry, virtual dispatch,
quickstart door, stream profiles and named modes (5/5, 0.03 s). The final
named-mode example independently passes strict GCC 14.2. `44b45ca` adds
conflicting control-block rejection in ILCPL; strict Clang 17 and GCC 14.2
ordinary and disabled-RTTI/exception variants all pass. No production code
or coverage machinery changed. No full CI, optional SDK, sanitizer or fresh
pinned formatter/Doxygen claim.

### Second clarity tranche — December 8, 2026

`afa2499`: physical-profile documentation and compiled standalone example;
strict Clang 17 baseline profile/stream/example tests pass 3/3 (0.09 s).
The initial example link failed without the required provider macros; these
were added before commit. `5f4e041` moves the Text/Wire definitions to
`stream/document.hpp`; both implementation blocks are byte-identical to the
preceding header. Strict Clang 17 Debug passes stream profiles, physical
profiles, registry, dispatch and three compiled documentation examples
(7/7, 0.24 s) after extraction; both header probes compile. The exact new
example also passes strict GCC 14.2 and a standalone strict Clang consumer
using the installed `find_package(lo6rs)` target. Naming (12), style sync
(5), reference check (10), both committed reference snapshots and changed
relative link paths pass. The snapshots are not regenerated: pinned Doxygen
1.18.0 and clang-format 23.1.1 are unavailable locally. Regenerate the
reference to update moved declaration source paths before external CI. No
full compiler/SDK matrix, sanitizer, or new coverage claim.

### Third clarity tranche — December 8, 2026

`bea8e3d`: new physical declaration characterization checks pass against the
original implementation (strict Clang 17 Debug, 1/1, 0.07 s). `06ff9dd`:
reflected records/metadata and executable registry preparation separated;
existing public include and definitions preserved verbatim. New declaration
header first/repeated-include probe and original umbrella probe compile.
Strict Clang selected seven suites pass (0.13 s): stream profiles, physical
profiles, serialization modes/dispatch, and stream profiles/named modes/
portable profile documentation examples. Independent installed-package
Clang and standalone strict GCC 14.2 declaration-only consumers construct
and check the reflected record without including the executable registry.
Naming (12), style sync (5), reference checks (10), both committed reference
snapshot checks and relative file links in touched guides pass. An initial
narrow-header compile probe identified a missing inline-object descriptor
include, corrected before commit. Fresh pinned formatting and reference
regeneration (moved source locations), complete CI, optional SDK and sanitizer
qualification are outstanding. No coverage machinery or format behavior changed.

### Fourth clarity tranche — December 8, 2026

`7fbdcc5`: strict Clang 17 Debug Binary schema validation and schema
definitions suites pass with the new characterization test before the
extraction (2/2, 0.16 s). `d73c2be`: metadata strings, indices and recursive
shape I/O are separated from class dictionary state and reconciliation,
with existing codec selection, checks, layout and public entry points
retained. The new independent/repeated header probe leaves `CObject`
incomplete and passes strict Clang and GCC 14.2 syntax checks. `e9c380d`:
portable runtime-schema guide compiles and executes its actual example;
the recovery guide and index clarify the choice of declaration versus
evidence. Strict Clang passes the two regression suites and both compiled
schema/recovery examples after extraction (4/4, 0.16 s). The exact new
example and narrow header probe also build and execute as a separate GCC
14.2 `find_package(lo6rs)` consumer using the installed headers and package.
Naming (12), style sync (5), reference check (10), both committed API
snapshot checks and edited guide file links pass. The first characterization
compile used direct equality on class layouts that do not define it;
replaced with the existing canonical comparison before committing. GCC
emitted its existing informational long-double ABI note. No format behavior,
coverage machinery or warning policy change intended. Pinned clang-format
23.1.1 and Doxygen 1.18.0 unavailable; regenerate reference for moved/new
source declarations and run formatting before external CI. Full CI, optional
SDKs and sanitizer qualification remain outstanding.

### Fifth clarity tranche — December 8, 2026

`7dcc19f`: prepared-call reference/void/error characterization and existing
native function tests pass strict Clang 17 Debug before extraction (4/4,
0.01 s), including real disabled-RTTI/exception variants. `3539dcc`: the
prepared execution functions and common native call machinery move unchanged
into `prepared_call.hpp` and `native_call.hpp`, retaining the original
`native_function.hpp` include. All 38 standalone strict Clang non-SDK,
non-build-contract invocations pass (4.08 s, including the Python Doxygen
Markdown tooling test). Eight selected strict GCC 14.2 invocations pass
(0.02 s): prepared calls, native functions, native objects and native
ownership, each in normal and disabled-runtime configurations. The exact
new guide example and independent/repeated shared call header probe build
and execute on both compilers with RTTI and exceptions disabled. The new
headers install normally; independent GCC `find_package(ilcpl)` consumer
passes both programs (2/2, 0.01 s). Parent strict Clang methods, runtime
dispatch and generated bridges pass (3/3, 0.02 s), including their associated
header builds. `31108aa` explains invocation selection, error semantics and
adapter lifetimes. Naming tests (12), style sync (5), reference checks (10),
both committed reference snapshots and touched Markdown file links pass.
GCC emitted its existing informational long-double ABI note. No coverage
machinery, serialization behavior, ABI or warning policy change intended.
Pinned clang-format 23.1.1 and Doxygen 1.18.0 are unavailable; regenerate
both API references and format before external CI. Full external CI,
optional SDKs, sanitizer and nested standalone build contracts not qualified
in this tranche.

### Sixth clarity tranche — December 8, 2026

`0ad78e7`: Binary schema and resource mapping validation pass before the
extraction (strict Clang 17 Debug 2/2, 0.05 s). `890ad0c`: static knowledge
planning is extracted from the Binary document facade; public method and
operation lifetime remain unchanged. Verified extracted algorithm identity
apart from indentation and member-to-parameter references. Strict Clang
configured Binary, schema validation, resource mapping validation and reader
knowledge pass (4/4, 0.15 s), including independent header probes. Clang and
GCC 14.2 independently compile the new header twice with native `CObject`
incomplete. `89b5145`: new exact Markdown example passes Clang CTest (1/1,
0.01 s), standalone strict GCC, and an independently installed Clang
`find_package(lo6rs)` consumer with the same example and header probe (1/1).
The initial CTest example failed to link until the required standalone
allocator and metadata provider macros were added to the fence. GCC emits
the existing informational long-double ABI note. Naming (12), style sync
(5), reference check (10), both committed API snapshot checks and edited
guide file links pass. No coverage machinery, persisted representation or
warning policy change intended. Pinned clang-format 23.1.1 and Doxygen
1.18.0 unavailable; fresh formatting/reference, full external CI, optional
SDKs and sanitizer qualification remain outstanding.

### Ordered structural layout contribution — December 8, 2026

Starting from `ed98e3a`, the supplied patch applied without conflicts. Its
original golden-byte suite was retained; an added child snapshot regression
failed against the original implementation. `09ef95a` generalizes it into
ordered native field bindings and independent structural value operations,
including optional/fixed/dependent/counted/marked sequences and nested records.
Root and nested depth, shared operation budgets, exact-buffer bounds,
allocator-aware element storage, nonseekable prefix reads, all representative
truncations and malformed markers/counts are covered. Strict Clang 17 Debug
7/7 selected CTest suites pass (0.05 s), including the exact Markdown
example and existing numeric, variable integer, field, Base64 and stream
profile tests. Strict GCC 14.2 record suite passes. Clang ASan/UBSan with
leak detection passes the focused record suite. An independent installed
GCC `find_package(lo6rs)` consumer compiles both headers twice, with
configured format include poisoned and native `CObject` incomplete, and
executes the exact guide example. Naming tests (12), style sync tests (5),
reference check tests (10), naming/style audits and both committed API
snapshot checks pass. Snapshot checks do not establish freshly generated
reference coverage. Pinned clang-format 23.1.1 and Doxygen 1.18.0 remain
unavailable; full external CI, optional SDKs, full sanitizer suite and
real independent consumer assets are not qualified. No default bytes,
warning policy or coverage machinery changed.

### Typed record-local metadata

Base `860d0f5`; navigation `fbcb9af`, feature `a053ca0`. The new test source
failed to compile before the local API existed, then passed with the new
implementation. Strict Clang 17 Debug selected CTest 8/8 (0.06 s): numeric
encoding, variable integers, field contract, record layout, Base64 payload,
stream profiles and both ordered-record documentation examples. Strict GCC
14.2 expanded record suite and standalone exact new Markdown example pass.
Focused Clang ASan/UBSan (`-O1 -g -fsanitize=address,undefined`, leak detection)
passes the complete record suite. Installed-package GCC consumer 1/1; exact
new example and three independent/repeated header probes with configured
format include poisoned and `CObject` incomplete. Local tests cover missing,
forward, duplicate and moved-from keys, key copies, exact derived lengths and
counts, every truncation, overflow, limits, repeated/nested operation isolation,
prepared snapshot, discriminator-selected width and invalid discriminators.
The initial documentation build exposed an incorrect big-endian factory name;
corrected to existing `fixed_width_integer` before committing. Naming (12),
style (5), reference (10) tooling unit tests, audits and both committed
reference snapshot comparisons passed; this does not establish regeneration
freshness. No warning, default format, coverage policy or dependency changed.
Pinned clang-format 23.1.1 and Doxygen 1.18.0 unavailable; full regression,
external compiler/SDK lanes and full sanitizer suite remain unqualified.

### Application class representation and reflected records

Base `9659a5a`; `9ce3bc9` adds application class overrides, `3f4ae20` adds
scalar reflected layouts, `129c1ee` extracts byte-buffer storage and freezes
legacy geometry bodies. Test-first compilation failed for the missing APIs;
a first variant integration build exposed an unhandled strict tree-section
visitor, corrected before the feature commit. Strict Clang 17 Debug selected
CTest 9/9 (0.11 s), rebuilt in relevant increments: named modes, dispatch,
reflected records, stream records, images, geometry, named-mode guide and both
new compiled guides. Strict GCC 14.2 reflected-record suite passed. Tests
exercise exact context-local identity, retained registry descriptors, ordinary
bypass, snapshot replacement, native/runtime scalar properties, complete
binding checks, exact bytes, truncated and invalid input, semantic constraints,
managed-setter rollback, unsupported shapes, and fifteen geometry value-body
goldens. Independent/repeated header checks are part of selected build targets.
Naming (12), style (5), reference (10) tests, naming/style audits and committed
reference snapshot comparisons passed; not fresh reference generation. Pinned
clang-format 23.1.1 and Doxygen 1.18.0 unavailable. Full regression, external CI,
installed-package consumers, sanitizers and optional SDKs not qualified here.
No dependency, warning, default representation or coverage policy changed.


## December 9: direct compound reflected structural values

Starting from `5f39c58457a1fe1e14b8b3275d8b15169694278b`, `5939c11`
introduces value-only compound bindings, raw byte-buffer representations,
reflected local metadata and complete-record invariants. Test-first syntax
checks failed for the missing compound binding and subsequently missing local
and invariant APIs; no failing tests were committed. The regression includes
nested optional constrained integers, every truncated prefix, invalid element
values, malformed blob extents, blob/collection budgets, rejecting and
value-distorting managed setters, prepared snapshot isolation, exact class
binding and context-local PMR sequence reconstruction. Opaque collection
descriptors and ownership-bearing native shapes are rejected.

Clang 17 Debug strict selection: 9/9 CTest invocations passed (0.05 s): native
and reflected record layouts, modes, dispatch, geometry, images, reflected
coordinate and compound frame examples and ordinary application frame.
Independent repeated header probes compiled. GCC 14.2 strict reflected suite
and the exact new Markdown example passed before the final change to invoke
derivations through a const lvalue view; final Clang rebuilt and verified that
change. GCC emitted only its informational long-double ABI note. Naming,
style-sync and reference-check tooling unit tests passed 12/12, 5/5 and 10/10.
An independent installed-package Clang consumer passed the frame program and
repeated header inclusion.
No complete external CI, optional SDKs, sanitizer or pinned formatter and
Doxygen generation were run. The existing default formats and geometry/image
fixtures are unchanged; these checks are not full nested-object or historical
format qualification.

## December 9: reflected color migration

The first test-first color compile rejected the missing class. The new actual
`CColor` class and generic sequence-framed record values now preserve the
fifteen existing native geometry body fixtures, and reproduce the three
compact color bodies with the reflected class. Tests cover direct default and
application BGRA representations, explicit inline selection, registry isolation,
truncated/surplus input, channel editing, ordinary object properties, and
legacy descriptor equivalence. The final strict Clang Debug selection passed
9/9 in 0.06 s (stream/reflected record layouts, named modes, dispatch, semantic
expansion, associative, geometric values, value-only header contract and the
exact published reflected-color example). GCC 14.2 strict geometry regression
and published example passed. The independently built ALife model contract
passed 1/1 (0.01 s), including migrated preview round trips; ecology.cpp
passed strict syntax checking. An independent header failure due to omitted
array/scalar includes was corrected before the final rebuild. No full external
CI, complete ALife simulation, optional SDK, sanitizer, pinned formatter or
Doxygen generation was run. The native array bridge is transitional, not
automatic nested class policy.

## December 9: common virtual list interface

Starting from `eeba163`, `4afd4ee` adds common list capabilities and ordinary
copyable positional list storage. Test-first builds rejected missing list and
descriptor APIs. An actual reflected member test also exposed the configured
native codec registration requirement; the native path now uses the default
element descriptor and rejects non-default descriptor writes. The standalone
GCC harness initially omitted the metadata provider; it passed after linking
the same empty provider as the CMake target.

Final strict Clang 17 Debug CTest selection passed 9/9 in 0.06 s; strict GCC
14.2 expanded suite passed, with only the informational long-double ABI note.
Independent repeated headers compiled, including the common interface without
the format inventory or complete CClassInfo. An independent GCC installed
package consumer ran the exact guide example. Naming/style/reference tooling
unit tests passed 12/12, 5/5 and 10/10; the public name audit passed. These do
not establish generated-reference freshness. No full external CI, optional SDK
or sanitizer run was performed. Pinned clang-format and Doxygen remain
unavailable locally.

## December 10: recursive reflected shared-owning structural records

Feature `e73b76b6`, based on `896741f4`, qualifies direct native shared-owning
reflected fields and vectors, including contextual native profiles, private
polymorphic reconstruction and recursive tree definitions. Identity reuse and
cycles reject; existing metadata-bearing or unsupported subtrees reject before
replacement. Strict Clang 17 selected CTest 13/13 (1.35 s), strict GCC 14.2
expanded owning test, independent header probe and 27 tooling unit tests passed.
See [owned record handoff](development/owned-record-handoff.md) for exact scope,
limitations and next steps. No full external CI, sanitizer or authentic consumer
acceptance in this increment. Pinned formatter and generated reference remain
outstanding.
