# Sprint 35 — editor and reflected transaction rollback

Starting main `e7b11a0cc311f125612c7fa40db678f7bb960f61` (sprint 34),
independently cloned from the delivered bundle and checked with git fsck.
Continue the owner's try/catch-first concentration strategy. No mandatory
foundation linkage change (Q11.06 remains open), format version change,
ILCPL change, or remote push.

## Implementation commits

- `9c43f43c`: supported editor changes use result-native property snapshot,
  interaction assignment and exact restoration operations. A partially applied
  failed managed setter is restored; the internal compound editor failure tree
  retains both original diagnostic objects (or legacy exception pointers).
  Generic and dynamic snapshot paths use supported result operations; legacy
  descriptors/callbacks use an explicitly compiler-enabled bridge. Preserve
  legacy public exception categories until those consumers migrate.
- `97a49d6a`: ordinary undo/redo preflights live targets, captures current
  values before each change, and restores all independent changes in reverse
  applied order after a failure. Failed replay retains the history entry.
  Grouped transactions restore independent changes even if another restore
  fails, preserve primary and restoration evidence, and clear pending state.
  The historical public group callback remains a legacy void/throw interface.
- `06ddc3df`: direct and structural reflected readers share a publication
  operation that runs rollback exactly once on native failure or an optional
  source-site/legacy exception. All three readers (direct, structural and graph)
  share independent snapshot restoration, with native errors unchanged and
  legacy setters isolated in one guarded adapter. Rollback forces result mode;
  source-site throwing remains available at the failure site. On successful
  rollback the primary result or legacy exception is preserved. The existing
  single-cause CError contract retains the primary cause and restoration
  description for compound native reflected failures; unlike the editor's
  temporary internal failure tree, this does not retain a second original
  diagnostic pointer. Compound legacy reflected failures retain the restoration
  diagnostic and nested primary exception. No guarantee of recovery from OOM
  or arbitrary exceptions thrown by callbacks claiming native result contracts.

Implementation/test changes: 11 files, +616/-181 lines.

## Compiler diagnostic comparison

Same Clang 17 C++20 strict umbrella scan as sprint 34, with actual
`-fno-exceptions -fno-rtti -ferror-limit=0 -fsyntax-only`, same parser:

| Metric | Sprint 34 | Sprint 35 |
|---|---:|---:|
| Rejected try lines | 35 | 22 |
| Rejected throw lines | 972 | 960 |
| Unique error lines | 1578 | 1550 |
| Distinct line/message pairs | 2127 | 2096 |
| Headers with errors | 124 | 123 |

| Targeted header | Try before | Try after |
|---|---:|---:|
| editor/detail/history.hpp | 4 | 0 |
| editor/detail/change.hpp | 2 | 0 |
| serialization/object_read.hpp | 4 | 0 |
| serialization/record_layout.hpp | 2 | 0 |
| graph/read_session.hpp | 3 | 2 |

Three guarded shared legacy/optional exception handlers replace the repeated
unguarded boundaries; not all exception handling has been eliminated. These
measurements are neither an independent-defect count nor a percentage complete.
The first full actual-disabled failure remains reflection/type.hpp:30.
The passive no-RTTI full umbrella compiles. See the complete
[remaining blocker inventory](../development/exception-migration-blockers.md).

## Verification

Strict direct builds (`-std=c++20 -Wall -Wextra -Wpedantic -Werror`) on Linux.
Existing continuation result suite expanded with the shared rollback helper:
Clang 17 and GCC 14, enabled, passive/no RTTI, and genuinely compiler-disabled
/no RTTI modes (six passes), plus Clang ASan/UBSan actual-disabled pass. Tests
check apply/restore invocation counts, primary error identity, compound causal
error, legacy exception identity, explicit nested_exception catch without RTTI,
and source-site throwing with scoped propagation restored. Initial test
iteration used rethrow_if_nested in no-RTTI mode; corrected to catch the nested
base explicitly. Narrow result tests do not establish disabled qualification of
full reflected/editor callers.

Expanded editor transaction suite passes Clang and GCC enabled and passive
modes. Tests inject partial result-setter mutation, restoration failure,
failed replay and grouped failure, independent cleanup, original primary and
restoration evidence, history retry and both retention modes. Neighboring
Clang enabled editor overrides, presentation, collections, dynamic properties
and property constraints passed during the implementation sequence.

Final reflected regression pass: graph rollback, graph, unknown inference,
reflected record layout, contextual record layout and property constraints
(all Clang enabled). The complete commands are recorded in the delivery logs. No full CI result or performance improvement claimed.

## Remaining work

Next prioritize editor/command_model.hpp (3 active try lines), graph/read_session.hpp,
stream/record_layout.hpp and stream/bit_record_values.hpp (2 each), followed by
single-site headers. Continue high-density throw and semantic virtual/metadata
contracts, connected operational callers, and removal of transitional legacy
adapters. Q11.06 remains unresolved; preserve current standalone linkage.
Full actual-disabled reflected/editor operations, full CTest, Release, native
MSVC/Apple Clang, source/install contracts, pinned clang-format/Doxygen,
optional SDKs, ALife and private ZaxReadTest remain unqualified. Last
owner-confirmed external full green remains c00835f1. Request fresh CI logs.
Retain full R01–R25, private acceptance requirements and independent ILCPL.
