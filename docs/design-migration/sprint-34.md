# Sprint 34 — try/catch-first exception migration

Starting main `d343b9747bd0ebda8de68c29c5c963f1085d4ea2` (sprint 33),
latest available bundle. Independently cloned, verified full Git history and
ancestry. The owner's latest direction is to start with the highest concentration
of `try`/`catch` boundaries. No new mandatory foundation linkage approved.

## Implementation commits

- `88add1b0`: structural record layout append-only bookkeeping now uses an
  internal noncopyable checkpoint with a nonthrowing destructor. Ordinary
  properties, new split-array groups, inline checks/supplementary bindings,
  owning slots, packed members and named shared slots restore bookkeeping on
  failure without eight catch/rethrow blocks. The same cleanup will work on
  early result returns as these builders migrate. Existing group validation
  still sets its bound flag only after successful action. Failed inline and
  split-array binding/retry regressions supplement existing slot/record tests.
- `690cccc3`: both legacy and result retained-index setters share the same
  staged-reference/active-setter scope. The legacy exception boundary still
  returns the original exception pointer; the native callback preserves its
  result. Remove the nested catch used only for cleanup, and the redundant
  catch/terminate within the already-noexcept ownership release function.
  This does not introduce a new termination policy: destruction of an invalid
  counted ownership invariant was already fatal. Tests check callback failure,
  exact exception pointer, recursive setter rejection, counts, reuse and success.
- `b67fa408`: speculative Text/native override and bounded Binary recovered
  field acquisition use a shared result decoder against captured bytes. A
  successful empty optional denotes an ordinary candidate nonmatch; a result
  failure preserves the original diagnostic and context. Probe operations
  force return mode temporarily and restore the caller's mode; no graph
  traversal is added. Exact byte consumption is required for Binary, and the
  configured generic-completion operation for Text. Unmigrated custom codecs
  retain an explicitly compiler-enabled legacy adapter with the historical
  exception categories. A missing completion contract must not invoke a custom
  codec. UNSPECIFIED is still treated as a candidate mismatch for some
  transitional collection codecs; it needs finer classification. The separate
  generic evidence encode/compare proof and outer reflected read transaction
  still have legacy handlers. Tests exercise valid, malformed, range, trailing,
  truncated, source storage, operational identity and legacy callbacks, as
  well as the existing Binary tree/graph recovery and override integration.

Implementation/test changes: 8 files, +352/-163 lines. No format version change,
mandatory linkage change, ILCPL change, or remote push.

## Compiler diagnostic comparison

Same Clang 17 C++20 strict full umbrella syntax scan, actual `-fno-exceptions
-fno-rtti -ferror-limit=0`, same parser for both transcripts:

| Metric | Sprint 33 | Sprint 34 |
|---|---:|---:|
| Affected LO6RS headers | 124 | 124 |
| Unique header/line error locations | 1606 | 1578 |
| Distinct header/line/message combinations | 2157 | 2127 |
| Disabled throw sites | 982 | 972 |
| Disabled try sites | 49 | 35 |

14 fewer rejected try locations (28.6%) and 10 fewer rejected throw locations.
Clang reports `try` locations, not every catch clause. Eight builder and two
resource handlers disappear outright, three speculative read handlers are
replaced by results, and one remaining legacy candidate decode handler is
isolated to compiler-enabled builds. This is diagnostic evidence, not overall
completion or proof that the affected reflection headers compile disabled.
First full disabled failure is still `reflection/type.hpp:30`; full passive
(no RTTI) umbrella passes. See [blockers](../development/exception-migration-blockers.md).

## Local qualification

Clang 17 / GCC 14 on Linux, C++20, strict `-Wall -Wextra -Wpedantic -Werror`.
All three implementation commits have focused passing regressions.

- Clang enabled six reflected layout suites: reflected record, reflected array,
  named slots, packed record, owned record values, contextual record. Expanded
  failed binding/retry regressions pass.
- Clang enabled resource index results (expanded), resource properties, catalog
  retention and mutations; passive/no-RTTI resource index results also pass.
- Clang enabled asset context (expanded), unknown definitions and contextual
  overrides, plus configured Binary known tree and graph field recovery using
  the existing fixture and selected case driver. An initial unknown-definitions
  invocation omitted the Merge Text format definition and failed; the corrected
  invocation passed. All logs retained. Final asset-context test also verifies
  missing completion does not enter the legacy codec.
- Existing narrow `asset_context_results.cpp` suite passes both compilers in
  enabled (`-DLO6RS_ENABLE_EXCEPTIONS=1`), passive (`-fno-rtti`) and actual
  disabled (`-fno-exceptions -fno-rtti`) configurations. This suite checks
  neighboring context and codec infrastructure, not the full reflected
  candidate decoder or resource/layout changes.
- Full passive umbrella passes. Actual-disabled gate still fails as described.
  Compiler transcript, parser, test commands and logs supplied.

Full CTest, full reflection GCC mode matrix, actual-disabled reflected suites,
ASan/UBSan, named CMake-preset builds, native Apple/MSVC, Release, source and
installed consumers, pinned clang-format/Doxygen, optional SDKs, ALife and
ZaxReadTest were not qualified this sprint. Last owner-confirmed full CI green
`c00835f1`; no new CI performance claim. Request fresh CI logs when pushed.

## Next work

Prioritize editor history and object read (4 active try sites each), editor
command model and graph read session (3 each). Remove cleanup-only catches;
when restoration can fail, preserve primary/restoration diagnostics and
continue independent recovery. Migrate actual result callbacks and transactions
before retiring legacy boundaries. Remaining largest throw concentrations are
structural record layout, class info, record values and native reflection.
Q11.06 is still open; preserve the standalone linkage contract unless the owner
explicitly approves a change. Keep the full roadmap and private acceptance goals.
