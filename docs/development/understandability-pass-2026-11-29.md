# Understandability pass: findings and verification

> Historical record: native identifiers in older examples and quoted findings refer to the source revision being discussed. For current C++ spellings, see the [shared coding standard](coding-style.md) and current API guides. Persistent file and script names are unchanged by the C++ naming migration.

This record summarizes the repository-wide understandability work performed on
2026-11-29. Read it when reviewing the structural decisions, source-size
exceptions, or verification evidence for this pass.

## Contents

- [Baseline](#baseline)
- [Implemented improvements](#implemented-improvements)
- [Source-size measurement](#source-size-measurement)
- [Deferred opportunities](#deferred-opportunities)
- [Tooling and documentation](#tooling-and-documentation)

## Baseline

The baseline at commit `fdb9d4a` configured and built successfully in Debug
mode. The complete CTest suite registered 212 tests and all 212 passed,
including optional Duktape, Node, Lua and PhysicsFS tests, ALife acceptance,
installed/source consumers, documentation examples, memory contracts, and
compile-time rejection tests. Clang-format 23.1.1 and Doxygen 1.18.0 were
available.

## Implemented improvements

- Added a maintained `Doxyfile` and an optional CMake/Make `doxygen` target.
- Added file-level Doxygen responsibility and contract summaries to the major
  public subsystem headers.
- Added a contributor source-layout guide describing dependency direction,
  optional adapters, tests, examples, and safe change workflow.
- Added stable GitHub-readable reference navigation and linked it from the
  README and documentation index.
- Kept the core header-only and public include paths unchanged. No behavioral,
  serialization, ownership, or compatibility mechanism was removed.

## Source-size measurement

Statistics use physical lines after the repository formatter, across human-
maintained `*.h`, `*.hpp`, `*.c`, `*.cc`, `*.cxx`, and `*.cpp` files under
`include/`, `src/`, `tests/`, `examples/`, and `benchmarks/`. Generated build
files, Doxygen output, research artifacts, images, and third-party material
are excluded. The before and after source set both contain 192 files; the
pass added only documentation comments, so the size profile is intentionally
unchanged:

| Measure | Before | After |
|---|---:|---:|
| Median | 116.5 lines | 116.5 lines |
| Largest file | 5,537 lines | 5,537 lines |
| Files over 200 lines | 54 | 54 |
| Files over 500 lines | 18 | 18 |

The files over 500 lines are `examples/alife/main.cpp`, the public headers
`reflection.hpp`, `formats.hpp`, `configured_binary.hpp`,
`stream_components.hpp`, `serialization.hpp`, `editor.hpp`, `graph.hpp`,
`catalogs.hpp`, `lists.hpp`, and `tree.hpp`, plus `src/node.cpp`,
`src/duktape.cpp`, `tests/configured_binary.cpp`, `tests/duktape.cpp`,
`tests/stream_components.cpp`, `tests/merge_text.cpp`,
`tests/sectioned_graph.cpp`.
The ALife application and tests are cohesive integration/fixture programs.
The public headers are header-only template/inline implementations with dense
compile-time dependencies; splitting them mechanically would create forwarding
layers and fragile include-order boundaries. They remain explicit exceptions
until a tested subsystem split can preserve independent inclusion and compile
diagnostics.

## Deferred opportunities

The largest safe future simplification is a dependency-driven split of the
serialization stack (`formats`, `stream_components`, `configured_binary`, and
`serialization`) into value codecs, structural envelopes, and compatibility
profiles. This requires owner review because it can alter public include paths,
compile times, and extension discoverability. A similar review is warranted
for the editor and catalog headers. No such contract-changing split was
silently performed here.

## Tooling and documentation

Run `make format` before committing. The pre-commit hook checks staged C/C++
bytes without rewriting the index; missing clang-format is an informative
warning unless `LO6RS_REQUIRE_CLANG_FORMAT=1` is set. Run `make doxygen` for
local HTML/XML reference output in `build/doxygen`. Doxygen is optional and is
not part of normal build, test, format, install, or consumer requirements.
