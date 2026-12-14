# Exception migration sprint 02 — 2026-12-14

Baseline: `52f285e7` (the previous complete owner handoff). The owner requested
at least three substantive, independently tested commits, not artificial
commit subdivision. No architectural decisions are reopened or changed.
This is an incremental checkpoint; full exception independence is not yet
achieved. No remote push.

## Delivered work packages

1. `b5b48e22` — Migrate Text scalar read and write to source-site reporting.
   Four native Text numeric/Boolean operation pairs now use a shared explicit
   context, capture semantic frames on descent, and expose optional throwing
   entry points only when enabled. Whitespace and token peek handle anticipated
   stream exceptions, including a clean EOF with an exception mask. Strict
   optimized GCC initially rejected the inherited stack-local frame linkage
   (`-Wdangling-pointer`); use context-owned frame storage and indexed RAII
   guards rather than suppress that warning. LIFO runtime checks and independent
   snapshots remain. This can allocate on successful operations; the effect on
   behavioral runtime and full CI is unmeasured.
2. `e9552bc6` — Migrate quoted strings and Text names through shared diagnostics.
   Five read/write operation pairs use the same context and source-site reporting.
   Quoted names capture both semantic frames without constructing extra
   failures during ascent. Preserve canonical escaping, bounded input,
   allocator-preserving throwing string success, non-consuming lookahead at
   clean absent-name EOF, and partial external output contracts. Translate
   anticipated stream exceptions from whitespace, direct streambuf lookahead
   and multi-byte escaped output. Legacy object-reader adapters remain.
3. This commit — Extract configurable physical integer operations into a
   result-first layer. Fixed-width and canonical base-128 reads/writes (both
   significance orders) now support result and optional exception APIs without
   including reflection, the format registry or an allocator provider. Move
   semantic width and byte-order contracts into a lightweight header without
   renaming them. The existing virtual fixed-width/base-128 implementations
   delegate to the new algorithms rather than maintain duplicates. Preserve
   width checks, signed widening/narrowing, ZigZag, bounded consumption and
   golden bytes. Existing virtual contracts and factories still use legacy
   throwing adapters/validation; the whole stream subsystem is not migrated.

## Verification

- At each of the three work packages, the strict standalone `tests/result_read.cpp`
  suite passed at `-O1 -Wall -Wextra -Wpedantic -Werror` on GCC 14 and Clang 17 in
  three modes: compiler/optional exceptions enabled; compiler exceptions on
  and optional API off with RTTI off; compiler exceptions and RTTI both off.
  Each of the six configurations ran the behavioral suite and all five existing
  invariant invocations. This is 108 overlapping successful invocations over
  the three checkpoints, not 108 unique test cases.
- Final Clang Release CMake build with strict warnings and optional SDKs
  disabled: 15/15 selected CTest entries (result suites and invariant invocations,
  original numeric encodings, variable integers and Unicode strings). The
  result header probes, including the new `integer_values.hpp` independent
  inclusion contract, compiled in both modes. Existing stream-header probes
  compiled as part of the neighboring targets. Selected CTest time was 0.10 s;
  this is not the full behavioral runtime or an estimate of CI time.
- Clang ASan/UBSan standalone expanded result suite passed in the enabled mode
  (`-O1 -g0`, `-fsanitize=address,undefined -fno-omit-frame-pointer`). No full
  sanitizer matrix claimed.
- Full-core `lo6rs.hpp` syntax probe with `-fno-exceptions -fno-rtti` remains
  failing; first errors include `formats/byte_io.hpp` legacy adapters,
  `formats/numbers.hpp` exact numeric evidence throws, and
  `metadata_contract.hpp` definition/lookup exceptions. Probe capped at 12
  errors. It is diagnostic evidence, not an expected green configuration yet.
- The pinned clang-format and Doxygen checks, Windows/Apple, SDK-enabled
  builds, entire external CI matrix and ZaxReadTest rebuild are unqualified.
  No full-suite or full-CI duration measured.

## Progress and next work

A repeatable lexical inventory stripping comments and ordinary/raw strings
found 2,050 -> 2,039 explicit `throw` tokens, 80 -> 83 catch clauses,
29 -> 84 `LO6RS_FAIL` occurrences (including two macro definitions). The
11 removed explicit throws were in stream integer algorithms/shape validation;
three added catches are guarded anticipated I/O handling. These counts include
conditionally compiled constructs and exclude src and ILCPL. The increase
of 55 source-site macro invocations is not 55 newly eliminated mandatory
throws: many previously result-first operations now use the final shared
reporting path instead of result-local ascent diagnostics. Do not calculate a
completion percentage from these counts.

The narrow physical layer now demonstrates source-site failure reporting for
Text scalars/lexical strings/names and configurable integers, in addition to
the previous byte, length, fixed integer, varint and native Binary/Wire string
operations. Native Binary/Wire scalar composition, address identity and Binary
version authorization still need the same propagation pattern. The next
material blockers are reflected CError bootstrap, metadata and CType virtual
contracts, and migration of the full higher-level call chains. The remaining
major inventory groups are stream (550), serialization (298), Binary (242),
reflection (231), and top-level headers (211). Two unconditional inline-object
RTTI checks also remain; the new narrow headers compile with RTTI off, not a
claim of whole-library RTTI independence. Root/child mapper and block-reader
architecture are documented requirements, not implemented in this sprint.

Prioritize complete chains and the reflection/bootstrap contract rather than
mechanically optimizing the raw count. Temporary bridges must be removed as
callers migrate, with breaking API changes in the pre-alpha migration guide.
Request fresh CI logs when the owner pushes and assess build performance
against the existing targets. The remaining work is still substantial; the
virtual contract and bootstrap dependencies make a calendar estimate or
percentage unreliable at this point.
