# Testing and contributing

This is the current development workflow. For historical results and commit-level milestones see [verification-history.md](verification-history.md); for current verification scope see [status.md](status.md).

## Contents

- [Optional consolidated behavioral tests](#optional-consolidated-behavioral-tests)
- [Test-driven development](#test-driven-development)
- [Build matrix and running tests](#build-matrix-and-running-tests)
- [Test layers and where to add cases](#test-layers-and-where-to-add-cases)
  - [Multi-file behavioral suites](#multi-file-behavioral-suites)
- [Independently runnable behavioral contract tests](#independently-runnable-behavioral-contract-tests)
- [Test runtime and clean build contracts](#test-runtime-and-clean-build-contracts)
- [Recording verification](#recording-verification)
- [Allocation contracts](#allocation-contracts)
- [C++ formatting and Git hooks](#c-formatting-and-git-hooks)
- [Coverage and serialization fuzzing](#coverage-and-serialization-fuzzing)
- [Executable documentation examples](#executable-documentation-examples)

## Optional consolidated behavioral tests

Seven explicitly reviewed cohorts (8, 8, 3, 3, 2, 4 and 2 sources) of ordinary
reflection, resource, serialization, graph mutation and editor behavioral tests
can share an executable per cohort.
CTest retains each original test name and invokes it in a fresh process.
Configure with `-DLO6RS_TEST_CONSOLIDATION=ON -DLO6RS_TEST_UNITY_BATCH_SIZE=4`
and build targets `lo6rs_consolidated_tests`,
`lo6rs_consolidated_catalog_tests`, `lo6rs_consolidated_editing_tests`,
`lo6rs_consolidated_transaction_tests`, `lo6rs_consolidated_presentation_tests`
`lo6rs_consolidated_value_tests` and `lo6rs_consolidated_container_tests`.
Pass a single area name (e.g. `semantic_expansion`, `asset_catalogs`,
`dynamic_properties`, `editor_transactions`, `editor_presentation` or
`type_capabilities` or `virtual_lists`, respectively)
to the corresponding executable, or use the original CTest selection such as
`ctest --test-dir build -R '^lo6rs_semantic_expansion_tests$'`.

Set the batch size to `1` for ordinary separate translation units in the same
executable. Sizes 2 through 16 combine that many explicitly eligible sources
using CMake unity GROUP mode. The default local configuration retains the
original separate executable targets. Consolidation and the existing PCH
option can coexist, but the consolidated cohorts do not use PCH yet.
Independent header probes, provider/ABI tests, negative compilation and link
tests, separate consumer builds and other format configurations are excluded.
Tests requiring localization-specific compile definitions remain separate.
The runners share each cohort's static registration state even though each
CTest invocation has its own process; do not add a suite that requires an
exclusive registry inventory or conflicts with another suite's identifiers.
Eager class registration happens before the dispatcher runs; separate C++
namespaces or unity batches do not isolate conflicting serialized names. Keep
such fixtures in different executable cohorts without renaming their wire IDs.
The same consolidation switch also groups reviewed behavioral source files
within four existing multi-translation-unit suites (`configured_binary`,
`stream_components`, `sectioned_graph` and `merge_text`). These keep their
original executable and CTest names, format inventories and scenario calls.
Fixture registration implementations, shared provider objects, lightweight
drivers and every independent header probe stay separate. Each grouped
source must already begin with its suite's fixture header and have no
source-local compile overrides; a changed source that fails the eligibility
check restores separate compilation for that suite. Batch size 1 disables
fixture unity. Fixture-local PCH can coexist with fixture unity, but the
CI rollout does not combine fixture PCH with unity.

The CI rollout includes MSVC Release, ordinary GCC Debug/Release and the
GCC coverage build. Set the repository variable
`LO6RS_DISABLE_TEST_CONSOLIDATION=1` to restore all separate-executable lanes,
or `LO6RS_DISABLE_COVERAGE_TEST_CONSOLIDATION=1` for coverage only. Other
compiler lanes retain independent behavioral compilation.

## Test-driven development

1. Establish the intended observable contract before writing implementation code. For a missing feature or defect, create a focused regression test and observe the expected failure. A compilation failure is useful evidence only if it is the intended missing contract, not an unrelated fixture error.
2. Implement the smallest useful change, rerun the targeted test and then the affected suite. Refactor with tests green. Commit green implementation/refactoring checkpoints; run both compiler inventories at integration checkpoints. Record any configuration not run rather than imply that it passed.
3. For behavior that already exists, add a characterization test and record that it passed on the existing implementation. Do not manufacture a red state. Keep unrelated refactoring separate. Update the relevant usage guide, status and design record when the observable contract changes.

Write positive, boundary, rejection and recovery tests. Check that failed operations preserve valid state and ownership where the contract promises it. Test lifetime and identity through observable outcomes, not implementation details. Never disable a broken test to improve the pass count. If a requirement is explicitly changed, update the obsolete test with the replacement contract and explain why. Use explicit checks that remain active under `NDEBUG`. Randomized tests should use bounded workloads and reproducible seeds with independent reference models where feasible. Timing measurements belong in benchmarks, not pass/fail tests. Add format fixtures only for documented format contracts, never claim compatibility with a historical file format without real fixtures.

### Semantic descriptor tests

`lo6rs_type_capabilities_tests` verifies independent concepts, concrete packed
field eligibility, erased dispatch, missing-capability behavior and custom
providers without a category inheritance hierarchy.
`lo6rs_semantic_expansion_tests` verifies semantic identity, composition,
constraints, defaults, tree round trips and nested editing for geometry and
localized strings. `lo6rs_variant_types_tests` verifies repeated native
alternative types, invalid alternatives, rollback after truncated input, graph
identity, configured Binary and boxed editing/undo. Run all three alongside the
existing type, context, resource and serialization suites when changing the
capability table or a descriptor's structural contract.

### Format extension and recovery tests

Keep default-format byte fixtures except for explicitly agreed revisions, and characterize existing consumer overrides. For the incompatible Text/named-enum revision, isolate representative old ALife level/save fixtures before changing codecs. Require independent fixtures, line-oriented tree merge tests, fresh write-time graph identities with correct alias resolution and explicit opaque recovery, tree/graph polymorphism, name-based enum migration across differing native values, and preservation/rollback checks; regenerate normal assets only after semantic comparison. See the [staged TDD plan](text-format-revision.md).
Use hand-authored independent fixtures for small, composable encoding changes
as well as alternate identifiers, framing, graph layouts and reference schemes.
Exercise unknown-data policies separately for formats that can capture and
re-emit opaque spans, formats that cannot infer their types, and positional
formats that cannot safely skip them. Verify reuse of core semantic validation,
resource retention and reference reconstruction; final consumer test formats
must not need private core changes. The full acceptance matrix is in
[design §7 format obligations](design-decisions-2026-11-25.md#format-extensibility-acceptance-obligations-7).
The independent source-consumer test already checks isolated signed 32-bit
endianness and string framing overrides and their composition against hand-authored
bytes and truncation/limit cases. The sectioned graph and configured Binary
suites also verify synthetic alternative structural layouts, independently
framed fields and supported opaque recovery.
Authenticated historical format compatibility remains a separate obligation.
Do not wait for external files or use their presumed grammar as a design input.

## Build matrix and running tests

The [GitHub Actions CI guide](ci.md) describes automated compiler/configuration
coverage, strict SDK profiles, sanitizer/fuzzing checks and documentation gates.
Hosted results must be checked before claiming platform qualification.

See [build.md](build.md) for the GNU Make launcher, dependencies, core/adapter options and exact Linux commands. `make test` configures, builds and tests in `build/`; from a configured build you can also invoke CMake and CTest directly:

```sh
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
ctest --test-dir build -N
ctest --test-dir build -R '^lo6rs_catalog' --output-on-failure
```

For compiler parity, configure both compilers with the same feature options. Include Duktape and both Unix ncurses PTY tests when available. Run Clang with ASan/UBSan and leak detection; also run optimized builds and the actual GUI SDK tests when available. An explicitly engine-free run is useful but does not replace a full optional-adapter run. Disabled or unavailable scripting adapters are listed as explicit CTest skips, including cross-engine tests when any required adapter is absent. Native and engine-free rejection tests remain active. The `lo6rs_optional_engine_contract` regression checks AUTO discovery of present and missing SDKs, explicit OFF, strict-mode failures, individual and cross-engine remediation output, and selection of Lua 5.4 alongside a newer version using configure-only SDK fixtures. CMake prints configured unavailable adapters; `make test` repeats this summary after CTest succeeds. Use `ctest --test-dir build -V -L optional-scripting` for individual skip output. The label selects skip placeholders, not enabled adapter tests. Use the corresponding `LO6RS_WITH_*` flags set to ON together with `LO6RS_REQUIRE_SCRIPT_ENGINES=ON` for required-engine qualification, and check actual CTest outcomes rather than assuming a listed test ran. On Unix, enabling ncurses with testing requires Python 3; missing Python is a configuration error. Native macOS, MSVC, 32-bit and graphical SDK verification remain separate targets, not inferred from Linux results. The GNU Make launcher smoke test is registered when GNU Make is available; native CMake does not require Make. When Git is available, it also verifies `distclean` and its preview in an isolated checkout: removal of ignored artifacts across all build profiles, local/global ignore rules, preservation of tracked and ordinary untracked files and nested repositories, and refusal to clean from a subdirectory. The source-consumer test checks isolation of embedded build defaults, absence of LO6RS library artifacts, separate per-target configurations, and application-owned ordinary C++ allocations; on Make/Ninja generators it checks the actual adapter compiler invocations.

The SDK-independent `lo6rs_virtual_filesystem_tests` always runs. The
`lo6rs_optional_physfs_contract` checks unavailable AUTO, explicit OFF, strict
ON and invalid configuration. The actual `lo6rs_physfs_tests` runs only with a
compatible SDK and uses checked-in synthetic stored/deflated ZIP fixtures
(no Python, ZIP utility or game assets required at test time). It covers
precedence, fallback, recursive discovery, lazy loading, purge/reload,
mount rollback, stream EOF and error paths. For required SDK qualification,
configure `-DLO6RS_WITH_PHYSFS=ON` and inspect the actual CTest result.

Compare exact inventories (including disabled flags) before comparing counts:

```sh
python3 - build/gcc build/clang <<'PYCODE'
import json, subprocess, sys

def inventory(build):
    data = json.loads(subprocess.check_output(
        ['ctest', '--test-dir', build, '--show-only=json-v1']))
    tests = data['tests']
    names = {t['name'] for t in tests}
    if len(names) != len(tests):
        raise SystemExit(f"Duplicate names in {build}")
    for t in tests:
        if any(p['name'] == 'DISABLED' and p['value']
               for p in t.get('properties', [])):
            raise SystemExit(f"Disabled test in {build}: {t['name']}")
    return names

a, b = map(inventory, sys.argv[1:])
required = {'lo6rs_duktape_tests', 'lo6rs_demo_javascript',
            'lo6rs_ncurses_pty', 'lo6rs_ncurses_collections_pty'}
if a != b or not required <= a:
    raise SystemExit(f"Coverage mismatch: {a ^ b}; missing: {required - a}")
print(f"Identical test inventories: {len(a)} entries")
PYCODE
```

This comparison assumes the full Linux adapter configuration and examples enabled. Adapt the required set for other deliberately selected configurations and record why a target is unavailable. Inventory equality is not evidence that tests passed; run both suites.

## Test layers and where to add cases

| Layer | Files/targets | Purpose |
|---|---|---|
| Focused behavioral contracts | `tests/contracts/{codec,catalog,object,presentation}.cpp` | Individually runnable boundary and error cases |
| Subsystem suites | `tests/types.cpp`, `methods.cpp`, `catalogs.cpp`, `unknown.cpp`, `editor_transactions.cpp`, etc. | Compositional behavior, lifetimes, fixtures |
| Independent models / mutations | `catalog_graph.cpp`, `catalog_candidates.cpp`, `catalog_retention.cpp`, `catalog_mutations.cpp`, `graph_mutations.cpp`, `formats.cpp` | Deterministic randomized operations, reachability oracle, malformed inputs |
| Allocation and PMR | `tests/memory/` | Provider pairing, pre-main and teardown use, alternate provider linkage, failure injection, allocator-aware strings and nested PMR propagation, format/editor/localization behavior |
| Consumer metadata | `tests/metadata_contract/` | Nonempty linked schema in separate TU, native and runtime validation, startup and linkage failures, typed snapshots |
| Build contracts | `tests/build_contracts/` | Type/codec/factory obligations, dependency DAG checks, separate TUs, static archives and configured formats |
| Integration | `tests/javascript_conformance/`, `ncurses.cpp`, `ncurses_collections.cpp`, `terminal_pty.py`, `tests/consumer/`, `tests/source_consumer/`, `tests/make_launcher/`, `examples/` | Actual optional adapter use, terminal interactions, installed package, source consumer, GNU Make launcher and end-to-end examples |
| Unknown recovery | `tests/unknown_definitions.cpp`, `tests/unknown_framed.cpp`, `tests/build_contracts/framed_config.hpp` | Shared graph class/property evidence, ranked population decoding and promotion, typed edits and exact undo/redo, independent copies, opaque binary replay, capability gating |
| Runtime value ownership | `tests/runtime_values.cpp`, `tests/memory/provider.cpp` | Provider-backed aligned storage, semantic defaults, validation, explicit non-default values, copy/assignment, throwing copy and population rollback |
| Late-bound class acceptance | `tests/runtime_classes.cpp`, `tests/runtime_classes.cmake` | Separate producer/consumer processes; absent definitions, on-demand registration, both identity modes and all codecs, strict/opaque fallback, authorization, alias identity and editing |
| Runtime method dispatch | `tests/runtime_dispatch.cpp`, `tests/javascript_conformance/runtime_classes.cpp` | Shared bridge, inherited and overridden implementations, required/optional binding, native fallback, const receiver, typed arguments and results, invalid registration, lifetime and actual host-installed JavaScript behavior |
| Script class declarations | `tests/script_class_declarations.cpp`, `tests/javascript_conformance/runtime_classes.cpp` | Engine-independent declarations, host-exposed base/type/callable selection, metadata/custom conversion, defaults, invalid registration, native dispatch, session/engine expiry and fresh-process default-format reconstruction |
| Authoritative runtime layouts | `tests/runtime_layouts.cpp`, `tests/runtime_classes.cmake` | Fresh producer/consumer processes, distinct reflected slots on one bridge, metadata requirements, tracked allocation, inherited slots, editor and script property access, default-format persistence and recovery |
| SDK-gated | `tests/qt.cpp`, `tests/imgui.cpp` | Real GUI adapter smoke tests; unverified in the recorded environment |

`lo6rs_native_boundary_tests` exercises explicit conversion, identity, const
access, foreign/expired handle rejection, numeric precision and callback
errors without an engine SDK. The Node conformance executable also tests a
cooperating independent ILCPL Node binding against the same LO6RS session.
When the peer SDKs are present, the JavaScript conformance suites include
real Node/Duktape, Node/Lua and Duktape/Lua shared-session scenarios (see
`tests/javascript_conformance/shared_engines.cpp`). These pair-specific cases
are compiled only when both targets are available; a passing individual
engine suite alone is not evidence that every pair ran. `lo6rs_lua_tests`
also covers native-only methods, mixed overloads and strict property edits
when no JavaScript SDK is enabled.

### Publication and document-context boundaries

`lo6rs_class_publication_tests` exercises all ordinary descriptor builder
mutation guards through a retained mutable alias after runtime publication.
It also checks that class descriptors cannot be copied or assigned, while
factories still construct the intended logical class. `lo6rs_context_contract_tests`
checks independent context copies, explicit shared consumer state, structural
location/depth, graph envelope selection, one mode query per component
operation, and rejection of reentry before I/O, including before configured
Binary parses its outer graph/tree/forest document. It verifies that direct
object operations still accept external bindings.
`lo6rs_compiled_operation_tests` checks that an unsupported graph identity
policy or invalid component body mode rejects before consuming a configured
Binary document, that a subsequent valid read still works, and that each
graph operation resolves its component mode only once. It exercises scope
isolation and exact re-export. The graph preflight/rollback and unknown-class
suites additionally protect the phase order of `CGraphReadSession`.
The existing sectioned graph suite checks the format-defined record plan and
exact custom identity bytes. Build these without any optional engine SDK:

```sh
cmake --build build --target lo6rs_class_publication_tests lo6rs_context_contract_tests lo6rs_compiled_operation_tests
ctest --test-dir build --output-on-failure -R '^lo6rs_(class_publication|context_contract|compiled_operation)_tests$'
```

### Multi-file behavioral suites

Five existing source suites have small entry-point sources and dedicated case
files. The CTest names and optional-engine behavior have not changed.

| CTest name | Case files under `tests/` | Use for |
|---|---|---|
| `lo6rs_configured_binary_tests` | `configured_binary/` | Schema and dictionary evolution, composition, custom headers, malformed input, field and bounded-document recovery, dynamic descriptors |
| `lo6rs_stream_components_tests` | `stream_components/` | Primitive codecs, framing and collection boundaries, consumer composition, external and empty sections |
| `lo6rs_merge_text_tests` | `merge_text/` | Exact tree bytes, localized edits, opaque layout, class narrowing, owning/embedded populations and rejection |
| `lo6rs_sectioned_graph_tests` | `sectioned_graph/` | Alternate graph envelopes and identities, parameterized construction/field hooks, resource dictionaries |
| `lo6rs_duktape_tests`, `lo6rs_node_tests` | `javascript_conformance/` | Host and retained callables, native and promoted properties, custom value conversion, runtime class declarations and dispatch |

The original `.cpp` entry points remain. Shared native declarations and helper
functions are in suite-local `fixture.hpp` files; descriptor definitions and
explicit unknown-factory registration occur once per executable. The sectioned
graph suite keeps its format-specific hooks with the cases they exercise. The
same CMake source inventory feeds both JavaScript targets, and the Node runner
supplies its realm factory to the shared engine harness. Disabled engines still
produce the original CTest skip placeholders. Use one target-wide format
configuration in each custom-format suite; never compile its case files against
different format inventories. Add new case functions to the relevant component,
declare them in the suite fixture and call them from the existing runner. Keep
hand-authored bytes and malformed-input checks independent of implementation
output.

```sh
cmake --build build --target lo6rs_configured_binary_tests lo6rs_stream_components_tests lo6rs_merge_text_tests lo6rs_sectioned_graph_tests
ctest --test-dir build --output-on-failure -R '^lo6rs_(configured_binary|stream_components|merge_text|sectioned_graph|duktape|node)_tests$'
```

Build the two engine targets separately when enabled (see [build.md](build.md)).
Each test case file is a separate translation unit, not an additional CTest
process. This improves localized source navigation and rebuild boundaries but
can increase clean-build compilation work. Do not infer a faster clean build
from smaller files.

Intentional compile/link failures use excluded targets and `expect_failure.cmake`: the expected diagnostic must match, and compiler crashes or resource exhaustion must not count as a successful rejection. Keep such targets out of normal builds. The positive split-TU/archive contracts are essential counterparts. Test counts and randomized operation counts are not coverage percentages. Use the optional instrumentation below for measured, explicitly scoped coverage.

## Independently runnable behavioral contract tests

The original 69 CTest entries were primarily integration/suite executables, not
69 individual assertions. That historical inventory predates the replacement of the eager-lease resource test by `lo6rs_catalog_retention_tests`. In addition, `tests/contracts`
contains 111 individually named behavioral scenarios, 41 of which are run against
each of the three built-in codecs. These produce 193 scenario executions:

| Suite | Distinct scenarios | Scenario executions | Contract focus |
|---|---:|---:|---|
| `codec` | 36 | 90 | Numeric extremes, precise finite round trips, malformed input, truncation, stream failures, cardinality and string budgets |
| `catalog` | 29 | 29 | Immutable identity, counts independent of loading, explicit purge, loader failure, deletion, managed reference preflight |
| `object` | 29 | 51 | Graph identity, ownership, inheritance, rollback of malformed reads, method validation, editor history and lifetime |
| `presentation` | 17 | 23 | Translation keys and pack replacement, JavaScript numeric and object-token safety |

Each `LO6RS_TEST_CASE(name, REGISTER_NAME)` or `LO6RS_TEST_FORMAT_CASE(name, CCaseType, REGISTER_NAME)` begins on its own line in its suite
source (horizontal whitespace around the macro invocation is permitted). CMake
collects every scenario, including `.text`, `.binary`, and `.wire` variants.
By default it runs each suite in one process with fresh local fixtures. This
avoids 189 redundant process launches; the dispatcher rejects missing,
duplicate and unknown case names in a batch. No assertion or codec case is
removed. Allocator and PMR contracts remain separate processes because they
exercise process-lifetime and failure-injection state.

```sh
ctest --test-dir build -R '^contract\.' --output-on-failure
build/lo6rs_contract_object address_identity_preserves_mixed_ownership.text
# Restore individual CTest cases for isolation, reporting or focused debugging:
cmake -S . -B build/isolated -DLO6RS_ISOLATED_CONTRACTS=ON
cmake --build build/isolated
ctest --test-dir build/isolated -R '^contract\.object\.address_identity' --output-on-failure
```

The assertions remain active in optimized builds.

These are characterization/acceptance tests of established behavior, not a claim
that each test exposed a bug. Some previously grouped checks now have a focused
counterpart with a fresh fixture; other cases extend coverage to boundaries and
combinations not previously exercised. No existing tests were weakened or
removed. A test should assert a user-observable outcome (including the unchanged
state after a rejected operation), never a particular hash table, purge queue,
object address, traversal order unrelated to the public contract, exact error
message, or execution duration. Codec-specific malformed byte fixtures belong
only to the format whose documented representation they exercise. The fixtures
are bounded, deterministic, and do not need a filesystem, display, network, or
external game assets. Existing randomized and integration tests remain important
complements, not interchangeable with the named cases.

## Test runtime and clean build contracts

`make test` builds the requested configuration, then runs the complete configured
CTest suite serially by default. `TEST_JOBS=N` enables additional parallelism,
not a smaller suite. `JOBS=N` also bounds nested compiler builds in CTest.
Ordinary CI lanes use two CTest slots; sanitizer and
coverage lanes remain serial. Compile/link rejection tests use the parent build
tree and remain serialized to avoid generator races. Nested compiler and SDK
configuration contracts and time-sensitive terminal/GUI tests remain exclusive. Each individual negative source
still has to fail with its expected diagnostic. Strict negative builds also
reject compiler warnings, including warnings promoted to errors. In particular,
rejected generated reference-returning methods must not instantiate value
unboxing from a temporary, and incomplete generated bridge classes must reach
the explicit abstract-method diagnostic without an abstract-final-class warning.
The context contract checks external default-argument/aggregate construction
while retaining private copy and assignment of the opaque read state. The
capability contract checks that throwing or incorrectly typed operations cannot
populate a noexcept slot and that unsupported fallback storage stays absent.
A shared precompiled-header experiment did not improve measured GCC rejection
times and was not retained. A separate optional Clang PCH experiment for
ordinary umbrella-header behavioral tests does not change this rejection
policy or the independent header-probe contracts.

Installed-package and source-embedding consumers intentionally configure and
compile in fresh directories. If the parent explicitly selected a compiler
launcher, those fresh consumers inherit it; configuration, installation,
linking and runtime checks are still performed. A lightweight regression
contract verifies multi-argument launcher forwarding, disabling, diagnostic
propagation and configuration mismatch rejection. The ordinary Linux CI
lanes initially use a compiler object cache, not a cache of test outcomes.
Negative compile/link contracts explicitly bypass ccache. These checks involve
compiler work even after the main build has completed. A universal 45-second
wall-clock limit is therefore not appropriate across compilers, machines,
sanitizer configurations and SDK selections. Measure the CTest phase separately
from the main build; record cold and warm runs separately. For iteration on a
specific subsystem, use `CTEST_ARGS="-R pattern"`, not a weakened full suite.

ALife generates its two checkpoints for each of the three sample levels in a
single continuous simulation, during its native identity checks, then reuses those worlds for independent-process
replay checks. All nine fresh-process codec/level resume comparisons, golden fixture
checks, and behavioral/negative tests remain. The standalone ALife `self-test`
without a checkpoint directory still performs its own long-run simulation.

## Recording verification

Record the source revision, compiler/version, build type, adapter flags, sanitizer flags, exact test inventory and results. Distinguish a targeted run from a complete run, and a fresh build from an incremental one. Explicitly record environmental blockers and known defects. Retain historical results in [verification-history.md](verification-history.md); summarize the latest known result in [status.md](status.md). Do not claim new source verification for a documentation-only commit unless it has actually been run.

## Allocation contracts

`tests/memory/` supplies a first-use custom provider with exact pointer, byte-count
and alignment checks, controlled failure injection, and no allocations through
itself during initialization. Test normal and over-aligned objects, constructor
failure, `allocate_shared` and transfer from default unique ownership, allocator
rebinding, zero-size and overflow, reflected vectors with the allocator, resource
catalog insertion failure and editor history after allocation failure. Negative
link tests intentionally omit or duplicate a provider. A single caller object
is linked against default and custom providers without recompilation. The
independent source-consumer test covers optional Duktape heap callbacks when
that adapter is available. See [memory.md](memory.md) for the public contract.
The PMR suite checks pre-main and late static-teardown use, provider ownership
of long strings and nested containers, resource identity and unchanged PMR default,
alignment/zero requests, pool upstream allocation, failure and truncation, native
codec equivalence (including custom specializations), reflected validation, editor
undo/redo, localization and scripting. Do not test exact container allocation
counts or assume a particular STL growth strategy. Pairing and valid observable state after failure are the contracts.

## C++ formatting and Git hooks

The formatting scripts accept **clang-format 18 or newer**, with the
repository-root `.clang-format` policy. Different versions can produce
slightly different formatting; teams and CI can opt into an exact version
with `LO6RS_CLANG_FORMAT_VERSION=23.1.1` (or another supported version).
Use the same version for formatting and checking when consistent output is
required. The policy uses four-space indentation, a 100-column target,
attached braces and expanded nonempty functions/control flow. It preserves
include order to avoid changing include dependencies. Long literals and other
constructs may still exceed the target.

Python 3 and a compatible clang-format executable are developer dependencies only;
ordinary builds and source consumers do not need them. The script looks for
`clang-format` on `PATH` first, followed by discovered `clang-format-N`
executables, newest first. An explicit version pin applies to both searches.
Set `LO6RS_CLANG_FORMAT` to an executable path if needed (e.g.
`export LO6RS_CLANG_FORMAT=/path/to/clang-format`). This setting applies to all
targets and hooks.

| GNU Make | Native CMake (after `cmake -S . -B build`) | Effect |
|---|---|---|
| `make format` | `cmake --build build --target format` | Rewrite C/C++ files to stable formatting, up to five passes per file |
| `make format-check` | `cmake --build build --target format-check` | Check working-tree files; exit nonzero on drift |
| `make install-hooks` | `cmake --build build --target install-hooks` | Opt in to the local Git pre-commit hook |
| `make uninstall-hooks` | `cmake --build build --target uninstall-hooks` | Remove the installed LO6RS hook only |

`make format` repeats formatting for each changed file until another formatter
invocation returns identical bytes. Stable files need only one invocation.
At most five rewriting passes are applied to each file, followed if necessary
by a final non-writing check (the same comparison as `format-check`). If a
file still changes, the command reports its name and exits nonzero; the last
rewrite remains in the working tree for review. This handles the multiple
passes sometimes required by clang-format without looping indefinitely.
`make format-check` and the staged hook remain single-pass, read-only checks;
no files are staged automatically.

Working-tree targets recursively cover `include/`, `src/`, `examples/`,
`benchmarks/`, and `tests/`, including new files and negative compilation
fixtures. Symlinks are skipped; generated files should live outside those trees.
Non-C/C++ files are excluded. The configuration is explicit and shared, not
inferred from nested configs. Targets exist only for standalone CMake projects,
not embedded consumers, and do not run during ordinary builds or installs.

The rollout requires an initial dedicated normalization commit: run `make format`,
review the diff, run `make format-check`, build and compare regression inventories
and results, and commit the formatting changes separately from behavioral changes.
The owner has performed dedicated real clang-format normalization passes, including `ad79a71`. Subsequent reconciliation may introduce drift; use `make format-check` on a host with the compatible formatter before publication. Install hooks optionally; avoid unrelated normalization in feature commits.

The installer copies `tools/scripts/pre-commit` into Git's actual hooks directory.
Installation is opt-in and idempotent; no existing nonidentical hook or configured
`core.hooksPath` is overwritten. If you use another hook manager, invoke
`tools/scripts/pre-commit` from its pre-commit chain. Hooks are local metadata,
not carried by a clone or bundle. Linked worktrees ordinarily share the hook
directory; each active checkout must contain the tracked scripts. On Windows,
the hook requires Git's POSIX shell and Python 3 (`LO6RS_PYTHON` overrides
`python3` for the hook). Native Windows hook execution has not been verified.

The hook checks the **staged blobs**, not working-tree files. Added, modified
and renamed C/C++ files are checked in their entirety. Deleted files and unrelated
documentation changes do not require a formatter. A change to `.clang-format`
rechecks all applicable staged sources using the staged policy, even if the
working-tree policy differs. When a compatible formatter is unavailable (missing
or wrong version), the hook warns and allows the commit without formatting verification. Set
`LO6RS_REQUIRE_CLANG_FORMAT=1` to make missing or incompatible versions reject
commits instead. When a compatible formatter is present, formatting drift and
formatter execution errors still reject the commit. A missing staged policy also
rejects the commit. Explicit `format` and `format-check` targets always require
a compatible formatter and fail if it is unavailable; they never report an
unperformed check as successful. The hook never edits files or stages changes.
For partial staging, format and review the intended hunks carefully, then stage them again. `git commit --no-verify` can
bypass the local hook, so require `format-check` in CI on clean checkouts once
the baseline lands; no hosted CI service is configured here.

Run the workflow tests with `python3 tests/formatting/test_tools.py` or
`ctest --test-dir build -R '^lo6rs_(formatting_tools|make_launcher)$' --output-on-failure`.
Tests use independent disposable copies of a shared initial Git repository and a deterministic formatter double. The standard-library-only scripts run without unrelated Python site initialization;
they do not establish that the actual clang-format policy produces compilable
C++ output. The normalization commit needs real formatter and regression runs.

## Coverage and serialization fuzzing

The independent **GCC / Debug / code coverage** CI job uses the full Linux SDK
profile and the entire parent CTest suite, including ILCPL and its Node binding.
Coverage processing uses two bounded gcov workers in CI, each writing to an
isolated temporary directory, with deterministic serial merging of all line
and branch records. Use `coverage.py --jobs 1` locally (the default), or set
`LO6RS_DISABLE_PARALLEL_COVERAGE_REPORT=1` to restore serial reporting in CI.
The coverage build retains full GCC debug information by default. Set
`LO6RS_COVERAGE_DEBUG_LEVEL=1` at configuration or the CI repository variable
`LO6RS_COVERAGE_MINIMAL_DEBUG=1` for a minimal-debug experiment; gcov
instrumentation remains on. Level 2 restores full debug information.
It publishes separate LO6RS and ILCPL line, raw branch-record and non-throw
branch-record percentages in the
GitHub Actions job summary. Download the `code-coverage-gcc-debug` artifact for
raw counts, per-file totals and uncovered line numbers (`report.json`), the
Markdown summary and test diagnostics. The separate `code-coverage-html`
artifact contains a self-contained source browser: download and extract the
ZIP, then open its `index.html` locally (the Actions artifact UI does not
host the HTML as a website). Choose LO6RS or ILCPL, then a source file. Green
lines are covered, red lines are uncovered, and neutral lines are not measured
(e.g. comments or uninstantiated code). Each numbered line has a linkable anchor;
branch columns show both raw and non-throw taken/total branch records, with
incomplete non-throw coverage underlined and linked from the source page.
All pages use relative links and local CSS; no server or network is required.
Both artifacts are retained for 14 days. Coverage is informational: a low
percentage alone does not fail CI. Missing executed coverage data for either
project, failed tests, skipped SDK tests and reporting errors do fail the job.

The publication job generates line-only coverage badge SVGs
from the latest successful main-branch workload. The README badges link
to the separate stable LO6RS and ILCPL diagnostic download pages on the generated
`coverage-publication` branch. Each page records the measured source revision,
all three percentages, and the actual artifact URL for its project
(`lo6rs-coverage-html-N` or `ilcpl-coverage-html-N`, where `N` is the run
attempt number). Using separate attempts preserves previously published
artifact IDs if a rerun fails. The combined browser remains
available as `code-coverage-html`. The separate archives each contain their
own index, source pages and stylesheet. The badge links lead to download pages
rather than directly to a changing artifact ID; sign in to GitHub if required,
extract the ZIP, and open `index.html`. Artifacts expire after 14 days.

The main-only `Publish coverage badges` job requires repository permission to
write the dedicated generated branch; it does not write to `main` or run on
pull requests. No Pages setup or third-party badge service is required. On the
first successful run the publication branch is created; until then the badges
and report links will not resolve. If main advances during the run, the
obsolete result is not published. If a coverage run fails, the previous published score remains with
its source revision. Rerun the main workflow to refresh an expired download.

A separate GCC build can be instrumented without imposing flags on normal
consumers or the installed interface target. Use a dedicated build folder and
remove old counters before running a fresh workload:

```sh
cmake -S . -B build/coverage -DCMAKE_BUILD_TYPE=Debug -DLO6RS_ENABLE_COVERAGE=ON
cmake --build build/coverage --parallel 2
find build/coverage -name '*.gcda' -type f -delete
ctest --test-dir build/coverage --output-on-failure
python3 tools/scripts/coverage.py build/coverage --project both --output build/coverage/report.json --summary build/coverage/summary.md --html build/coverage/html --project-html build/coverage/project-html
```

Open `build/coverage/html/index.html` to inspect the local report. Use a fresh
output directory when the set of compiled source files changes. The HTML
report must be generated from the same source revision as the coverage data.

Use matching GCC and gcov versions (`--gcov PATH`); the CI job explicitly uses
`g++-14` and `gcov-14`. The local example uses the selected system GCC and its
matching gcov; optional SDK availability determines which code is compiled.
The original single-project JSON interface remains the default (`--project
lo6rs`); `--project ilcpl` selects only ILCPL. No Python or gcov is needed for
normal builds.

A source line counts as covered if any compiled translation unit reports a hit
on it. Branch counts are per translation-unit/instantiation record, so branch
percentages are not unique source-level decision coverage. The non-throw metric
excludes only records explicitly tagged `throw: true` by gcov. Records without
a Boolean classification are retained, and the JSON separately reports throw
and unclassified counts so the reduction can be audited. Non-throw records
can still include compiler-generated control flow and repeated template
instantiations, including records for redundant inline definitions discarded
by the linker.

For these libraries, the aggregate GCC branch-record percentage is effectively
meaningless as a test-quality metric: false indications of untested behavior
are sufficiently numerous to overwhelm the useful signal. A record may be
irrelevant to a source-level decision, or impossible to exercise because its
redundant definition is discarded or its path is infeasible for valid inputs.
These are false negatives with respect to meaningful source-level test
coverage, not necessarily errors in gcov's record counting. Even exhaustive
testing of a source-level decision need not produce full branch-record
coverage. In the controlled inline-function experiment documented in the
[roadmap](roadmap.md#coverage-measurement-and-safeguards), a fully exercised
two-outcome decision scored 50% with two translation units and 12.5% with
eight, while Clang source coverage reported 100%. Filtering explicitly tagged
throw records does not resolve this denominator problem.

Neither a low aggregate branch-record percentage nor an increase in that
percentage reliably establishes test quality. Inspect individual records when
they help identify meaningful missing tests; do not pursue unreachable or
irrelevant records merely to improve a number. Line coverage is a more useful
headline metric here, but does not establish exhaustive decision coverage or
correctness. The owner suspended numerical coverage milestones and further
coverage-tool work on December 8. README badges display line coverage only;
the existing branch-record diagnostics remain unchanged. Do not use this metric
as a substitute for source-level decision coverage or as a minimum coverage
gate. The report includes
public library headers, adapter sources and examples for each project, but not
test code, benchmarks, SDK or system headers. Compiled objects without `.gcda`
execution data contribute zero counts, including deliberately unexecuted
objects from build contracts. Uncompiled files and uninstantiated templates
are outside the denominator; this is measured workload coverage, not a
full-library guarantee. Compare runs with the same toolchain, SDKs and test
configuration. A process that aborts before flushing counters may underreport
its executed code.

`lo6rs_serialization_fuzz_smoke` is an ordinary dependency-free CTest entry. It
constructs valid direct-object, graph, owning-tree and bounded-forest seeds in
all three default formats, including packed fields, shared/weak graph aliases
and alternate compatibility profiles, then truncates and mutates bounded
documents with a fixed xorshift sequence. The first byte selects a format
(bits 1–2), graph (bit 0), address32 (bit 3), legacy profile (bit 4), explicit
unknown-class recovery (bit 5), owning tree (bit 6), or bounded forest (bit 7).
Forest takes precedence over tree, then graph, then direct-object reading.
Format selector 3 (low bits 6/7) uses the default dictionary Binary document
parser. For this selector bit 5 alone chooses metadata inspection, and bits
4 and 5 together choose permissive known-class recovery using ordinary class
profiles. The dictionary seeds cover strict and permissive direct, tree, graph
and forest reads, both graph identity encodings and a compatibility profile.
Every recovery seed contains an extra field and must reject under the strict
selector. Detailed round-trip, provenance and transactional recovery cases are
in `tests/configured_binary/`.
These are harness selectors, not LO6RS format identifiers or serialized flags. Address32 seed bytes vary
between processes. The harness permits documented parser rejection and checks
that valid seeds are accepted. Inline Text recovery seeds rename one object
consistently across its definition and every typed reference, leaving the other
object known. Both sequential and address32 seeds must load with explicit
recovery, fail in strict mode, and reject the original definition-only rename
as conflicting class labels for a single identity. Additional Text recovery
seeds contain one unresolved owning child alongside known objects, with and
without a second root; strict mode must reject them. Bounded forests containing
a complete first root and a partial second root must reject in all three
formats, including Text recovery. A rejected valid seed reports its corpus
index, reader mode and exception diagnostic. Input size, collection size,
string size, depth, blob size and graph bytes are capped; native factories are
restricted to the fixture, using automatically generated unknown bridges and
logical-name/base authorization.

For coverage-guided fuzzing with Clang/libFuzzer:

```sh
cmake -S . -B build/fuzz -DCMAKE_CXX_COMPILER=clang++ -DLO6RS_BUILD_FUZZER=ON
cmake --build build/fuzz --target lo6rs_serialization_fuzz_smoke lo6rs_serialization_fuzzer --parallel 2
build/fuzz/lo6rs_serialization_fuzz_smoke build/fuzz/corpus
build/fuzz/lo6rs_serialization_fuzzer -max_len=16384 -runs=10000 build/fuzz/corpus
```

The optional fuzzer uses ASan and non-recovering UBSan instrumentation (a
UBSan diagnostic terminates the run). Save crash artifacts and reproduce
with the same executable before fixing a bug. This is a bounded parser fixture,
not a general security audit; custom codecs, application callbacks and all
historical/opaque policies require their own campaigns. Ordinary compilation,
installation, testing and embedding do not require libFuzzer or clang-format.

### ALife runtime-class acceptance

`ctest --test-dir build -R lo6rs_alife_runtime_acceptance --output-on-failure`
runs independent CLI processes with mixed native and runtime creatures,
reflection/metadata/undo/default tests, actual movement and newborn class
behavior, missing-definition rejection, Text opaque recovery and byte replay,
and deterministic continuation through all three default codecs. It also
checks invalid edits and disallowed recovery names. With Duktape disabled it
checks that `--js` is rejected; with Duktape enabled it compares actual JS
virtual behavior and continuation with the engine-free provider's canonical
state. The original ALife acceptance suite remains separate and unchanged.

The first `MergeText` acceptance targets are `lo6rs_merge_text_tests` and `lo6rs_merge_graph_tests`; `lo6rs_alife_tree_acceptance` compares regenerated levels and migration of the frozen Maze level/save pair. The original ALife and runtime acceptance targets now use the new grammar. The default now uses revised Text. Counted-format fixtures that intentionally test the older envelope or exact legacy layout opt into LegacyText; ordinary editor and collection inputs use the count-free grammar. The ALife tree suite also performs an actual Git three-way merge when Git is installed, then reads and reserializes the result. The full engine-free Linux Debug migration regression passed at `baa6943`;
see the verification history. Final release-matrix qualification is outstanding.

## Optional editor fixture contract

`lo6rs_editor_backend_fixture_tests` compiles and exercises the reflected
sample shared by the Qt, Dear ImGui and ncurses smoke tests even in a
core-only configuration. It checks the persistent `value` key, native
assignment, invalid range rejection, undo and redo. This catches stale
reflection registrations before an optional graphical SDK build is needed;
the actual editor smoke tests remain necessary to qualify the adapters.

## Executable documentation examples

Complete C++ examples in the quick start, runtime classes/values, metadata,
unknown recovery, localization, stream-format and memory guides carry `lo6rs-example` markers. The CMake
test configuration extracts the exact fenced text into generated sources and
builds them with the same C++20 core target; no second copy of the examples
is maintained. The linked-provider example compiles one caller and links it
against each documented provider. Assertions remain active in Release for
these examples. Run `ctest --test-dir build -R '^lo6rs_doc_' --output-on-failure`
after the ordinary build. Add a marker and register new standalone examples in
`tests/documentation/examples.cmake`; illustrative fragments remain identified
as such and are checked against their corresponding implementation tests.


### Asset environment regression

`lo6rs_asset_context_tests` exercises strict and translated isolation, versioned
mode transitions, failed-read rollback, alternate scalar storage and durable
Text round trips, effective reflected editor/scripting access and history,
context-owned classes with identical names and independent constraints,
descriptor lifetime after context destruction, learned-range enforcement in a
frozen snapshot, resource bounds on retained evidence, unknown classes, and
configured Text/Binary and graph entry points. The suite also checks whole-class
staging and rollback, source-width-aware Binary scalar recovery, byte-exact
direct-object and graph re-export, typed Binary editor history and truncated
input rollback. The compiled version-envelope regression covers two historical
class aliases, differing field order and types under a single fixed physical
plan, absent and observing callbacks, unknown versions, byte budgets, outer
validation rollback, isolated contexts and byte-exact target writes.
`lo6rs_asset_catalogs_tests` independently binds same-named
catalogs with different index orders, checks retaining resource ownership,
ordinary named-list ownership, script/editor edits, cross-context rejection,
nonnullable factory construction, and configured Binary name resolution. See
[the asset-context contract](asset-contexts.md) for the recovery scope.


### Contextual compound property alternatives

`lo6rs_contextual_overrides_tests` checks explicit property-scoped alternate
CType registration, separate environments, native storage priority, ordered
candidate fallback, native/compound/variant transitions, rejection of missing
or unsupported descriptors (including nested object references), frozen
observations, registration rollback, malformed/truncated input rollback, and
editor history. It verifies round trips through native Text and standard
embedded-schema framed Binary, including byte-exact unchanged documents and
edited variant values. `lo6rs_methods_tests` additionally verifies semantic
reference-result snapshots and object identities using the native method's
exact return qualifier and rejecting incorrect wrappers or result categories.


### Canonical fallback values

`lo6rs_fallback_values_tests` covers the four storage alternatives, exact signed
and unsigned integer limits, enum and bitfield encoded values, numeric adapter
rejection, negative zero, shared/null object identity, null versus empty C
strings, nonlocalizable literal extraction/translation, compound semantic
identity, PMR strings, aliasing shared control blocks, custom native lifetime,
whole-snapshot assignment and permissive Text/Binary recovery/edit/save/reload.
The Binary case also checks exact `UINT64_MAX` wire replay and frozen-range rejection.
The existing recovery, contextual override, runtime value, editor and
localization suites exercise the integrated storage path.
The asset-context suite also exercises exact unsigned 64-bit observed bounds,
unsupported evidence types and invalid scalar wire descriptions. The asset
catalog suite verifies contextual named-list reads and writes in each configured
format, including the rejection of bare native serialization without changing
the stream or the retained catalog.


### Live descriptor self-reflection

`lo6rs_self_reflection_tests` tests direct CObject ancestry, the self-referential
class metaclass, exact numeric class identity, checked casts, full-width numeric
bounds/defaults, live class/property/type identity, read-only native/editor/script
access and ILCPL upcasts, explicit concrete descriptor registration and failure
rollback, local definition lifetime, and rejection of ordinary object I/O into
live metadata. `lo6rs_reflection_value_only_tests` still links no metadata
provider, and tests that value construction does not implicitly bootstrap the
metaclasses. The independent-header guards now distinguish the lightweight
CObject base from complete CClassInfo/registry. See [self-reflection](self-reflection.md).


### Portable runtime-class schema and callable self-reflection

`lo6rs_schema_definitions_tests` captures actual contextual class and property
schemas, saves the reflected document using Text and configured Binary,
reconstructs two inherited runtime classes in a fresh environment, compares
exact semantic descriptors and defaults, loads an ordinary instance, and
checks byte-exact canonical Binary schema re-export. It exercises a custom
point codec, malformed/unsupported arguments and keys, unknown native bases,
forward parents, global-name shadowing, duplicate declarations, version and
resource limits, strict/frozen environments, atomic rollback, and retained
class lifetime. Header-driven schema installation additionally checks nested
batch failure caught by a caller, preservation of existing staged definitions,
visibility through copies of the active context, read-start installation, and
transactional rollback of both schemas and compatibility mode on truncated
payloads. `lo6rs_self_reflection_tests` additionally verifies method and
parameter identity, native-only null semantic types, default-argument copy,
read-only access, array extent, reference identity and ownership, enum names
and bitfield member identity. See [portable schema](schema-definitions.md).


### Portable physical profiles

`lo6rs_physical_profiles_tests` verifies byte-exact defaults for all four base
plans, a named custom Binary plan against the corresponding direct C++
configuration, declaration round trips through Text, Wire and dictionary
Binary, independent binding order, customized Text and Wire, shared graph
identity, and lifetime after registry destruction. Auxiliary section ordering,
marker corruption, missing dependencies and duplicate sections are covered.
The negative cases exercise unknown versions/IDs/slots, wrong component
families, null and duplicate registration, reserved namespaces, duplicate
slots, section policy mismatches, revision requirements and resource limits.
The narrow public header is compiled independently as part of this target.
