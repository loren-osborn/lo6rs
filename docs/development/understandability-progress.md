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
