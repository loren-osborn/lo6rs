# Test-driven development and verification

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
