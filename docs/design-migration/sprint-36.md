# Sprint 36 — terminal command outcomes and graph reconstruction rollback

Starting main `2b64c284fea07cc6f174f713cab0890a1cb38685` (sprint 35).
Fetched the updated saved bundle revision, verified its SHA-256, complete Git
history and base head, independently cloned main, and ran git fsck. No remote
push, format change, ILCPL change or foundational linkage decision.

## Implementation

- `0175964a`: the command model now uses result-native index/path and field-name
  parsing, including quoted names with the existing bounded Text grammar.
  Invalid syntax stays local; it does not invoke a mutating session action.
  The narrow grammar is registered in the existing result test suite in
  enabled and actual-disabled builds. Command field and composite display now
  consume result-native rendering, use supported descriptor writeImpl rather
  than adapting its result to an exception, and maintain the unavailable-row
  behavior. A projected property's view remains alive throughout rendering.
  Reflection lookup, context construction and legacy codecs/actions still
  use the guarded editor compatibility bridge; non-standard legacy exceptions
  continue to propagate rather than being swallowed by the command model.
  The legacy public session text/composite and edit APIs remain transitional.
- `dc636d3e`: graph reconstruction under an authorized, validated plan returns
  CResult<CObjectGraph> internally. The actual population and document
  completion paths share the rollback helper used by direct and structural
  readers. Rollback runs once and attempts independent restoration, including
  owning edges. Native primary failure identity and context are preserved on
  successful rollback. Native compound failure retains the primary diagnostic
  as cause and restoration description (the single-cause diagnostic contract
  does not retain both original pointers). The historical legacy graph entry
  preserves nested primary exceptions and the original restoration diagnostic
  through a compiler-enabled compound adapter. Factory failure categories
  remain distinct from body failures. Public asset-scope and graph entry
  adapters and custom body/binding interfaces still require migration.

14 implementation/test/build registration files; +542/-183 lines.

## Source and compiler evidence

| Previously rejected try sites | Sprint 35 | Sprint 36 source |
|---|---:|---:|
| editor/command_model.hpp | 3 | 0 |
| graph/read_session.hpp | 2 | 0 |

Five active try locations previously diagnosed by Clang have been removed.
One shared, guarded nested exception adapter is retained for legacy graph
compound failures (the existing shared publication and editor callback handlers
also remain). This is not a fresh Clang count or a claim that all exception
handling has been eliminated.

GCC 14.2, C++20, Linux, same before/after actual-disabled/no-RTTI full
umbrella syntax-only diagnostic command (no strict-warning promotion for
the diagnostic inventory, unlike tests):

| Header diagnostics | Sprint 35 | Sprint 36 |
|---|---:|---:|
| Unique header/line errors | 1101 | 1096 |
| Distinct header/line/message pairs | 1198 | 1192 |
| Total header errors | 1266 | 1260 |
| Affected LO6RS headers | 93 | 92 |

First GCC failure remains reflection/type.hpp:122. The compiler suppresses
repeated exception-disabled errors, so GCC counts are **not comparable**
with earlier Clang numbers (sprint 35: 22 rejected try, 960 rejected throw).
An updated Clang scan is outstanding. These counts include dependency cascades
and exclude uninstantiated templates; they are not a completion percentage.

## Verification

Linux GCC 14.2 strict direct builds with
`-std=c++20 -Wall -Wextra -Wpedantic -Werror`, embedded ILCPL headers,
and ordinary default allocation / empty metadata providers as required.

- Editor operand grammar: enabled, passive/no RTTI, actual compiler-disabled/
  no RTTI pass. Covers index limits, negative/overflow/partial/empty segments,
  root paths, quoted and escaped property names, absent/truncated/oversized
  names, exception-mask rejection and optional source-site throwing.
- Publication continuation and rollback (existing suite): pass in all three
  modes. Actual-disabled grammar ASan/UBSan passes with leak detection off
  (LeakSanitizer unavailable under the environment's tracing restrictions).
- Editor, editor collections and editor presentation enabled pass. Collections,
  presentation and editor transactions passive/no RTTI pass. Tests cover
  malformed commands without mutation, quoted-name success, failed codec
  rendering and composite all-or-nothing display, and legacy custom codec
  rendering. New grammar extraction is covered by the final passive integration
  tests and all three standalone modes.
- Graph rollback enabled and passive/no RTTI pass with the actual
  merge_text_config.hpp historical format inventory. Native success/cyclic
  identity, invalid stream, original primary diagnostic/context, compound
  restoration failure, independent cycle release, existing legacy nested
  catches and managed setter failure cases exercised. Graph test RTTI use
  replaced by checked native object casting and direct nested exception catch.
- Full umbrella passive/no RTTI syntax probe passes. Full actual-disabled
  umbrella remains red as above.

The verification archive includes compilations and logs, including initially
incorrect direct test invocations lacking the metadata provider or historical
format configuration, and the corrected passes. No red changes committed.
CMake, Clang and pinned clang-format/Doxygen were not available in this
environment; CMake registration follows the existing result-suite pattern,
but full CMake/CTest, compiler/platform matrix, Release, source/install,
SDK, ALife and private ZaxReadTest qualification remain outstanding. No new
external CI or performance claim; last owner-confirmed full green c00835f1.

## Next priorities

Continue the highest remaining concentrations from sprint 35's Clang ranking:
stream/record_layout.hpp and stream/bit_record_values.hpp (two try sites each),
then thirteen single-site headers. Migrate the actual erased value and record
field contracts through configured operations rather than simply guarding
catches. Follow with high-density throws and metadata/semantic virtual
contracts. Obtain new Clang diagnostics and work down the full inventory.
Foundation Q11.06 remains unresolved. Preserve the full R01–R25 roadmap,
original application acceptance, independent ILCPL and owner authority.
See [remaining blockers](../development/exception-migration-blockers.md).
