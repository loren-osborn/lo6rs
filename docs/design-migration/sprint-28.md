# Sprint 28 — isolated CMake configurations and reconstruction results

Authoritative baseline: `lo6rs-exception-sprint-27-15303fdd-main.gitbundle`,
HEAD `15303fdd934e544223f75b1576bdbbd2fad79bf7` (not the differently named
Sprint 27 alternative bundle). Independently cloned and checked with `git fsck --full`.

## Build-system commit

Historical qualification below uses the original `results-*` preset names.
The follow-up naming-only commit replaces those with `err_as_val_only-*`;
compiler settings are unchanged (see [build guide](../build.md)).

`9b0aff17` adds CMake schema-2 presets (minimum CMake 3.20 unchanged), 50
visible configure presets and 62 build/test presets each. Compiler exception
support, optional LO6RS exception propagation and compiler RTTI are distinct.
Explicit modes are private to standalone development targets; unconfigured
consumers and legacy direct/CI builds retain inherited settings. Intentional
target-local mode overrides remain, including matching provider/PCH contexts.
The guard rejects mismatched preset identity and materially incompatible
reuse of managed binary directories. Custom builds use a named user preset
or `-B` directory; a rejected reconfigure may update the cache, so restore
original arguments before using that tree. GNUmake delegates to presets by
default; explicit BUILD_DIR/CONFIG/CMAKE_ARGS remain supported. Ordinary clean
selects one tree; distclean is intentionally destructive. See build.md and
ide-setup.md for setup, platform/IDE instructions and compile database selection.
No independent IDE project definitions or mandatory new dependencies.

Locally executed with CMake 3.31.6, GCC 14.2 and Clang 17: GCC Ninja
noexcept-nortti, Clang Ninja exceptions-rtti and results-nortti, GCC Unix
Makefiles results-rtti, Clang Ninja Multi-Config results-rtti; each passed eight
capability/isolation tests (40 total), including actual opposite-mode target
feature checks. Multi-Config Release feature test passed. Compile databases
contain the requested options and macro values; coverage/mode collision
rejection, restoring the original settings, incremental Ninja no-work reuse,
selected-tree clean and three legacy Make/allocator/consumer launcher tests
passed. Earlier GCC configure/test attempt failed and was corrected/rerun.
CodeBlocks - Ninja generated lo6rs.cbp; Eclipse CDT4 - Unix Makefiles generated
.project and .cproject (deprecated optional generators). No interactive IDE
sessions. clang-cl compiler-only feature probe informed static RTTI handling;
no Windows SDK/STL build, native MSVC, VS, AppleClang or Xcode execution. Actual
CMake 3.20 runtime not installed/tested; schema 2 uses its documented features.
The installed and source consumer CTests reached compilation but were killed
on expensive translation units; they are unqualified, not passed. Separate
minimal add_subdirectory and freshly installed find_package consumer executables
compile and run with compiler exceptions and RTTI enabled despite standalone
cache settings requesting both disabled, confirming no mode leakage. Existing
external CI is unchanged and remains unqualified for this checkpoint.

## Exception migration and architectural work

- `e38dc1cf`: graph-local 32-bit identity allocation, reservation including
  canonical spelling, collision/wrap behavior and index resolution use native
  results and structured `INVALID_OBJECT_IDENTITY`. Existing graph and inline
  writers use the shared spelling/reservation operation; legacy entry points
  delegate. Narrow tests with optional source-site exceptions and with actual
  compiler exceptions/RTTI disabled pass. The enclosing graph operations still
  have legacy interfaces.
- `da353c80`: unknown recovery factory resolution, base narrowing and common
  tree/graph placeholder construction report checked errors. Missing, null or
  incompatible factories and invalid constraints are tested, successful
  placeholders retain original class evidence and rejected candidates are not
  published. Profile authorization remains authoritative. Legacy callers use
  adapters; arbitrary application factory and discovery callbacks still need
  migration. `require_unknown_factory` is still legacy.
- `1c4be56f`: shared property snapshots use checked capture and restoration on
  migrated descriptors, including runtime-defined slots. Existing reconstruction
  and editor rollback consumers share these operations; legacy-only descriptors
  still use legacy paths and legacy address-error categories are preserved.
  Wrong object/storage rejects without changing its value. Full transaction
  rollback, ordering and publication are not yet result-native.
- `0d37c290`: retained CGenericData unknown base now stores `CClassReference`
  (`m_unknownBase`, replacing `m_pUnknownBase`). Native identities retain static
  accessors; contextual identities retain their owner when available. Cloning
  and field reconstruction preserve the binding. This is an architectural
  prerequisite, not a complete exception-independent subsystem. Shared
  CUnknownPropertySet::m_pNativeClass and further persistent pointers still
  need auditing. No intended serialized byte changes.

Four implementation commits after the separate build commit: three substantive
result-chain changes, one related persistent-identity correction; 21 changed
implementation/test/build files, +245/-40 lines. Focused direct Clang strict
C++20 tests pass: identity enabled and both disabled, document factory recovery
including final accessor clone, and runtime snapshot. Final CMake/CTest passes: four selected Clang
results-nortti targets (0.03 s), two GCC noexcept-nortti identity targets
(0.02 s), including the intentionally exception-enabled target. Existing
reconstruction factory contracts also pass in a direct strict Clang build
covering tree/graph recovery and selected-profile behavior. See logs.

## Full compiler feature gates and remaining work

Equivalent baseline/final Clang full-header syntax probes both pass with
`-fno-rtti`; `-fno-exceptions` and both flags fail at the original
`reflection/type.hpp:30` descriptor bootstrap hook. GCC's full disabled preset
also fails (first emitted diagnostic at type.hpp:122); these are existing
mandatory exception dependencies, not a reason to weaken the preset gate.
No full compiler-disabled core or all-target preset qualification yet.

The critical path remains the owner-mandated static metadata architecture,
removing descriptor/error special hooks and the memory-provider/linkage
boundary without changing standalone header linkage unilaterally. Separate
fundamental allocation/definition from application providers; preserve
incomplete-type/narrow-object usage and all normal startup definitions. If
incompatible contracts require a linked foundation, present concrete tested
alternatives for owner approval. Remove remaining legacy CType capability and
reflection/resource contracts, connect real object/tree/graph transactions,
compatibility/dynamic/unknown recovery, configured services and higher-level
consumers, then retire adapters and enforce actual disabled gates in CI.
Do not disable features to obtain a passing build. Exceptions and RTTI remain
legitimate features, not defects in themselves.

Progress is uneven: raw physical codecs/framing/transforms, dictionary codecs,
Wire negotiation and structured diagnostics are substantially migrated in tested
scope. Semantic reflection, resource/ownership, context/compatibility, object
reconstruction and configured document services are mixed. Complete editing,
scripting integration and full application acceptance remain unqualified.
A rough engineering estimate is 50–70% of implementation scope addressed,
not an estimate of remaining effort or a measured percentage; difficult
architecture/transaction work is disproportionately concentrated in the
remaining portion. No full release-readiness percentage is defensible while
both actual exception-disabled umbrella gates fail. Prioritize the critical
path rather than accumulating isolated result APIs. Full regression matrix,
Release, sanitizers, pinned format/docs, SDKs, private ZaxReadTest and exact
external CI remain outstanding.
