# Sprint 33 — concentration-driven exception migration

Starting main `9baece4770709fc96bbbc682fef07a2ca715eefd`, the latest available
bundle (sprint 32). Independently cloned; full history, integrity and sprint 31
ancestry verified. Owner recommends prioritizing the greatest concentrations of
compiler-rejected throws and tries. No new mandatory foundation linkage approved.

## Implementation commits

- `499530c6`: structural record publication in `serialization/record_layout.hpp`
  now preflights supported boxed property validators, captures snapshots, assigns
  and restores through results. Failure rolls back independent properties even
  when a restoration setter fails; retained generic and dynamic state are also
  restored. Legacy custom callback and unsupported descriptor paths remain.
  The regression preserves the primary result diagnostic on successful rollback,
  and checks that an independent property is restored despite another setter
  failing. If restoration fails, the outer error describes the restoration
  failure and retains the primary result diagnostic causally.
- `238872ab`: converted ordered-line lexical grammar validation, reading,
  field/block framing, extraction, editing and writing to native results. Old
  compiler-enabled methods forward to these implementations. Preserves physical
  CRLF/indent/separator/null/opaque behavior, stream bounds and no lookahead.
  Tests include exact bytes, nonseekable streams, every truncated prefix,
  malformed grammar, edit rejection, configured limits and failed streams.
  Higher-level reflected and erased record consumers still have legacy paths.
- `273ac28b`: class dictionary section encode/decode and external class layout
  validation use native result metadata/index/name/type/digest codecs, including
  inherited field flattening and parent order checks. New tests exercise physical
  roundtrip, truncated prefixes, duplicate classes/fields, bounds/depth, digest
  corruption and external evidence. Native descriptor description, reconciliation,
  registry resolution, custom providers and outer document sessions still include
  compiler-dependent paths. Section decode mutates the unpublished session; it
  does not promise rollback within a partially consumed session.
- `ef323e36`: Binary configuration validation, value codec bindings and section
  dependency/layout planning use native results, as do the default fixed header
  extent/read/write algorithms and virtual header result contract. Reject invalid
  enum configurations explicitly; preserve standard header bytes and section
  order. Legacy custom header overrides remain available through transitional
  compiler-enabled dispatch. Tests cover invalid plans, dependency ordering,
  exact byte extent, every truncated prefix, limits, malformed header and I/O
  failures. Native default codec paths run without compiler exceptions/RTTI;
  the complete Binary document remains mixed-contract.

Implementation/test changes: 11 files, +1,128/-348 lines. No format version
change, mandatory linkage change or independent ILCPL change. No remote push.

## Compiler diagnostic comparison

Same Clang 17 C++20 strict full umbrella syntax scan, actual `-fno-exceptions
-fno-rtti -ferror-limit=0`, same parser for both transcripts:

| Metric | Sprint 32 | Sprint 33 |
|---|---:|---:|
| Affected LO6RS headers | 127 | 124 |
| Unique header/line error locations | 1748 | 1606 |
| Distinct header/line/message combinations | 2402 | 2157 |
| Disabled throw sites | 1079 | 982 |
| Disabled try sites | 49 | 49 |

97 fewer direct throw diagnostics, not a measure of overall completion. The
three cleared headers (ordered lines, Binary plan and Binary header) have
real native operational coverage; legacy adapters remain. First full disabled
failure is still `reflection/type.hpp:30`; full passive/no-RTTI umbrella passes.
See [updated blocker inventory](../development/exception-migration-blockers.md).

## Local qualification

Linux GCC 14 and Clang 17, C++20, strict `-Wall -Wextra -Wpedantic -Werror`.
Each implementation commit has focused passing tests before commitment.

- Clang enabled reflected and contextual record-layout tests, including the
  expanded rollback regression.
- Existing ordered-line regression and new ordered-line result suite: both
  compilers in enabled (`-DLO6RS_ENABLE_EXCEPTIONS=1`), passive (`-fno-rtti`)
  and actual disabled (`-fno-exceptions -fno-rtti`) for the new suite.
- Clang enabled Binary class-reference results (expanded) and schema validation.
- New Binary plan/header result suite: both compilers in all three modes.
- Clang enabled ordered-line record, ordered-object-value and Binary section
  directory regressions and existing custom header integration case
  (`independent_header`, with configured Binary fixture). Both new narrow
  actual-disabled suites pass Clang ASan/UBSan. Full passive umbrella passes,
  full actual-disabled gate unchanged.
- GCC `ninja-gcc-debug-noexcept-nortti` preset: build both new disabled
  result test targets with `--parallel 1`; selected CTest passes 2/2.
- See verification archive for commands, logs, compiler transcript and parser.

Full CTest, all modes of reflected suites, native Apple/MSVC, Release, source
and installed consumers, pinned clang-format/Doxygen, optional SDKs, ALife and
ZaxReadTest remain unqualified. Last owner-confirmed full CI green `c00835f1`;
no new CI performance claim. Request fresh CI logs when pushed.

## Next work

Continue the owner-recommended density triage: structural record layout remains
largest (69 throw + 10 try sites), then class info, record values, native type,
CType, object write and class dictionary reconciliation. Connect actual virtual
and consuming contracts rather than merely conditionally hiding legacy methods.
Configured document/transport, relationship and final publication still need
migration, along with resource, editor and scripting consumers. Q11.06 is still
open; preserve the standalone linkage contract unless explicitly approved.
Retain the full roadmap and private acceptance goals.
