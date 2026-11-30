# Understandability continuation ledger

This is the active progress record for the owner-authorized, incremental
understandability pass. Read it before continuing the work. The earlier
[Codex checkpoint](understandability-pass-2026-11-29.md) is historical evidence,
not a declaration that its deferred restructuring is complete.

## Contents

- [Scope and constraints](#scope-and-constraints)
- [First continuation checkpoint](#first-continuation-checkpoint)
- [Remaining work](#remaining-work)
- [Verification policy](#verification-policy)

## Scope and constraints

Optimize for human comprehension without removing features, extension points,
compatibility behavior, or tests. Preserve the header-only C++20 core. Public
include paths may change for clarity; keep useful umbrella headers, not
unnecessary compatibility forwarding layers. Prefer cohesive files around
200 physical lines, with 500 as the normal upper limit. Oversized files are
unfinished work unless an individual exception can be justified. Do not
suppress compiler or Doxygen diagnostics merely to achieve clean output.
Self-reflection is a separate architectural project, not part of this pass.

Use ordinary additive Git commits; never rebase, cherry-pick, amend, squash,
rewrite history, or push without authorization. Install the repository hook
locally and explicitly run `make format` before each commit. Do not bypass the
hook. Keep optional dependencies optional and report unavailable tools.

## First continuation checkpoint

Starting commit: `c72e91e` (both Codex commits retained). The owner's native
macOS baseline reported 212/212 tests, with all optional SDKs present. This
Linux checkpoint ran a focused five-test baseline before refactoring; all
five passed. The four optional SDK adapters were disabled in this focused
configuration; this is not a full native macOS qualification.

The stream-component header formerly mixed eleven responsibilities in 1,422
lines. It is now a convenience include over focused families in `stream/`.
Shared nonseekable byte-budget buffers formerly defined in `graph.hpp` now
live in `detail/bounded_stream.hpp`, removing a graph dependency from field
and hex-string codecs. See the [source map](../stream-formats.md#component-source-locations).
Existing names and the umbrella path are retained. No format bytes or public
extension signatures were intentionally changed.

Independent compilation of each new public header is exercised by the stream
component test target. Installed-package and source-tree consumers exercise
framed strings through narrow headers in an independent translation unit.
The first post-split run passed eleven tests, including the focused baseline,
serialization fuzz smoke, graph/rollback/limits and both consumer tests.

### Consolidate the continuation contract

Previously, the reflected-body hooks tracked successful completion while
configured Binary and framed value codecs merely counted calls. A custom
frame could swallow a property callback exception and return normally,
accepting an incomplete payload. The new regression `stream_field_contract`
failed on the original implementation with `suppressed Binary write accepted`.
All three paths now share `detail/checked_continuation.hpp`; Binary delegates
to the existing frame helpers instead of maintaining a parallel implementation.
The regression covers valid round trips, omission, repetition (including
suppressed repetition), swallowed failures, and native destination rollback.
This intentionally strengthens rejection of invalid consumer components;
valid representations and extension signatures remain unchanged.

An independent compatibility witness compiled against both the original
`c72e91e` headers and the updated headers. The 12 documents (graph, tree,
direct-object and forest for each of Text, Binary and Wire) were byte-identical
when concatenated with length prefixes: 2,078 bytes, SHA-256
`dc2887f65d480c0d403d1e5f969dd86835268142ea471ae31789f8a2ddbe6806`.
This is one fixture across the default profiles, not exhaustive format proof.

### Final focused verification

Clang 17, Linux/libstdc++, C++20 Debug (`-O0 -g0`): all 18 selected
CTest entries passed, zero failures/skips within this selection (30.18 s).
The selection includes the new frame contract test, configured Binary,
stream components and profiles, mutation smoke, native formats, graph and
rollback, limits, tree sections, parameterized trees, contextual sequences,
sectioned graphs, framed unknown recovery, installed/source consumers and
both executable stream guide examples. No compiler warnings were reported
in this final focused build. The full test inventory and optional adapter
builds were not rerun. The installed Git hook ran normally; `make format`
was attempted before both commits but no compatible clang-format was
installed. Doxygen was also unavailable; new comments were not rendered.
Native macOS, Release and sanitizer checks remain outstanding for this slice.

### Source size

Same source roots and extension selection as the earlier report: `include/`,
`src/`, `tests/`, `examples/`, and `benchmarks/`; physical lines in human-maintained
C/C++ source. Generated output is excluded. These are actual source line
counts; a compatible clang-format was unavailable here.

| Measure | Baseline | First continuation |
|---|---:|---:|
| Source files | 192 | 207 |
| Median lines | 116.5 | 115 |
| Largest file | 5,537 | 5,537 |
| Files over 200 lines | 54 | 55 |
| Files over 500 lines | 18 | 17 |
| `stream_components.hpp` | 1,422 | 17 |

The eleven stream component headers are all below 500 lines; the largest is
under 300 lines. The slight increase in files over 200 reflects the two
cohesive new string and field headers. The remaining 17 large files are
not accepted exceptions: the work is unfinished. The largest remaining file
is still `examples/alife/main.cpp`; the next core focus is `formats.hpp`.

## Remaining work

- Continue dependency-driven source reorganization through `formats.hpp`,
  `configured_binary.hpp`, `serialization.hpp`, and `reflection.hpp`; look for
  reusable responsibilities and eliminate duplicated mechanisms rather than
  split by line number. Investigate reflection/serialization include cycles.
- Continue graph/tree, resource lists/catalogs, editor, scripting adapters,
  ALife and oversized tests. Do not mark the file-size gate complete while
  ordinary oversized files remain. Measure all human-maintained source files.
- Complete the documentation audit across every existing guide. Introduce
  overview and contents navigation, correct inaccuracies against the source,
  maintain executable examples, and reconcile references after relocation.
- Expand Doxygen contracts at meaningful classes, methods, templates and
  macros. Validate Doxygen generation and missing-tool behavior. Generate a
  checked-in, GitHub-browsable reference representation (e.g. Markdown from
  Doxygen XML) without automatic external publication.
- Run complete Debug and Release regressions and qualify optional SDKs,
  compiler/standard-library variants, sanitizers, and installed/source
  consumers as available. Final release qualification remains separate.

## Verification policy

Record the actual scope, environment, skipped tests and limitations at every
checkpoint. Characterize behavior before consolidation; add failing regression
tests for defects before implementation. Verify dependencies with independent
consumer builds. Do not equate a focused green suite with a complete regression.
Compare format bytes and preserve lossless recovery contracts. Update this
ledger and the affected guides at each verified increment.
