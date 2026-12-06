# Understandability continuation ledger

> Historical record: native identifiers in older examples and quoted findings refer to the source revision being discussed. For current C++ spellings, see the [shared coding standard](coding-style.md) and current API guides. Persistent file and script names are unchanged by the C++ naming migration.

This is the active progress record for the owner-authorized, incremental
understandability pass. Read it before continuing the work. The earlier
[Codex checkpoint](understandability-pass-2026-11-29.md) is historical evidence,
not a declaration that its deferred restructuring is complete.

## Contents

- [Scope and constraints](#scope-and-constraints)
- [First continuation checkpoint](#first-continuation-checkpoint)
- [Second continuation checkpoint](#second-continuation-checkpoint)
- [Third continuation checkpoint](#third-continuation-checkpoint)
- [Checkpoint 04 — Reflected serialization and recovery responsibilities](#checkpoint-04--reflected-serialization-and-recovery-responsibilities)
- [Checkpoint 05 — Native reflection responsibilities](#checkpoint-05--native-reflection-responsibilities)
- [Checkpoint 06 — Editor responsibilities](#checkpoint-06--editor-responsibilities-and-atomic-owned-object-publication)
- [Checkpoint 07 — Graph and tree reconstruction](#checkpoint-07--graph-and-tree-reconstruction)
- [Checkpoint 08 — Lists and resource catalogs](#checkpoint-08--lists-and-resource-catalogs)
- [Checkpoint 09 — Shared write-side traversal](#checkpoint-09--shared-write-side-traversal)
- [Checkpoint 10 — Shared read-side reconstruction](#checkpoint-10--shared-read-side-reconstruction)
- [Checkpoint 11 — Reconstruction policy study and optional editor history](#checkpoint-11--reconstruction-policy-study-and-optional-editor-history)
- [Checkpoint 12 — ALife persistent model and application boundaries](#checkpoint-12--alife-persistent-model-and-application-boundaries)
- [Checkpoint 13 — ALife native simulation kernel](#checkpoint-13--alife-native-simulation-kernel)
- [Checkpoint 14 — ALife runtime, scenarios and acceptance organization](#checkpoint-14--alife-runtime-scenarios-and-acceptance-organization)
- [Checkpoint 15 — Shared JavaScript bridge](#checkpoint-15--shared-javascript-bridge)
- [Checkpoint 16 — Behavior-focused test suites](#checkpoint-16--behavior-focused-test-suites)
- [Checkpoint 17 — Scripting cohesion, Lua verification and Markdown reference tooling](#checkpoint-17--scripting-cohesion-lua-verification-and-markdown-reference-tooling)
- [Checkpoint 18 — Documentation onboarding and current status](#checkpoint-18--documentation-onboarding-and-current-status)
- [Checkpoint 19 — Publication and document policy boundaries](#checkpoint-19--publication-and-document-policy-boundaries)
- [Checkpoint 20 — Scoped document and graph reconstruction](#checkpoint-20--scoped-document-and-graph-reconstruction)
- [Checkpoint 21 — Recovery stages, shared snapshots and closure review](#checkpoint-21--recovery-stages-shared-snapshots-and-closure-review)
- [Checkpoint 22 — Final cognitive clarity closeout](#checkpoint-22--final-cognitive-clarity-closeout)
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
Follow the [bounded completion plan](understandability-completion.md), which
also records the owner's deferral of substantive CType design and hashing.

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

## Second continuation checkpoint

Starting commit: `a9137f4`. The focused baseline passed five existing tests.
`formats.hpp` has been reorganized from 2,272 lines into a six-line umbrella
and twenty focused headers under `formats/`. The largest new header is
`factory.hpp` (248 physical lines before any owner formatting). The new
headers preserve the native format types, codec customization points,
`Format` aggregate, and `LO6RS_FORMAT_CONFIG` selection workflow. See the
[native format source map](../stream-formats.md#native-format-infrastructure).

Physical graph table and identity I/O moved out of `graph.hpp`, so graph
envelope components no longer require native object reconstruction. Low-level
stream components now include only their actual dependencies, rather than
selecting `ConfiguredFormats`. The CMake stream-component test compiles each
of the twenty format headers and eleven existing stream headers independently
and twice. A deliberately nonexistent format configuration verifies that
headers not needing the registry cannot accidentally select it. Registry and
graph-table/envelope headers are the explicit exceptions to this guard.

Clang 17/Linux/libstdc++, Debug (`-O0 -g0`): twenty selected build targets
compiled, including the format/header probes, custom grammars, executable
stream examples and independent build-contract archive. All 55 selected
CTest entries passed (31.14 s), including the installed and source-tree
consumers, all PMR cases, native/compiled formats, custom sequence/tree/graph
framing, unknown framed recovery, object contracts and mutation smoke. No
compiler warning or error was reported in the selected build log. The twelve
default-profile witness documents again matched the original `c72e91e`
fixture byte-for-byte (2,078 bytes, SHA-256
`dc2887f65d480c0d403d1e5f969dd86835268142ea471ae31789f8a2ddbe6806`).

Documentation now maps both format layers and the serialization guide has
an overview and linked contents. Doxygen comments describe key contracts
and lifetimes. This is not the complete documentation audit or rendered
reference. Optional adapters were disabled for this focused Linux run;
full, native macOS, Release, and broader sanitizer verification remain open.

### Transactional external identity binding

The mutable and const `Context::bind()` overloads formerly duplicated the
validation and two-map insertion logic. If the second insertion threw
`std::bad_alloc`, the first mapping remained published and prevented retry.
The new `memory.context_binding_failure` regression reproduced the incomplete
mapping before the change. Both overloads now use a single helper which
rolls back the first insertion on failure. The test sweeps allocations for
both mutable and const objects, verifies previous bindings remain intact,
checks retries, empty and duplicate identities, and compares live allocation
counts after context destruction. `Context` remains an aggregate; the
existing overloads and borrowed lifetime contract are unchanged.

The test passed after the fix and under ASan/UBSan with leak detection.
Seven final-source CTest entries (new binding regression, object contracts,
graph, graph rollback, configured Binary, native formats and checked field
continuations) passed after rebuilding, in 0.07 seconds. The independent
12-document byte witness again matched the original baseline. The wider
55-entry regression above was run at the structural checkpoint before the
binding correction, not rerun in full after that localized fix.

The installed pre-commit hook was confirmed active. `make format` was
attempted before each commit; a compatible clang-format (18+) remains absent,
so the hook warned and permitted the commits without staged formatting
verification. Doxygen remains unavailable; comments have not been rendered.

### Updated source size

Same source selection and physical line-count method as the first checkpoint.

| Measure | Original | Checkpoint 01 | Checkpoint 02 |
|---|---:|---:|---:|
| Source files | 192 | 207 | 228 |
| Median lines | 116.5 | 115 | 116 |
| Largest file | 5,537 | 5,537 | 5,537 |
| Files over 200 lines | 54 | 55 | 57 |
| Files over 500 lines | 18 | 17 | 16 |
| `formats.hpp` | 2,272 | 2,272 | 6 |
| `graph.hpp` | 1,044 | 985 | 883 |

The 20 new format headers are all under 250 lines; 17 are at most 200.
The remaining 16 oversized files are still unfinished work. The next core
focus is `configured_binary.hpp`, followed by `serialization.hpp` and
`reflection.hpp`. A physical format split is not a substitute for reviewing
semantic type-description duplication and the dependency relationships among
these subsystems. Continue to keep self-reflection outside this assignment.

## Third continuation checkpoint

Starting commit: `25053be`. Five focused baseline tests passed. The former
1,594-line `configured_binary.hpp` is now a six-line convenience header over
thirteen focused headers in `binary/`. The first structural commit (`670d5ce`)
separated profile policies, semantic layouts, header encoding, component and
section planning, type description, string and class dictionaries, recovery,
session dispatch, physical document transport and public document operations.
The [Binary implementation map](../configured-binary.md#implementation-map)
locates each responsibility. Profile-aware native class-name lookup now lives
in `detail/class_names.hpp`, rather than graph traversal. String dictionaries
and class dictionaries have distinct owners; inspection and recovery share a
string snapshot operation, and both dictionaries share bounded count decoding.
Document operations share one session-binding helper. Valid extension contracts
and public include paths are retained. No self-reflection or new representation
was introduced.

The first structural build and 61 selected CTest entries passed (30.44 s),
including source/installed consumers, custom formats, PMR, recovery and mutation
smoke. No compiler diagnostic was reported in the selected build log.

### Separate physical section transport from semantic interpretation

The transport now accepts already encoded section bytes and returns the
validated header and section bytes; it does not depend on native reflection.
The session handles dictionary and auxiliary-section encoding/decoding in
compiled dependency order. Named mode/context flags replace repeated magic
bit masks; inspection and native schema validation use an explicit scoped
policy. The session's read/write direction determines whether retained
provenance is being replayed, avoiding a second mutable direction flag.

The new `lo6rs_binary_section_directory_tests` regression failed before the
change with `invalid section directory consumed payload bytes`. A malformed
later offset or nonzero disabled-slot offset was rejected only after earlier
payload bytes had been consumed. The reader now validates the entire directory
before any section read. Present empty auxiliary sections remain distinct
from disabled slots. This improves early rejection on nonseekable streams;
it does not promise that arbitrary malformed documents can be resynchronized.

### Account for the complete string section

The string dictionary previously omitted the encoded count prefix from its
local byte-budget check. The outer document budget still rejected oversized
output, but the string section itself could stage more than its limit. The
new `lo6rs_binary_string_dictionary_tests` regression first failed with
`count prefix excluded from write budget`. The string pool now writes through
the shared byte-budget buffer, checks the complete input extent before copying,
and rejects growth when the existing blob already exceeds a narrower context
budget instead of subtracting unsigned values that could underflow. Tests
cover 32/64-bit directory offsets, fixed32/varuint counts, independently
constructed exact bytes, duplicate and embedded-NUL strings, exact and short
budgets, all truncated prefixes, invalid IDs, and count-limit violations.

### Final verification

Clang 17/Linux/libstdc++, C++20 Debug (`-O0 -g0`): the final selected build and
all 63 selected CTest entries passed (51.91 s), no failures or skips within
that selection. This includes the two new regressions, all 13 Binary header
compilation probes (first include and repeated include), native and compiled
formats, graph/tree/forest, unknown recovery, mutation smoke, PMR, executable
stream guides, and installed/source consumers. Physical headers have explicit
probes confirming that CObject remains incomplete; low-level header/pool
probes also use a deliberately nonexistent format configuration. Both
independent consumers now compile a separate translation unit using
`binary/document.hpp` and perform a complete Binary tree/inspection/replay
round trip, including the source consumer's custom format inventory. No
compiler warning or error was reported in the selected build log.

Both new boundary regressions passed under Clang ASan/UBSan with leak
detection. GCC 14.2 passed the existing configured-Binary suite in an
optimized `-O2 -DNDEBUG -Wall -Wextra -Wpedantic` build. All twelve original
compatibility witness documents again matched byte-for-byte (2,078 bytes,
SHA-256 `dc2887f65d480c0d403d1e5f969dd86835268142ea471ae31789f8a2ddbe6806`).
This is a default-profile witness, not exhaustive compatibility proof.

The Git formatting hook was active and `make format` was attempted before
each commit. Clang-format 18+ and Doxygen remain absent; the formatting hook
allowed commits with its missing-tool warning. The focused Linux configuration
explicitly disables the four optional SDK adapters. Full repository testing,
native macOS/libc++, broader sanitizer/Release qualification, rendered Doxygen
and the complete documentation audit remain outstanding.

### Source size

Same human-maintained C/C++ source roots and extensions as earlier checkpoints;
actual physical lines before owner formatting (clang-format unavailable here).

| Measure | Original | Checkpoint 01 | Checkpoint 02 | Checkpoint 03 |
|---|---:|---:|---:|---:|
| Source files | 192 | 207 | 228 | 245 |
| Median lines | 116.5 | 115 | 116 | 114 |
| Largest file | 5,537 | 5,537 | 5,537 | 5,537 |
| Files over 200 lines | 54 | 55 | 57 | 60 |
| Files over 500 lines | 18 | 17 | 16 | 15 |
| `configured_binary.hpp` | 1,608 before first continuation | 1,594 | 1,594 | 6 |
| `graph.hpp` | 1,044 | 985 | 883 | 864 |

All thirteen new Binary headers are below 500 lines (largest: `document.hpp`,
360 lines); nine are at most 200. Fifteen oversized source files remain
unfinished. Next recommended focus: `serialization.hpp`, then `reflection.hpp`.
The existing `BinaryTypeLayout` translation remains explicitly isolated in
`binary/type_description.hpp`; replacing it through self-reflection is a
separate architectural decision, not silently undertaken here.

## Remaining work

The principal implementation and handwritten documentation refactor is closed.
The [closeout report](understandability-completion.md) records the disposition
of all fifteen architectural findings, source metrics and individual cohesion
review. Do not start another general restructuring pass. Reopen an existing
component only for a concrete defect or demonstrated comprehension problem.

Substantive CType redesign, self-reflection, checksums and external dictionaries,
new reconstruction modes and additional format capabilities are separately
scoped design work. The owner's decisions are recorded in the closeout report.
They are not omitted requirements or incomplete refactoring tasks.

The remaining work is qualification and tooling: actual clang-format, actual
Doxygen extraction and generated-reference inspection, and the unverified
compiler/SDK/platform configurations listed in the latest verification entry.
The separate [release plan](../release-plan.md) still governs 0.1.0 readiness.

## Verification policy

Record the actual scope, environment, skipped tests and limitations at every
checkpoint. Characterize behavior before consolidation; add failing regression
tests for defects before implementation. Verify dependencies with independent
consumer builds. Do not equate a focused green suite with a complete regression.
Compare format bytes and preserve lossless recovery contracts. Update this
ledger and the affected guides at each verified increment.

## Checkpoint 04 — Reflected serialization and recovery responsibilities

### Implemented reorganization and simplification

`serialization.hpp` (1,301 lines at checkpoint 03) is now a six-line umbrella.
Eleven independently includable headers under `serialization/` separate
selected fields, native body writing, staged native body reading, exact inline
object codecs, dynamic fields, strict/permissive policies, opaque value
encoding, structural edit snapshots, candidate proofs, metadata capture and
population aggregation. The [implementation map](../serialization.md#reflected-serialization-implementation-map)
locates the individual responsibilities. The recovery population builder
retains its existing friend access to final native storage; type candidate
and metadata validation no longer reside inside that privileged class.

`BoundField::type`, `field_schema` and `declared_property_name` centralize
repeated type selection, profile-order schema construction and reserved
native-name tests. The same rules now serve object reads/writes, dynamic
property schema validation, structural edits and Binary class-schema
construction. `formats/registry.hpp` owns validation against the selected
format inventory. The Binary class dictionary imports only the field selection
header rather than object reconstruction; a compile probe confirmed that its
include does not complete `UnknownPopulationBuilder`. Existing public include
paths remain useful convenience entry points. No features or serialized
representations were removed.

### Bound edited value evidence and reject failed codecs

Candidate inference previously bounded additional encoded witnesses, but
typed unknown-property editing used an unbounded `ostringstream`. The new
`lo6rs_promoted_edit_tests` first failed with `promoted edit exceeded evidence
budget`. A separate ordering of the regression against checkpoint 03 failed
with `failed codec accepted as successful edit`: a custom writer could emit a
complete-looking token, set `failbit`, and have its result accepted by the
editor's staging helper.

Both paths now use one provider-backed `EvidenceOutput` and
`encode_value_evidence` helper, with explicit ordinary versus exact-numeric
spelling policy. The newly encoded value (not including outer field framing)
must fit both `max_string` and `max_graph_bytes`. Output stream failure is an
error; no partial evidence is returned. Candidate failures of the recognized
codec-error types remain conservative nonmatches; allocation failures remain
errors. The typed edit decodes the actual emitted value, preserving its
previous lossy-codec and exact-undo semantics. Tests cover exact and short
budgets, zero budget, escaped spelling, failed writers and unchanged original
opaque/typed evidence. This does not claim to sandbox trusted user codecs.

The recovery and serialization guides now have focused source navigation,
section outlines, clearer unknown-field policy and layout explanations, and
explicit typed-edit budget semantics. Corrected the stale statement implying
that no separately composed Binary recovery profile exists. The repository-wide
documentation audit and generated reference remain unfinished.

### Verification

Clang 17/Linux/libstdc++, C++20 Debug (`-O0 -g0`): 70 selected CTest entries
passed (2.18 s) after rebuilding the selected targets; no failed or skipped
entries. The installed-package and source-tree consumers passed separately
(2/2, 62.84 s), for 72 distinct passing CTest entries. The consumers now
instantiate a native embedded-object descriptor in a translation unit that
includes only `serialization/inline_objects.hpp` and exercise strict direct
reconstruction, malformed input and unchanged state across their configured
formats (including the independent custom inventory). All eleven serialization
headers compiled independently and twice-included; durable compile probes are
registered in CMake. The selected build had no reported compiler warnings or
errors. The new edit regression also passed Clang ASan/UBSan with leak detection.
Both separately reproduced red cases were corrected. All twelve original
serialization witness documents remained byte-identical (2,078 bytes,
SHA-256 `dc2887f65d480c0d403d1e5f969dd86835268142ea471ae31789f8a2ddbe6806`).

The pre-commit hook was active, and `make format` was attempted before the
commit. Compatible clang-format and Doxygen remain unavailable. The full
218-entry inventory, optional SDK integrations, native macOS/libc++ build,
Release build and broader sanitizer qualification were not rerun.

### Source size and next work

Same source roots and physical-line measurement as earlier checkpoints;
measured before owner formatting because clang-format is unavailable here.

| Measure | Original | CP 01 | CP 02 | CP 03 | CP 04 |
|---|---:|---:|---:|---:|---:|
| Source files | 192 | 207 | 228 | 245 | 258 |
| Median lines | 116.5 | 115 | 116 | 114 | 111.5 |
| Largest file | 5,537 | 5,537 | 5,537 | 5,537 | 5,537 |
| Files over 200 lines | 54 | 55 | 57 | 60 | 62 |
| Files over 500 lines | 18 | 17 | 16 | 15 | 14 |
| `serialization.hpp` | 1,313 | 1,301 | 1,301 | 1,301 | 6 |

All eleven new headers are at most 270 lines, eight at most 200. Fourteen
ordinary oversized files remain unfinished. Next recommended focus is the
3,038-line `reflection.hpp`: separate fundamental semantic descriptors,
object storage/lifetime, native values, class/property/method metadata,
registry and generated bridges by actual dependency boundaries. Preserve
strict-only compile/link contracts and avoid silently undertaking the separate
self-reflection design change. Continue using the prior overall assignment
and outstanding-work list above; this checkpoint is not release qualification.

## Checkpoint 05 — Native reflection responsibilities

Starting checkpoint: `59c20ae`. The 3,038-line `reflection.hpp` is now a
15-line convenience entry point. Twenty-three independently includable
headers in `reflection/` own semantic type capabilities, native boxing and
codec dispatch, scalar and collection descriptor families, reference codecs,
object identity/views, dynamic property vocabulary, property/method metadata,
compatibility fields, class definitions, registry, factories and generated
bridges. `runtime_value.hpp` now contains the actual independent owned-value
implementation rather than including the full native reflection system. The
largest of these 24 implementation headers is 343 lines; 20 are at most 200.

### Remove unnecessary native-class dependencies

The base `CType` and independently owned `RuntimeValue` require neither
native class definitions nor the configured format inventory. Codec-backed
`NativeType<T>` requires the inventory but not class publication. The
built-in value extensions (bitfields, geometry, images, owned C strings and
static enum descriptors) now include their owning value-level components.
Independent opaque evidence encoding and Binary recovery-policy checks also
no longer import native class definitions. The full reflection entry point
and class-declaration macros retain built-in unknown-class startup registration,
metadata-provider requirements and native bridge semantics. Clients relying
on the former incidental includes of the value-only headers should include
the desired class or descriptor family explicitly. No existing public header
path was removed. The distinction is useful for future self-reflection work;
no new self-reflected descriptor hierarchy was implemented here.

### Consolidate owned-value layout validation

`RuntimeValue` and authoritative runtime properties already rejected missing
owned-value support, zero-sized storage and invalid alignment. The dynamic
property vocabulary checked only owned-value support. A regression against
checkpoint 04 rejected invalid layouts at the first two boundaries but failed
with `invalid owned layout accepted by dynamic vocabulary`. All three now
use `detail::valid_owned_value_layout`. Rejection happens before publishing
an unusable vocabulary; no valid descriptor contract is changed. Regression
coverage includes zero size, zero alignment, non-power-of-two alignment,
unsupported ownership, null and duplicate entries, valid defaults and
unchanged class properties after rejection. These checks do not establish that
an arbitrary custom descriptor honestly describes its native storage.

### Documentation and verification scope

The architecture, semantic-type and metadata-contract guides now have linked
section outlines and the reflection implementation map. The source-layout,
index and memory guides clarify value-only versus class-registration provider
requirements. Meaningful Doxygen comments document core type, property,
method, lifetime, compatibility and macro responsibilities. The broader
repository-wide documentation audit and generated API reference remain
outstanding.

The new value-only executable deliberately links only the allocation provider,
uses native values and codecs, and asserts that `CObject` and `CClassInfo`
remain incomplete. The reflection header probes include each header twice
in a separate translation unit; low-level probes reject accidental format
registry or object-definition dependencies. Both independent consumers now
exercise a native class registered through the narrow macro header, including
property validation, named default arguments, method invocation and expired
object views. A direct compile probe also confirms that generic evidence and
Binary recovery-policy headers do not complete native object definitions.

Clang 17/Linux/libstdc++, C++20 Debug (`-O0 -g0`); GCC 14.2 optimized
(`-O2 -DNDEBUG`) passed both new value tests. The layout regression passed
ASan/UBSan with leak detection. All twelve original serialization witness
documents remain byte-identical (2,078 bytes, SHA-256
`dc2887f65d480c0d403d1e5f969dd86835268142ea471ae31789f8a2ddbe6806`).

The final rebuilt focused regression registered 119 CTest entries: 112
passed, seven optional scripting acceptance cases skipped, zero failed
(78.22 s). All 13 engine-free ALife acceptance cases passed. The focused
suite covered native types, owned storage, dynamic properties, runtime
classes and dispatch, generated bridges, metadata, serialization and
mutation testing, PMR, strict-only and split-TU factories, and 26 negative
compile/link contracts. The expanded independent source and installed
consumer tests passed separately (2/2, 70.39 s), giving 114 distinct passing
entries and seven skips. The initial generated probe build had macro
redefinition warnings because the guard was overriding the test target's
custom inventory; the guard now explicitly undefines that macro and the
rebuilt probes produced no diagnostics. No warning suppression was added.

### Source size and next work

| Measure | Original | CP 04 | CP 05 |
|---|---:|---:|---:|
| Source files | 192 | 258 | 284 |
| Median lines | 116.5 | 111.5 | 112 |
| Largest file | 5,537 | 5,537 | 5,537 |
| Files over 200 lines | 54 | 62 | 65 |
| Files over 500 lines | 18 | 14 | 13 |
| `reflection.hpp` | 3,038 | 3,038 | 15 |

Thirteen oversized ordinary files remain unfinished. Recommended next work:
separate the editor subsystem's presentation, navigation, transaction and
validation responsibilities, or organize the graph/tree reconstruction
boundaries together. Do not treat the new convenience headers alone as a
measure of total implementation reduction. The full 220-entry test inventory,
optional SDK qualification, macOS/libc++, full optimized build and broader
sanitizer qualification remain outstanding. Compatible clang-format and
Doxygen are unavailable; the hook was installed and `make format` attempted
before commit. The comprehensive documentation audit and checked-in generated
reference are also unfinished.

## Checkpoint 06 — editor responsibilities and atomic owned-object publication

Starting checkpoint: `ab16806`. The 1,211-line `editor.hpp` is now a
five-line convenience entry point. Fourteen new headers under `editor/` and
`editor/detail/` separate backend declarations, editor registry, session
interface, identity/navigation, value edits, collection paths, composite
controls, method dispatch, transactional history and stream command UI.
All fourteen are at most 199 physical lines. The five public entry points
compile independently and twice in separate translation units. The backend
probe deliberately supplies a nonexistent format inventory and confirms that
native object definitions remain incomplete. Registry declarations do not
complete Session; the complete Session does not import command UI definitions.
Internal session implementation headers are not separate public APIs; include
`editor/session.hpp` for their inline definitions. No existing public include
path was removed.

### Consolidate editor edit history and collection paths

`editor::internal::History` owns snapshots, grouping, reentrancy checks,
rollback and replay independently of Session's navigation and UI. A change
has one discriminated target (native property, generic field, generic
structure or dynamic structure), instead of a nullable property pointer and
multiple independent flags. Initial edits and replay now share the actual
application path; separate ad hoc callbacks no longer duplicate it. Existing
reserve-before-mutation, rollback, retaining snapshots and expired-target
contracts are retained. Nested collection address descent is shared by
reference navigation and text collection edits, and command parsing uses a
single index-token validator. No method invocation or arbitrary native
side effect is silently made undoable.

### Stage owned-object publication

Previously `create` and `duplicate` bound and retained the new object before
allocating navigation history. A failure in that last step left the reported
failed object registered and owned. Separate runs of the new failure sweep
against CP 05 failed for both operations at the assertion that only the
original identity remains. `publish_owned` now stages the lifetime view and
both vector capacities before identity publication, so the remaining
selection and ownership operations do not allocate. The test sweeps provider
allocation failures, checks original identity/selection/navigation and prior
undo/redo, retries successfully, checks allocation balance, rejects empty and
duplicate identities, and reuses an expired identity without prior selection.
The guarantee concerns editor state, not arbitrary factory or setter side effects.

### Documentation and verification

The editor guide has a linked outline, readable-format selection and ownership
sections, compact choice and override tables, and public/internal header maps.
Significant editor interfaces and history contracts have Doxygen comments.
The source-layout guide and index have matching links. The full documentation
and generated reference assignment remains unfinished.

Clang 17/Linux/libstdc++ C++20 Debug (`-O0 -g0`): rebuilt selected targets with
no reported compiler diagnostics. The final selected CTest run registered 93
entries: 86 passed, seven optional scripting ALife cases skipped, zero failed
(15.38 s). All 13 engine-free ALife cases passed, alongside editor presentation,
transaction, navigation, custom-format and binary-only editor cases, resource
and associative suites, dynamic and unknown fields, scripting and allocation
contracts. Both independent consumers passed separately (2/2, 48.17 s),
including the source consumer's custom format inventory and a new narrow
editor session contract for grouped edits, failure rejection, duplication
and navigation. In total 88 distinct selected entries passed, seven skipped.
The publication and existing transaction tests passed ASan/UBSan with leak
detection; GCC 14.2 optimized (`-O2 -DNDEBUG`) publication regression passed.
All twelve serialization witnesses remain identical (2,078 bytes, SHA-256
`dc2887f65d480c0d403d1e5f969dd86835268142ea471ae31789f8a2ddbe6806`).

### Source size and next work

| Measure | Original | CP 05 | CP 06 |
|---|---:|---:|---:|
| Source files | 192 | 284 | 300 |
| Median lines | 116.5 | 112 | 111.5 |
| Largest file | 5,537 | 5,537 | 5,537 |
| Files over 200 lines | 54 | 65 | 64 |
| Files over 500 lines | 18 | 13 | 12 |
| `editor.hpp` | 1,211 | 1,211 | 5 |

Twelve ordinary oversized files remain. Recommended next: graph/tree
reconstruction as related responsibilities, followed by catalogs/lists and
then the remaining tests, adapters and ALife application. Do not automatically
exempt these files. The full 221-entry inventory, macOS/libc++, optional SDKs,
full optimized and broader sanitizer qualification remain outstanding. The
local Git hook is active; `make format` is required before the checkpoint
commit. Compatible clang-format and Doxygen are unavailable in this environment.

## Checkpoint 07 — Graph and tree reconstruction

Starting checkpoint: `cfbd525`. The former 864-line `graph.hpp` and 551-line
`tree.hpp` are six-line convenience entry points. Fourteen new headers under
`graph/` and `tree/` own graph lifetime, identity, options, physical records,
recovery, writing and reconstruction; and tree framing, capture, discovery,
read sessions, reading and writing. Thirteen are at most 200 physical lines;
the largest is 276 lines. Shared context, structural collection scanning and
unknown-class authorization/base narrowing live in three `detail/` headers.
Tree reconstruction no longer imports native graph reconstruction. Physical
graph records can be validated without completing native object definitions.
Existing public entry paths remain; code using both tree and graph APIs must
include both explicitly instead of relying on the former transitive include.
Binary and the two existing mixed-use test consumers were updated accordingly.

### Shared graph preflight and inline byte accounting

A custom inline reader could provide failed-stream or excessive staged records
before native authorization, class definition loading or construction. The
new preflight regression failed six cases against CP 06, then passed with the
shared validation for table and inline framing. It exercises record counts,
class names, identities, staged extents, input failure and rejection before
native side effects. Inline identity numeric rules remain in the reconstruction
engine; numeric identities are not artificially constrained by string limits.
An initial combined staged-byte budget was too strict for nested inline Text
because child class labels are present both in parent bodies and record
metadata. The final version separately bounds those two staged categories for
inline layouts while retaining the combined bound for table records and the
physical input bound. Single and nested Text graphs at their exact physical
byte limits are positive regressions. This strengthens invalid custom-envelope
rejection, not the format of valid serialized documents.

### Verification

Clang 17/Linux/libstdc++ C++20 Debug (`-O0 -g0`): final selected build
completed without reported compiler diagnostics. An earlier build exposed an
incomplete mixed-use include update in the unknown-positive contract; it was
corrected before the final build. The 45-entry selected CTest run passed 38,
skipped seven disabled optional scripting cases, and failed none (15.57 s).
A supplementary selection passed all 35 PMR/metadata tests (0.11 s), and
both independent consumers passed (106.52 s). Combined: 75 distinct passes,
seven skips, zero failures. The 18 header probes cover independent inclusion,
repeated inclusion, separation from native object/graph definitions, and
registry-independent contracts. The consumer builds exercise a tree-only
bounded forest and repeated-ownership rejection; the source-tree consumer
also exercises a custom format inventory. GCC optimized and ASan/UBSan with
leak detection passed the new preflight regression. All twelve serialization
witnesses remain byte-identical to the original baseline (2,078 bytes,
SHA-256 `dc2887f65d480c0d403d1e5f969dd86835268142ea471ae31789f8a2ddbe6806`).
Updated serialization and recovery guides, source map, index and Doxygen
contracts accompany the code. The full 222-entry inventory, native macOS,
optional SDKs, full Release and broader sanitizer qualification remain
outstanding. Compatible clang-format and Doxygen remain unavailable here.

### Source size and next work

| Measure | Original | CP 06 | CP 07 |
|---|---:|---:|---:|
| Source files | 192 | 300 | 320 |
| Median lines | 116.5 | 111.5 | 110 |
| Largest file | 5,537 | 5,537 | 5,537 |
| Files over 200 lines | 54 | 64 | 63 |
| Files over 500 lines | 18 | 12 | 10 |
| `graph.hpp` | 1,044 | 864 | 6 |
| `tree.hpp` | 551 | 551 | 6 |

Ten ordinary oversized files remain: ALife main, catalogs, lists, two
scripting adapter implementations and five test implementations. Next:
organize catalogs and lists together, then remaining adapters and tests,
and the ALife application. Continue the full documentation and generated
reference assignment separately; do not declare the file-size gate or
understandability pass complete yet.

## Checkpoint 08 — Lists and resource catalogs

Starting checkpoint: `f47fa35`. `lists.hpp` (573 lines) and `catalogs.hpp`
(897 lines) are seven- and eight-line convenience entry points. Eighteen
new headers separate ordinary lists, registry adapters, resource policies,
abstract catalogs, permanent class metadata, static/dynamic payload ownership,
master dependency ordering, scoped borrows, retaining indices and their
codec/descriptor/macro contracts. Seventeen are at most 200 lines; the
389-line `resources/basic_list.hpp` coordinates one catalog's entry lifetime.
No core library header now exceeds 500 physical lines. The original entry
points continue to expose the built-in registry views.

### Simplifications

`resources/detail/name_directory.hpp` owns the two name domains and sorted
live IDs. Both append and reinstatement stage the entry and use one directory
publication transaction. Only fresh identities insert a canonical mapping;
rollback erases only mappings created by that attempt. A failed reinstatement
restores the old tombstone. A comparator-failure test now covers both paths,
and the allocation-failure contract exercises reinstatement, preservation of
other residents, absent aliases and retry into the original reserved slot.
Ordinary CList lookup and duplicate checking scan live entries directly rather
than constructing a temporary ID vector. These are behavior-preserving
simplifications, not a claim of newly reproduced correctness defects.

The sparse cycle collector computes unreachable resident IDs in
`resources/detail/cycle_collection.hpp` without constructing or destroying
payloads or depending on native class definitions. The catalog continues to
own the intrusive candidate/resident queue and the detach-before-destruction
sequence. The collector retains its sparse trial counts, including unloaded
edge targets. Abstract list contracts, indices, operation guards and resource
reference codecs need neither native class definitions nor the configured
format inventory. A new independent value-list/catalog executable links with
only an allocation provider, exercises typed named references and borrowing,
and verifies non-loading serialization, purge and canonical reinstatement.
The built-in registry entry point still requires native class publication and
the application metadata provider.

### Verification

Clang 17/Linux/libstdc++ C++20 Debug (`-O0 -g0`): final selected build
reported no compiler diagnostics. Eighteen CMake header probes check independent
and repeated inclusion (including the list and resource index headers with
identical basenames), and foundational headers reject accidental import of a
nonexistent format inventory or completion of native object/class definitions.
The selected CTest run registered 101 entries: 94 passed, seven optional
scripting acceptance tests skipped, zero failures (25.19 s). An initial
selection omitted two memory-provider executable targets; the Not Run results
were corrected by building both and rerunning the entire selection. The
separately rebuilt sparse-cycle and virtual-filesystem tests also passed. Both
independent consumers passed (102.89 s combined), including the source
consumer's custom format inventory. Combined selected results: 98 distinct
passes, seven skips, zero failures.
GCC optimized (`-O2 -DNDEBUG`) independent narrow-consumer test passed;
ASan/UBSan with leak detection passed the catalog and randomized mutation
suites. All twelve general serialization witnesses match the original
baseline (2,078 bytes, SHA-256
`dc2887f65d480c0d403d1e5f969dd86835268142ea471ae31789f8a2ddbe6806`).
Nine additional resource-specific witness outputs (ordinary named list and
retaining resource references, native Text/Binary/Wire with current and legacy
resource-name domains, and the three composed default direct-object formats)
match CP 07 byte-for-byte (584 bytes, SHA-256
`33eb82b526e4c79e64dc9e2f88c2b18f7567829f2f2ed079fd4ecb9d4836a171`).

### Source size and next work

| Measure | Original | CP 07 | CP 08 |
|---|---:|---:|---:|
| Source files | 192 | 320 | 339 |
| Median lines | 116.5 | 110 | 105 |
| Largest file | 5,537 | 5,537 | 5,537 |
| Files over 200 lines | 54 | 63 | 62 |
| Files over 500 lines | 18 | 10 | 8 |
| `lists.hpp` | 573 | 573 | 7 |
| `catalogs.hpp` | 897 | 897 | 8 |

The eight remaining ordinary oversized files are ALife main, two scripting
adapter implementations and five test implementations. Next: organize the
adapter implementations and their shared test infrastructure, then the other
large test suites and ALife. The core-header size milestone does not complete
the whole assignment. Continue the full documentation audit and checked-in
generated reference, then qualify the complete 223-entry inventory on
available configurations. Native macOS, optional SDKs, full Release and
broader sanitizer qualification remain outstanding. Compatible clang-format
and Doxygen are still unavailable here.


## Checkpoint 09 — Shared write-side traversal

Starting checkpoint: `e33ad2e`. The owner asked why graph and tree traversal
were independently implemented. This checkpoint addresses the **write side**:
three independent address/identity/encounter registries have become one
`detail/object_traversal.hpp` (120 lines). It owns the native-address map,
discovery-ordered graph nodes, their identity tokens and definition state.
Tree encounters require no serialized identity storage. A definition claim
before field traversal is common to both topologies: a repeated graph
node is already defined, while a repeated tree node is an error. Graph
physical identity allocators still own token spelling, collision resolution
and representation-specific validation; the shared registry ensures one
assigned identity per independently addressable native object. Allocation of
an identity entry and its ordered node is transactional.

The previous internal `Context` write callbacks (`write_tree_object`,
`write_graph_reference`, `write_graph_value`) are replaced by one synchronous
`write_object_edge` service. It receives a borrowed, shared, weak or
embedded relationship, with a lazy declared-class accessor. An engaged
optional string is an identity for the original native reference codec to
encode; an empty string means null, whereas `nullopt` means the physical
representation has already written the entire edge. Ordinary direct-object
external identity bindings and the existing `discover_object` extension
remain. Native write codecs no longer choose tree versus graph. The public
document APIs and physical `Format` extension signatures are unchanged;
consumer code relying on the old internal write callbacks must migrate.

Inline and table graphs retain their respective first-encounter/deferred
body ordering, original graph identity reuse, physical encoding and class
framing. Embedded graph values are not independently addressable; historical
table support for repeated embedded value bodies and inline rejection of
repeated embedded values are retained. Tree borrowed/weak restrictions and
per-representation depth accounting are unchanged. Readers still use their
previous construction scheduling, ownership, rollback and read callbacks.
This is a substantial shared traversal increment, not a claim that read-side
reconstruction has been unified. The topology/physical-strategy distinction
is documented in the serialization guide and contributor source map.

### Verification

A new topology characterization test passed against CP 08 before the
refactoring. It covers distinct objects with equal values, shared aliases,
borrowed and weak references, raw cycles, null/expired edges, original-graph
re-export, rejection of repeated owning edges and identity across a forest,
and atomic rejection without destination-stream changes. The final test also
exercises the shared encounter registry, retained identity allocation,
repeat/limit behavior, embedded-address conflicts and owning self-cycles.
The existing allocation-failure suite now sweeps the shared registry's
address and ordered-node publication, checking preserved entries, retry,
and allocation cleanup. Nineteen independent reconstruction header probes
include a reflection-free compile of the new tracker with a deliberately
unavailable configured-format inventory.

Clang 17/Linux/libstdc++, C++20 Debug (`-O0 -g0`): the final selected build
reported no compiler diagnostics. The selected graph/tree/format/recovery,
mutation and ALife regression registered 39 tests (32 passed, seven optional
scripting skips, zero failures; 15.44 s). All 35 separately rebuilt PMR and
identity-publication test entries passed (0.06 s). GCC 14 optimized and
ASan/UBSan with leak detection passed the new traversal suite. Both independent
consumers passed (105.38 s combined), including custom format configuration.
Combined final selection: 69 distinct passes, seven skips, zero failures.
The original 12 general compatibility outputs (2,078 bytes) and nine resource-specific
outputs (584 bytes) remained byte-identical. Eighteen additional witness
outputs from native and configured Text/Binary/Wire graph/tree/forest writes
with shared, weak, borrowed and embedded objects matched CP 08 exactly
(5,208 bytes, SHA-256
`163228d39424f73fa9f24e07b069ac87ba1d57820a42502e7cd2cb0de2aefd58`).
These witnesses are useful but not exhaustive compatibility proofs.

### Next work

Examine common reader-side reference dispatch, native class resolution,
construction scheduling and rollback; consolidate shared mechanisms where
ownership and forward references permit. Then review editor history and its
separation from transactional mutation: undo/redo is an editor capability,
not a generalized object revision subsystem. Preserve existing features and
avoid imposing retained history on non-editor use. These owner-directed
investigations take priority over the remaining mechanical source-size work.
Eight source files remain over 500 lines (no core headers). Source inventory:
341 files, median 106 lines, 62 over 200, largest 5,537. Full documentation
and generated-reference work, optional SDK verification, native macOS,
full Release, and the complete 224-entry CTest inventory remain open.
The Git pre-commit hook is installed; `make format` was attempted before
committing, but clang-format 18+ and Doxygen are not available here.


## Checkpoint 10 — Shared read-side reconstruction

Starting checkpoint: `ea25954`, recovered and verified from the saved full
checkpoint 09 bundle in a fresh environment. The owner clarified that Velocity's
first-encounter graph traversal did not require an owning edge and that an
owning dictionary suffices to preserve reconstruction lifetime. This is a design
comparison, not authenticated historical format validation.

### Shared relationships and construction

Native raw/shared/weak codecs report `ObjectReadEdge` through the synchronous
`Context::read_object_edge` document service. Graph body reconstruction now
looks up the owning population directly by logical ID and returns its existing
shared ownership handle, irrespective of the destination relationship. The
native codec applies the appropriate pointer type. `read_object_value` replaces
the separate tree/graph embedded-value callbacks. The physical inline identity
parser remains available to structural recovery. Native codec identity decoding
is passed lazily to preserve custom and configured Binary reference encodings.
Direct-object bindings retain their separate borrowed/const semantics, including
rejection of a smart-pointer destination without a shared control block. The
existing raw Context bindings remain for recovery and extension hooks; document
references use the owning graph's declared identity index. These internal callback
changes do not change public graph/tree document signatures or Format hooks.

A named `TreeReadSession` now owns tree counters, class-wide inferred bases and
retained recovery instances rather than capturing independent mutable locals in
several cooperating callbacks. Its callbacks are synchronous borrowed services.
`detail/object_construction.hpp` shares checked parameter construction and
unknown-class factory validation/metadata initialization. Both prior readers
crashed when a registered custom placeholder factory returned null. A new
regression independently reproduced exit 139 in each mode against CP 09; both
now reject with `serialization::Error` before dereference or publication.

The root-owned tree API continues rejecting non-null borrowed/weak edges. This
is a lifetime policy, not topology itself; changing the returned ownership
contract is explicitly deferred. Graphs can retain weak-only nodes via the
returned ObjectGraph. Inline Text currently stages records; table formats
retain existing class preflight and construction scheduling, and graph rollback
continues restoring native fields to break owning cycles on failure. Do not
claim a new one-pass strict inline reader or full unified reconstruction
scheduler. Such a strategy, and any separate policy for implicit/explicit IDs
in trees or enforcing strong reachability, needs independent design and tests.

### User and developer documentation

Updated `serialization.md` with linked read/write architecture sections and a
user-facing lifetime contract; `quickstart.md` explains keeping the graph owner
alive; `unknown-recovery.md` documents shared factory validation;
`development/source-layout.md` documents the new responsibilities, borrowed
callbacks and independent topology, representation, ownership and recovery
choices. Added meaningful source comments. No generated Doxygen output was
created; the broader documentation audit remains open.

### Verification

Clang 17/Linux/libstdc++ C++20 Debug (`-O0 -g0`), optional Duktape, Node,
Lua and PhysicsFS disabled. New raw-first, weak-first and weak-only lifetime
characterization passed before refactoring. The final traversal test also covers
borrowed stack/const direct bindings, ownerless smart-reference rejection,
existing shared identity and invalid/missing references. The null factory
regression demonstrated red then green. Both new/expanded test executables
passed GCC 14.2 optimized (`-O2 -DNDEBUG`) and ASan/UBSan with leak detection.
Twenty independent reconstruction header probes compiled. Final selected CTest
run: 77 entries, 70 passed, seven optional scripting ALife entries skipped,
zero failures (16.19 s). Both independent consumers passed (61.32 s total).
Three actual documentation programs extracted from Quick Start and unknown
recovery passed (0.02 s). Combined: 75 distinct passes, seven skips, zero
failures. No compiler diagnostics in the selected repository build or final
witness harness. Eighteen native and configured Text/Binary/Wire graph/tree/
forest read-and-reexport outputs matched CP 09 byte-for-byte (3,120 bytes,
SHA-256 `3c8ab83b9782a631c60117e6bd451c334060762f3ac1d57f918b901c680bf211`).
The temporary initial witness harness renamed main and generated a warning;
it was replaced with a standalone fixture and the final comparison reran cleanly.
The earlier CP 09 witness fixtures were not available in this fresh environment;
no claim is made to have rerun all earlier witness sets.

Source inventory: 343 human-maintained C/C++ files, median 105 physical lines,
63 over 200, eight over 500, no core header over 500. Full 225-entry CTest
inventory, optional SDK and macOS qualification, full optimized build, wider
sanitizers and comprehensive documentation/generated reference remain open.
The local formatting hook was reinstalled; `make format` was attempted before
commit. Compatible clang-format and Doxygen are unavailable. Next: assess a
simpler first-encounter reconstruction schedule without sacrificing recovery
or table formats, then review editor history before remaining large files.


## Checkpoint 11 — Reconstruction policy study and optional editor history

Starting checkpoint: `2f7aa5f`. The owner requested investigation of immediate
inline graph construction, identity presence independent of topology, and
simpler optional editor undo before resuming the oversized-file inventory.
The first two investigations are recorded in
[reconstruction-policy-study.md](reconstruction-policy-study.md); the third
is implemented. Existing graph/tree read and write algorithms and physical
format signatures are unchanged in this checkpoint.

### Reconstruction and identity findings

A strict, known-schema first-encounter graph reader can construct, register
an owning shared pointer, and populate each object on encounter. It can
resolve backward/self references without requiring the body to have completed.
But the existing staged Text reader accepts forward references and performs
whole-directory class preflight before native construction; opaque recovery
can discover definitions inside unknown fields. A new first-encounter
capability must explicitly select its definition-marker grammar, reject
forward references and specify authorization and recovery behavior. Do not
silently replace the existing staged path or change its callback ordering.
`tests/merge_graph.cpp` now characterizes strict forward-reference acceptance
explicitly, in addition to the existing default-reader and recovery tests.

The new synthetic `IdentifiedTree` format in `tests/build_contracts/` uses
existing contextual class-header hooks and a shared document counter to
write a sequential 32-bit ID for each non-null tree definition. Its exact-byte
fixture checks bounded forest round-trip, duplicate/zero ID rejection, missing
format state, and repeated native object rejection within and across roots.
It passes against CP 10 as well as CP 11: this particular representation
already works. The generic traversal still allocates identities only in graph
mode; common arbitrary/address-derived tree identities remain a prospective
format-component improvement, not a completed capability. Neither this
fixture nor the policy study establishes historical Velocity compatibility.

### Optional editor history

`editor::HistoryRetention::{retain,discard}` selects retention at Session
construction. Existing constructors default to `retain`; the enum can be
passed as a sole argument or as the fourth argument with UI/codec selection.
Discard mode uses the same temporary value snapshots, validation, batch
rollback and mutation guards, but releases all successful snapshots and
returns false from undo/redo outside a transaction. It does not allocate
standalone history batches. Temporary group scratch capacity may remain.
No retained revision history is added to reflection, persistence or native
objects. `editor/detail/change.hpp` now owns target-specific snapshot and
application logic; `history.hpp` only coordinates grouping, rollback and
optional retention. The former 191-line header is now 153 lines plus a
62-line change component (215 total); this is a responsibility separation
and feature addition, not a claim of reduced total line count.

New tests cover successful and failed mixed native/generic groups, repeated
edits, dynamic membership and value restoration, forbidden nested/reentrant
operations, immediate resource-count release and allocation-failure rollback
with retry. Original retained-history tests and assertions are preserved.
The new API initially failed compilation against CP 10 as expected. A first
combined resource test run failed an existing exact callback-count assertion
because the new test used the same Character instance; the new test was
isolated in its own scope, leaving the original assertion unchanged. All
final tests pass. User-facing editor and serialization guides, developer
source map, index and new policy study are updated. The actual new editor
documentation snippet was extracted, compiled in a reflected Guard fixture,
and executed.

### Verification and remaining work

Clang 17/Linux/libstdc++ C++20 Debug (`-O0 -g0`); final selected build reports
no compiler diagnostics. Selected CTest: 79 entries, 72 passed, seven
optional scripting ALife entries skipped, zero failures (15.89 s). Both
independent consumers passed (57.34 s); the extracted documentation example
passed. Combined 75 passes, seven skips, zero failures, counting the one
standalone documentation example. Identified-tree and editor-transaction
regressions also passed GCC optimized and Clang ASan/UBSan with leak
detection. The 18 CP 10 native/configured graph/tree/forest serialization
witnesses remain byte-identical (3,120 bytes; SHA-256
`3c8ab83b9782a631c60117e6bd451c334060762f3ac1d57f918b901c680bf211`).
The synthetic identity fixture also passed on the independently cloned CP 10.
The installed formatting hook is active; `make format` must be attempted
before committing. Compatible clang-format and Doxygen remain unavailable.

Source inventory: 346 C/C++ source files, median 104.5 lines, 63 over 200,
eight over 500, no core header over 500. Full 226-entry CTest inventory,
macOS and optional SDK qualification, broader Release/sanitizer tests and
comprehensive documentation/generated reference remain outstanding.
The three questions have been investigated; a production first-encounter
reader and general identity allocation service require explicit contract
selection before implementation. Next continue the oversized source
inventory unless the owner elects to prioritize these format capabilities.


## Checkpoint 12 — ALife persistent model and application boundaries

Starting checkpoint: `c3122ae`. Resume oversized implementation work after
CP 11's owner-directed policy investigations. ALife's `main.cpp` decreased
from 5,537 to 4,084 physical lines. The model is now in seven cohesive
headers and four implementation files under `examples/alife/model/`.
Native reflection definitions remain out of line, together in
`model/reflection.cpp` (239 lines), with original registration order, names,
profiles, methods and properties. `Creature`'s generated inherited-method
contract and `CellPosition`'s codec specialization are header-visible;
resource accessors have one implementation, maintaining shared identity
across translation units. The custom asset format, level geometry and
migration, strict document I/O, display/metadata, localization, object
inspector and terminal loop are independently owned components. `support.hpp`
shares application limits; `simulation.hpp` exposes the existing simulation
operations used by presentation. The save context remains with the runtime
host in `main.cpp`. No library implementation or persistent format changed.

All native and optional scripting hosts use one CMake source inventory. A
new standalone `lo6rs_alife_model_contract` target links only the actual
model/level/asset components and ALife providers, without `main.cpp`, the
simulation, persistence/application context, UI or scripting adapters. It
checks native registration and inheritance, unknown bridge fallback,
semantic defaults, prototype retention and gate behavior, historical level
conversion, asset-header validation, duplicate terrain rejection and custom
bookmark codec round-trip/error handling. The initial target link exposed
CMake's automatic default provider injection; excluded this explicit-provider
executable as for native ALife and Lua. The first test execution also exposed
an invalid assumption in the new fixture: LegacyText lacks self-describing
tree framing. Corrected the test to select tree or direct-object framing
according to the existing format capability. No original test was weakened.

### Documentation

Added [ALife developer guide](../../examples/alife/DEVELOPMENT.md), covering
source ownership, header-visible contracts, registration, retained population
lifetime, build and test procedures, and the remaining application split.
Updated the [ALife user guide](../../examples/alife/README.md) with an outline,
model-test command, persistence source navigation and corrected stale claim
that Duktape defaults OFF in standalone builds (actual default is AUTO).
Updated developer source map, documentation index and this ledger.

### Verification

Clang 17/Linux/libstdc++ C++20 Debug (`-O0 -g0`), native configuration with
optional SDKs disabled. Before restructuring, all 13 native acceptance cases
passed, seven skipped. Final native selected CTest: 21 entries, 14 passed
(including the independent model contract), seven optional scripting skips,
zero failures (15.34 s). A separate Node 22.16.0/V8 12.4 configuration built
the reorganized addon and passed both Node species/runtime acceptance tests
(4.20 s), so two of the native-configuration skips were independently
qualified. Combined 16 distinct passes, five remaining optional cases not
qualified. The new model test uses the actual native format inventory. The
final native and Node builds had no reported compiler diagnostics. The
independent model executable passed ASan/UBSan with leak detection, using
all actual model TUs. All twelve new headers compile separately and twice
with the configured format inventory and strict warning flags.

Sixteen ALife witness files matched CP 11 byte-for-byte: three committed
sample-save canonical exports, three extracted levels, three seeded generated
levels, fresh and resumed canonical worlds and terminal output, generation
command output, metadata enumeration and sample language pack. Normal
address-derived graph IDs are not expected to match; canonical sequential
exports compare semantics and ordering. Existing native acceptance exercises
all three physical save codecs, alias restoration, migration, editor and
replay. These are application-specific comparisons, not exhaustive format
qualification. The witness script is reproduced in the verification log.

### Remaining work

Source inventory: 370 human-maintained C/C++ files, median 100.5 lines,
64 above 200, eight above 500. All 24 new C/C++ files are at most 239 lines;
23 meet the preferred 200-line target. The largest remaining file is ALife
`main.cpp` (4,084 lines). It is not an accepted exception. Next extract the
simulation kernel and behavior/context hosts, then separate scenario builders,
acceptance tests and the command dispatch. Continue oversized adapters and
test implementations, then finish the comprehensive guide audit and generated
reference. No core headers exceed 500 lines. Full 227-entry inventory, native
macOS, Duktape/Lua/PhysicsFS, full Release and broader qualification remain
outstanding. This checkpoint does not claim a newly fixed library defect.
The formatting hook is installed and `make format` was attempted before
commit; compatible clang-format and Doxygen are unavailable here.


## Checkpoint 13 — ALife native simulation kernel

Starting checkpoint: `3a4d590` (restored from the saved full bundle). The native
kernel now lives in ten implementation files under `examples/alife/simulation/`.
`simulation.hpp` remains the checked application entry point, while `rules.hpp`
exposes the private direct-rule test seams. `random.hpp`/`random.cpp` require
no reflection or configured format inventory. The kernel depends only on the
model, terrain operations and native LO6RS contracts, not on file I/O, editor
UI, script declaration hosts, or the command dispatcher. It constructs logical
classes through the existing native factory and invokes the virtual movement
permission without knowing the engine behind it. Seeded level generation and
its file-writing command now live under `scenarios/level_generation.*`.

The former monolithic single-generation function delegates clonal offspring
placement/inheritance and dead-member relationship cleanup to focused functions.
Keep the original hunter-role snapshot across the creature's turn: the clonal
birth helper receives the role already used by the caller, rather than querying
it again after virtual calls. The scheduler preserves the exact turn ordering,
random draws, placement, ordinary birth during each parent turn, deferred
reproductive phase, removal of dead members, field deposition and generation
increment. The checked `advance` retains pre/post validation and destroyed-wall
cleanup. The low-level `step` is a test seam, not an alternative validated entry
point. No persistent model declarations, reflection registration, file formats,
CLI arguments or library APIs were changed. No newly discovered correctness
bug is claimed for this refactoring.

A new `lo6rs_alife_simulation_contract` executable links the same model and
kernel inventory as the application, with the ALife providers but without
`main.cpp`, persistence/context, UI or engine hosts. It checks deterministic
turn ordering, newborn age/energy/identity, rejection of invalid world state
and counts before advancing, and cleanup of dead members whose lifetime is
extended by an external owner. The existing model-only contract remains.
The same kernel source inventory feeds native, Duktape, Node and Lua hosts.

Both ALife guides and the developer source map were updated. The user guide
includes the standalone test target and links to the implementation guide;
the developer guide explains phase order, source ownership, checked versus
low-level entry points and the boundary between native simulation and engines.
The larger user/developer documentation audit and generated API reference
remain open.

### Verification

The restored CP 12 baseline was built and tested on Linux/Clang 17/libstdc++
C++20 Debug (`-O0 -g0`). All 14 native/model entries passed, seven optional
engine entries skipped. Final native build and selected CTest run: 22 entries,
15 passed, seven skipped, zero failures (16.26 s). This includes all 13 native
acceptance suites plus the model and simulation contracts. The original 16
ALife witness files match CP 12 byte-for-byte. An additional eight scenarios
(cooperative, genome, ecology, trail, reproduction, founder brood, evolving
trail and engine-neutral runtime behavior) each compare initial display,
resumed display and canonical saved state after 40 additional turns (20+20
for runtime). All 24 additional files match byte-for-byte. Canonical outputs use
sequential IDs; normal address-derived IDs are not expected to match between
processes. No compiler diagnostics reported in the native build. These
comparisons are not exhaustive format qualification. Separate Node 22.16.0
/V8 12.4 build and both Node acceptance tests passed; 17 distinct test entries
passed across the two configurations and five optional cases remain
unqualified. The independently linked simulation contract passed ASan/UBSan
and leak detection with every model/kernel TU instrumented. Four header
probes passed independent and repeated inclusion. The formatting hook was
installed and `make format` attempted before committing; compatible
clang-format and Doxygen remain unavailable.

### Remaining work

ALife main: 5,537 originally, 4,084 at CP 12, 3,262 at CP 13. All 15 new C/C++
files meet the preferred 200-line target; the generation scheduler is 185
lines. Inventory: 385 human-maintained C/C++ files, median 98 lines, 64 over
200, eight over 500. No core headers exceed 500. ALife main is still oversized
and is not an exception. Next separate runtime host and save context policy,
then scenario builders and acceptance tests, then command dispatch. The full
228-entry inventory and macOS, full Release and remaining SDK qualification
are outstanding. Continue with the remaining oversized adapters and tests,
and the full documentation and generated-reference assignment.


## Checkpoint 14 — ALife runtime, scenarios and acceptance organization

Starting checkpoint: `6e4d8f9`. The entry point is now 270 physical lines,
compared with 3,262 at CP 13 and 5,537 originally. No ALife C++ file exceeds
500 lines. Native model, simulation, document I/O and presentation boundaries
remain intact. The four new runtime implementation files own built-in behavior
registration, optional trusted species, document context policy and recovery.
Both hosts now share their bounded energy and flag declaration converters.
The command still owns its hosts and worlds; the application remains a
one-command-per-process program, not a reusable engine service. No library
API, persistent model declaration, command syntax or serialized format changes.

Scenario construction is separate under `scenarios/`; reproductive and founder
brood worlds use two explicit instantiations of the same factory. Experiment
creation, independent ownership validation and advancement share one module.
The former interleaved acceptance functions are compiled from 17 focused
implementation files under `tests/`, with a private common test interface.
The local self-test checks run before catalog discovery, then the existing
per-level integrated replay checks run in their original order. Existing
model-only and kernel-only test targets are unchanged. All application hosts
consume the same explicit CMake source inventory. Direct authorization tests
check the context limits and identity mode, allow native and enabled runtime
classes, reject the registered test-only alias probe and verify built-in
behavior names and explicit species authorization. No newly discovered core
correctness defect is claimed.

The ALife user and developer guides, repository source map and this ledger
are updated. The developer guide explains host lifetime and authorization,
scenario factory boundaries, test organization and registration-order caveats.
The first native run passed all available tests but the byte comparison
revealed a changed position of the built-in Metadata Node in metadata output:
removing the original metadata include from main changed static registration
order on this platform. Restoring the include preserved the prior output.
The code does not assume a portable cross-TU initialization order guarantee.

### Verification

Clang 17/Linux/libstdc++, C++20 Debug (`-O0 -g0`). The final native build
and selected CTest run registered 22 entries: 15 passed, seven optional
scripting skips, zero failures (16.01 s). Includes the 13 native ALife
acceptance cases and two independent model/kernel contracts. All 40
compatibility comparison files match CP 13 byte-for-byte: 16 original
files including metadata and language pack output, and 24 scenario files
including canonical saved state and resumed terminal output. Six new headers
passed standalone/repeated inclusion with the application format inventory.
Both separately rebuilt Node 22.16.0/V8 acceptance suites passed; 17 distinct
test entries passed across the two configurations, with five optional cases
still unqualified. No reported compiler diagnostics in the final native or
Node builds. The initial
build invocation was interrupted by the tool timeout; a subsequent build
completed. No new sanitizer run in this checkpoint; the earlier instrumented
model and kernel evidence applies to unchanged implementations only. Clean
build runtime was not measured; the additional translation units may increase
clean compile work, while narrowing subsequent changes. Full CTest inventory
(228 entries), native macOS, full Release, remaining optional engines and
generated API docs remain outstanding. The formatting hook was installed;
`make format` was attempted before committing, but compatible clang-format
and Doxygen remain unavailable.

### Source size and next work

| Measure | Original | CP 13 | CP 14 |
|---|---:|---:|---:|
| Human-maintained C/C++ source files | 192 | 385 | 417 |
| Median lines | 116.5 | 98 | 96 |
| Files over 200 lines | 54 | 64 | 67 |
| Files over 500 lines | 18 | 8 | 7 |
| ALife main.cpp | 5,537 | 3,262 | 270 |

ALife's five files above the preferred 200 lines are integrated replay (454),
reproduction tests (311), CLI entry (270), native schema registration (239)
and local contracts (218). Review these individually; do not split a coherent
schema or sequential fixture mechanically. Next: remaining adapter
implementations `src/duktape.cpp` and `src/node.cpp`, then the five oversized
library tests. Continue the repository-wide user/developer documentation audit
and generated reference work. No core header exceeds 500 lines.


## Checkpoint 15 — Shared JavaScript bridge

Starting checkpoint: `c9beffa`. Duktape and Node/V8 already shared the
JavaScript wrapper source and the engine-independent `Session`, but independently
implemented its native operation dispatch, argument-count checks, validation of
numeric and name tokens, list-token tables, host-callable registration and
owned/borrowed Session management. The new source-private
`src/script/javascript_bridge.hpp` (139 lines) owns those shared responsibilities.
It takes SDK-specific argument readers and returns a `Value` or `Description`.
No SDK handle crosses the seam. The separate stack-based and handle-based
value marshaling, engine roots, retained-callable lifetime and error handling
remain in their respective adapters. Lua continues using the engine-independent
Session without adopting the JavaScript protocol. `duktape_api.hpp` (135 lines)
contains the existing optional Debian ABI declarations, provider-backed allocation
and stack primitives; `node_api.hpp` (67 lines) contains Node-API error
conversion, handle scopes and reference management. The public adapter
headers and source targets are unchanged. Invalid-operation diagnostics are
now common, not exact old engine-specific message strings.

### Correctness and regression evidence

Before changing the implementation, a real-engine shared conformance test
registered a mutable counter callable and invoked it across an invalid-argument
failure and duplicate-registration failure. Duktape passed; Node/V8 failed the
second successful call because it copied the `std::function` before invoking it.
The shared registry now invokes the registered instance, preserving mutable
state; a reference to it is acquired before argument decoding because decoding
can enter trusted script and insert other entries. An append-only unordered-map
registry preserves references across rehashing. Adapter destruction from a
callback and general reentrancy remain outside the contract. The SDK-free
`tests/javascript_bridge.cpp` exercises numeric bounds, invalid names, list-token
isolation, borrowed sessions, missing/duplicate/empty host calls, malformed arity
without invoking argument readers, and registration during argument decoding.
The existing conformance fixture tests actual engine calls and mixed array
values, including retained callable lifetime and native class declarations.

The user scripting guide now has a navigation outline, explicit host-callable
state/registry guarantees and SDK-free test instructions. The contributor
source map describes the new private seam and which mechanics remain engine
specific. The historical Lua probe description no longer contradicts the
experimental Lua adapter documented immediately after it.

### Verification

Clang 17/Linux/libstdc++, C++20 Debug (`-O0 -g0`), Node 22.16.0 with
Node-API 8, and Duktape 2.7 via the repository's explicit Debian ABI option
and system `libduktape.so.207` (official Duktape headers unavailable). The
pre-change regression failed only in Node, as expected; both real-engine
conformance suites passed after the refactoring. The selected integrated
CTest run contained 29 entries: 26 passed, three Lua-dependent skips, zero
failures (16.35 s). This includes both ALife script hosts, all available native
acceptance/model/kernel cases, bidirectional Duktape/V8 cross-engine replay
through Text/Binary/Wire, the JavaScript demo, runtime dispatch and class
declaration tests. Two additional core scripting suites passed with all
engines disabled; the new bridge test also passed in that configuration.
The final rebuild/retest of both adapters and the bridge passed 3/3.
Combined distinct selected passes: 28. All three new private headers compiled
independently and with repeated inclusion. The SDK-free bridge and Duktape
conformance passed ASan/UBSan with leak detection; GCC optimized bridge
contract passed. No compiler diagnostics reported in the final selected builds.
No new standalone serialization byte-witness suite was run; the integrated
cross-engine replay compares canonical state in both engine orders. The
serialization implementation and public adapter APIs were not changed.
The hook is installed and `make format` was attempted before commit, but
clang-format 18+ and Doxygen remain unavailable. The full engine-free 229-entry
inventory (228 in the Duktape/Node configuration), native macOS, official
Duktape SDK headers, Lua/PhysicsFS SDKs, full Release and generated reference
remain outstanding. No new Node sanitizer qualification is claimed.

### Source size and next work

| Measure | Original | CP 14 | CP 15 |
|---|---:|---:|---:|
| Human-maintained C/C++ files | 192 | 417 | 421 |
| Median lines | 116.5 | 96 | 96 |
| Files over 200 lines | 54 | 67 | 67 |
| Files over 500 lines | 18 | 7 | 5 |
| `src/duktape.cpp` | 553 | 553 | 338 |
| `src/node.cpp` | 533 | 533 | 386 |

All five remaining oversized files are test implementations:
`tests/configured_binary.cpp` (709), `tests/duktape.cpp` (614),
`tests/stream_components.cpp` (558), `tests/merge_text.cpp` (556) and
`tests/sectioned_graph.cpp` (542). Next: reorganize the shared real-engine
conformance fixture (preserving both engine runs) and the other four test
suites by behavioral responsibility, then complete the comprehensive user and
developer documentation audit, generated API reference and final qualification.


## Checkpoint 16 — Behavior-focused test suites

Starting checkpoint: `c394134`. The last five files over 500 physical lines
were test implementations. All five retain their original `.cpp` entry points,
CTest target names, exact format fixtures, test macros and rejection checks.
The 36 new C++ case/fixture files are independently compiled translation units
and shared headers; each has at most 179 physical lines. No production source,
public library API, format hook, or serialized representation was changed.

| Entry point | Before | After | Case directory |
|---|---:|---:|---|
| `tests/configured_binary.cpp` | 709 | 19 | `tests/configured_binary/` |
| `tests/duktape.cpp` | 614 | 89 | `tests/javascript_conformance/` |
| `tests/stream_components.cpp` | 558 | 17 | `tests/stream_components/` |
| `tests/merge_text.cpp` | 556 | 17 | `tests/merge_text/` |
| `tests/sectioned_graph.cpp` | 542 | 12 | `tests/sectioned_graph/` |

The Binary and stream suites share native fixture declarations and register
metadata once in their respective fixture translation units. Sectioned graph
format hooks live with the relevant envelope, parameterized construction or
resource dictionary test. Merge Text cases are scoped by responsibility; they
share the hand-authored exact document and native root factory, and preserve
population-specific candidate policies when delegating embedded recovery checks.
Its explicit placeholder declarations are visible in the fixture header, while
the original metadata/override registration order remains in the fixture `.cpp`.
Some independent scenarios now destroy local objects sooner and group root
hint checks with class narrowing, instead of keeping all locals until the end
of the old monolithic `main`. The JavaScript property case explicitly passes its
live engine to the custom conversion case to retain the expired-object test.
The runner owns Node's thread-local realm factory state. Both JavaScript CMake
targets consume the same explicit source list. Custom format configuration is
still target-wide; the generated independent-header probes are not removed.

The testing guide gains linked contents and a multi-file suite map with actual
build/test commands. The source map, configured Binary, stream-format,
serialization, scripting and roadmap guides now refer to the relocated case
files. An obsolete statement that alternative structural layouts and opaque
recovery were entirely future obligations is corrected, without claiming
historical Velocity compatibility. Historical research and verification records
remain unchanged.

### Verification

Clang 17/Linux/libstdc++, C++20 Debug (`-O0 -g0`), Node 22.16.0 / Node-API 8,
Duktape 2.7 using the explicit Debian ABI option. The original four native test
sources were independently compiled and executed from a clean CP 15 clone;
both existing CP 15 JavaScript conformance executables also passed. The final
reorganized targets (including existing generated header probes) rebuilt and
all six CTest entries passed (0.19 s), and a final rebuild after a comment
clarification passed the same six entries (0.35 s). Four native suite console outputs are
byte-identical to the baseline. A token-wise multiset audit, excluding comments
and the assertion macro definitions themselves, found all 543 original CHECK
and THROWS expressions unchanged: Binary 135, stream components 91, Merge Text
120, sectioned graph 57, and shared JavaScript 140. These are source expressions,
not dynamic assertion execution counts or a coverage percentage. Both CTest
name inventories exactly match a fresh CP 15 configuration: 229 engine-free
and 228 Duktape/Node-enabled entries. The two engine-free adapter placeholders
were run and correctly skipped. Clang ASan/UBSan with leak detection passed
the multi-TU Merge Text and Duktape suites. GCC 14.2 optimized (`-O2 -DNDEBUG`)
sectioned graph passed. The testing guide contents links were checked. No
compiler diagnostics in selected builds. The hook is installed; compatible
clang-format and Doxygen remain unavailable, and `make format` was attempted
before committing.
The new structure may increase clean-build compilation work; no clean-build
performance comparison was performed. No new production defect is claimed.

### Source size and remaining obligations

| Measure | Original | CP 15 | CP 16 |
|---|---:|---:|---:|
| Human-maintained C/C++ files | 192 | 421 | 457 |
| Median lines | 116.5 | 96 | 89 |
| Files over 200 lines | 54 | 67 | 62 |
| Files over 500 lines | 18 | 5 | 0 |

The largest remaining file is `include/lo6rs/scripting.hpp` (465 lines).
The normal upper-size threshold has been met for the entire source inventory,
not the preferred-size review or overall understandability assignment. Next:
review the remaining >200-line files for genuine cohesion and justified size;
complete the comprehensive user/developer documentation audit and generated
GitHub-browsable API reference; perform full Debug/Release and platform/SDK
qualification. Do not infer full qualification from the six selected passes.


## Checkpoint 17 — Scripting cohesion, Lua verification and Markdown reference tooling

Starting checkpoint: `c8a269a`. Begin the individual preferred-size review
with the largest core header, `scripting.hpp` (465 lines), now a six-line
umbrella. Five independently includable components separate the engine-neutral
value vocabulary, borrowed object bindings, checked numeric conversion,
recursive native/script value conversion and the public Session interface.
The Session continues to own its registries, including when copied. The
numeric conversions share one inventory of the thirteen fundamental types;
characterization tests passed against CP 16 before consolidation. No engine
SDK is required for the engine-independent core.

Lua's original registered-callable implementation copied the callable on each
invocation, losing mutable captured state. A stateful counter regression failed
against the original implementation and passed after correction. Duktape,
Node and Lua now share the private append-only host-callable registry. Argument
decoding or native callable execution may insert registry entries without
invalidating the selected callable; this is not general engine reentrancy or
thread-safety. Lua's stack/ABI helpers and wrapper bootstrap live in separate
private headers, and the existing bootstrap literal is unchanged. No new public
scripting dependency or format was introduced.

### Local Lua SDK workaround

Use the actual Debian amd64 Lua 5.4.7 runtime (`liblua5.4-0`), with narrowly
matched C ABI declarations in a temporary directory outside the repository.
Explicitly configure `LO6RS_WITH_LUA=ON`, `LUA_INCLUDE_DIR` and `LUA_LIBRARY`
using the preexisting CMake interface. Do not add fake headers to the normal
search path, modify autodetection or claim an official SDK qualification.
The verification log records the exact temporary declarations and library.
The user-facing build guide documents this distinction.

### Markdown reference

Doxygen emits XML, not Markdown. A small Python standard-library converter
was chosen to avoid a further tool/package dependency. `make doxygen-markdown`
uses the selected build's Doxygen XML and writes a generated-only `docs/api/`
reference with source links, signatures and cross-references. Local HTML/XML
remain build artifacts. The previous CMake invocation now writes a real
Doxygen configuration file with the chosen output directory instead of passing
an unsupported `-DOUTPUT_DIRECTORY` argument. Conversion refuses handwritten
files/symlinks, handles stale pages and is deterministic. Six fixture cases
exercise navigation, ownership and malformed input. Doxygen is not installed
here: actual extraction, reviewing parser coverage and committing the real
reference remain outstanding. No synthetic fixture output is shipped as the
library reference. See `docs/reference.md` for regeneration instructions.

### Verification

Clang 17/Linux/libstdc++, C++20 Debug (`-O0 -g0`), Duktape 2.7 explicit Debian
ABI, Node 22.16.0, and Lua 5.4.7 explicit local ABI declarations. The final
integrated selection passed 36/36 CTest entries (92.29 s), including all
four Lua-dependent entries, both other engines, cross-language ALife replay,
engine-independent scripting, native ALife and the optional-engine detection
contract. The installed consumer passed. The source consumer initially failed
because its application allocator probe still identified Duktape heap
allocations by the old `duktape.cpp` source location. CP 15 had moved those
callbacks into `duktape_api.hpp`. Corrected the probe to require allocations
from the actual header, retaining the allocation and deallocation assertions;
the complete source consumer then passed. Separate engine-free configuration:
four passed, three correctly skipped; Make launcher forwarding contract passed.
The five scripting header probes and four private adapter header probes
compiled independently. GCC optimized scripting and Clang ASan/UBSan with
leak detection on Lua conformance passed (the system Lua library is not itself
instrumented). Six converter fixture cases passed; missing Doxygen produced
an explicit failure diagnostic only on the documentation target. No compiler
diagnostics in the final selected production builds. No new general serialized
byte comparison was performed; deterministic cross-language replay passed.

The hook is installed and `make format` attempted before committing;
compatible clang-format and Doxygen remain unavailable. The full Debug and
Release suites, macOS, official Lua SDK, and complete reference generation
remain to be qualified. Updated README, reference/build/scripting guides,
source map and index; comprehensive documentation audit remains open.

| Measure | CP 16 | CP 17 |
|---|---:|---:|
| Human-maintained C/C++ files | 457 | 465 |
| Median lines | 89 | 89 |
| Files over 200 lines | 62 | 62 |
| Files over 500 lines | 0 | 0 |
| Largest C/C++ file | 465 | 454 |

The preferred-size count is unchanged: the new Session is 205 lines and is a
cohesive public facade. The largest remaining file is ALife's replay acceptance
implementation (454 lines). Continue the individual review and the guide audit,
not mechanical fragmentation of every file over the preferred size.


## Checkpoint 18 — Documentation onboarding and current status

Starting checkpoint: `d632c0b` (full checkpoint 17 bundle retrieved and
cloned independently). The owner requested documentation next. No production
C++ implementation, adapter detection, public API, persistence behavior or
normative design decision changed. This is the first documentation-focused
increment, not completion of the guide audit.

The README introduces native reflection before provider and integration details.
The documentation index now has eight task-oriented reading paths. The
architecture guide explains the relationship between an ordinary member,
property descriptor, class descriptor and semantic type, and distinguishes
storage from semantics, object ownership from resource retention, topology
from format, and recovery from trusted runtime registration. The Quick Start
begins with a simple two-property Door class and demonstrates strict tree
reconstruction, validated editing, rejection and undo without an X-macro
method list or scripting engine. The existing advanced Actor and resource
examples are retained verbatim. Serialization adds a selection table for
direct-object, owning-tree, graph and bounded operations, plus a separate
format/profile table that distinguishes native packed Binary from the
compiled dictionary profile. Runtime-class documentation introduces the
normal authoritative layout and generated bridges before the exceptional
explicit compiled factory; all existing marked examples are unchanged.

The current status guide is reduced from 525 to 139 lines, separating what
exists, important limits, adapter verification, ownership, release scope and
historical evidence. The entire previous status document is retained verbatim
in `docs/status-history.md` beneath an explicit historical notice. This
preserves all prior evidence and caveats, without treating old checkpoints
as current qualification. The status and roadmap link to the actual CP 17
verification (including the explicitly configured local Lua runtime ABI
probe). References to retained callables now distinguish live engine-owned
closure snapshots from serialization of closure state. Added linked contents
in the memory, runtime-value, localization, scene, release-plan and roadmap
guides. The localization example is now a complete program covering context
separation, borrowed language selection and duplicate-key rejection. Both new
programs are extracted by the existing CMake documentation example mechanism.

### Verification

Linux Clang 17/libstdc++ C++20 Debug (`-O0 -g0`), optional SDKs disabled.
The complete executable documentation inventory passes: 15 CTest program
entries (including the two new examples), plus the Markdown converter fixture
suite, 16/16 passed in 0.55 seconds. All 14 preexisting marked source fences
(including the separate provider TUs) are unchanged. The old status file is
verified byte-for-byte as the suffix of the archive. A lightweight local
inline-link/heading scan covered 30 Markdown files, including the new archive,
637 relative links and no unresolved destinations. This does not check external
URLs, arbitrary Markdown syntax or every historical research file. No final
build warnings reported. No production C/C++ files changed, and the full
regression, Release/platform/SDK matrix and larger source-file cohesion review
remain open. Doxygen and compatible clang-format are unavailable; the actual
Markdown generation target fails with its expected missing-tool diagnostic.
A direct download attempt failed DNS resolution; no synthetic API pages were
committed. The previous local Lua verification was not rerun here.

Next: deeper source/guide comparison for the format, recovery, resource,
editor and scripting contracts; judicious Doxygen comment audit and real
reference extraction on an environment with Doxygen; individual review of
remaining >200-line sources and full integration qualification. Keep the
handwritten guides and generated reference complementary.


## Checkpoint 19 — Publication and document policy boundaries

Starting checkpoint: `c1c6a50`. The original comprehensive design review is
preserved verbatim in [design-review-checkpoint-18.md](design-review-checkpoint-18.md).
Begin the owner-authorized architectural follow-up without silently changing
existing native and historical-format contracts.

### Publication invariant

`CClassInfo::set_factory()` and `add_profile()` previously lacked the normal
publication guard. A new standalone regression retained a mutable runtime
builder alias through ownership transfer and attempted each mutation
independently: both failed the test on the original source, both pass after
adding `require_unpublished()`. The regression exercises other ordinary
builder mutators and verifies that the original descriptor/profile/property/
method identities and native factory remain intact. `metadata_sealed_` is
renamed `published_` to describe its actual broader invariant. Explicitly
delete descriptor copy/move construction and assignment, since the registry
and runtime layouts borrow stable descriptor addresses. This is a deliberate
source-API tightening for code which previously treated descriptors as values;
ordinary native object copy/assignment remains unchanged. The test includes
compile-time noncopyability and nonmovability assertions. Native direct-factory
result validation before/after publication remains a separate follow-up; do not
claim the entire factory API has been redesigned.

### Context and graph representation

The public aggregate retains its existing fields, order, borrowed services,
copy semantics and `format_state` behavior. Named predicates distinguish
requested recovery, external identity bindings, traversal services, opaque
read-identity context and compiled representation services. Use these rather
than duplicating condition lists. `at_field()` scopes a new field without
consuming depth; `nested()` and `sequence_element()` retain their original
semantics. `detail::document_read_context()` creates the private read copy
whose outer document owns population finalization. The independent-document
guard checks the same forbidden context state as before. Context still copies
its maps for nested values: do not claim a new shared session-storage model or
allocation improvement. Preserving public map inspection and custom hook
copy behavior takes precedence over changing it implicitly.

`graph/options.hpp` resolves a small `GraphOperationPlan` at native graph
entry. It records an inline/positional/custom-record/component-record/
component-streamed envelope and the selected identity encoding. Readers and
writers use the same normalized decision for physical record acquisition,
staged/streamed bodies and explicit table-ID budgets. Component body mode is
queried once per graph operation, not on every record. Paired existing format
hooks and compiled components remain the physical implementations. Conflict,
unsupported identity and count-free/positional combinations are rejected at
that boundary. The native staged reader still accepts forward references and
preflights all known classes before constructing; root-owned tree restrictions
and opaque recovery contracts are unchanged. A one-pass graph reader and
arbitrary ID-bearing trees are not new capabilities in this checkpoint.

During the documentation audit, the configured Binary transport was found to
consume the outer document before its inner graph/tree/forest reader rejected
an already-bound Context. An independent baseline probe showed rejection after
consuming 133, 131 and 131 bytes respectively; the corrected readers all reject
at byte zero. Graph/tree/forest writes now also check independent identity
state before creating the compiled Binary session. Direct-object external
binding is still supported and covered by the new contract. Broader native
graph-plan checks still occur at the inner graph boundary for compiled Binary;
do not claim every invalid compiled profile is detected before outer transport
I/O. The new context contract covers copy independence, borrowed lifetimes,
location, envelope selection and invalid modes, one mode query for both
component styles, exact round trips, and native/compiled reentry before I/O.
The sectioned graph test additionally checks the custom allocator plan.

The architecture, runtime-class, serialization, developer source-map, testing
and index guides explain these boundaries. The full prior review remains a
historical baseline, not a list of all currently unfixed defects. No persisted
representation has intentionally changed; existing user format hooks remain.

### Verification

Clang 17/Linux/libstdc++ C++20 Debug (`-O0 -g0`), optional scripting and
PhysicsFS SDKs disabled. Final selected CTest run: 35 passed, zero failures
(0.21 s), including publication/context contracts, graph/tree/forest,
parameterized construction, explicit tree IDs, contextual sequences, graph
preflight and rollback, custom envelopes, unknown inference and recovery,
compiled Binary/stream components, metadata and runtime layout/dispatch,
allocation-failure identity publication, Binary section directories and string
dictionaries. The initial broad run lacked the metadata empty-provider link
executable; after building it and rebuilding the compiled-format targets on
the final source, all 35 entries passed. Initial fixture compilation mistakes
(an extra method macro argument and ambiguous namespace qualification) were
corrected. The direct-object regression uses canonical numeric identities
for the compiled Binary profile, not arbitrary strings. Clang ASan/UBSan
with leak detection passed both new contracts; the final Context contract was
rerun with the early Binary guard included. The optimized GCC Context/plan
check passed before that last guard change. All 18 native and configured
Text/Binary/Wire graph, tree and forest read/re-export witnesses matched
CP 18 exactly (3,861 bytes; SHA-256
`ddc85933077c236510305c6e3558d7d9b204763a0462d31b4cf88165a16fa4c9`).
Final selected builds had no reported compiler diagnostics. Ordinary relative
link paths in revised guides were checked. The hook was installed and
`make format` attempted; compatible clang-format and Doxygen are unavailable.
The complete 234-entry test inventory, optional engines, independent installed
and source consumers, macOS, full Release, and actual generated API reference
were not rerun or qualified in this increment.

Source inventory: 467 C/C++ files, median 89 lines, 63 above the preferred
200-line target, none above 500; the new 252-line Context contract remains a
cohesive suite. Next: move operation-owned session state behind an explicit
lifetime boundary without implicitly sharing mutable public maps; continue
normalizing format capabilities and precedence beyond graph envelopes. Then
address CType capability organization, explicit recovery stages, common
rollback operations and remaining findings. Existing topology/ownership and
recovery guarantees remain requirements. No allocation or build-time speedup
is claimed.

## Checkpoint 20 — Scoped document and graph reconstruction

Starting checkpoint: `d533229`. Follow the new [completion plan](understandability-completion.md)
for bounded milestones A–E. Per the owner's direction, substantive CType
redesign and the future type-expression model, hashing, external dictionary
formats and new reconstruction variants are deferred. The owner's tentative
CRC32/default and pluggable checksum preference is recorded as future design
context, not a production format decision. No CType or hashing implementation
changed.

### Operation ownership and preflight

`CompiledStreamFormat` and `CompiledBinaryFormat` each have a private
non-movable `Operation` that owns the physical session and its bound Context
copy. The Context is destroyed before its borrowed services. All 12 compiled
stream entry paths use the same scope; Binary graph, tree, forest and direct
operations share their scope while inspect deliberately retains the unbound
inspection context. Direct read preserves the prepared caller-context copy
passed to custom section-state creation, then moves that copy into its scope.
Write recovery seeding still precedes service binding. External bindings,
consumer format state, strict/permissive policy selection, and nested Context
value-copy behavior remain intact. No shared mutable maps or new public
Context API are introduced. No allocation or clean-build speedup is claimed.

The CP 19 outer Binary guard did not cover the graph representation plan.
Two independently executed pre-change regressions rejected a missing custom
identity allocator and an invalid component body mode only after consuming the
transport. `CompiledBinaryFormat::read_graph` now resolves the existing
`GraphOperationPlan` after session binding but before outer transport input;
`detail::read_graph_with_plan` consumes that plan without a second component
mode query. Both regressions reject at byte zero, and a valid read can follow
the rejection on the same stream. This is not a guarantee that malformed
bytes or all consumer callback failures can be detected before I/O; custom
section-state creation still precedes plan resolution.

### Graph reconstruction ownership

`graph/read.hpp` (30 lines) exposes the public strict/permissive/native entry
points and internal validated-plan dispatch. `graph/read_session.hpp` (338
lines) owns the single-use session. Its private `read` sequence acquires and
indexes records, installs inline reference services, authorizes all known
classes, constructs and binds known nodes, installs relationship services,
reads streamed/staged bodies, checks completion and finalizes recovery. The
session owns the unpublished graph, identity index, names, inferred native
bases, rollback snapshots and borrowing Context. The static `reconstruct`
entry cannot return or reuse the session. Its phase methods are kept together
as a cohesive transaction boundary; no new graph algorithm, forward-reference
policy, or root ownership mode is introduced. The rollback scope still starts
before reflected-body population; known factory construction and class
preflight remain before it. Restore attempts continue after one setter fails,
including properties that can break owning cycles. Shared native/opaque
recovery contracts remain unchanged.

The documentation updates explain the operation owners, preflight scope,
source map and test commands. Review of the three touched >200-line files
retains the graph transaction and compiled profile boundaries for cohesion,
not arbitrary size targets. Source inventory: 469 human-maintained C/C++
files, median 89 lines, 63 above 200, none above 500; the largest remains the
454-line ALife replay fixture. The complete >200-line cohesion review is still
outstanding. The seven initially revised Markdown files (including the new
completion plan) were scanned for 139 relative link destinations, with no
unresolved destinations; all 14 existing C++ code blocks in those guides
were preserved exactly. The reconstruction policy study source reference was
also updated to the new session header.

### Verification

Clang 17/Linux/libstdc++ C++20 Debug (`-O0 -g0`), optional engines/SDKs OFF.
Both new regressions failed against CP 19 and passed after the correction.
The initial selected 20-entry regression and final rebuilt 20-entry regression
passed (0.10 s and 0.09 s respectively). The final run includes the new compiled
operation contract, context contract, configured Binary, stream profiles and
components, dictionaries and section directory, custom graph envelopes,
preflight, rollback, graph/tree/forest traversal, parameterized and explicit-ID
trees, Merge Text/graph, framed/inferred unknown data, and allocation-failure
context binding. The generated header probe inventory includes the new session
header. Final exact comparison: all 18 native and configured Text/Binary/Wire
write/read/re-export graph, tree and forest witnesses match CP 19 byte for byte
(3,861 bytes; SHA-256
`ddc85933077c236510305c6e3558d7d9b204763a0462d31b4cf88165a16fa4c9`).
ASan/UBSan with leak detection passed compiled operation, Context and graph
rollback contracts. The initial standalone graph rollback sanitizer command
omitted the required LegacyText inventory, aborted at `format not configured`
and leaked the fixture's intentional source cycle before cleanup. Repeating
with the CMake target's `merge_text_config.hpp` passed with leak detection;
this was a test invocation error, not an identified production leak. The new
header compiled independently and with repeated inclusion. Optimized GCC
14.2 compiled operation contract passed.
Independent installed-package and source-tree consumer CTest entries both
passed (44.39 s and 92.61 s; 137.02 s total including independent compilation).
Together with the selected regression, 22 distinct CTest entries passed.
The final eight-file documentation check found 140 relative link destinations,
zero unresolved, and the 14 original C++ code blocks unchanged. This checks
relative paths, not all heading anchors or external URLs. No compiler
diagnostics in final selected builds. The formatting hook was installed and
`make format` attempted; compatible clang-format and Doxygen remain unavailable.
The complete 235-entry Debug inventory and full baseline, Release, optional
engine/SDK builds, ALife acceptance, executable documentation and actual
Doxygen Markdown reference were not rerun in this checkpoint. The 45-second
full-suite execution target is not evaluated by the 0.09-second focused run;
consumer tests include compilation and exceed that target by themselves.
Milestone A remains open for the final format/identity and Context audit;
prioritize full current regression early in the next checkpoint. No new type
system, hashing or serialization features are required to finish this project.

## Checkpoint 21 — Recovery stages, shared snapshots and closure review

Starting commit: `ce6b8bb`.

### Implementation and bounded review

`serialization/population.hpp` names the collection, metadata attachment,
per-property proof, inference and publication phases. Keep final native storage
traversal, class-qualified sample grouping, validation order and exact opaque
bytes intact. The new private `detail/property_snapshot.hpp` shares native
property capture and restoration with direct-object/graph reconstruction and
editor capture. Each transaction owner retains its own snapshot order, error
handling, graph-cycle cleanup and editor history retention policy.

`script_class_declarations.hpp` separates the class, property and method
positional record readers from assembly of the runtime definition; no change
to the script protocol or validation order is intended. The record fields
borrow their input values for the synchronous declaration operation.

The factory audit demonstrated a mismatched native factory result on CP 20:
a manually configured published descriptor could construct another class.
The added `class_publication` regression failed before the fix. `CClassInfo`
default creation now validates the result centrally, including runtime
factories. Parameterized construction retains its separate result check;
the redundant default-construction check is removed. The compatible exception
category is retained; the null-result diagnostic explicitly identifies null.

The narrow persistence audit retains caller-visible Context value copies,
explicit external identities, existing physical envelope/allocator contracts
and the validated compiled-format profiles. Catalog canonical-name and explicit
legacy migration behavior remain intact. No new CType, checksum or format
feature is introduced. See the [completion plan](understandability-completion.md)
for the rationale and remaining acceptance gates. The [cohesion review](source-cohesion-review.md)
individually records all 64 files above the preferred 200-line size. Inventory:
470 human-maintained C/C++ files, largest 454 lines, none above 500. No further
size-driven splitting is needed. Principal implementation milestones A and B
are substantially complete, subject to final regression and fresh-reader review.

### Final-source targeted verification

Clang 17/Linux/libstdc++ C++20 Debug (`-O0 -g0`), optional engines not enabled
in these standalone test builds. Fourteen distinct focused executables or
produce/consume suites passed: class publication, unknown definitions,
unknown inference, graph rollback, graph, address identity, editor transactions,
resource properties, resource identity, dynamic properties, script class
declarations, editor publication, owned-value failure, and runtime classes.
Owned-value failure covers 179 allocation failures across five formats;
editor publication failure sweeps passed. The new snapshot header compiles
independently and with repeated inclusion. The final class-publication
regression passed ASan/UBSan with leak detection. All 18 native and configured
Text/Binary/Wire witnesses match CP 20 byte for byte (3,861 bytes; SHA-256
`ddc85933077c236510305c6e3558d7d9b204763a0462d31b4cf88165a16fa4c9`).
No compiler warnings reported in these focused builds. Six converter fixture
cases passed; actual Doxygen generation remains unavailable. The ordinary
relative link/heading audit covers 32 current and navigation Markdown files;
all 27 existing C++ fenced examples in edited guides are unchanged. This is
not a complete technical or public-interface documentation audit.

The baseline checkout is distinct from the edited source; baseline results
below are CP 20 evidence, not CP 21 qualification. Complete final Debug and
Release suites, available optional SDKs, actual generated API reference and
final fresh-reader review remain open. Do not infer the full 45-second test
runtime target from the focused tests or omit consumer compilation times.

### Pre-change baseline (CP 20 only)

The complete 235-entry engine-free Debug build succeeded in a separate
unchanged CP 20 checkout. The CTest run was intentionally stopped to bound
this iteration after 208 entries completed: 196 passed, 12 skipped,
0 failed, 27 unfinished (nested optional-engine configuration and
expected compile/link rejection tests). Both independent source and installed
consumer tests passed. These are partial predecessor results; neither full
CP 20 nor full CP 21 regression is claimed. The build and test logs record
the actual completed entries and skips.

The hook is installed; `make format` was attempted and failed because
clang-format 18+ is unavailable. Doxygen remains unavailable.

## Checkpoint 22 — Final cognitive clarity closeout

Starting revision: `61e3e2b`. The implementation/documentation closeout is
committed as `a7e907e`. See the [final review](understandability-completion.md)
for the scope, before/after source inventory and disposition of all fifteen
architectural findings. No substantive CType, checksum or new format work
was introduced. No tests or declarations were changed in this final pass;
all fourteen modified headers retain their exact non-comment lines.

The principal refactor is complete. The source inventory contains 470 C/C++
files under the implementation, example, test and benchmark directories;
64 exceed the preferred 200 lines, all individually reviewed, and none
exceed 500 lines. The largest remains 454 lines. These are checked-in physical
line counts, not counts after a new clang-format run.

The guides distinguish native and compiled format choices, immutable class
publication, existing CType capabilities, and the limits of retained Binary
recovery. The API reference includes a maintained 22-entry source-linked
contract index as the practical GitHub-readable alternative to unavailable
Doxygen extraction. All six converter fixtures passed; actual generated
reference pages are not claimed. Existing C++ fenced examples are unchanged.

### Final qualification evidence

Clang 17/Linux/libstdc++ C++20 Debug (`-O0 -g0`): the complete engine-free
build succeeded with no reported compiler diagnostics. All 235 registered
CTest entries are accounted for across nonoverlapping batches: 223 passed,
12 configured adapter-dependent skips, zero failures or unfinished entries.
The first 98 CTest cases, 76 direct invocations of the registered test
commands, and both independent consumer CTest cases passed. The remaining
59-entry CTest selection passed 47 and skipped 12, including all 28 negative
compile/link contracts and the optional SDK discovery contracts. All 15
executable documentation programs passed. Independent installed and source
consumers took 107.12 and 157.43 seconds in this contended build environment;
the final 59-entry CTest selection took 198.64 seconds. These timings include
nested compilation/configuration and are not a demonstrated 45-second
full-suite runtime. The separate Node 22.16.0 / Node-API 8 adapter conformance
CTest entry passed with Node enabled using its actual SDK. Duktape and Lua
runtime libraries are present but matching official SDK headers are absent;
other optional adapter configurations, cross-engine ALife replays, full
Release builds, macOS and Windows were not rerun here. Previous sanitizer
and optional-runtime evidence remains specific to its recorded revision.

All 18 serialization witnesses reproduce the CP 21 bytes in both Clang
Debug and GCC 14.2 optimized (`-O2 -DNDEBUG`) builds: 3,861 bytes, SHA-256
`ddc85933077c236510305c6e3558d7d9b204763a0462d31b4cf88165a16fa4c9`.
The initial build invocation failed when comments were edited concurrently
with compiler input; the final stable-header restart completed and a second
build confirmed success. No test was disabled or weakened to obtain the
results. The installed hook ran normally; `make format` was attempted but
clang-format 18+ was unavailable. `make doxygen-markdown` correctly reported
missing Doxygen. Actual formatting, generated-reference extraction and the
remaining release qualification matrix are explicit follow-ups, not further
clarity-refactoring milestones. No dependency was downloaded or installed.
