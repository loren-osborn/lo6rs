# Sprint 32 — direct reflected transactions and graph body reconstruction

Starting main `7bac758dffd7e4f51e72c903d4468ee823d17b65`, independently
cloned from the latest available sprint 31 bundle. Full Git integrity and
ancestry verified. Owner asked for implementation plus a remaining-work
inventory; no approval of a new standalone linkage dependency.

## Implementation commits

- `f38ca9a6`: direct object snapshot capture for supported descriptors uses
  native results; rollback attempts all independent restoration operations
  despite a failed legacy or native setter, and restores retained generic and
  dynamic state. First restoration error is preserved. Tests cover the four
  independent failure combinations and retained state.
- `dc8df08c`: `read_object_checked_impl` returns native failures from ordinary
  format/framing, field selection and staging, and managed-property apply
  through the same diagnostic context. The public/legacy entry adapts only
  after the internal transaction has returned. Tests preserve the original
  setter diagnostic and inner reflected-body context, and verify rollback.
  Custom/translated/retained data and other legacy callback paths coexist.
- `459c132c`: streamed and staged graph body scheduling and supported envelope
  completion consume native body results. Placeholder construction and checked
  identity lookup use the active graph context, including unknown node recovery
  and physical graph identity in captured frames. Result failure reaches
  population rollback before legacy adaptation; nested legacy diagnostics
  retained if rollback also fails. New graph regression checks exact primary
  diagnostic and graph/body context, owning-cycle cleanup and document close.
  The old traversal callbacks, custom body grammar and outer graph API remain
  transitional. Unknown-base inference and final publication remain legacy.

Implementation/test delta: four files, +353/-142 lines (documentation excluded).
No serialized layout changes intended. No mandatory foundation linkage change,
no independent ILCPL change, no remote push. See [remaining blocker inventory](../development/exception-migration-blockers.md) for actual full disabled
compiler diagnostics and dependency-ordered work.

## Local qualification

Strict C++20 warnings (`-Wall -Wextra -Wpedantic -Werror`), Linux Clang 17 and
GCC 14. Direct builds link the test memory provider and, for reflected suites,
empty application metadata provider. Each implementation commit had focused
passing tests before committing.

- Clang enabled direct rollback and property constraints after first commit.
- Clang enabled property constraints and graph rollback, plus passive/no-RTTI
  property constraints after second commit. Passive umbrella syntax passes.
- Clang enabled graph rollback, unknown type inference, graph round trip,
  unknown class preservation, inline envelope preflight and multi-TU sectioned
  graph reconstruction after third change.
- `graph_record_results.cpp` and `graph_plan_results.cpp` pass both compilers
  in enabled (`-DLO6RS_ENABLE_EXCEPTIONS=1`), passive (`-fno-rtti`) and actual
  disabled (`-fno-exceptions -fno-rtti`) configurations: 12 runs.
- Final passive full umbrella syntax passes; actual compiler-exception-disabled
  umbrella fails at the existing `reflection/type.hpp:30`. Uncapped diagnostic
  inventory retained. No gate weakened.
- Clang actual-disabled graph record acquisition passes ASan/UBSan.

Full CTest, all compiler/configuration combinations of reflected operational
suites, native Apple/MSVC, Release, source/install consumers, pinned formatting
and Doxygen, SDKs, ALife and ZaxReadTest remain unqualified. Last owner-confirmed
full CI green `c00835f1`; no new CI performance claim. Request fresh CI logs.

## Next priority

Resolve Q11.06 narrowly and attack actual metadata and virtual contract
compile boundaries. Continue through body and edge callbacks, tree/write
paths, unknown recovery, configured document/asset publication and remove
legacy adapters. Do not mistake connected result paths for a compiler-disabled
reflection implementation. Retain full roadmap and private consumer goals.
