# Exception migration sprint 07 — December 14, 2026

Baseline: `631e6cd7` (sprint 06 main bundle). Continue mandatory exception
removal under the agreed design; no remote push. This increment connects
physical scalar operations to the virtual codec, configured session and
native value dispatch layers without changing persisted encodings.

## Implementation checkpoints

| Commit | Scope |
| --- | --- |
| `4f377a28` | Native result-first UTF-8/UTF-16 scalar and Unicode index operations, bounded consumption, checked index factory and independent narrow headers. |
| `338ca7af` | Virtual integer codec result contract. Fixed-width, base-128, ZigZag, decimal and delimited decimal operations use the active context. Framed integers temporarily use a guarded legacy adapter. |
| `11ae646f` | Configured integer, floating-bit, Boolean and Binary count session hooks use the result contract. Missing optional overrides leave input/output untouched. Mixed-object Boolean override implements the same contract. |
| `fe724e2d` | Native Binary/Wire façade scalar, count and string result implementations, and built-in arithmetic `CCodec` dispatch through the configured session or native representation with one shared diagnostic context. Custom format scalar semantics remain delegated to the custom format. |

Four implementation commits, 20 distinct files, +1167/-402 lines before
this documentation checkpoint. No new test executables or full CI jobs.
The native scalar dispatch adds semantic diagnostic frames on successful
as well as failed operations; the performance cost is unmeasured. Existing
reflection consumers still call explicitly transitional legacy wrappers;
these are not the final optional throwing interface and do not guarantee
that the live original failure stack is retained. Unicode string, framed
integer/index and higher collection operations remain partly legacy.

## Qualification

- Four narrow suites/checkpoints passed on GCC 14 and Clang 17 with strict
  warnings as errors in enabled, passive (compiler exceptions available but
  optional APIs disabled, RTTI off), and disabled (compiler exceptions and
  RTTI off) modes: 24 successful compiler/mode suite invocations. The final
  native scalar suite initially failed because the new Text round-trip test
  concatenated numeric and Boolean tokens without a separator. The test was
  corrected and all six invocations rerun successfully.
- Final combined Clang Release CMake build and 26/26 selected CTest entries
  pass, including native result, asset-context, Unicode, numeric, bit,
  variable-integer, framed-index, Binary dictionary and compatibility-authority,
  and Wire mixed-recording suites. Independent header probes are part of
  these targets. The initial wider build discovered a missed mixed-object
  Boolean override; the session commit was amended before delivery and the
  corrected combined tree passed. Earlier direct integration regressions
  also passed for Unicode, variable integers, bits and configured numerics.
- Clang ASan/UBSan on the final asset-context/native scalar result suite
  passes with compiler exceptions and RTTI disabled.
- Full umbrella Clang RTTI-disabled syntax probe passes. Full umbrella
  exception-disabled probe remains unsuccessful, but now reaches
  `formats/sequence.hpp` (collection cursor and legacy count calls) and
  `formats/text_evidence.hpp`. The native Binary façade is no longer the
  first blocker. This is not full exception-independent functionality.
- No new external CI evidence, Apple/MSVC, SDK, pinned formatting/Doxygen
  or private consumer qualification; no measured CI speedup.

## Source inventory and next steps

Explicit throw tokens 1,971 -> 1,942; catch clauses 82 -> 84; source-site
`LO6RS_FAIL` calls 171 -> 206 (two macro definitions excluded). The two
new catches are guarded transitional framed-integer adapter paths. The
lexical audit includes optional throws and temporary adapters; it is not
an exact count of mandatory dependencies or a completion percentage.

The reflected `CError` base, serializable diagnostics, and virtual `CType`
operations remain outstanding. No reflection bootstrap was changed in this
increment. Preserve existing independent-header contracts until the error
bootstrap and provider linkage requirements have been resolved deliberately.
The next priority is to migrate a coherent collection/virtual property call
chain, with the reflection/error bootstrap in parallel, rather than add
more unrelated primitive convenience APIs. Complete framed and string
virtual paths when needed by those callers, then remove temporary adapters.
Do not classify conditionally hidden legacy operations as migrated.

Root/child compatibility mapper and named configurable block dispatch
remain approved requirements, not implemented features. Existing progress
and owner decisions are unchanged. Request fresh CI logs when the owner
pushes a checkpoint.
