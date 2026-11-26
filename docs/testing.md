# Test-driven development and verification

> **Design update (2026-11-25):** See [agreed design direction](design-decisions-2026-11-25.md) for the next implementation requirements. This guide describes the existing baseline; newer requirements there may supersede it.

The repository history is intentionally incremental. During development, tests for newly required capabilities were compiled/run first, observed to fail, and then the implementation was introduced or corrected and the suite rerun before committing. Red working-tree states were not committed. Later characterization tests and example integration sometimes passed immediately because the behavior already existed. Optional Qt/ImGui source was committed with the available suite green but is explicitly unverified; no successful SDK-specific red–green cycle is claimed for those two targets.

Representative green checkpoints (see `git log --oneline`):

| Commit | Capability driven by tests |
|---|---|
| 0ed6028 | Member reflection, bounds, dual names, automatic class registration |
| 72e1476 | Three stream formats and historical names |
| 874414a | Arrays, custom codecs and cooperative references |
| ad42363 | Native callable registration and invocation |
| 890c75b | Typed lists and stable indices |
| 9c2c7ee | Resource DAG, failure rollback and deferred eviction |
| 7372dd2 | Editor semantics and injected headless backend |
| 0bd2c1c / f4d5757 | Script conversion and actual JavaScript |
| bffa8c3 | Nested profiles, adapters and staged reading |
| a318e2f | Cross-TU static initialization, static archive and negative builds |
| e4092e2 | Catalog/retention integration |
| cca820f / c0d069c | Editor commands, class factories, ncurses PTY |
| 2da90ac / df1d8cf | Const and reference semantics; optional and enum composition |
| adbbdbf | Registry list views |
| d5fef5b | Golden encodings, malformed input and randomized scalar tests |
| 32785e0 | Refactor build/test configuration |
| c53fe95 | Integrated demo, including testable legacy output |

Tests use explicit assertions that also work in Release. CTest entries are suites, not individual assertions. The negative build tests build separate excluded targets and require the expected diagnostic, rather than considering every failure a success. They cover wrong property type, missing read/write, missing fourth-format support and missing out-of-line definition. The positive executable links an archive containing a registered class, accesses metadata on entry to `main`, and exercises a fourth format and separate codec definitions. See `tests/build_contracts` for precise inputs and expected failures.

Resource tests include deterministic randomized operations compared against a graph reachability model; scalar tests include 2,000 randomized 64-bit cases. Tests exercise failures, invalid bounds, malformed data, expired references and retention rollback. No claim of exhaustive combinations or code-coverage percentage is made.

Run the full optional Linux suite (when SDKs are missing but the corresponding tested runtimes exist):

```sh
cmake -S . -B build \
  -DLORRS_WITH_DUKTAPE=ON -DLORRS_DUKTAPE_DEBIAN_ABI=ON \
  -DLORRS_WITH_NCURSES=ON -DLORRS_NCURSES_DEBIAN_ABI=ON
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

For new changes prefer an ordinary compiler run, an optimized build, and sanitizer runs. Keep GUI-specific assertions in optional targets. In addition to headless tests, run the curses PTY test and SDK-specific GUI tests when available. Add historical file fixtures before making any claim of Velocity compatibility. See `status.md` for delivery verification and limitations.

## Second development pass

New failing tests drove the following green checkpoints after the original `a45003e` baseline. The engine-neutral collection and Duktape array changes were consolidated into one checkpoint because the intermediate variant expansion required an adapter update; that intermediate non-building optional configuration is not retained in the delivered branch. The earlier 22 commits are unchanged.

| Commit | New capability |
|---|---|
| 4bc7b1a | Owned graph, dynamic class, cycles and shared references |
| f9f642b | Recursive collection edits and structured values, including actual JavaScript arrays |
| 13db009 | Const-reference navigation and reflected metadata projection |
| dd67512 | Historical class identifiers and post-migration validation |
| 4e116fc | Generic list mutation, typed reference choices and reflected-state duplication |
| c3bcae5 | Weak interning, nested native pointers and negative serialization contract |
| f30ded3 | Resource diagnostic snapshots and exact count comparisons |
| 832fd48 | Explicit overload aliases and resource metadata projection |
| f98c993 | Unescaped readable graph bodies and bounded nonseekable graph I/O |
| b129f01 | Inline validation and rollback after throwing editor assignments |

The new suites `graph`, `composition`, `metadata` and `list_editing` test positive and rejected cases. The native-pointer negative build contract verifies that raw addresses cannot be serialized without a codec. Existing compatibility, types, methods, resource, and Duktape suites also gained checks. Targeted red failures were observed before the corresponding implementation changes. Some optional SDK-dependent changes cannot be verified here, as before. The complete graph example is also an executable acceptance test.

### Second-pass verification

Verified implementation tree at `d0903ef` (the following commit records these results only):

| Configuration | CTest result |
|---|---|
| GCC 14.2, Duktape and ncurses enabled using the available Debian runtimes | 26/26 passed |
| Clang 17 Debug, `-fsanitize=address,undefined -fno-omit-frame-pointer`, same optional adapters | 26/26 passed |
| Independently cloned candidate bundle, GCC 14.2 Release, IPO/LTO, function/data sections and linker garbage collection, dependency-free default configuration | 23/23 passed |

The Release build emitted unused-variable/parameter warnings in `ResourceManager::rollback_add` where assertions compile out. No Qt/ImGui SDK, macOS or Windows verification is claimed. The candidate bundle passed `git bundle verify` and `git fsck --full`. The final bundle contains the same tested implementation and this documentation-only verification record.
