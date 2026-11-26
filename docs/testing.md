# Testing and contributing

This is the current development workflow. For historical results and commit-level milestones see [verification-history.md](verification-history.md); for current verification scope see [status.md](status.md).

## Test-driven development

1. Establish the intended observable contract before writing implementation code. For a missing feature or defect, create a focused regression test and observe the expected failure. A compilation failure is useful evidence only if it is the intended missing contract, not an unrelated fixture error.
2. Implement the smallest useful change, rerun the targeted test and then the affected suite. Refactor with tests green. Commit green implementation/refactoring checkpoints; run both compiler inventories at integration checkpoints. Record any configuration not run rather than imply that it passed.
3. For behavior that already exists, add a characterization test and record that it passed on the existing implementation. Do not manufacture a red state. Keep unrelated refactoring separate. Update the relevant usage guide, status and design record when the observable contract changes.

Write positive, boundary, rejection and recovery tests. Check that failed operations preserve valid state and ownership where the contract promises it. Test lifetime and identity through observable outcomes, not implementation details. Never disable a broken test to improve the pass count. If a requirement is explicitly changed, update the obsolete test with the replacement contract and explain why. Use explicit checks that remain active under `NDEBUG`. Randomized tests should use bounded workloads and reproducible seeds with independent reference models where feasible. Timing measurements belong in benchmarks, not pass/fail tests. Add format fixtures only for documented format contracts, never claim compatibility with a historical file format without real fixtures.

## Build matrix and running tests

See [build.md](build.md) for the GNU Make launcher, dependencies, core/adapter options and exact Linux commands. `make test` configures, builds and tests in `build/`; from a configured build you can also invoke CMake and CTest directly:

```sh
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
ctest --test-dir build -N
ctest --test-dir build -R '^lorrs_catalog' --output-on-failure
```

For compiler parity, configure both compilers with the same feature options. Include Duktape and both Unix ncurses PTY tests when available. Run Clang with ASan/UBSan and leak detection; also run optimized builds and the actual GUI SDK tests when available. A default dependency-free run is useful but does not replace a full optional-adapter run. On Unix, enabling ncurses with testing requires Python 3; missing Python is a configuration error. Native macOS, MSVC, 32-bit and graphical SDK verification remain separate targets, not inferred from Linux results. The GNU Make launcher smoke test is registered when GNU Make is available; native CMake does not require Make. The source-consumer test checks isolation of embedded build defaults, absence of LORRS library artifacts, separate per-target configurations, and application-owned ordinary C++ allocations; on Make/Ninja generators it checks the actual adapter compiler invocations.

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
required = {'lorrs_duktape_tests', 'lorrs_demo_javascript',
            'lorrs_ncurses_pty', 'lorrs_ncurses_collections_pty'}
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
| Independent models / mutations | `catalog_graph.cpp`, `catalog_candidates.cpp`, `catalog_mutations.cpp`, `graph_mutations.cpp`, `formats.cpp` | Deterministic randomized operations, reachability oracle, malformed inputs |
| Allocation and PMR | `tests/memory/` | Provider pairing, pre-main and teardown use, alternate provider linkage, failure injection, allocator-aware strings and nested PMR propagation, format/editor/localization behavior |
| Build contracts | `tests/build_contracts/` | Type/codec/factory obligations, dependency DAG checks, separate TUs, static archives and configured formats |
| Integration | `tests/duktape.cpp`, `ncurses.cpp`, `ncurses_collections.cpp`, `terminal_pty.py`, `tests/consumer/`, `tests/source_consumer/`, `tests/make_launcher/`, `examples/` | Actual optional adapter use, terminal interactions, installed package, source consumer, GNU Make launcher and end-to-end examples |
| SDK-gated | `tests/qt.cpp`, `tests/imgui.cpp` | Real GUI adapter smoke tests; unverified in the recorded environment |

Intentional compile/link failures use excluded targets and `expect_failure.cmake`: the expected diagnostic must match, and compiler crashes or resource exhaustion must not count as a successful rejection. Keep such targets out of normal builds. The positive split-TU/archive contracts are essential counterparts. No measured line/branch coverage is claimed; test counts and randomized operation counts are not coverage percentages.

## Independently runnable behavioral contract tests

The original 69 CTest entries were primarily integration/suite executables, not
69 individual assertions. They remain unchanged. In addition, `tests/contracts`
contains 111 individually named behavioral scenarios, 41 of which are run against
each of the three built-in codecs. This adds 193 registered tests:

| Suite | Distinct scenarios | Registered executions | Contract focus |
|---|---:|---:|---|
| `codec` | 36 | 90 | Numeric extremes, precise finite round trips, malformed input, truncation, stream failures, cardinality and string budgets |
| `catalog` | 29 | 29 | Immutable identity, counts independent of loading, explicit purge, loader failure, deletion, managed reference preflight |
| `object` | 29 | 51 | Graph identity, ownership, inheritance, rollback of malformed reads, method validation, editor history and lifetime |
| `presentation` | 17 | 23 | Translation keys and pack replacement, JavaScript numeric and object-token safety |

Each `CASE(name)` or `FORMAT_CASE(name)` begins at column zero in its suite
source. CMake registers it as `contract.<suite>.<name>` or as three entries
with `.text`, `.binary`, and `.wire` suffixes. Adding a case triggers CMake
reconfiguration; the test executable dispatches exactly one named case per
process. No external testing framework is needed. The assertions remain active
in optimized builds. Use e.g.:

```sh
ctest --test-dir build -R '^contract\.catalog\.' --output-on-failure
ctest --test-dir build -R '^contract\.object\.address_identity' --output-on-failure
ctest --test-dir build -R '^contract\.' --output-on-failure
```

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
