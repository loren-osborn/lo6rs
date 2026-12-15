# Current continuation — December 10, 2026

**Active task:** documentation and comprehensibility review. Read the
[review plan](documentation-review.md) and [latest named-slot handoff](named-record-slots-handoff.md).
The owner requested a pause in feature development after the R13 increment.
The owner authorized the [interface-layer refactor](documentation-review.md#december-11-pass-interface-comprehensibility):
read the public layout declaration and prefer named class-policy operations.
The wider `CContext`, compiled-plan and public-interface review remains active.
The technical continuation below is retained for when the owner resumes features.

Start from the supplied bundle's actual `main` HEAD. Read the [current goals
and roadmap](current-goals-and-roadmap.md), [continuation prompt](continuation-prompt.md)
[historical object consumer assessment R12–R19](historical-object-consumer-feedback.md),
and [latest derived serialization handoff](derived-serialization-handoff.md).
The owner confirms `684d0a2` is externally green; the newer source baseline
`f299f098` is focused-qualified only. The entries below are historical records,
not newer instructions that supersede this checkpoint. No release scope change.
R12–R19 are recorded in the roadmap and prompt. The subsequent
[mixed representation checkpoint](mixed-representation-handoff.md) adds R14
mandatory-NUL strings and R06 bounded selected-region evidence. Prioritize
safe contextual ownership and the remaining R12 binary polymorphic composition,
then R13/R16 with schema evidence; see the addendum for sequencing and acceptance.
The [owned record checkpoint](owned-record-handoff.md) supersedes the initial
reflected owning-parent blocker for direct native shared fields and vectors.
It does not qualify graph references or all ownership shapes.

# Active owner clarification — 2026-12-09

Read [contextual class definitions](../asset-contexts.md#owner-approved-contextual-class-definitions-2026-12-09)
first. The primary use case is multiple games with non-monotonic per-class
variants sharing native C++ implementations. Selected shims replace rather
than augment class definitions; persistence and editors must share the same
effective view. Permissive input does not re-enable native fallback or require
reapproval for already-permitted behavior. Qualify these rules before resuming
metadata carriers and release work. The previous handoff follows.

## Count-free bounded collection checkpoint — December 10, 2026

### Baseline and scope

Continued the supplied previous development artifact
`lo6rs-ordered-object-main.gitbundle`, `main` at
`5f7114be21cf10dbf49b406b76b4a91e2951f1c0`. This preserves the owner's
`684d0a2d` formatting/reference revision and all subsequent commits. No prior
patch needs replaying. Implementation commit:
`7472d2f90335af54942e9d56ab48ad0bc1491d63`.

The independent consumer worklist now has two additional opt-in value codecs:

- `record_extent_sequence<Container>(extent, element, minimum, maximum)`
  uses an exact physical byte extent, not an upper bound on a consecutive
  record. There is no implicit count/length prefix; the writer must emit
  exactly the extent. An earlier typed local can select the extent.
- `record_ordered_block_sequence<Container>(grammar, name, tag, element,
  minimum, maximum)` establishes a complete lexical block boundary before
  semantic reconstruction, preserving the following sibling. Empty block
  and null element are distinct; a null block is not accepted by this codec.

The shared count-free repetition helpers enforce positive byte progress,
explicit cardinality and the operation's collection limit. A malformed or
unknown child is an error, not an end marker. No speculative parsing,
seeking, inferred stable Binary evidence, default format change, or
consumer-specific type is introduced. Existing typed/nullable polymorphic
child codecs compose in native plans under the established asset transaction.
The native plan retains private child ownership until successful return.

### Qualification

Strict Clang 17 Debug CMake (`-O0 -g0`, warnings-as-errors, optional SDKs
OFF): 7/7 selected suites passed (stream record, ordered line grammar,
ordered line record, ordered object value, reflected record, contextual
record and external record schema). Public header probes built as part of
the corresponding targets. Strict GCC 14.2 direct builds and execution of
the stream-record and ordered-object suites both passed, using the default
memory provider and empty metadata provider. Strict Clang 17 ASan/UBSan
ordered-object suite passed with leak detection enabled. All 65 frozen
historical fixture hashes match. Public type naming and style synchronization
scripts passed; `git diff --check` passed.

New tests were added first; the initial compile failed because the new API
did not exist. No independent behavioral red run is claimed. Tests cover
exact primary bytes, missing/excess/partial extent, no-progress codecs,
explicit min/max and operation collection limits, empty collections,
nonseekable following siblings, nullable mixed derived objects, every
truncated prefix of the ordered collection fixture, unknown child tags,
late failure cleanup and staged profile rollback. No compiler-warning,
assertion or validation relaxation.

Fresh full ALife and scene acceptance, authentic ZaxReadTest migration,
full external CI, installed-package testing, optional SDKs, pinned
clang-format and Doxygen generation were not run. No release gates are
removed, and nothing was pushed to GitHub.

### Next development priorities

The ownership-bearing reflected parent binding remains a priority. The
existing reflected staging uses copyable boxed values and native property
snapshots; the new polymorphic definition codec stages uniquely owned
children. Do not silently enable arbitrary shared/weak/borrowed reference
bindings, duplicate shared identity, or weaken current value-only eligibility.
Qualify explicit tree ownership, alias and cycle rejection, typed assignment,
late setter/validation failures, retained dynamic state and exclusive shim
isolation before expanding publication. Keep unframed optional occurrence
lookahead separate from this qualified exact-extent mechanism. Continue
retained transformed-byte evidence and regeneration policy, portable external
schema compilation, managed/synthetic contextual transactions, authentic
consumer acceptance and supplementary document metadata integration. See
`docs/development/consumer-format-feedback.md`, `docs/record-layouts.md`,
`docs/ordered-line-grammar.md`, `docs/roadmap.md` and `docs/release-plan.md`.
Prioritize any new CI failure reports before further expansion.

## Bounded ordered lexical grammar checkpoint

Continue the experimental `contextual-record-direct` branch. `feec4031` adds
`COrderedLineGrammar`: bounded LF/CRLF input, configurable first delimiter,
standalone block markers, optional indentation checking and exact lexical
occurrence replay. Repeated fields, explicit null, empty values, opaque lines
when enabled, and nested occurrence parents remain distinct. `withValue`
validates structure and byte budgets before publishing a new document; no
native setter runs. See [ordered line grammar](../ordered-line-grammar.md).
The lexical grammar does not replace native Text or select class descriptions.

Qualification: strict Clang 17 Debug CMake 4/4 selected suites (ordered lines,
contextual records, native records, reflected arrays), strict GCC 14 focused
standalone grammar target including the header probe, 65/65 frozen fixture
checksums, public type names and style configuration synchronization. No full
external CI, pinned formatting/reference regeneration, ALife or authentic
consumer acceptance claimed. The previous minimal CI repair and repaired
consumer-composition branches remain unchanged.

Next: connect lexical field occurrences to contextual named-field traversal;
select ordered external schemas explicitly and qualify semantic scalar
interpretation, repeated slots and polymorphic ownership. Keep managed and
synthetic contextual setters behind their existing restriction until their
transaction contract is proven. Continue original transformed-byte evidence
and regeneration policy, then supplementary document carrier integration and
remaining 0.1.0 gates. Prioritize any newly supplied CI errors. No deferrals
or implicit compatibility escalation authorized.

## CI recovery and direct contextual structural records (2026-12-10)

The owner-supplied run `131052395368` tested `c1757c7b`, not the later
consumer composition checkpoint `5b630ff1`. All ten failing build jobs stopped
with ambiguity between `scene::CPoint` and `lo6rs::CPoint<T>` in
`examples/scene.cpp:177`; formatting and generated reference passed. Qualify the
application-local construction in both places. A minimal repair commit
`39eca884` is based directly on `c1757c7b`; its equivalent on the newer
consumer composition history is `e3cf035a`. No CI settings or warnings changed.
Local strict Clang 17 reproduced the original failure, then passed the scene
acceptance and three other small application example tests. GCC 14.2 on the
repaired consumer-composition history passed scene acceptance and the stream
record, reflected array and unity registrar suites. External CI has not been
rerun: later errors can remain hidden behind the first build failure.

The separate experimental branch `contextual-record-direct` adds
`CReflectedRecordLayout(cls, context)` in `72a525ee`. Direct unmanaged value
fields bind against the shared effective field resolver, use contextual names,
require complete nonoverlapping applicable field coverage, retain profile
identity and preserve omitted state. A mismatch is rejected before input is
consumed; a read-start application shim change that invalidates the prepared
plan rolls back. This API cannot yet handle managed or synthetic mappings,
inline compound replacement, supplementary records, automatic dictionary/graph
selection, or native structural Text envelopes. See
[record layout guide](../record-layouts.md#direct-structural-layouts-for-selected-class-shims-experimental).
The new direct test passed strict Clang and GCC; the actual Clang CMake targets
for native reflected records, contextual records, and reflected arrays all
passed (3/3). The three frozen fixture SHA256SUMS inventories pass (65 entries
in total), as do naming/style configuration checks. Pinned formatting and
API generation were unavailable; no full CI, ALife or ZaxReadTest execution
is claimed. Keep this feature branch separate from the minimal CI retest.

Next prioritize the actual CI results. Then qualify managed/synthetic and
compound contextual bindings, external schema selection, ordered line grammar,
and transform evidence retention using independent consumer tests. Continue the
standalone supplementary carrier's document integration and existing 0.1.0
release gates. Do not treat focused passing tests as full release qualification.

## Previous checkpoint: consumer-driven physical record composition

Starting from `ac1688bd`, the independent consumer extension workstream now
covers unity-safe registrars (`3c586e1f`), multiple typed local dependencies
(`8019cfc0`), complete and split fixed-array bindings (`f5343562`), semantic
fields as locals (`0290721e`), and typed value framing (`6125c27f`). See
[consumer extension worklist](consumer-format-feedback.md) and the
[record layout guide](../record-layouts.md). All mechanisms remain generic;
no consumer-specific data, classes or compression dependencies were added.
Fixed-array bindings require complete nonoverlapping coverage and preserve
whole-property validation. Only codecs declaring stable physical evidence
contribute exact descriptions. The arbitrary callback and frame adapters do
not automatically establish dictionary evidence.

Qualification: final strict Clang 17 Debug selected CTest 10/10 (0.70 s);
strict GCC 14.2 focused CTest 3/3 (0.02 s). Synthetic tests cover same-line
registration, multi-local dependencies, interleaving, semantic header reuse,
array collection limits, stable layout evidence and independently bounded
Base64 payload composition. All 63 frozen historical fixture hashes remain
unchanged; Python CI tooling 82 passed, 2 skipped, 29 subtests. No fresh
full ALife or downstream consumer build, actual compression-codec tests,
MSVC/unity qualification, pinned formatter/API generation, full CI,
sanitation or installed-consumer qualification is claimed.

Next: qualify structural layout binding against exclusive effective class
profiles with preserved omitted state, approved schema providers and ordered
named grammars. Resume supplementary direct-document integration from the
checkpoint below; coordinate retained original physical evidence with that
work rather than introduce game-specific storage. Keep all existing release
gates. Independent consumer acceptance requires authentic-format comparisons
and edits through the public APIs, not merely synthetic round trips.

## Previous checkpoint: standalone supplementary metadata carrier

Starting from `2d7ca68d` (descendant of the owner's `c1757c7b` format/API
reference revision), `1bd9c176` implements the first explicit standalone
carrier slice. Read [the programming guide](../named-serialization.md#separate-supplementary-metadata-for-structural-records-experimental)
and [the rolling carrier worklist](supplementary-metadata.md).

- `CReflectedRecordLayout::encodeSupplemented<F>` returns both primary and
  supplementary extents; `readSupplemented<F>` consumes explicit bounded
  extents and publishes only after reconciliation. F is `CBinary` or `CWire`,
  independent of the primary layout's field codecs. Ordinary record and
  document formats/metadata guards remain unchanged.
- Typed root-relative paths resolve explicit inline fields, vector indices
  and positional list indices; class and tag checks, native field collision
  checks, aggregate record/value/path-step limits and byte bounds apply.
  Source data is untouched; malformed, duplicate, unresolved or trailing
  carrier data rejects. A complete empty carrier clears stale typed bags.
- Scope is exact described native value-only structural records, registered
  scalar/numeric/enumeration/string metadata; no selected profile, asset
  context, retained generic data, external reference/resource services or
  dictionary/graph integration. No implicit mode selection. Separate extents
  must be correctly associated by the application; no digest or portable
  document/version framing is selected. Primary codecs and initial nested
  invariants must be independent of the supplemental data.
- Managed setter metadata loss caused the red regression. Supplemented read
  rollback now restores native property storage directly instead of replaying
  setters. Arbitrary external setter side effects and repeated allocation
  failure during rollback remain outside the guarantee. Ordinary structural
  record restoration retains its previous semantics.

Qualification: strict Clang 17 Debug `-O0 -g0`, optional SDKs disabled, eight
selected regression suites passed (0.60 s), including standalone carrier,
metadata coverage, structural layouts/Text, Binary inline traversal, Binary
application authority and frozen historical geometry. Strict GCC 14.2 focused
carrier test passed (0.29 s). The custom provider sweep passed an independent strict Clang build and its
integrated CTest target (0.10 s), rolling back 141 injected failures for each grammar
(282 total), without leaked provider allocations. All 63 geometry/ALife
fixture hashes unchanged, Python CI tooling 82 passed/2 skipped/29 subtests,
public type naming and style configuration audits passed. New header probe
compiled. Do not infer a fresh full ALife or cross-platform CI result from
these checks. Pinned formatter/API generation, optional SDKs, sanitizers,
installed consumer, broader regressions and external CI remain outstanding.

Next: integrate the separate carrier into explicitly selected ordinary direct
packed Binary/Wire document plans, including operation-local paths across
ordinary and selected embedded bodies. Retain primary bytes and verify
carrier correspondence, schema evidence, validation and single transaction
publication. Extend dictionary sections only with qualified physical evidence
and independent/shared dictionary semantics; then graph identities, optional,
variant and map paths, and contextual shim applicability. Continue synthetic
editor mappings, remaining geometry bridge qualification, portable declaration
and source clarity work, independent consumers and strict release gates. Use
newer owner-supplied bundles and CI logs first; do not change defaults, relax
warnings or reintroduce numerical coverage machinery.

## Historical checkpoint: selected shim preflight and Text evidence

The owner supplied `lo6rs-dump-2026-12-09-21-20.gitbundle` with complete
main history at `c1757c7b7dc527b626913786865ae1f580da9844`, including the
owner's formatting and generated API reference commit. The owner pushed
that revision to GitHub CI; its result has not been obtained. Preserve it
and all subsequent commits. The following focused fixes are new:

- `63ffa396`: unknown-class recovery cannot invoke authorization/factory
  callbacks for a base with a selected shim. Also validate a returned native
  placeholder class before installing it, and reject opaque replay through
  shimmed classes. Native unshimmed recovery/replay remains available.
- `29974fe8`: standalone native structural Text definitions check inherited
  shim selections before invoking native factories or selecting a native
  write layout. This API does not implement contextual structural shims.
- `9bae3f16`: supplied Text class-layout evidence must match an exclusive
  shim (including inherited shims) even with advisory comparison enabled.
  An unshimmed mismatch handler can still install a profile and recheck;
  ACCEPT cannot authorize contradictory evidence after installing a shim.
  Missing supplementary evidence remains distinct from conflicting evidence.

All three new regressions failed on their respective starting implementations
and passed after correction. Strict Clang 17 Debug, `-O0 -g0`, optional SDKs
explicitly disabled: eleven selected CTest contracts (0.20 s) pass, including
native compatibility, unknown classes/inference, graph rollback, tree
sections, schema definitions, Text schema configuration, structural Text,
reconstruction factories, Binary authority and contextual editor. Independent
header syntax checks pass for both modified reconstruction helpers. Strict GCC
14.2 Debug focused structural Text, Text schema configuration and reconstruction
factories contracts pass (3/3, 0.05 s). Frozen
fixture hashes 63/63, Python CI tooling 82 passed/2 skipped/29 subtests, public
naming and style synchronization passed. Do not infer fresh ALife round trips
or full regression from the hash check. Pinned formatting, regenerated API
reference, external CI, optional SDKs, sanitizers, installed-consumer and
complete application qualification remain outstanding.

Next: take the first direct structural Binary/Wire dynamic metadata carrier
slice described in [the carrier worklist](supplementary-metadata.md), which
is a proposed decomposition, not a selected wire encoding. Preserve the
current failure guard unless a complete carrier is explicitly available.
Continue contextual synthetic/translated edit and safe compound-merge
qualification, other custom reconstruction paths, geometry bridge retirement,
portable declarations and release qualification. Use fresh owner CI logs
first when supplied. Do not add numerical coverage machinery or change
historical defaults. Prior checkpoint details below are historical.

## Active checkpoint: exclusive contextual class descriptions and editor views

Starting from `fa4a0f2e`, document the clarified multi-game contract first
(`9b8a7237`), require exact selected named descriptions (`1d830dc4`), and
resolve contextual editor fields through the persistence resolver (`a1cfca3c`).
The selected Binary dictionary schema is checked before recovery; named
readers reject additional/missing fields and typed fallback under a selected
profile. Excluded native class aliases cannot enter unknown-class recovery.
The initial implementation is conservative for inheritance (exact flattened
schema when any ancestor has a shim), and refuses retained or dynamic fields
not in the selected description. Identical positional bytes cannot establish
source provenance. Keep the unshimmed application policy unchanged.

`CSession(context)` freezes class selections and the owned asset environment;
`reflected_properties` and `reflected_property` have context overloads.
Direct mappings preserve native checks and history; the historical wire name
is the current editor identifier and display label. Adapter `m_inspect`
provides a read-only value snapshot. Synthetic/translated setters, contextual
labels/controls, and rich-script context dispatch remain open. Native
extension and composite controls are not exposed for shimmed classes.
Nested navigation keeps the context. Wholesale replacement of known native
compounds containing a shimmed embedded class is blocked (including when
its parent has no shim) rather than reset omitted native state; navigation to
applicable leaves is still available. Ordinary native reflection is unchanged.

Verification: strict Clang 17 Debug (-O0 -g0), optional SDKs disabled, warnings
as errors: 11/11 selected regression contracts plus ALife model contract
(12/12 total). Strict GCC 14.2 Debug focused compatibility authority and
contextual editor 2/2. The new selected-profile rejection test failed on the
starting implementation and passed after correction. All 63 historical
fixture SHA-256 hashes unchanged. ALife model contract verifies the 36 frozen
application documents. Python CI tooling 82 passed/2 skipped (29 subtests);
public naming, style synchronization and diff checks passed. Full external
CI, full regression, optional SDKs (including actual GUI backends), installed
package, sanitizers, complete ALife CLI acceptance and pinned clang-format/
Doxygen verification remain outstanding. No warning or assertion relaxation.

Next: extend contextual resolution to remaining custom/opaque reconstruction
paths and qualify synthetic edits/compound merges, preserving native state
and application authority. Resume the supplementary Binary/Wire metadata
carrier design with operation-local typed paths or serialized identity, no
live-object mutation or silent loss; remaining geometry bridge qualification,
portable declarations, source clarity and strict release qualification follow.
Do not add numerical coverage machinery. Preserve historical default bytes,
TDD, independently green commits, and existing warning requirements. Read
[contextual editor guide](../editor-scripting.md#editing-through-a-game-specific-compatibility-context)
and [release plan](../release-plan.md). Previous checkpoint details below are
historical, not current qualification claims.

# LO6RS continuation prompt — 2026-12-09

> **Current direction (December 8, 2026):** The owner approved application-controlled class representation, migration of geometry/color to ordinary reflected objects with preserved default representations, and eventual extraction of the image type into an application example. Direct scalar and initial compound value integration is implemented, including explicit native inline structural bodies. The legacy image implementation now belongs to the ALife application. Follow the [governing migration roadmap](../roadmap.md#owner-approved-class-representation-and-value-class-migration-2026-12-08). Continue clarity alongside features; numerical branch gates and new coverage machinery remain deferred. Older checkpoints below are historical.

Continue LO6RS (The List Oriented Rich Resource Reflection Retention Revision
and Reconstruction System for C++). Use the newest owner-supplied Git bundle
as authoritative; otherwise use `lo6rs-contextual-shims-main.gitbundle`. Verify the
complete bundle, clone `main`, establish exact HEAD and preserve all owner
commits and branches present in the supplied bundle. Do not recreate removed branches. Do not replace the bundle with a GitHub snapshot. If
new CI logs are supplied, restore the strict baseline before implementing
features. The last available starting repair checkpoint was `7d9ebdc`; the
owner confirms all external CI jobs passed for `7d9ebdc`. Later
serialization checkpoints are not externally qualified. Do not confuse local
testing with external qualification.

## Active checkpoint: application-selected compatibility permissions (December 9)

The owner corrected the earlier interpretation: the application is final
input authority, and its choice of mode or narrower explicit policy already
permits the behaviors covered by that policy. Do not invoke a second approval
callback or use it as a veto of a behavior the caller has enabled. LO6RS must
never initiate a mode transition; a ceiling permits the application to
request a transition but grants no recovery permission on its own. The
application may use a parsed-header/active-context hook or explicitly retry
with a new policy after a failed read. A one-shot mismatch approval does not
itself change the mode.

Starting at `27f43823`, `6c8406da` corrects the Binary dictionary path. The
schema callback now runs only for a mechanically reconcilable known-field
omission/reordering not already permitted. Extra-field and typed recovery
remain subject to their existing policies and no longer trigger that callback
just to obtain redundant approval. Explicit `PERMISSIVE` asset mode and the
explicit permissive read entry points now permit known-field reconciliation;
`CContext::m_bAllowBinaryKnownFieldMismatch` is a narrower independent
permission. `IGNORE` alone does not authorize missing known fields. A ceiling
or translated mode alone does not grant discovery. Exact schema contracts,
framing, incompatible native types, resource bounds and validation are not
waived. External version aliases still require evidence that the selected
layout is correct, even in permissive mode; a version number alone is not a
decoder. See [application authority](../asset-contexts.md#application-authority-over-binary-mismatches).

Verification: the updated regression failed against the prior implementation
and passed after the correction. Strict Clang 17 Debug 6/6 selected CTest
contracts (0.22s): Binary compatibility authority, Binary schema validation,
legacy geometry, asset contexts, contextual overrides and Text schema
configuration. Strict GCC 14.2 Debug focused authority 1/1. All 63 frozen
fixture SHA-256 hashes unchanged. Python CI tooling 82 passed/2 skipped;
public type naming, style synchronization and diff checks passed. No warning
or assertion relaxation. Full configured Binary/inline traversal, ALife model
and CLI, full regression, external CI, sanitizers, optional SDKs, installed
package and pinned clang-format/Doxygen remain outstanding for this checkpoint.

Next: resume supplementary Binary/Wire metadata carriers and remaining
geometry bridge qualification. Continue extending the corrected authority
contract across other format/recovery paths. Do not assume every mismatch
has a same-operation policy-change hook: the Binary schema callback currently
provides one-shot approval of known-field discrepancies; the existing
application header hooks or an explicit application retry are the mode-change
seams. No universal automatic relaxation or carrier encoding is implied.

## Previous checkpoint: application-owned image extraction (December 9)

Starting at `74cc2727`, `9b462fdb` replaces the Binary image type inference
with an optional `CBinaryLayoutCapability` in the existing descriptor capability
table. `CCapabilityType` binds `capBinaryTypeLayout() const` returning
`std::optional<CBinaryTypeLayout>`; `CType::binaryTypeLayout()` exposes it to
the erased resolver. An explicit `m_describeType` configuration result takes
precedence; an absent declaration leaves existing built-in inference in charge.
This is trusted codec evidence, not permission to accept incompatible input.
Do not infer an `image-v1` schema from `TypeKind::IMAGE` or a native type.
The old checkpoint fails the new undeclared-image regression; explicit
application-owned evidence and configuration precedence pass.

`eb866f90` moves the original concrete image value, pixel formats, codec and
native descriptor into `examples/alife/model/image.hpp` under namespace
`alife`. The two former public image headers are removed; `lo6rs.hpp` exposes
`byte_buffer.hpp` instead. The existing historical `image-v1` tag, positional
codec, resource limits, validation and rollback are unchanged. ALife preview,
trail and mating-field values now use the application-owned type. The old tag
remains recognized as historical opaque-replay evidence; no new generic opaque
recovery permission is implied. `TypeKind::IMAGE` remains a semantic category.
The example retains a native custom codec for old bytes; a new reflected frame
may instead use the documented ordinary-property/structural examples.

Verification: strict Clang 17 Debug selected CTest 6/6 (0.43s), including
image/bulk, independent reflection, provider allocation-failure rollback,
Binary compatibility authority, historical geometry and ALife model. Strict
GCC 14.2 focused image suite 1/1. All 63 fixture hashes unchanged; 36 ALife
frozen documents round-trip exactly in the default and explicitly selected
historical profiles. Four image-using ALife simulation/scenario/replay sources
pass strict syntax checks. CI tooling 82 passed/2 skipped; public type naming,
style sync, diff check and 238 changed-guide relative file destinations pass.
The broader configured Binary/inline traversal build was interrupted to
prioritize the migration-specific checks; do not claim its fresh qualification.
No warning or assertion relaxation. Full regression, ALife CLI, external CI,
optional SDKs, installed package, sanitizers, pinned clang-format 23.1.1 and
Doxygen 1.18.0 remain outstanding.

Next: continue the explicit legacy geometry isolation, generalized application
mismatch authority and supplementary Binary/Wire metadata carrier work. Keep
actual legacy physical and interaction bindings until qualified replacements
exist. Use an operation-local collector with typed structural paths or serialized
identity; preserve exact information transactionally, refuse ambiguous targets,
never mutate live objects or silently omit metadata. No Binary/Wire carrier
encoding has been selected. The owner must remain final authority for input
acceptance, independent of the library's ability to decode it. Continue portable
declarations, comprehensibility audits and release qualification. Prefer fresh
CI failures when supplied; do not recreate removed branches. Separate reader
research remains out of scope.

## Previous checkpoint: application compatibility authority (December 9)

Starting at `e869d507`, the owner clarified that a compatibility/version
mismatch is a decision for the application, not permission for LO6RS to
accept any interpretable input. `9cc24662` adds two read-context callbacks:
`m_authorizeBinarySchemaMismatch` receives the ordered stored/expected
physical field schemas (including inheritance); `m_authorizeBinaryVersionMismatch`
receives stored/expected external class version evidence. Missing or reordered
known dictionary fields require approval. Existing explicit ignore/preserve and
permissive policies authorize their narrowly supported extra-field or typed
recovery operations. The original implementation also allowed a callback to
veto already permitted recovery; that behavior is superseded by `6c8406da`.
EXACT evolution,
incompatible representations, identity/authorization rules and validation are
not waived. A version alias approval attests the selected physical layout is
appropriate, not that arbitrary input can be converted. Real layout migration
still requires the existing application envelope/profile selection seam. Do
not add fallbacks that bypass rejection. These hooks cover reconcilable known
Binary class schema/version mismatches, not every Text/Wire/value-level or
custom recovery case; audit those separately. See [application authority](../asset-contexts.md#application-authority-over-binary-mismatches).

`5f819c24` moves the old point and color descriptor factories from their
canonical reflected class headers to `legacy_geometry.hpp`, alongside the
polygon view and explicit historical projections. Existing explicit physical
and interaction bindings, legacy encodings and metadata guards remain intact.
ALife still needs those bindings; full bridge retirement is not claimed.

Verification: strict Clang 17 Debug 10/10 selected CTest suites (0.51s),
including configured Binary, new authority, bounded Binary/Wire traversal,
metadata, geometry, property constraints, asset context, contextual overrides
and ALife model contract. GCC 14.2 Debug focused authority suite passed. The
baseline test reproduced unauthorized missing-field acceptance before the fix.
Both accepted and rejected typed recovery, native rollback, staged asset mode
rollback, explicit version alias and matching-schema/profile cases pass.
All 63 historical fixture SHA-256 hashes unchanged; both historical geometry
and ALife byte-exact document tests pass. Python CI tooling 82 passed/2 skipped;
public naming, style configuration sync and Git diff check passed. No warning
or assertion relaxation. Full external CI, full local suite, full ALife CLI,
sanitizers, optional SDKs, installed package, pinned clang-format 23.1.1 and
Doxygen 1.18.0 remain outstanding.

Next: finish the transition toward application-owned image/frame values.
The deprecated image descriptor is still referenced by ALife and by the core
Binary `image-v1` type description. Separate trusted generic physical-schema
evidence from the concrete image type without weakening historical evidence;
then qualify actual ALife consumer replacements and preserve or explicitly
migrate the frozen bytes. Keep explicit historical geometry adapters until
independent generic interaction and physical bindings fully replace their
consumer functions. Apply the owner authority rule to further compatibility
and recovery paths; retain explicit version/profile selection and never infer
application acceptance from mechanical decodability. Continue supplementary
metadata carriers, portable declarations, generalized preservation, clarity
and release qualification. Prefer new CI logs and independently green TDD
increments; separate reader research remains out of scope.

## Previous checkpoint: bounded Binary/Wire traversal (December 9)

Implementation commit `633cd16b` continues the verified `7f1b31a6` dictionary
inline checkpoint. The same opt-in `binaryInlineContext(mode)` now works in
strict direct, tree, forest and ordinary positional/standard streamed table
graph documents for packed Binary, dictionary Binary and byte-oriented Wire.
Exact embedded values alone select length-bounded structural bodies. Root and
indirect definitions retain ordinary reflected bodies and class/identity
framing. Selected bodies cannot carry references; their nested structural
children and the selected object itself are observed by the surrounding
traversal for authorization and address encounters. Tree counts include these
values; graph node counts still count independently addressable nodes. Graph
references to embedded values reject in either encounter order. Dictionary
class schema authorization precedes traversal-local prototype selection.
Caller-supplied identity bindings or observers, nonstandard graph envelopes,
recovery provenance, compatibility/asset contexts and unsupported metadata
remain rejected. Ordinary default documents are unchanged.

Verification: strict Clang 17 Debug CTest 9/9 (0.42s), including bounded
Binary/Wire traversal, graph rollback, tree sections, Text body dispatch,
Binary schema validation, legacy geometry and ALife model contract. Strict
GCC 14.2 Debug focused CTest 1/1 (0.24s). The new traversal regression failed
on the unmodified checkpoint as expected; all selected tests passed after
implementation. Tests cover shared pointer identity and ownership, forest
boundaries, class denial, tree limits, metadata rejection, every truncated
tree/graph prefix, two alias encounter orders and malformed final selected
body after earlier graph nodes form an owning cycle (no leaked nodes).
All 63 historical fixture SHA-256 hashes unchanged. CI tooling: 82 passed,
two skips; public naming/style synchronization and Git diff check passed.
No warnings or assertions relaxed. Full external CI, full regression suite,
full ALife CLI, sanitizers, optional SDKs, installed package, pinned
clang-format 23.1.1 and Doxygen 1.18.0 remain outstanding.

Next: qualify retirement of transitional geometry bridges and extraction of
the deprecated image implementation into an application example. Preserve
explicit historical descriptors and default physical field/interaction
bindings until the consumer contract and all frozen documents demonstrate
safe replacements. Audit actual usages and metadata refusal; avoid blind
removal or unrelated renames. Follow with explicit supplementary metadata
carriers, portable declarations, generalized preservation, comprehensibility
and release qualification. Custom envelopes, reference-bearing structural
records, automatic selection of independently addressable definitions and
additional physical description components remain separate open work; do not
claim those are implemented. Prioritize fresh external CI failures. Continue
TDD and independently green commits; the separate reader is out of scope.
See [named serialization](../named-serialization.md#embedded-selection-in-trees-forests-and-table-graphs).

## Previous checkpoint: dictionary Binary embedded bodies (December 9)

Starting at `f607bac2`, `71e49e72` introduces stable optional physical
record descriptions and `2d078dd7` enables strict dictionary Binary direct
selection. The prior packed Binary and byte-oriented Wire scopes are unchanged.
See [named serialization](../named-serialization.md#opt-in-bounded-binary-and-wire-embedded-bodies).

- `CStreamRecordValue<T>` may describe its standalone physical representation.
  Native Binary/Wire scalar adapters, ordered positional/counted record
  framing, exact reflected nested records, and recognized counted collection
  codecs provide descriptions automatically. Arbitrary trusted callbacks may
  declare an exact `CBinaryTypeLayout`; undescribed fields make the whole
  record ineligible. Text, suffix, derived and other unqualified codecs are
  not automatically described.
- Selected embedded objects in eligible dictionary Binary direct documents
  use `bounded-record` in the containing class schema, with exact class,
  uint32-le byte boundary, and recursive record/field/codec shape. This is
  schema evidence, not an executable portable declaration. The selected body
  remains standalone (no nested dictionary or document header); surrounding
  ordinary fields and schema metadata use the shared outer dictionaries.
- The operation caches physical descriptions per exact class identity.
  Application overrides precede default-class prototypes. Each actual
  selection must match the cached shape; a value-dependent selector is
  rejected unless an exact override removes the dependence. Empty native
  collections and absent optionals retain declared element evidence. Class
  prototype construction is trusted, and a class lacking a factory requires
  an exact application override.
- Only embedded-schema, length-framed, standard sectioned Binary profiles
  are eligible. External dictionaries, custom type descriptions, custom
  components/extra sections, unknown recovery, asset/compatibility profiles,
  graph/tree/forest traversal and external identities still reject. Existing
  historical defaults, fixed-body metadata refusal and ordinary replacement
  semantics remain unchanged.

Fresh qualification: strict Clang 17 Debug selected CTest 12/12, including
Binary schema validation, standalone record layout/header probes, nested
Binary/Wire/Text dispatch, metadata, property constraints, historical geometry
and the ALife model contract (36 frozen document round trips). The first ten
suites ran in 0.28 s; the two additional suites in 0.05 s. Strict GCC 14.2
Debug focused CMake/CTest passed (1/1, 0.07 s). All 63 frozen geometry/ALife
fixture hashes unchanged. Python CI tooling 82 passed, two environment skips;
public type naming, style synchronization and 137 relative documentation
file link destinations passed. The new dictionary regression failed before
the integration as expected. No compiler warnings or assertions were relaxed.
Full external CI, full local suite, full ALife CLI, optional SDKs, sanitizers,
installed-package testing and pinned clang-format 23.1.1/Doxygen 1.18.0
remain outstanding; the pinned tools are not installed here.

Next qualify Binary/Wire tree and graph traversal and identity/ownership
integration in separate green increments. In particular, a selected definite
embedded body must not bypass traversal discovery, class checks, reference
fixups or shared ownership; selected standalone record codecs do not currently
carry reference identities. Maintain framing, dictionaries, transactional
publication and resource limits. Start with a proven narrow value-only shape
and test malformed extents, indirect identity, aliases, ownership and rollback.
Expand physical descriptions to other qualified components as needed. Then
continue transitional geometry bridge retirement, deprecated image extraction,
supplementary metadata carriers, portable declarations, comprehensibility and
release qualification as agreed. Prioritize any fresh external CI failures.
Keep defaults unchanged, no red commits, no unrelated renames, no new numerical
coverage machinery. The separate reader application remains out of scope.

## Previous checkpoint: bounded Binary/Wire embedded bodies (December 9)

Starting from `45295df4`, implementation commit `311a092e` adds strict,
opt-in `CSerializationRegistry::binaryInlineContext(mode)` for definite
native embedded object values in ordinary direct documents. See
[named serialization](../named-serialization.md#opt-in-bounded-binary-and-wire-embedded-bodies).

- Bare positional Binary and byte-oriented Wire use an immutable registry
  snapshot, with exact application override precedence and virtual class
  defaults. An ordinary selection preserves ordinary reflected fields; a
  structural selection uses its exact record layout. The root document
  plan and historical defaults are unchanged.
- A selected body is staged and byte-length prefixed using native uint32
  (little endian for Binary, canonical varuint for Wire). The enclosing
  bounded transport, blob/graph byte budgets, collection/depth limits and
  ordinary staged publication remain authoritative. No independent document
  envelope, automatic retry or guessed physical format. The reader and
  writer must select the same layout independently of unread values.
- Selected records use their own explicit codecs. Ordinary surrounding
  fields retain the configured operation services; a custom fixed-integer
  Wire test proves the distinction. Explicit structural child layouts
  retain their own binding rather than receiving an extra automatic frame.
- Dictionary Binary, bit-framed Wire, graph/tree, compatibility profiles,
  asset contexts, recovery and external identities reject this policy.
  Fixed structural bodies refuse unrepresented source metadata. Ordinary
  replacement semantics remain unchanged; no supplementary metadata
  carrier has been designed or selected.

Verification: strict Clang 17 Debug selected CTest 9/9 (0.23 s), including
new inline selection, Text bodies, serialization modes/dispatch, stream
profiles, metadata coverage, property constraints, legacy geometry and
context contracts. Strict GCC 14.2 Debug focused CMake/CTest 1/1 (0.04 s),
including linked providers and a standalone header probe. The negative
control failed as expected with selected write dispatch temporarily disabled;
no red commit was made. All 63 historical fixture hashes unchanged. Python
CI tooling 82 passed, two environment-dependent skips. Public type naming
and style synchronization audits passed. Independent strict Clang ALife model contract passed (1/1, 0.04 s), including
the 36 frozen ALife document round trips.
No compiler-warning requirements or assertions were relaxed. Full external
CI, complete local regression, full ALife CLI, optional SDKs, installed
package, sanitizers, pinned clang-format 23.1.1 and Doxygen 1.18.0/reference
regeneration remain outstanding. The two pinned tools are unavailable here.

Next, prioritize any fresh CI failures. Design dictionary Binary schema
representation for selected embedded bodies before enabling selection in
that format: class/schema evidence must describe the actual encoded body,
shared dictionaries must remain operation-local, and no independently
serialized document envelope should be spliced into a field. Qualify
Binary/Wire tree/graph traversal, indirect identity and ownership, bounds,
reference fixups and rollback before enabling those contexts. Keep default
bytes and explicit historical profiles unchanged. Then continue bridge
retirement, deprecated image extraction, supplementary metadata design,
portable declarations and release qualification as agreed. Do not introduce
unrelated naming changes or new numerical coverage machinery.

## Previous checkpoint: canonical ALife geometry and independent bindings (December 9)

Starting from `84c37e15`, the ordinary property model now separates native
semantic identity, validation, physical encoding and interaction presentation.

- `f46ce400`: independent physical field descriptor (`fieldType`,
  `LO6RS_PROPERTY_FIELD_TYPE`). Explicit same-storage binding preserves the
  default physical schema, including dictionaries; explicit compatibility
  layouts remain independent. Do not guess a contextual recovery codec for a
  separately bound physical field.
- `fad579df`: independent checked interaction descriptor (`interactionType`,
  `LO6RS_PROPERTY_INTERACTION_TYPE`). Editor indexed paths and script values
  use the presentation descriptor; native snapshots, validation and rollback
  retain the semantic descriptor. Constrained embedded-child navigation is
  read-only where borrowing would bypass the enclosing property checks.
- `2a618b4f`: ALife polygons, colors and optional waypoint use canonical
  reflected geometry descriptors. Independent historical physical and
  interaction bindings preserve the default document bytes, explicit legacy
  profiles, indexed editing, scripting arrays, and distinct 0–63/0–64 bounds.
  See [legacy geometry](../legacy-geometry.md) and [semantic types](../semantic-types.md).

Strict Clang 17 Debug selected CTest 10/10 passed (0.22 s): legacy geometry,
property constraints, editor, scripting, compatibility, asset contexts,
contextual overrides, editor collections, editor transactions and actual
ALife model contract. Strict simulation translation-unit syntax check passed.
All 63 frozen fixture hashes match; all 36 ALife historical documents round
trip with unchanged default and explicit legacy profile bytes. Python tooling
114 passed, two environment-dependent skips; naming and style-sync audits
passed. An exploratory GCC 14.2 focused compilation reached linking but the
standalone command omitted the allocator and metadata provider translation
units; this is not a passing GCC qualification. No warnings or assertions
were relaxed. Full current regression, external CI, full ALife CLI acceptance,
optional SDKs, installed package, sanitizers, pinned clang-format 23.1.1 and
Doxygen 1.18.0/reference regeneration remain outstanding.

Next, prioritize new external CI failures if provided; otherwise integrate
automatic nested Binary/Wire class representation selection in bounded field
payloads, with strict framing, dictionary/identity/reference ownership and
rollback tests. Retain historical defaults and explicit compatibility profiles.
Retire transitional adapters only after replacements qualify, extract the
deprecated image implementation, then continue supplementary metadata and
portable declaration work, followed by release qualification. Native
constraints and these descriptor bindings are not yet a portable declaration
of application behavior. Do not silently erase metadata or widen bounds.

## Previous checkpoint: native property constraints and rollback (December 9)

Starting from `3f12ab5c`, this increment separates executable-local native
property validation from reusable semantic and physical descriptors.

- `6296115a`: `CClassInfo::addPropertyConstraint<T>()` and
  `LO6RS_PROPERTY_CONSTRAINT` register pure native-value validators for own
  writable native properties. Checked assignment, reflected reads/writes,
  scripting and structural record operations enforce them without changing
  wire schemas. See [semantic types](../semantic-types.md).
- `021f60a3`: failed editor operations restore exact prior native snapshots
  even when the prior value violates a constraint; explicit undo/redo remain
  checked edits. Red regression reproduced the original rollback failure.
- `3574ee16`: ALife vertices and waypoint use independent 0–63 bounds;
  preview boundary uses 0–64. These constraints do not reject geometry
  metadata merely because a historical layout cannot carry it.

Strict Clang 17 Debug (`-O0 -g0`) selected CTest 8/8 passed, including the
actual ALife model and historical document contracts, legacy geometry,
property constraints, editor, editor transactions, editor collections,
compatibility and scripting. Strict GCC 14.2 focused property-constraint
suite passed. Python tooling: 114 passes and two environment-dependent
skips across 116 cases; public type-name and style-sync audits passed.
All 63 frozen historical fixture hashes remain unchanged. No warnings or
assertions were relaxed. Full current regression, external CI, pinned
clang-format 23.1.1 and Doxygen 1.18.0 (including reference regeneration),
sanitisers, optional SDK and installed-package qualification remain open.

Constraints are executable-local, not portable schema declarations. Raw
native writes and arbitrary native methods are not automatically intercepted;
independent borrowed-child edits and custom codecs require their own checks.
Retain the transitional default descriptors until independent indexed
presentation and physical default field bindings are qualified. Then proceed
with nested Binary/Wire integration and the previous roadmap. Prioritize new
external CI failures ahead of features. Do not silently change historical
bytes, remove metadata, or widen ALife bounds.

## Previous checkpoint: ALife geometry migration and collection replacement (December 9)

The prior working environment was reset before the final bundle was delivered.
Recovered the complete `4eda1436` checkpoint from the file library and rebuilt
its interrupted increment. The reconstructed commits have new identities;
all existing history at the recovered checkpoint is preserved.

- `34f748e1`: regenerate and freeze 36 actual pre-migration ALife documents
  from `4eda1436648a975bd18b4626b43ce8748ad9b043` (two identical generator runs,
  SHA-256, three classes, four formats, direct/tree/graph).
- `f8236ab2`: `legacy_polygon_type()` exposes the old indexed schema and
  bounds while storing an ordinary reflected `CPolygon<T>`.
- `27a3d1bb`: migrate `CFertilityZone` and `CTerrainPreview` polygon storage;
  existing model contract and all frozen direct/tree/graph documents pass.
- `01baf154`: add explicit `legacy_geometry` profiles to fertility, preview,
  ecological classes; exact-byte reconstruction and existing indexed editor
  operations, insertion, undo and distinct coordinate bounds pass.
- `998030f6`: `CType::requireReadReplacement()` composes through native and
  LO6RS value collections; reject replacing metadata-bearing legacy values,
  including empty incoming optionals, without confusing metadata refusal
  with ordinary validation of old coordinates. Red test reproduced the
  original silent replacement; Clang and GCC focused suites pass.

The existing default saved bytes and indexed editor presentation remain.
Actual polygon storage is reflected, but the default property descriptors
are still transitional. Historical compatibility is explicit and portable
through existing descriptor/profile mechanisms; no implicit fallback or
new format promotion. See [legacy geometry](../legacy-geometry.md).

Fresh qualification in the recovered workspace: strict Clang 17 selected
CTest 15/15 (0.47 s), including full configured Binary regression, native ALife
model and simulation contracts, native and LO6RS collections, editor,
compatibility, nested Text and two compiled examples. Strict GCC 14.2 focused
legacy geometry suite passed. All four changed ALife CLI/scenario/test source
files passed strict syntax checks. Naming/style/reference tooling 27/27,
public type-name audit, independent header probes and both historical fixture
SHA-256 manifests (63 files) passed. Debug is `-O0 -g0`, with warnings and
assertions unchanged. Full external CI, the complete ALife CLI acceptance
suite, sanitizers, optional SDKs, installed-package qualification and pinned
clang-format/Doxygen remain outstanding. The original interrupted build logs
and unexported commit identities were not recovered; these are newly run tests.

Next prioritize separating modern semantic constraints from indexed editor
presentation and historical physical field descriptors. Migrate canonical
ALife property descriptors only after bounds, undo, scripting and historical
profile acceptance are demonstrated. Complete nested packed Binary/Wire
integration without breaking dictionary schema or identity services; do not
insert independent document envelopes or silently change existing defaults.
Then retire transitional geometry views, extract the deprecated image example,
and qualify an explicit supplementary metadata carrier and portable declarations.
Keep the separate reader and numerical coverage machinery out of scope.

## Previous checkpoint: frozen legacy geometry acceptance (December 9)

Starting at `a8a1dbaf`, the owner prioritized legacy deserialization before
bridge retirement. Five feature commits are present:

- `1762cfdc`: freeze twelve complete historical documents using the actual
  pre-migration revision `de1906cd13f84941720ca3b82eb2dd3eca61ddab`.
- `7d080adc`: `legacy_geometry_field()` projects old descriptors into
  ordinary registered modern geometry members via explicit compatibility
  profiles, including optional/vector wrappers. Modern semantic types are
  not replaced by legacy array descriptors. Direct fixtures round-trip.
- `5e343be3`: owning trees and single-root graph fixtures reconstruct modern
  factory classes through profile-local historical aliases.
- `4a5d18c1`: unsupported nested dynamic/retained metadata rejects on write
  and read replacement; rollback, empty collections and explicit modern
  upgrades pass.
- `e6700ee0`: add fifteen independent old body fixtures and read them using
  generic reflected structural layouts, including different point bounds
  for different enclosing shapes; independent header probe.

The [legacy geometry guide](../legacy-geometry.md) documents both paths.
`tests/fixtures/legacy-geometry` contains 27 frozen synthetic historical
LO6RS fixtures, producer source, provenance and SHA-256 checks. All reproduce
exactly against the old revision. Complete Text, packed Binary, Wire and
dictionary Binary direct/tree/graph fixtures and individual Text/packed
Binary/Wire bodies reconstruct all five modern geometry classes. All direct
and individual-body truncation prefixes, class/profile mismatch, negative
coordinate bounds, metadata refusal and exact re-encoding are tested.
The old native descriptor supplies the full document's historical schema
and constraints, not new automatic Binary/Wire dispatch. Structural layout
acceptance is independent of the legacy field adapter. The adapter requires a
registered writable native member and applies historical constraints only in
the selected profile; qualify modern editor/property-specific constraints
before changing actual ALife declarations. Native Text class selection and
compatibility profiles currently require separate operations. No implicit
fallback or format promotion. No commercial assets examined.

Strict Clang 17 selected CTest 35/35 (0.49 s), including nine compiled
examples; strict GCC 14.2 expanded legacy geometry suite, independent header
probe, public type-name audit and naming/style/reference tooling 27/27.
Local build Debug `-O0 -g0`, strict warnings retained. A test assumption about
Text trailing whitespace and a test macro naming issue were corrected; the
structural test needed dependent-template qualifiers. No full external CI,
full configured Binary regression rebuild, ALife simulation, sanitizer,
optional SDK, installed-package or pinned formatter/Doxygen qualification.

Next: qualify actual ALife color/point/polygon property constraints, modern
native schemas and old profile selection without changing historical file
bytes or editing capabilities. Continue automatic nested Binary/Wire
integration with fixture-driven assertions for physical/schema contracts,
identity and transactions; then retire transitional descriptors only where
qualified. Preserve old native descriptors as selectable historical knowledge,
not as a second modern semantic system. Continue deprecated image extraction,
explicit supplementary carriers, portable declarations and architecture audit
per roadmap. Work in roughly six independently green commits; no numerical
coverage machinery and no separate reader application work.

## Previous checkpoint: opt-in nested native Text bodies (December 9)

Starting at `4c865e40`, five independently tested feature commits establish
class-specific body selection inside ordinary native Text documents:

- `8891a5ee`: transactional consecutive framed structural body reads; caller
  extent validation runs before property publication.
- `79452536`: `CSerializationRegistry::textDocumentContext()` owns a registry
  snapshot; ordinary direct reflected bodies and nested values use exact
  registered or virtual class selection.
- `1083e3a3`: integrate owning trees, optional exact embedded names,
  required new-object headers, class authorization, alias rejection and limits.
- `3ca02a15`: capture balanced selected bodies and optional suffixes in native
  inline graph discovery, retaining factory preflight and shared identities.
- `e16c523a`: qualify ordinary fixed/variable lists, optional values, maps,
  polygon vertices, ordinary dynamic reference edges, nonseekable/extent
  boundaries and inherited indentation. Reject an exhausted open-ended budget
  that cannot establish absence of the optional suffix.

Use the ordinary document plan from `registry.lookup(mode)` and the context
from `registry.textDocumentContext(mode)` on both sides. Default document
bytes remain unchanged without opt-in. Direct structural plans remain direct
only; an independent whole-document selection cannot replace a body. Explicit
structural children keep their own prepared layouts. The initial integration
requires strict native Text and rejects recovery, retained generic data, asset
contexts, external identity services, compatibility translations and custom
lexical profiles. Selected structural dynamic suffixes are value-only and
cannot encode object/resource/list identities; ordinary reflected dynamic
references still use ordinary traversal. Shared graph identities remain
addressable, embedded values do not become reference targets, and trees
reject aliases. See the [compiled document example](../named-serialization.md#opt-in-nested-text-document-bodies).

Final qualification: strict Clang 17 Debug `-O0 -g0` selected CTest 32/32
(0.28 s), including eight compiled examples and graph preflight, rollback,
merge, limits, tree sections and legacy geometry/collection regressions.
GCC 14.2 focused nested Text regression passed with strict warnings. Header
isolation probes passed; the wider rebuild caught and corrected an unwanted
reflection dependency in the dispatch header. The standalone example needed
its allocator and metadata provider declarations; corrected and rerun.
Public type-name audit, naming/style/reference tool tests (27/27) and 8,888
relative documentation file destinations passed. The initial tree-section
fixture incorrectly repeated an embedded identity and was corrected to use
an independent root. Full external CI, full ALife, optional SDKs, sanitizers,
installed-package requalification, and pinned clang-format 23.1.1/Doxygen
1.18.0 remain outstanding. No strict warnings, assertions or coverage policy
were relaxed.

Next stabilize the current external CI baseline if logs are supplied. Qualify
remaining Binary/Wire selection with explicit compatible framing, dictionary,
identity and ownership services before retiring geometry bridges; do not
silently replace historical layouts. Continue the deprecated image extraction,
supplementary Binary/Wire metadata design, portable declarations, Type suffix
audit and release qualification in independently green increments. Keep the
separate reader project out of scope and avoid new numerical coverage machinery.

## Previous checkpoint: native maps and reflected polygons (December 9)

Starting at `4f875a15`, five green feature/test commits implement the next
collection and geometry milestones:

- `07ae0fd5`: separate `CVirtualMap` and provider-backed ordered `CMap<K,V>`;
  unique typed keys, independent semantic descriptors, staged validated edits.
- `bebd2695`: `CMapType` / `map_value_type()` delegate to native associative
  descriptors; existing reflected properties, pair-sequence codecs and editor
  operations apply without a second map serializer.
- `f39040d8`: mapped embedded/owned object traversal, shared identity and
  dynamic properties qualified in ordinary native and configured graphs;
  scripting, duplicate key and native codec tests, public header probes and
  compiled map guide.
- `bcbb69bb`: structural `inlineList<T>`, `inlineTextList<T>` and complete
  `textListBody<T>` for `CVariableList<T>` with exact `object_type<T>()`
  elements. Private list reconstruction, child metadata checks, independent
  Text identity/suffix and context/index bounds. Whole Text list bodies are
  exclusive primary bodies; no preceding/following physical fields or framing.
- `633e45e8`: reflected `CPolygon<T>` with `CVariableList<CPoint<T>>`, compact
  defaults matching undecorated native polygon bodies and caller-selected
  point layouts. Text preserves root and vertex dynamic properties. Fixed
  Binary/Wire reject unrepresented metadata; explicit ordinary reflection
  remains available. Class is final like the initial other geometry classes.

See [native maps](../collections.md#native-lo6rs-maps),
[positional structural lists](../record-layouts.md#compose-positional-reflected-lists)
and [reflected polygons](../semantic-types.md#reflected-polygons). Native
containers and legacy ALife polygon fields are unchanged. No new hash or
insertion-ordered wrapper, custom structural map grammar, arbitrary fixed-list
structural binding or exact portable wrapper-storage reconstruction yet.

The final local strict Clang 17 selected regression passed 21/21 (0.14 s),
including seven compiled documentation examples and new independent header
probes. GCC 14.2 passed all three new suites with configured fatal warnings,
plus the independent installed-package map/polygon consumer. Naming/style/
reference tool tests 27/27 and public type-name audit passed. An initial
expanded compilation timed out; the resumed build and final selection passed.
Debug remains `-O0 -g0`; warnings and assertions were not relaxed. Full
external CI, sanitizer, full ALife, optional SDKs, pinned formatter and
Doxygen qualification remain outstanding.

Prioritize ordinary nested class representation selection and stable consumer
migration next. Preserve exact embedded versus new factory-dispatched class
identity, existing graph/shared ownership and reference/null/identity services,
configured dictionary and lexical framing, transaction and metadata contracts.
Never silently switch to a different representation or invent historical
extensions. Continue deprecated image extraction, Binary/Wire supplementary
metadata design, broader preservation/portable declarations, Type suffix audit
and independent qualification according to the roadmap. Do not modify the
separate reader application or resume numerical coverage machinery. Keep roughly
six independently green commits per increment with tests, docs, a complete
verified Git bundle and compact continuation. Prefer stability and actual
consumer acceptance to unrelated refactoring.

## Previous checkpoint: specialized Text bodies and identity (December 9)

Starting at `2a9f2c5c`, the owner clarified `CLine((-3, 4) - (1, -2))`,
optional typed metadata such as `+ { "Label" = string("..."); }`, and the
semantic distinction between definite embedded values and new polymorphic
object definitions. Five feature/test commits through `b84c5c5a` implement:

- `7fbb45bb`: native punctuation framing `textDelimitedFields(open, close,
  separator)` with scoped numeric/Boolean token boundaries and reserved `+`.
- `24fb2715`: `TextDynamicValueSyntax::TYPE_CALL`, bare/quoted tag names,
  optional suffix after any supported framed native Text body.
- `a0d5e298`: `CTextKnownClassName`, explicit exact embedded Text names and
  bounded known-object envelope APIs. Writer may omit names; reader checks
  canonical class or explicitly configured exact-context alias if present.
- `f2c928da`: standalone `encode_text_definition` / `read_text_definition`
  require canonical class names; resolve visible class, compatible base,
  public factory and authorization before construction. Select structural
  body independently and publish only after complete read. No implicit aliases
  for factory dispatch; actual template names are quoted.
- `b84c5c5a`: `asTextValue<T>()` and `inlineTextObjects<T>()` for native vector
  elements with independent optional exact-name checks and suffixes.

See the [compiled specialized line example](../record-layouts.md#punctuation-delimited-text-bodies-and-object-identification).
No geometry-specific parser, new default, persistent identity change, or
Binary/Wire representation change. Ordinary reflected Text dynamic section
still uses its existing syntax. The new definition API is standalone, not
ordinary tree/graph traversal; class aliases for factory dispatch would need
an explicit unambiguous format vocabulary. Nulls/shared references/identity
remain separate envelopes. Configured grammar, arbitrary codec boundary proof,
portable declarations and LO6RS-native list structural binding remain open.

Verification: strict Clang 17 selected CTest 14/14 (0.11 s), including the
new structural Text object suite and four compiled examples; strict GCC 14.2
structural Text suite passed with configured fatal warnings. Independent
header probes, naming/style/reference tooling tests 27/27 and public type-name
audit passed. The standalone GCC harness initially omitted the metadata
provider; corrected linking passed. Local Debug remains `-O0 -g0` with
assertions enabled and warnings unchanged. External CI, sanitizer, installed
package, optional SDKs, pinned formatter and Doxygen remain unqualified.

Next: native `CVirtualMap`/`CMap` (reuse native associative reflection), then
positional-list structural binding and reflected polygon, followed by general
nested class-policy selection with identity/lexical/transaction services and
bridge retirement. Preserve the owner's metadata retention requirement.
Binary/Wire supplementary metadata remains a design milestone, not a chosen
encoding: operation-local collector, stable typed path/serialized identity,
explicit supporting carrier, transactional reconstruction, no mutation of live
objects. Continue image extraction and Type suffix audit as agreed. Do not
change ordinary/default Text bytes without an explicit migration decision;
keep existing selectable alternatives. Work in roughly six green commits,
full verified bundle plus compact continuation, no numerical coverage machinery
or separate-reader changes.

## Previous checkpoint: optional typed Text dynamic extension (December 9)

The completed unified-list bundle was recovered from the file library at
`a4912207`; its geometry ancestry, two list commits and clean clone were
verified. The owner requested roughly six independently green commits per
increment, with complete Git history and a compact continuation prompt.

This increment adds `CStreamRecordLayout::suffix()` after the primary record
boundary (`9928293`), `CTextDynamicExtension` (`464739c`), and
`CReflectedRecordLayout::textDynamicExtension()` (`379d4e0`). Its actual
component contributes `TAGGED_VOCABULARY` to metadata coverage and the
bounded transaction stages both native fields and the dynamic property bag.
The native Text sequence grammar reserves `+` after the complete value;
`+ { "name" = "tag" value; }` is omitted for an empty bag. The reader uses
registered dynamic CTypes, rejects malformed/colliding names, tags, values and
limits, and consumes no following non-whitespace delimiter. Absence means
an empty bag on complete replacement. No fallback or generic retained-data
support is introduced. Fixed layouts lacking the component still reject.

`f9cac96` enables the extension for default Text color, point, line and
rectangle bodies; `4a28ab0` adds nonseekable consecutive-body and managed
setter rollback qualification. Undecorated Text and existing Binary/Wire
bytes remain unchanged. Binary/Wire compact bodies still reject decorated
values. Explicit nested Text point bodies retain their own metadata; ordinary
nested document dispatch, legacy component bridges and configurable lexical
services do not yet use this extension. See [the guide](../record-layouts.md#optional-text-dynamic-property-extension).

Strict Clang 17 selected CTest 12/12 passed (0.09 s), including recovered
virtual lists, geometry, metadata, dispatch, stream/reflected records and
three published examples; GCC 14.2 expanded extension suite passed under the
configured fatal-warning flags. Naming/style/reference tooling tests 27/27
and public type-name audit passed. The local Debug configuration suppressed
debug symbols (`-O0 -g0`) after a build timeout, without disabling assertions
or relaxing warnings. Full external CI, optional SDKs, installed-package,
sanitizers, pinned formatter and Doxygen generation remain unqualified.

Next: implement `CVirtualMap`/`CMap` reusing existing native associative
capabilities; then reflected polygon and positional-list structural binding.
Continue automatic ordinary nested class policy and retirement of legacy
bridges. The owner also proposed a Binary/Wire supplementary carrier: design
serialization-local collection of missing child metadata, structural paths or
serialized identity, explicit ancestor/document/buffer storage, and one
reconstruction transaction. Never mutate live enclosing objects or introduce
implicit fallback. No specific Binary/Wire encoding is approved/implemented.
Portable declarations, full collection/editor/script qualification and image
extraction remain in the governing roadmap. Do not restart numerical code
coverage or work on the separate reader application. Keep commits small,
green and bounded, with a clone-verified complete bundle each increment.

## Previous checkpoint: unified list interface (December 9)

Feature commit `4afd4ee` builds on `eeba163`. `CVirtualList` exposes common
live enumeration, element descriptor/access, positional versus stable-slot
identity, fixed extent, replacement and structural edit capabilities without
names or global registration. Keep `CListBase` as its named specialization;
existing `CList`, resource lists and registry/master views use the common
interface while retaining their original contracts. Resource IDs are not
positions and generic access does not load or retain payloads.

`CFixedList<T,N>` and `CVariableList<T>` are aliases of `CPositionalList`
using standard arrays and provider-backed vectors. `fixed_list_type()` and
`variable_list_type()` reuse the existing native descriptors, including
validation, element capabilities, assignment and resource-reference traversal.
Element descriptor compatibility is checked. Default native codecs reject
non-default descriptor writes; use the explicit property descriptor. Existing
native storage and physical formats remain unchanged. Initial lists require
copyable/assignable elements and addressable variable elements. Structural
edits stage replacement storage. New list properties work in ordinary reflected
documents; a list of reflected points preserves tagged dynamic metadata in
ordinary traversal. This is not automatic nested class-specific selection or
portable reconstruction of the exact list wrapper storage. See [collections](../collections.md).

Strict Clang 17 selected 9/9 CTest invocations passed (0.06 s), including
existing list editing, resource collections/retention, narrow resource list,
class catalog, associative, new virtual-list tests and compiled guide.
Strict GCC 14.2 expanded regression and independent installed-package guide
and header probe passed. Naming/style/reference unit tests 27/27 passed.
Full external CI, optional SDKs, sanitizer tests and pinned formatting/fresh
Doxygen reference generation remain outstanding. No default format, dependency,
coverage machinery or warning policy changed.

Next: implement `CVirtualMap` and `CMap`, reusing native associative
capabilities and preserving explicit key/value semantics; then reflected
polygon with a positional point list. Extend ordered structural binding and
ordinary nested dispatch where the migrations require it. Broaden list
ownership and nonassignable-element support, portable storage reconstruction,
editor/script qualification, naming corrections and image extraction in
bounded follow-ups. Do not revisit numerical coverage machinery; the separate
reader application remains out of scope.

## Previous checkpoint: reflected points and compound geometry (December 9)

Feature commit `1e76d05` starts from `9d44865` and adds `CPoint<T>`,
`CLine<T>` and `CRectangle<T>` as ordinary reflected CObjects. Stable class
names use explicitly named fixed-width coordinate types (and float/double);
register needed template specializations with `GetStaticClassInfo()` before
reading a document naming them. Lines/rectangles contain actual points via
`object_type<CPoint<T>>()`, and their compact default sequence bodies resolve
endpoint layouts through the caller's registry. A full document plan is not
an inline body and rejects; no fallback. Prepared parent snapshots do not
change when registry overrides change. The fixed-body metadata guard rejects
unrepresented root or endpoint properties. Explicit ordinary reflection can
retain tagged dynamic values. The new classes are final. Equality compares
coordinates rather than complete object metadata.

Native `CPoint2<T>`, `CLine2<T>`, `CRect<T>` and native polygon storage remain
available. `legacy_point_type()` is a transitional array-shaped descriptor
for reflected points, preserving property-specific coordinate constraints and
wire bodies, not a dispatch point. ALife's optional waypoint now uses
`CPoint<int>` through this bridge. Preserve full replacement semantics of
ordinary collection reads; do not claim recursive existing-target metadata
retention for every legacy container. Ordinary nested policy dispatch,
geometry storage overhead/presentation and other consumer migrations still
need qualification. The [semantic types guide](../semantic-types.md#reflected-points-lines-and-rectangles)
contains a compiled alternate endpoint example.

Local strict Clang 17: selected geometry, ALife independent model contract,
and compiled example pass 3/3 (0.04 s). GCC 14.2 expanded geometry suite and
independent installed-package example/repeated-header probe pass. Changed
ALife ecology scenario/test and steering source files compile. New tests
cover integer and double point bodies, legacy constraints/defaults, direct
registry override, overflow and truncation, metadata rejection and explicit
full reflection, line/rectangle exact bodies and nested override snapshots.
Naming/style/reference tooling tests 27/27 and public type-name audit pass.
No default format, warning policy, dependency or numerical coverage change.
Full external CI, SDKs, full ALife simulation, other coordinate specializations,
sanitizer runs, and pinned formatting/generated API reference remain open.

Next main milestone: introduce `CVirtualList` with fixed/variable/native
list capabilities while retaining resource catalog index/name/retention
contracts. Then establish `CVirtualMap`/`CMap`, migrate polygons and continue
ordinary nested class selection. Preserve existing native container adapters.
Continue retiring transitional descriptors and image dependencies, and enforce
object metadata coverage on every new structural path. Review the Type suffix
convention without unnecessarily renaming persistent identities. The separate
reader application remains out of scope; do not resume numerical coverage
machinery or use speculative refactoring as a barrier to actual migration.

## Previous checkpoint: object-body preservation contracts (December 9)

The owner explicitly rejected automatic fallback: the selected composition
must retain dynamic properties or fail when the object contains them. Feature
commit `3408616` adds `serialization/metadata_coverage.hpp` and
`metadataCoverage()` to the fixed reflected record and prepared document
interfaces. The actual body mechanism determines the result: fixed fields
have no open metadata section; ordinary traversal uses tagged dynamic
entries requiring the authoritative registered vocabulary. The shared
fixed-body guard covers compact CColor, arbitrary reflected fixed layouts,
explicit inline objects and collections, and the legacy component descriptor.
Ordinary reflected emission checks registered dynamic descriptor identity.
Retained generic replay is separately reported as conditional on compatible
provenance; existing context and evidence validation remains authoritative.
Coverage is per body, not a proof of graph-wide or arbitrary codec fidelity.
No implicit fallback, format change or new numerical coverage machinery.

The final strict Clang 17 selection passed 7/7 (0.04 s): metadata coverage,
named modes, dispatch, reflected record layouts, geometric values, dynamic
properties, and the actual published reflected-color example. Strict GCC
14.2 compiled and ran the expanded metadata suite with the project's fatal
warning options. New regressions cover default and application compact
rejection, typed round-trips via explicit ordinary policy, unknown dynamic
tags, packed Binary, nested bodies and ordinary trees/graphs, retained data,
legacy read refusal and no partial tree/graph publication. Independent and
repeated inclusion of the new header passed via CTest target compilation.
Naming/style/reference tool tests 27/27 and the public type-name audit passed;
modified documentation file links checked. No sanitizer, complete external
CI, installed-package or SDK qualification was run in this increment. Pinned
formatter and Doxygen remain unavailable.

Continue actual point/line/rectangle migrations, CVirtualList and CVirtualMap
consolidation, polygon migration and ordinary nested class selection as
previously agreed. Each new fixed body must use the preservation contract;
add capability analysis as new structural components gain dynamic/retained
metadata support. Portable layout declarations, explicitly configured
alternatives, supplementary buffers, and analysis of arbitrary callbacks are
not implemented. The reader must never guess a different grammar after a
failure. Separate reader project and deferred numerical coverage stay out of
scope.

## Previous checkpoint: actual reflected color migration (December 9)

The owner asked to accelerate actual value-class migration, not extend
serialization infrastructure indefinitely before migrating the classes.
`include/lo6rs/color.hpp` now defines final `CColor : CObject` with four
ordinary registered byte properties and compact class-selected static Text,
packed Binary and Wire layouts. Application exact-class overrides work for
the library class itself, including explicit nested structural selection.
`sequenceFields<F>()` and `record_scalar<T,F>()` provide generic native
sequence grammar and scalar composition. No new dedicated color descriptor
class was necessary. The lightweight `CRgba8` remains available. The
transitional `legacy_color_type()` descriptor binds `CColor` to the old array
schema and physical representation. It is not automatic class-policy dispatch;
ordinary object properties still use their normal document body unless
explicitly composed. ALife's ecological colors and terrain preview now use
CColor through the bridge; the legacy image remains deprecated.

The final strict Clang core selection passed 9/9 (0.06 s); the independent
ALife model contract passed 1/1 including the migrated preview round trips.
Strict GCC 14.2 geometry regression and the exact compiled color guide passed;
the changed ALife ecology TU passed strict Clang syntax checking. Existing
native associative tests passed. The complete external CI, SDKs, full ALife
simulation, sanitizer runs and pinned formatter/Doxygen remain unqualified.

Next migrate actual point, line and rectangle classes in small green
increments while preserving their existing constraints and encodings. Develop
`CVirtualList` for fixed, variable and resource lists and `CVirtualMap`/`CMap`
for LO6RS-native maps; keep native container descriptors and their existing
behavior. Native associative map support already exists. Formalize the `Type`
suffix convention without changing persistent identities by accident. Continue
ordinary nested class-policy integration to retire the compatibility bridge;
polygon migration follows list and point support. Preserve the separate reader
project boundary and do not restart coverage machinery. See the
[governing migration roadmap](../roadmap.md#owner-approved-class-representation-and-value-class-migration-2026-12-08).

## Previous checkpoint: explicit inline reflected bodies and image deprecation

`1057303` relocates the existing implementation, byte-for-byte, to
`include/lo6rs/deprecated/image.hpp`. There is no core `CFrame` class at this
checkpoint: the legacy class is `CImage`. The old header forwards, and the
umbrella and Binary type-description resolver still expose the compatibility
implementation. No geometry or generic byte-buffer facility is deprecated.

`36e592c` adds explicit exact-native-class structural bodies, selected at
preparation with `CSerializationRegistry::selectInlineLayout(prototype, mode)`.
Whole-document plans and wrong-class selections reject. A prepared child can
be used as a native `CStreamRecordValue<T>` via `asValue<T>()`, or bound to a
reflected `object_type<T>()` property with `inlineObject<T>()` and a vector
of such values with `inlineObjects<T>()`. Child bodies share one bounded
operation and consume depth, without an additional identity, dictionary or
asset transaction. Reader and writer use the same prepared snapshot. Existing
inline values carrying unsupported generic/dynamic metadata reject before
read replacement; nested checks run again after outer managed setters.
Publication replaces a native value; child setters run on staging, not the
original child. Managed restoration still requires setters to restore old
state without cross-property corruption. No generic guarantee about callback
side effects is made. See the compiled [inline body guide](../record-layouts.md#embed-a-reflected-class-body-inside-another-layout).

Next integrate class body selection into ordinary Text, Binary and Wire
object traversals. Resolve known native/runtime descriptor identities without
unread-value dependence; distinguish body grammar from document plans and
preserve enclosing lexical syntax, dictionaries, compatibility profiles,
resource/identity services and asset rollback. Start with a concrete known
inline value and extend the fifteen existing geometry body golden fixtures to
configured document defaults and nesting before migrating the actual geometry
classes. Preserve per-property constraints and lightweight storage options.
The image implementation is already deprecated and copyable; migrate ALife and
legacy schema compatibility before removing the remaining forwarding and core
resolver dependencies. Generalized bit/byte operations, other compound types,
portable declarations, multiple dependencies, external knowledge and release
qualification remain open. Do not work on the separate reader repository or
add numerical coverage machinery.

Final strict Clang CTest 9/9 (0.07 s), expanded GCC direct test and exact
published example passed, and independent installed-package Clang consumer
passed both the example and deprecated/forwarding header probe. Naming,
style and reference tooling tests 27/27 passed; pinned formatting/Doxygen,
full external CI, optional SDKs and sanitizers remain open. An extra
GCC `-Wshadow` probe found an existing unrelated shadow in
`reflection/method.hpp`; the configured warning policy is unchanged.
See [verification history](../verification-history.md) for scope.

## Earlier checkpoint: reflected compound layouts

`5939c11` extends the direct reflected binder to ordinary and allocator-aware
strings, generic byte buffers, sequences and optionals recursively containing
value-only storage. It checks native and semantic shape; object and resource
reference families remain excluded. `record_blob()` supports fixed or
independently counted raw byte extents. `local()` and `valueFrom()` reuse typed
earlier metadata keys, with a complete read-only `CValues` source view for
writer derivation. `checkValues()` validates complete values before output,
before read setters and after assignment; the latter participates in the
existing rollback contract. The new grayscale-frame guide is a compiled
application-owned example. All properties must still be covered once; these
are direct-only byte-oriented trusted plans, not portable declarations.

Next qualify inline embedded object bodies and nested class representation
selection. Distinguish a self-delimiting body from a full document envelope;
never start an independent dictionary/graph/transaction implicitly. Resolve
policy before consuming a child's fields and keep reader/writer decisions
consistent. Start with one known-class embedded value and a collection of such
values, explicit body boundaries and golden bytes; add outer transaction,
truncation, wrong class, depth/byte limits and independent-registry tests.
Preserve existing native geometry/color codecs and golden fixtures until the
generic nested mechanism can replace them. Preserve property-specific
constraints and lightweight storage options. Retain `CImage` until consumers,
legacy schema evidence and the application example have been migrated. Fixed
arrays, maps, variants, resource references and general inline objects remain
open. Continue documentation/clarity and meaningful tests with each feature;
no further coverage machinery, no separate reader-project work.

Final strict Clang selected CTest 9/9 (0.05 s); strict GCC 14.2 suite and new
published example passed before the final const-reference callback adjustment.
All three selected documentation programs passed the final Clang rebuild.
An independent installed-package Clang consumer passed the new frame program
and repeated inclusion of the blob and storage-eligibility headers.
Naming/style/reference unit tests 27/27 passed. Full external CI, optional
SDKs, sanitizers and fresh pinned formatting/reference generation remain open.

## Earlier checkpoint: class-specific representations

`9ce3bc9` implements exact-class application overrides of named document
plans, with context-local class retention, independent registries, explicit
ordinary-mode bypass, replacement and removal. `3f4ae20` adds
`CReflectedRecordLayout` for authoritative native and runtime scalar properties,
complete binding validation, bounded direct execution and transactional property
publication. The prepared document facade accepts these direct-only layouts;
other document shapes reject before execution. `129c1ee` isolates generic
byte-buffer storage and adds fifteen golden geometric value-body fixtures.
The published [reflected layout guide](../record-layouts.md) and
[application-frame example](../semantic-types.md) are compiled CTest examples.

Next implement compound reflected values, local metadata and cross-property
validation; then nested representation selection, preserving enclosing document
services and transaction/identity semantics. Do not convert built-in geometry or
remove core image support before their replacements are qualified. Preserve
property-specific constraints, current bytes, runtime/editor/script support and
lightweight native values as appropriate. Migrate ALife before removing legacy
image descriptors; preserve or explicitly migrate old schema evidence. Keep the
separate reader project out of scope. No coverage machinery changes.

Strict Clang 17 selected CTest 9/9 (0.11 s), strict GCC 14.2 reflected-record
suite passed, 27 tooling unit tests passed. Fresh pinned formatting and Doxygen,
full external CI, installed-package and sanitizer qualification remain open.

## Earlier checkpoint: documentation clarity

Start from the newest complete owner bundle (the owner formatting checkpoint
`2ab1e3b` is the ancestor for this pass). Numerical GCC branch targets and
new coverage machinery are suspended at the owner's direction. Existing CI
coverage reports remain diagnostic; both READMEs link to reports instead of
showing combined badges. Retain all behavioral tests. The new [named mode
guide](../named-serialization.md) is an actual compiled documentation example;
`cbac373` introduces it and `44b45ca` verifies rejection of conflicting shared
ownership in ILCPL. Continue phase 5 by reviewing current public guides and
reference navigation, especially prepared profiles, compatibility/recovery
and native invocation. Then perform bounded source clarity refactors using
the [current cohesion inventory](source-cohesion-review-2026-12-08.md). Keep
real application acceptance separate; do not claim completion of either
clarity phase on the basis of this first increment. No further coverage
instrumentation work is authorized at this point.

### Second clarity tranche

`afa2499` adds the [physical profile guide](../physical-profile-guide.md), a
compiled bootstrap/preparation example with exact 24-bit integer bytes,
immutable-plan, invalid-width, overflow and rollback checks. It distinguishes
physical configuration, asset compatibility, schema installation and native
invocation. `5f4e041` separates the existing Text/Wire execution into
`stream/document.hpp`, keeping the public `configured_stream.hpp` facade and
all implementation definitions unchanged. First-include probes cover both
headers. The renewed clarity review remains active; next review the
physical-profile definition/registry boundary and remaining public guides.
Do not claim a narrower dependency graph or completed phase 6. See the
[current source review](source-cohesion-review-2026-12-08.md).

### Third clarity tranche

`bea8e3d` characterizes physical declaration class identities, inheritance,
ordered reflected properties and factory identity before extraction. `06ff9dd`
separates reflected declarations into `physical/declarations.hpp` (669 lines)
from executable preparation in `physical_profiles.hpp` (663 lines), retaining
the original include and byte-identical moved definitions. The guide and
stream-format reference explain when each header is useful. Both header probes
compile; seven selected strict Clang suites pass (0.13 s), the standalone GCC
14.2 declaration consumer passes, and an independent installed-package Clang
consumer passes. Phase 5 remains active, with bounded source improvements.
Next review portable schema/recovery guides and class dictionary or document
session responsibilities; preserve behavior and generated reference links.
Application-specific readers belong to their own workstreams; core acceptance
remains generic. Do not import consumer format-specific tasks into this roadmap.

### Fourth clarity tranche

`7fbdcc5` characterizes embedded class-layout bytes against the standalone
stored dictionary codec. `d73c2be` extracts metadata string/index selection
and recursive type shape encoding into `binary/class_metadata_codec.hpp`;
identity, reconciliation, ownership and section orchestration remain in the
original dictionary. Both baseline suites and all four selected post-change
strict Clang tests pass; the new header leaves `CObject` incomplete and passes
independent Clang/GCC compilation. The installed-package GCC 14.2 consumer
also passes the exact example and header probe. `e9c380d` replaces the runtime schema
fragment with a compiled example covering independent contexts, unauthorized
base rejection, default values and payload reconstruction, and improves
unknown-data recovery navigation. No production format change or coverage
machinery work. Continue the remaining guide and reference navigation review,
then inspect logical class reconciliation, document sessions, runtime schema
or ILCPL native invocation internals. Keep application-specific reader work
separate. Both clarity phases remain open.

### Fifth clarity tranche

`7dcc19f` characterizes the typed prepared invocation seam before moving it.
`3539dcc` extracts `ilcpl/prepared_call.hpp` (36 lines, standard headers only)
and `ilcpl/native_call.hpp` (431 lines, shared conversion, preparation and
ownership machinery), leaving free-function registration in the original
114-line `native_function.hpp`. All moved definitions remain unchanged;
old includes and namespaces are preserved. `31108aa` clarifies signature-only,
neutral, overload, object and adapter call paths, including the difference
between pre-call rejection and failure after native side effects. Exact guide
example and independent header probes pass Clang and GCC 14.2, including a
separate installed ILCPL consumer. Standalone strict Clang passes all 38
registered non-SDK/non-build-contract invocations; selected GCC passes eight
normal and no-runtime variants. Parent strict Clang methods, runtime dispatch
and generated bridges also pass (3/3). Numerical coverage work remains deferred.
Next finish the remaining reference/navigation review, then prioritize Binary
operation sessions or logical class reconciliation and the larger source
cohesion candidates. Do not expand the independent native binding architecture
without a concrete requirement; do not import separate reader work.

### Sixth clarity tranche

`0ad78e7` characterizes Binary knowledge planning without I/O or provider
invocation, logical prerequisites despite physical section reordering, and
reusing an unmodified caller context and prepared profile after failure.
Both baseline strict Clang suites pass. `890ad0c` extracts the static
knowledge algorithm to `binary/reader_knowledge.hpp` (93 lines), leaving the
public document facade and transaction/session lifetime boundary intact
(630 to 551 lines). The algorithm is unchanged except for indentation and
explicit configuration/layout parameters. Both compilers accept independent
and repeated inclusion with `CObject` incomplete. `89b5145` adds a compiled
[Binary knowledge example](../configured-binary.md#what-does-the-reader-need-to-know)
and reference navigation. The four rebuilt strict Clang Binary/knowledge
suites pass (0.15 s); the exact example passes CTest, strict GCC 14.2 and
an independently installed Clang package consumer. The initial CTest link
failure was corrected by including the standalone allocator and metadata
providers in the published example. No coverage, warning or persisted-byte
policy change. Fresh pinned formatting/reference generation, full external
CI, optional SDKs and sanitizers remain unqualified.

Next: review Text runtime schema framing and logical class reconciliation
for bounded cohesion improvements, then return to substantive integration
(property-specific physical bindings, generalized mixed bit/byte execution,
nested selection and external knowledge). Do not require a fixed file size
or indefinitely postpone functional work. Keep the separate application
reader project and deferred coverage machinery out of scope.

## Previous checkpoint: ordered structural layouts

The owner approved adapting the supplied independent-consumer patch to the
core architecture. Start from the complete `lo6rs-ordered-record-layouts-main.gitbundle`.
The implementation commit `09ef95a` descends from `ed98e3a` and preserves all
prior owner history. It retains the original `CStreamRecordLayout<Record>`
API and golden bytes, including `nullableRecords`, but builds it over
`CStreamRecordValue<T>` in `stream/record_values.hpp`. Optional values,
fixed/dependent sequences, existing counted/marked collection codecs and
nested records compose independently. `prepare()` and `asValue()` copy the
field list; nested reads/writes use one operation-local byte budget instead
of separate encoded child buffers. Root and nested depth, remaining raw
extents, allocator-aware strings and vectors, malformed/truncated data,
nonseekable prefixes and zero-byte records are tested. Trusted callbacks and
custom codec state are not deeply frozen or a sandbox. `std::function`
allocations and arbitrary codec temporaries remain outside universal provider
or aggregate heap guarantees.

The [guide](../record-layouts.md) compiles as `lo6rs_doc_ordered_record_layout`.
Strict Clang selected regressions 7/7, strict GCC 14.2 record suite, focused
Clang ASan/UBSan with leak detection, and a separate installed GCC package
consumer including both independent header probes pass. The original patch
failed the added child-snapshot test; the adapted implementation passes it
and zero-depth rejection. No default representation, warnings or coverage
machinery changed. Pinned clang-format 23.1.1 and Doxygen 1.18.0 are absent;
regenerate reference and format before full external CI.

## Latest active checkpoint: record-local metadata

Start from the complete `lo6rs-record-local-metadata-main.gitbundle`, which
includes `a053ca0` (native typed record-local metadata) and `fbcb9af`
(documentation navigation). The original ordered record API remains available.
`CStreamRecordLocal<T>` identifies one local, `local()` decodes or derives its
value, and `valueFrom()` selects a compatible representation using a declared
earlier local. One local dependency per consumer is currently supported.
Separate record invocations create independent frames; copied keys preserve
identity and cannot retain values. No persistent or portable identifier is
implied. Factories and derivations are trusted callbacks. The local's codec
must preserve metadata exactly when the dependent operation needs it; derived
output can intentionally normalize a noncanonical source representation.
Use stored fields when original physical evidence must be preserved.

The [guide](../record-layouts.md) now has two actual compiled examples, a
layer selection guide, local dependency rules, resource and snapshot contracts,
and direct links from the component and API maps. Strict Clang 17 Debug
8/8 selected suites, strict GCC 14.2 record suite and exact example, focused
Clang ASan/UBSan with leak detection, and independent GCC installed-package
consumer with all three header probes pass. See [verification history](../verification-history.md).
Pinned formatter/Doxygen and complete external qualification remain open.

Next: implement one bounded direct native reflected-property binding using
existing semantic validation, managed setters and transactional publication.
Then extend the same path to runtime-defined properties; reject incompatible
bindings and unsupported ownership explicitly. Do not create a second semantic
type system or bypass `CProperty`. Extend structural dependencies, conditionals
and retained metadata as driven by fixtures. Prepare portable declarations
through the allowlisted registry with stable IDs, not serialized lambdas.
Generalize mixed bit/byte transport, nested format policy and external knowledge
on this foundation. The [bounded integration sequence](../roadmap.md#ordered-structural-layouts--active-feature-development)
sets acceptance criteria for each increment. Update discoverable guides and
compiled examples alongside code. Continue useful clarity reviews without a
hard file-length cap. Keep coverage machinery deferred and the separate
consumer application out of scope.

## Working procedure

Keep each increment small and independently green. Read targeted files only;
write failing tests, implement the smallest coherent change, test errors and
normal behavior, update handwritten/Doxygen documentation, commit on `main`
with `ChatGPT <chatgpt@openai.com>`, and verify a complete Git bundle by clone.
No red commits, warning suppression, disabled tests, gratuitous renames or
rewriting user history. Package completed work before starting another major
slice. Return the bundle plus a concise updated continuation prompt as a
linked file (this file can serve as its source). Preserve a safe checkpoint
if a build or context limit interrupts progress. The owner normally runs
pinned clang-format 23.1.1 and Doxygen 1.18.0 when unavailable locally; explicitly
stage new generated pages (`git add -A`). Keep normal test runtime around 45s.

## Authoritative architecture and scope

Read `docs/serialization-design-2026-12-07.md` first, plus targeted sections of
`docs/stream-formats.md`, `docs/asset-contexts.md`, `docs/schema-definitions.md`
and `docs/development/coding-style.md`. The new design supersedes earlier
serialization roadmap ordering, not existing public behavior. It records the
owner-approved requirements in detail; don't infer that they are implemented.

- Encoding, framing (including indentation), transformations, semantic types,
  schema, reader knowledge, logical placement and physical transport are
  independent concerns. Text-friendly vs binary-only applies to whole exposed
  components, including dictionary framing. Bit/byte operations and character
  encodings/length units must compose.
- A reflected physical profile is ordinary data, never an instruction to
  change the current operation's plan. The plan is fixed before operation;
  application-selected historical class translations change context, not
  physical encoding. Preserve strict/translated/permissive distinctions and
  rollback. Never guess unknown unframed bytes or mutate native bindings.
- Compute what knowledge the reader needs, receives, derives, identifies or
  verifies. A digest cannot supply missing information. Schema includes class
  descriptions and ordered properties; indexed resources need catalog mapping,
  whereas named references need identity/name semantics but not original
  order. Schema may be embedded/external/assumed, validated per class or
  globally, or unvalidated. CRC32 is a provisional mismatch detector, not
  authentication. Explicitly distinguish exact/approximate/complementary data.
- Text/Binary are static and should have self-describing defaults. Wire is intended as a fixed decision-tree/state-machine
  protocol with dynamic negotiated knowledge (match digest or synchronize
  and verify, then proceed). Static captures/replay may require starting state
  and synchronization/branch evidence. Do not silently change physical plans
  mid-operation or invent final handshake mechanics yet. Current Wire is static.
- External dictionaries, multiple buffers/files, scoped nested encodings and
  transactional contextual knowledge are important. Deferred inverse image and 3D reconstruction research is not an initial
  release requirement. Representative authorized consumer fixtures drive
  external acceptance; synthetic tests alone do not establish compatibility. Keep ALife integrated and aim
  for credible 0.1.x rather than indefinite architectural expansion.
- Preserve C++20, minimal dependencies, engine-neutral optional integrations,
  and separation of semantic CType from ILCPL native invocation. The latter
  lives under `embedded/ilcpl/`; do not reopen it unnecessarily. Keep compile-time
  capabilities/fixed-slot erasure, canonical fallback variant plus semantic
  metadata/provenance, live read-only descriptors separate from portable schema
  declarations. Structured errors primary; optional exceptions/RTTI-free
  support long-term, not yet qualified library-wide. The temporary MSVC
  Boost.Any workaround for microsoft/STL #6590 stays until qualified removal.

## Checkpoint history (latest section specifies the next bounded task)

`79ccbb2` adds the design document. The following commit adds
`include/lo6rs/stream/bit_cursor.hpp`, `tests/bit_cursor.cpp`, umbrella include,
CMake test/header probe and supporting guides. Memory-backed `CBitReader` and
`CBitWriter` handle unsigned widths 0–64, independent packing/significance
orders, bounded extent, aligned byte copying, explicit alignment/final padding,
skipping and structured validation. Existing serializers are unchanged.
Focused Clang 17 CMake/CTest (bit cursor, Base64, field continuation) passed;
GCC 14.2 and Clang ASan/UBSan standalone cursor with exceptions/RTTI disabled
passed, all strict. No full matrix/pinned formatting/fresh Doxygen/MSVC/Apple
Clang qualification. Public headers require reference regeneration.

The following increment adds `include/lo6rs/stream/bit_components.hpp`,
`tests/bit_components.cpp`, a standalone header probe, and explicit `FIXED_BITS`
boundaries. `CBitUnsignedCodec` shares a cursor across fields and supports
independent skipping; `write_aligned_payload()`/`read_aligned_payload()` bridge
existing byte codecs at an independently known, aligned byte extent. They
stage bounded bytes and commit cursor movement only on success. Callback
semantic effects are not automatically rolled back. Existing byte-only
boundary validators reject bit-only contracts. No document format bytes or
reflected profile definitions changed. These are memory-backed components,
not general stream-backed or document-level bit execution yet. Strict
Clang 17 CTest passed cursor, component, Base64 and field-continuation suites;
GCC 14.2 and Clang ASan/UBSan passed the new component suite. See verification
history for exact scope. Public headers changed: regenerate and stage reference
pages and apply pinned formatting before external CI.

The next increment adds `include/lo6rs/stream/bit_frames.hpp`, a standalone
header probe, `tests/bit_frames.cpp` and `BIT_LENGTH_PREFIX` (a byte-aligned
envelope with a meaningful bit count, not a raw fixed-bit contract).
`CBitLengthFrame` composes a configurable existing index codec with a bounded
shared bit cursor, independent packing order and final padding, and can be
wrapped in Base64. The writer stages an exact known extent; the reader checks
all bytes and padding before the callback; skip validates without seeking or
payload-sized allocation. Failed writes publish nothing before transport
publication, failed reads do not rewind, and semantic callback effects still
require their own transactions. This is not an unbounded streaming cursor or
document-level bit execution. Strict Clang 17 CTest passed five focused
suites; strict GCC 14.2 and Clang ASan/UBSan passed the new frame suite. Full
CI and pinned formatting/Doxygen remain unverified; regenerate and stage API
pages. Existing default formats remain unchanged.

The next increment adds `framed_index()` in `stream/framed_values.hpp`,
with an independently delimited inner index and skippable outer scalar
frame, bounded staging through the existing continuation helpers, and
preservation of the inner numerical range and composed representation.
The stress-test string is `"AAAABQ=="Hello`; nested indices, collection
counts, and bit-length frames in both physical packing directions also
roundtrip. The owner explicitly confirmed both bit-packing directions are
required; keep them independent of integer significance order, with golden
bytes and exhaustive offset/width tests. No default format changes or
recursive reflected configuration yet. See verification history for scope.

This increment extends `stream/fields.hpp` with `CFieldDelimiterOptions`,
`CFieldEscapeMapping` and `delimited_field()`. Optional opening byte, closing
byte, optional escape prefix and one-to-one single-byte escape table are
independent. Mandatory closing/escape byte mappings default to identity and
may be overridden. The frame is exact-position, bounded, independently
skippable and conservatively text-compatible when its framing bytes are
printable ASCII. Existing quoted and terminator codecs retain their original
behavior and classification. Tests cover the comma example, asymmetric
markers, all 256 byte values, explicit replacement codes, malformed input,
limits and Base64/index composition. This is not multi-byte, doubling or
indentation framing. See verification history for actual test scope.

Maintain the [rolling serialization checklist](serialization-roadmap.md) and
include completed versus outstanding items in each incremental user update.
Next: reflected component parameters and recursive composition; remaining
primitive encodings and framing as needed by concrete layouts. Continue
bit-aware integration; buffered frames are not fully integrated document
execution. Incrementally extend recursive reflected parameters, information
dependency contracts, dictionaries, resource maps, multi-destination I/O,
default schemas and negotiated/replayable Wire. See the governing design
for the detailed sequence. Package each completed increment before starting
another.

This increment introduces `stream/unicode.hpp` with strict UTF-8 and UTF-16
LE/BE scalar I/O, `unicode_length_string()` and explicit code-unit/scalar-count
boundaries. The native semantic input/output for this opt-in codec is UTF-8;
legacy raw strings are untouched. The selected prefix counts encoded bytes,
code units or Unicode scalars. Decoding never crosses a declared byte/code-unit
extent to complete a malformed scalar. Semantic UTF-8 and wire payload budgets
are independent; writing stages the payload. No normalization or BOM detection,
and no blanket text-compatible classification. Both UTF-16 orders and all count
units have golden fixtures, including the composed quoted Base64 count. Strict
Clang 17 CTest passed eight focused suites, GCC 14.2 optimized and ASan/UBSan
passed the new suite. General pluggable character encodings, Unicode scalar
index adapter, UTF-32, character/bit framing, reflected configuration and final
Unicode Text grammar are still open. See verification history and rolling
roadmap. Regenerate public reference pages and format before external CI.

## Fixed-width numeric encodings and plan terminology

The owner questioned whether compilation or code generation was intended. Plan
preparation means validation, reference resolution and construction of ordinary
C++ components, not source generation or executable compilation. Keep shared
document-level bit/byte state on the roadmap; do not introduce a JIT, bytecode
VM or generated code. The design and checklist now explicitly say this.

This increment adds `stream/numeric.hpp`: `CBitSignedCodec` supports signed
two's-complement bit widths 1–64, both cursor packing directions and both
value significance orders; `fixed_width_integer()` supports independent
physical widths 1–8 octets and LE/BE, with checked signed/unsigned conversion
to and from existing native widths. Both work with existing framing and
transport components. Existing default encodings are unchanged. Additional
variable-length encodings, Boolean/float encodings, reflected parameters and
full document-level integration remain outstanding. See verification history
for actual test scope. Public API changes require pinned formatting and API
regeneration before CI.


## Variable-length integer checkpoint

`stream/variable_integers.hpp` adds canonical base-128 integers in both
significance group orders (signed ZigZag, unsigned direct), 32-bit index
variants and direct Unicode scalar indices in UTF-8/UTF-16 LE/BE. LE agrees
with the existing Wire integer representation; no default format is changed.
Unicode indices have a sparse domain (surrogates and >0x10ffff rejected) and
are binary-only despite being Unicode encodings. They compose with existing
framed indices, Base64 and counted strings. Reads are bounded by the maximum
native-width group count or four Unicode octets; failures do not rewind.
See verification history for tested scope and outstanding external CI.

Next: prioritize recursively configurable reflected component parameters over
additional primitive codecs. Read the actual `physical_profiles.hpp`, registry,
plan preparation and portable schema code before choosing a small TDD slice.
A useful initial acceptance target is a reflected parameterized index or frame
that resolves to existing ordinary C++ components, preserves legacy named
components and rejects invalid/missing parameters without changing an active
plan. Do not introduce JIT/code generation or require arbitrary nested
configuration in a single increment. Preserve the complete roadmap and
remaining transport, reader knowledge, schema and Wire protocol tasks.

## Initial reflected component parameters

Owner-supplied `c1bad77998c95851874a71c1aed22846f0dd075d` (format and
Doxygen commit) is the authoritative parent of this increment, including
all previous implementation commits. External CI after `7d9ebdc` remains
unconfirmed. `physical_profiles.hpp` now has a separate versioned
`CParameterizedPhysicalProfile` envelope, `CPhysicalComponentDefinition`
base record and typed `CPhysicalFixedIntegerDefinition` (1–8 bytes, LE/BE).
Legacy profile/binding schemas and named host components are unchanged. Use
strict graph bootstrap with an already-selected format and register the
envelope's native classes before decoding. Preparation currently supports
only the exact fixed-integer definition class; it constructs ordinary
immutable codecs in a private copy of the registry, then delegates to the
existing plan validation. No registry mutation, JIT or code generation.
Local IDs cannot shadow host IDs. Invalid parameters, definitions and plan
bindings reject; existing prepared formats remain unchanged. See verification
history for actual local tests.

Next bounded task: add trusted typed definition resolution for a composed
component (e.g. framed integer or counted string), with explicit references
to local or host components, order-independent resolution and clear cycle,
missing-reference and wrong-family rejection. Prefer a reusable factory
mechanism to a growing class switch; do not overgeneralize until the first
composed definition is tested. Preserve old profile bytes and fixed bootstrap
plan separation. General recursive declarations, editor acceptance, full
bitwise document execution, informational analysis, dictionaries, schema
validation, multiple destinations and negotiated Wire are still outstanding.
Regenerate and stage public API documentation after this increment.


## Trusted recursive component definitions

Starting from `e83f541` (parent `c1bad77` is the owner's formatting and
Doxygen commit), `physical_profiles.hpp` now registers typed definition
factories by exact native `CClassInfo` identity. The public API is
`addDefinitionFactory<Definition, Interface>(dependencies, construct)`;
callbacks declare named dependencies then construct immutable ordinary C++
components from a callback-scoped typed read-only dependency view. The
resolver validates IDs, missing references, local depth and cycles before
constructing components in iterative dependency order, once per local ID.
Host components are leaves; the factory must not retain the declaration or
view and must not mutate the registry. External callback effects are not
transactional. The existing private registry copy and frozen bootstrap plan
remain in effect. The built-in fixed integer now uses the same factory API;
new reflected Base64 field and framed integer definitions support recursive
composition. Strict Text/Binary/Wire bootstrap tests exercise an application
factory and out-of-order definitions. Existing profile schemas/default bytes
are unchanged; see verification history for exact test results.

Next bounded slice: add reflected index, framed index and length-prefixed
string definitions, plus a configurable field definition if useful; build the
previous quoted Base64 big-endian string length acceptance example entirely
from reflected declarations, comparing against direct components and round
tripping using an independently selected bootstrap plan. Do not change
legacy profile schemas or introduce generated code. Remaining primitives,
full reflective coverage, bitwise document state, informational dependency
analysis, dictionaries, multi-destination output and negotiated Wire are
still outstanding. Regenerate public API documentation before external CI.


## Reflected index and string composition

Starting from `646361fbe980bfafd946407ce390014fea6d5734`, added
`CPhysicalFixedIndexDefinition` (32-bit LE/BE), `CPhysicalDelimitedFieldDefinition`
(single-byte optional opening/escape, required closing byte and typed
`CPhysicalEscapeMapping` records), `CPhysicalFramedIndexDefinition` and
`CPhysicalLengthStringDefinition`. All use the existing trusted factory
and dependency resolver. The fully profile-local Wire string composition
produces `"AAAABQ=="Hello`, with no preconfigured host field; the optional
explicit `A -> a` comma escape produces `",a,a,a,aBQ=="Hello`. Tests compare
against directly constructed codecs, round-trip both configurations under
all three bootstrap formats, validate malformed parameters and dependencies,
and preserve earlier prepared plans. Existing schemas/defaults unchanged;
raw string payloads remain binary-only. The mapping vector has a hard
256-entry preparation bound, distinct from bootstrap read limits.
See verification history for actual local results.

Next bounded slice: add reflected length-framed field and counted collection
components, use local count/index/field definitions in an actual Binary
profile, and test against direct configuration and strict bootstrap round
trips. Then move toward reader-knowledge contracts rather than exhaustively
wrapping every primitive. Complete reflection coverage, full bitwise
transport, informational analysis, schema validation, dictionaries,
multiple destinations and negotiated Wire remain outstanding. Regenerate
public API documentation before external CI; no JIT or generated code.

## Reflected field lengths and counted collections

Starting from `0152023b2370f9329878097a28c5a5943ec099f9`, added
`CPhysicalLengthFieldDefinition` (`m_length`) and
`CPhysicalCountedCollectionDefinition` (`m_count`), using the existing typed
factory and dependency resolver. A Binary revision-2 graph uses one local
32-bit index definition as a direct index/count binding and as the byte
length and logical collection count dependencies. The test compares exact
bytes with a direct Binary configuration, reads the cyclic graph, and
round-trips the configuration via Text, Binary and static Wire. Changing
byte order does not alter a prepared plan; missing/wrong-family references
and revision-1 overrides are rejected. No old profile schemas or default
representations change. See verification history for actual tested scope.

Next bounded slice: establish a minimal typed reader-knowledge contract
and test it independently of transport and protocol machinery. Distinguish
information requirements, exact provision and derivation, identification and
verification (neither supplies information), and external/assumed knowledge.
Demonstrate with positional keys and resource-index mappings, with explicit
unresolved prerequisites and dependency order. Avoid claiming that checksums
supply schema data. Then integrate the contract with prepared component
configurations and actual schema/dictionary sections. Later extend to
fidelity, alternative sources, multiple destinations, and negotiated Wire.
No JIT or code generation. Further reflected wrappers should be motivated by
concrete format requirements; full document-level bit transport and broader
reflection coverage are still outstanding. Regenerate public API reference
before external CI.


## Reader knowledge and schema fingerprint checkpoint

Starting from `31dea75970f176e1620a267b37e19c083c770937`, four small
implementation commits were made: `cf8343b` (typed reader-knowledge
contracts/closure), `8f754fe` (prepared Binary profile analysis), `b7bd1ed`
(pluggable byte digest/CRC32), and `adfc7c7` (canonical class dictionary,
individual class and resource mapping fingerprint inputs). See the design
file's initial implementation scope, roadmap and verification history.

The public headers are `stream/knowledge.hpp`, `stream/checksums.hpp`,
`binary/schema_fingerprints.hpp`, and the existing Binary/document facade
headers. `readerKnowledge()` is an abstract analysis, not actual read-time
knowledge or authentication. For the facade, Text/Wire return nullopt.
Facts describe availability at exact or approximate fidelity; identifier
and verifier evidence never creates facts. Analysis reports direct blocked
prerequisites, not a minimal external knowledge set; it assumes availability
of each declared source when that step is executable. No actual provenance,
external source selection, conflicting fact resolution or generic inverse
solver yet. CRC-32/ISO-HDLC returns four network-order digest octets; use
canonical v1 scope bytes with an explicitly selected algorithm. A per-class
fingerprint includes ancestry, but not unrelated classes; a global class
fingerprint preserves dictionary order. Resource mappings are independent;
separate dynamic property type dictionaries need their own fingerprint scope.
No checksum metadata or new physical representation is emitted yet.

Next: implement an opt-in, versioned global class-dictionary validation policy
in actual Binary documents, with a stable canonical candidate representation,
explicit digest identity/scope, missing/matching/mismatching candidate tests,
and legacy byte preservation. Decide whether the first policy validates an
embedded dictionary or an external candidate, then implement the other as a
separate green slice. Follow with per-class evidence, ordered resource mappings,
external dictionaries and knowledge-aware contextual reconstruction. Develop
actual read-event evidence/provenance incrementally; do not imply hashes prove
identity or supply a schema. Continue in several small tested commits per turn
when feasible. Avoid promising a percentage target; current rough estimates
are 65–75% for static configuration and about half for the complete subsystem,
with substantial Wire and multi-destination work remaining. Update the roadmap,
verification log and a concise external handoff. Preserve owner commits and
run pinned formatting/Doxygen before external CI submission.

## Schema validation in actual Binary documents

Starting from `485c6e4`, five small implementation commits:
`9237219` (embedded ordered class-dictionary digest), `1dc6b28` (embedded
per-class ancestry digests), `3c35395` (external per-class evidence table
and selected native-layout verification), `43756cd` (reflected digest
bindings and optional sectioned packed/external base), `6484455` (external
resource mapping digest section and custom section knowledge contracts).
Read the updated design and stream-format guide for exact scope and wire
representation. Both class digest policies require revision > 1 and sectioned
Binary. Flags 26 and 27 select global and individual class evidence; digest
records are independent fixed32-length algorithm and digest byte strings.
Global class digest is embedded-only; external per-class evidence provides
no layouts. Inspection exposes verified embedded records separately from
unverified external records. The reader checks the context-selected layout
before each body; unused external evidence need not be resolved. Dynamic type
vocabularies and native code are excluded. `schema.digest.dictionary` and
`schema.digest.class` are reflected Binary bindings; the additional
`lo6rs.external.v1` base has sectioned packed values, revision 2, and adds a
classes evidence section when the class digest is bound. No old schema or
default changed. Registry resolves a trusted digest, not executable code from
an algorithm name in the input.

`binary/resource_mapping_validation.hpp` offers an evidence-only extra section
with an explicitly configured catalog identity and trusted per-operation
candidate provider. It verifies a canonical ordered mapping before objects
and also during inspection. It does not install catalogs or resolve resource
indices; the application must ensure that the mapping verified is the mapping
actually used. `CStreamSectionComponent::readerKnowledge()` is an optional
semantic contract distinct from physical section scheduling. Knowledge closure
remains abstract (not actual read provenance). Custom section dependencies
must still be declared explicitly in their section specification.

Next: generalize dictionary provision independently of physical placement.
Start with a bounded externally supplied string dictionary or ordered class
schema candidate (explicitly selected, verified before use, independent
session state, legacy bytes unchanged). Then support internal/external
source strategies, actual scoped validation outcomes and dynamic vocabulary
fingerprints. Implement real resource index mappings and contextual schema
reconstruction, independent buffers/files and nested sessions. Do not delay
integrated Text/Binary acceptance or negotiated Wire indefinitely to add
unneeded primitive codecs. Remaining bitwise document transport and broader
reflected coverage are still outstanding. No JIT/code generation. See
verification history and roadmap for qualification limits. Maintain multiple
small green commits per prompt when possible; package a verified bundle and
concise handoff. Pinned formatting and API reference generation still needed.

### Independent dictionary provision and encoding (2026-12-07)

Starting at `aec84d5`, five implementation commits: `a4453ea` fixed ordered
string snapshots; `c04f527` external string dictionary and canonical fingerprint;
`eb6aebb` independent counted string entries; `f461a1a` reflected entry/count
bindings; `79c3076` external indexed class dictionaries. See the updated
stream-format guide for flags 28–30 and exact section contents.

`CBinaryConfiguration::m_externalStrings` and `m_externalClasses` select
trusted per-operation providers returning optional ordered vectors. Missing
mapping fails, no implicit extension, and candidates are session-owned.
The former requires `m_pStringDictionaryDigest` and replaces the strings
section with evidence; the latter keeps the legacy indexed class mode
(`m_schemas == EMBEDDED`) and requires `m_pClassDictionaryDigest`, omitting
class count/records but retaining embedded dynamic vocabulary followed by
global and optional per-class evidence. The writer checks used class layout
against the fixed candidate. Readers/inspection require and verify the
candidate before reconstruction; this is not the previous name-based
external-schema policy. Static knowledge closure requires the supplied facts.
No automatic external file loading, provider registry binding or negotiated
Wire synchronization is implemented yet. Independently encoded embedded
string entries use `m_pStringEntryComponent` and `m_pStringCountComponent`
(both required, no bootstrap dependencies); reflected slots
`dictionary.string.entry` and `dictionary.string.count` select the codecs.
Legacy defaults remain unchanged.

Next: add trusted reflected provider bindings and explicit source selection;
then independent class dictionary encoding, dynamic vocabulary fingerprint,
actual resource index resolution/catalog installation and external physical
files/destinations. Advance integrated static defaults and Wire negotiation
rather than indefinitely expanding codecs. Provider callbacks are host code,
not code loaded from the file. See the roadmap and verification history.

### Reflected dictionary sources and independent vocabulary evidence (2026-12-07)

Starting at `1ef8ecf`, six implementation commits: `45d8941` trusted external
provider bindings; `d8230c1` independent class metadata; `0fb9755` reflected
class codecs; `8a99877` canonical dynamic vocabulary fingerprints; `2a23215`
actual vocabulary evidence; `e48b7c0` reflected vocabulary policy.

`CExternalStringDictionaryProvider` and `CExternalClassDictionaryProvider`
are named host callback types, registered by shared const pointer. Reflected
slots `dictionary.string.source`, `dictionary.class.source` select them;
`dictionary.string.digest` / `schema.digest.dictionary` supply their required
verification policy. No provider is called during preparation; a prepared
plan retains shared ownership of the chosen callback, and each operation
samples it once. Host captures must remain valid. No implicit file access.

`m_pClassStringComponent` / `m_pClassIndexComponent` configure embedded class
metadata independently from object strings/indices, including dynamic type
records. Both are required, neither requires a bootstrap service. Reflected
slots `dictionary.class.string` / `dictionary.class.index` select them. Header
bit 31 identifies this opt-in mode (sectioned revision > 1); class metadata
no longer depends on the string section. External indexed class dictionaries
and named external schemas do not accept these two codecs yet. Existing
legacy bytes and logical canonical class fingerprints are unchanged.

`canonical_dynamic_vocabulary()` v1 covers ordered type tags and recursive
layouts. `m_pDynamicVocabularyDigest` / `schema.digest.dynamic` append an
independent digest record after global/per-class evidence in indexed Binary
revision > 2. There is no additional header flag; the policy belongs to the
explicitly agreed custom profile. Missing/extra evidence fails. Inspection
reports `m_dynamicVocabularyEvidence` only after verification. Knowledge
analysis exposes `DYNAMIC_VOCABULARY` with scope `document dynamic types`.
This checks embedded vocabulary data, not native implementations or dynamic
values. Native type reconciliation is still required. No default changed.

Next: tie indexed resource interpretation to a verified session-owned
mapping (not a separate independently sampled callback); enable catalog
installation and actual external dictionary storage/retrieval using explicit
trusted destinations and sources. Continue with separated section buffers,
transactional publication, final default Text/Binary and fixed decision-tree
Wire negotiation/capture/replay. Do not assume all physical components are
already reflected or that arbitrary unknown data can be recovered. Document
bit transport, richer framing, read-time knowledge and genuine historical
fixtures remain outstanding. See verification history and roadmap. Pinned
formatting, Doxygen generation and external CI are still required.

### Verified resource references and physical dictionary/section storage (2026-12-07)

Starting at `4817cc4`, implementation checkpoints `694b72b` (owned resource
mapping), `d564dc5` (native indexed references), `ca4ea36` (standalone string
storage), and `2030cca` (standalone class storage and byte-source adapters)
precede `3693d5d` (named graph section buffers) in this bundle.

`CResourceIndexMapping` owns a catalog-scoped ordered mapping. Wire code zero
is null; other codes are slot + 1. Present empty/duplicate identities and
references to holes are rejected. `indexed_resource_mapping_section()` uses
one snapshot for both verification and resolution in sectioned Binary
revision > 3. The provider is sampled once per operation. Native retaining
resource and ordinary named-list descriptors resolve the resulting identity
against the reader's local catalog. Unselected catalogs retain their named
representation. The selected identity name domain must agree with the native
codec; resource content and native catalog installation are not provided.

`CStoredStringDictionaryCodec` / `CStoredClassDictionaryCodec` have standalone
independent count/entry encodings, exact physical extents, limits and
representation capabilities. `stored_string_dictionary_provider()` and
`stored_class_dictionary_provider()` adapt trusted host byte sources to the
existing external dictionary providers; they never choose paths. The main
document verifies the decoded ordered mapping. Class storage excludes native
implementations and the separate dynamic vocabulary.

`CBinarySectionBuffers`, `encodeGraphSections()` (root and owning graph),
`joinSections()` and `readGraphSections()` stage and reassemble ordinary
sectioned graph documents with the existing header and section order. Named
buffers are independently owned and the host chooses their destinations.
Inventory, per-section offsets and total extent are validated before normal
reading. No new file manifest, cross-file atomic publication, constant-memory
multi-source read or direct/tree staging is claimed. Bare formats are rejected.

Next: reflected indexed-resource section and catalog installation contracts;
explicit source/destination routing, transaction/rollback, nested sessions;
integrated default Text/Binary and negotiated Wire with deterministic capture
and replay. Keep bit integration, contextual read-time knowledge, broader
configuration coverage and real asset acceptance tracked. Preserve existing
physical representations and fixed prepared profiles, no JIT/code generation.
See the verification history for actual test scope and the roadmap for
outstanding work. Pinned formatting, Doxygen and external CI remain pending.


### Routed physical sections and reflected indexed-resource definitions (2026-12-07)

Starting at `50803e7`, implementation commits `92b81b5` (tree/forest/direct
section staging), `fc063aa` (bounded source routing and shared directory
validation), `d19b78c` (host publication transaction), `9bf9a48` (reflected
indexed resource definition), `c457383` (sequential borrowed section input).

All sectioned Binary modes support independent staging and reading. Header and
section extents are validated before `loadSections()` invokes a host source
callback. `publishSections()` validates inventory before staging to the host's
`CBinarySectionDestination`, then commits or rolls back. Atomic cross-file
publication is a host contract; no implicit paths or manifest format. Normal
reconstruction now reads through borrowed segments without joining the whole
document, but individual sections are still buffered. `joinSections()` remains
available explicitly. No wire changes. A `CPhysicalIndexedResourceDefinition`
references a trusted registered `ResourceMappingProvider` and `CStreamDigest`;
preparation does not invoke the provider. Binary revision > 3 remains required.
Native resource installation/payload retrieval is not implemented.

Next: catalog installation and scoped nested sessions; prioritize production
self-describing Text/Binary and then the negotiated Wire decision tree and
capture/replay. Preserve remaining bit transport, richer framing, read-time
knowledge, broader reflected coverage, genuine historical fixtures and ALife
acceptance on the roadmap. No JIT/code generation or default format change
without an explicit versioned decision. See verification history for actual
local test scope. Pinned formatting, Doxygen generation and external CI remain
outstanding.

### Nested contexts, versioned format candidates and Wire dictionary agreement (2026-12-07)

From `c6b80e5`, six implementation commits: `8afe204` (explicit nested
physical/knowledge scopes), `99ff461` (self-describing Binary candidate),
`3d9ee26` (common facade and reflected base), `5d1054a` (portable runtime
schema Text tree envelope), `d305aa8` (typed ordered string dictionary
negotiation), `267c664` (ready-gated external dictionary providers).

Nested contexts consume depth and clear physical/traversal/identity services;
inherit asset transaction or independently select policies with capped limits.
Inherited errors must propagate; independent savepoints and explicit reflected
nested-plan bindings remain outstanding. The Binary candidate `lo6rs.binary.v2`
uses on-disk revision 5, embedded dictionaries and CRC32 global/per-class/
vocabulary evidence. The legacy defaults remain unchanged. The Text runtime
schema prototype has a fixed textual header and decimal extents; it installs
portable runtime classes before reconstructing a tree in one asset transaction,
with explicit trusted registry/bases. It is not a complete native schema or
final merge-friendly grammar, and currently requires published runtime
source declarations. `readSchema()` inspects without installing.

Wire's first typed single-scope ordered string dictionary handshake is in
`stream/wire_dictionary.hpp`: explicit authority/receiver, match or request,
verified transfer and confirmation. The contract is fixed, invalid messages
leave state unchanged, and a digest never supplies a missing mapping.
`negotiated_string_dictionary_provider()` retains either endpoint, supplies
nothing before ready, and subsequently supports actual dependent Binary
objects. Both match and transfer branches have exact graph acceptance.
CRC32 remains mismatch evidence, not authentication. No on-wire message
encoding, class/resource exchange, session authority selection, replay or
network transport yet. Next: bounded message encoding and transcript/replay,
class dictionary synchronization, multiple knowledge prerequisites, then
integrated dependent Wire object messages. Complete native Text schema,
remaining transport/framing/knowledge integration, resource installation,
actual historical fixtures and ALife/CI qualification remain required.

### Physical Wire messages, ordered sessions and replay (2026-12-07)

Starting at `94da8bb`, five implementation commits: `8327ab6` (bounded LWN1
message framing), `f526860` (shared decision state machine and ordered class
layouts), `83d3c8b` (ordered multi-subject session and all-ready providers),
`5ec9009` (LWC1 capture and receiver replay), `0aac6e5` (LWG1 graph channel).
The application preselects the protocol, role, ordered scopes, storage codecs
and digest algorithms. No received data switches the physical plan. Message
kinds identify direction; session endpoints validate phase and scope. The
string and class endpoints now share internal templates; public string class
names and provider usage are retained. The class codec negotiates layouts, not
native implementations. Fresh endpoints handed to a session/replay must not
be driven through other mutable aliases. Replay only publishes a ready session
on complete success; discard handed-over subjects on failure.

The LWC1 capture stores both directions, not implicit starting knowledge.
Replay compares generated replies and confirmations against recorded messages;
missing matched data or a changed branch is rejected. The LWG1 channel uses a
caller-selected sectioned Binary configuration with both session-wide external
providers, verifies dependent document digests normally, gates input/output
before agreement and bounds the complete graph frame. It supports sequential
nonseekable input and separately saved capture + graph replay. No final Wire
format, unified capture container, authority election, resource synchronization,
renegotiation, sockets, timeouts or replay protection; CRC32 is not authentication.
Existing static Wire and other defaults unchanged. See stream-formats.md for
exact prototype framing, verification-history.md for test scope. Next: resource
mapping negotiation, general decision/protocol configuration and capture
packaging, complete native Text schema and merge-friendly framing, then
remaining bit/byte transport and integrated qualification. Do not mistake
successful synthetic graph replay for historical asset compatibility.

### Owner clarification: eight-way dictionary reconciliation

Before finalizing negotiated Wire, implement batched three-level bisection of
ASCIIbetically ordered key ranges (seven key/value-digest pivots and eight open
subranges per refinement exchange), not positional reconciliation of arbitrary
native slot sequences. Native catalog slots remain stable with tombstone/name
reinstatement; a separate live index vector is lexically ordered by unsigned
bytes. Canonical wire indices can be derived from sorted keys and remapped to
native slots. Preserve explicitly ordered historical mappings. See the new
section in the governing serialization design for limits, surplus keys, final
verification, whole-transfer fallback and replay prerequisites. Documentation
only; no new C++ implementation or test results at this checkpoint.


### Implemented eight-way reconciliation (2026-12-07)

Starting at `99223fe`, five implementation commits: `16e9fab` canonical
snapshots and open-range pivot comparisons; `59c8963` batched state machine
and staged verified patches; `57612bb` LWR1 framing; `54daefa` canonical
string/resource mapping providers in real Binary operations; `595dbc1` LRC1
capture and deterministic receiver replay. The generic algorithm operates on
key/value bytes, cached value digests and raw-value final evidence. Eight-way
is default; host-selected fanout 2..64. All mismatching nonempty authoritative
ranges are batched in one exchange; empty mismatching gaps become removal
intervals. Final raw-value verification and confirmation gate agreement.
The 511-entry sparse-difference fixture uses three rounds, two complete
value updates, three removal intervals. No network timing benchmark.
Existing full replacement stays independently available; on budget failure
or dense differences the host can choose a fresh exchange, not a silent
strategy change. Oversized batches/patches currently fail instead of splitting.
LRC1 replay requires the initial matched candidate; no unified graph capture.
The string and live resource-name providers use lexical wire ordering and
leave native slots unchanged, with actual cyclic graph and native resource
reference acceptance. Historical index mappings untouched.

Next: implement named-parent class-entry reconciliation adapter and deterministic
parent-first reconstruction (existing Binary class layout has parent-before-child
constraint; preserve canonical name traversal and native indices). Integrate
partial and full-transfer endpoints into shared multi-subject sessions and
capture, explicit strategy selection/fallback, then finish the native Text
format, mixed bit/byte transport, integrated default qualification and actual
asset acceptance. No new code generation/JIT or implicit default change.


### Mixed strategy Wire and class reconciliation

Starting at `89a7d67`, six implementation commits: `2d04f38` stable named
class entries and deterministic parent-first remapping; `fcd4577` trusted
semantic snapshot validation before agreement; `acb9eeb` typed mixed
full-transfer/reconciliation sessions; `f43ff68` actual mixed-session graph
I/O; `a35adfb` shared LWN1/LWR1 message codec; `f22e20f` LWM1 recording and
receiver replay plus actual recorded graph reconstruction.

`wire_reconciliation_dictionaries.hpp`: LCE1 counted parent name plus a
single local stored class record; class name is the key. Lexical visitation
emits ancestors first, detects cycles and missing parents and validates the
whole layout including inherited field uniqueness/depth. A changed base
needs only its own value update. No historical index sort, no native class
installation. `class_reconciliation_contract()` validates initial and final
snapshots (including correct-digest malformed patches) before confirmation.
`wire_mixed_session.hpp`: explicit role and strategy for each unique scope,
all subjects gate providers, no automatic retry/strategy switch; discard
failed sessions and handed-over endpoints. Typed class/string/resource
reconciliation validates values, full-transfer string/class preserves the
provided ordering. `wire_mixed_messages.hpp` dispatches registered LWR1 scopes
and LWN1 without changing either encoding. `wire_mixed_recording.hpp` LWM1
counted complete negotiation prefix and graph frames; replay compares exact
responses with external initial candidate knowledge. Graph bodies opaque to
the recording codec, validated by ordinary `CWireGraphReader`. No automatic
protocol discovery, interleaved renegotiation, bidirectional graph payloads,
or recording-wide asset transaction. CRC32 remains provisional.

Next: complete native schema provision and merge-friendly framing for Text;
finish document-level stream-backed bit/byte transport. Remaining Wire work:
reflectable protocol/authority configuration, adaptive full-transfer policy,
batch/patch fragmentation, stronger digest choices, live error/timeout policy,
additional payload modes, final qualification. Prioritize integrated formats
and real asset/ALife acceptance, not indefinite optional features. Do not
switch defaults implicitly. Pinned formatting and Doxygen regeneration,
full external CI and real historical fixture acceptance remain outstanding.

### Stream-backed bit transport and editable Text framing

Starting at `9747e27`, implementation adds bounded sequential
`CStreamBitReader`/`CStreamBitWriter` in `stream/bit_stream.hpp` with one cached
or pending octet, checked raw aligned chunk transfer, independent packing and
significance order, explicit finish and padding. No seeking, implicit flush,
whole-payload buffer or destructor publication. Stream failure is terminal
(`IO_FAILURE`); transport cannot be rewound, and an aligned read may partially
change its output span. Exceptions propagate with terminal state.
`CBitLengthFrame::writeStreaming`/`readStreaming` preserve original bytes;
stream callbacks must stage semantic effects until exact extent and final
padding succeed. Aligned byte-codec bridges stage only their individual fields.
Signed integer and fixed-pattern Boolean codecs support both cursor families;
unknown Boolean patterns consume the field but leave the output unchanged.
Existing prepared reflected native-property operations are not yet bit-aware.

`stream/indented_fields.hpp`: `indented_field` adds an explicit line-oriented
`|` opening, configured 1–16 byte space/tab prefix on each line, and dedented
`.` closing, all LF-terminated. Stripping exactly the prefix and joining lines
with LF preserves original bytes, including a final LF represented by an empty
indented line. Payload limits include reconstructed LF; skip does not allocate
payload storage. The entire frame is validated before semantic read. Binary
payloads remain binary-only unless transformed. This is a provisional enclosure,
not general grammar-level indentation and not a final Text specification.
`CTextRuntimeSchemaEnvelope::mergeFriendly()` selects LO6T-RUNTIME-2 with two
consecutive indented enclosures and no counted byte extents; revision 1 stays
default and cross-revision reads reject. Runtime schema installation still uses
the same trusted native bases, registry and asset transaction. No automatic
native-layout provisioning, profile switching or default promotion.

Next: finish native-schema self-describing Text (native class descriptions,
all document modes, validated native layout compatibility, then optional
reflectable editing grammar), and connect bit/byte transport to prepared
reflected property and document operations with explicit padding/boundary
contracts. Add floating-point codecs as required by these integrations. Do
not turn bit transport into JIT/code generation. Remaining Wire, storage,
knowledge and release items are unchanged. Actual historical assets and ALife
must drive acceptance; pinned format/Doxygen and external CI still outstanding.


### Runtime-schema Text graphs and selected class layouts

Starting at `00e0930`, `39b581e` extends both runtime-schema envelope revisions
with separate explicit graph modes, inspection and original-graph re-export.
Revision 3 (`withClassLayouts()`) adds a third indented section with selected
parent-first class shape inventory, encoded using the existing stored class
codec (decimal counts and quoted strings). The writer observes actual object
bodies, including embedded objects, and collects ancestors. The reader installs
portable runtime declarations transactionally, compares all supplied layouts
against host-selected native/runtime definitions, then requires matching layouts
for actual nodes and embedded bodies. A document-local object-layout observer
is cleared at independent nested-document boundaries. No native installation,
unknown-class guessing, profile switching, default promotion or new digest.

Class and field identities use selected Text spellings; the shared Binary
semantic type-shape vocabulary does not include complete CType constraints or
all Text enum spellings, dynamic fields or catalog requirements. Unsupported
shapes fail. Existing revisions and host allowlists remain unchanged; revision
3 explicitly rejects unresolved classes. Next: broaden type descriptions to
complete semantic evidence, support direct-object and forest modes with correct
transaction/extent semantics, improve editable class schema grammar, and
integrate prepared reflected mixed bit/byte transport. Other roadmap items
remain outstanding. See verification history for focused local scope.

### Text forest and direct-object modes

All three revisions now have mode-specific forest and direct-object headers,
write/read and schema inspection APIs. Forests reuse the bounded tree section
with a shared traversal budget and identity set; empty forests are valid.
Direct bodies prefix the selected quoted Text class identity and restore only
an authoritative caller-owned object with that identity. Full frame and exact
body consumption precede native publication. A successful inherited direct read
cannot be undone by a later outer failure; keep its destination private until
outer success. Runtime schema and selected layouts share the transaction.
Tests include later-root failure and direct trailing data with staged runtime
declarations, preserving both context and registered native values on error.
Next: enrich semantic evidence and editable grammar without changing existing
revision bytes, then connect prepared reflected mixed bit/byte transport.

### Extended selected Text class layouts

Starting at `65af4ad`, revision 4 (`withExtendedClassLayouts()`) retains the
three indented sections and opts in through separate mode-specific headers.
Recursive type descriptions append exact decimal integer bounds/defaults,
unsigned IEEE float/double bit words for bounds/defaults, or `shape-only` for
unrecognized numeric descriptors. Named enum evidence includes canonical
programmatic/human name pairs and the default programmatic name, not native
ordinals. Revision 3 and Binary shapes are unchanged. The implementation
reuses the existing descriptor capabilities and known typed descriptors;
not a general CType exporter. Next: add the remaining meaningful semantic
metadata and contextual requirements, improve class editing grammar, and
connect prepared reflected operations to mixed bit/byte streams. No default
promotion, native installation or historical interoperability claim.

### Scalar and bitfield Text layout evidence

Owner bundle `860a526ca68d49b7c8e42afcdb0d9afbabb9c2d7` includes the previous
Text checkpoints plus pinned formatting and Doxygen regeneration. Its only
local branch is `main`; the obsolete `old_main` ref is absent and must not
be recreated. Full external qualification after `7d9ebdc` remains unconfirmed.
Revision 5 (`withScalarAndBitfieldLayouts()`) uses explicit mode headers and
retains revision 4 evidence. It adds exact known Boolean and string defaults
(including allocator-independent native string variants), C-string byte limit
and explicit null/nonnull default, and recursive bitfield human names. Custom
Boolean/string/C-string descriptors explicitly remain shape-only. No change to
revisions 1–4, Binary or defaults. The same layout verification and runtime
installation transaction apply. Next: contextual resource identity and dynamic
vocabulary, remaining meaningful defaults, editable class metadata grammar,
then prepared reflected mixed bit/byte transport. Do not interpret the latest
owner documentation commit as external CI qualification.

### MSVC Debug CI repair

CI logs for owner `860a526` identify C4702 in the full-transfer instantiation
of mixed Wire validation. The repair on descendant `bbed8cf` uses a constexpr
else to discard the unreachable token/extent branch; full transfers remain
forbidden for reconciliation scopes and valid elsewhere. Three affected
strict Clang 17 targets and CTest suites passed (0.11 s). No local MSVC,
pinned formatting or fresh Doxygen. Re-run the full external matrix before
qualifying this checkpoint; no feature changes in this repair. See verification
history for exact scope.

### Embedded selected schema direction and Text revision 6

Starting at CI repair `16a377154f6edfa33fd52f2f5f21775f01b8ad40`, the owner
favored actual embedded document-specific class schemas over requiring a
mutable external schema. External/assumed knowledge remains opt-in; named
resources do not require redundant manifests or content digests. Resource
contents may change; optional content fingerprints are separate revision
observations. See the governing design's final section. Revision 6
(`withSelectedSchema()`) projects portable runtime declarations onto observed
object classes and ancestry, retaining revision 5 layout evidence, all four
modes, and ordinary transactional resolution. Unused unsupported descriptors
no longer block writing. Native binding and custom codec prerequisites remain
host-supplied. No defaults changed. Next: improve editable class metadata,
complete semantic/dynamic type knowledge and test named resource resolution
with selected schemas; then prepare mixed bit/byte reflected transport.
MSVC repair still awaits the owner's external rerun; last confirmed full
external qualification is `7d9ebdc`. Do not recreate `old_main`.

### Named resource identity regression

Revision 6 now has an end-to-end resource identity regression: the same
selected schema and payload names decode with reordered slots, an extra
unrelated entry and updated payloads in a separately bound catalog. No
payload load is needed for writing, reading or identical re-export. Missing
names fail; failed direct-object reads retain the prior destination and
reference counts. This exercises existing name-resolution behavior rather
than introducing a second manifest or a digest. Next: editable metadata,
remaining semantic/dynamic knowledge and prepared mixed bit/byte transport.

### Reflected encoding/framing coverage

Starting at `dd869a4`, six new profile-local definition classes expose
base-128 integer/index order, Unicode scalar indices, Unicode strings with
independent length unit and index codec, indented fields, and framed strings.
All use the existing typed registry, immutable prepared plan, and independent
bootstrap; no old declaration schema or default bytes changed. Actual cyclic
Wire graphs use Unicode values and big-endian base-128 integers; a Text graph
uses Base64 inside configurable indentation. Invalid parameters, dependency
families and incompatible raw Text payloads are rejected. See verification
history. Remaining policy coverage, mixed bit/byte reflected operations and
read-time knowledge remain outstanding.

### Reflected structural layout policies

Starting at `5978e3c`, `CPhysicalTextSyntaxDefinition` selects the existing
bounded native Text syntax with `text.syntax`; `CPhysicalBinaryLayoutDefinition`
selects magic, ordered built-in sections, string representation/offsets,
reference encoding, schema supply, framing, evolution and explicit external
class versions with `binary.layout`. `CPhysicalClassVersion` is a reflected
name/version pair. Apply layout before other bindings; preserve unrelated base
choices and validate the combined plan. Explicit sectioned layout requires
revision > 1. Both are ordinary data and copied into the prepared plan; no
legacy record/default changes. External versions are not historical schemas.
Remaining: additional component/policy coverage (including Text envelopes),
prepared mixed bit/byte reflected operations, read-time knowledge, explicit
nested plan binding, storage adapters, negotiated Wire configuration, historical
assets and ALife. See verification history for qualified scope.

### Supplementary Text layouts

`TextClassLayoutPolicy::SUPPLEMENTARY` via
`CTextRuntimeSchemaEnvelope::withClassLayoutPolicy()` selects coverage
independently of physical revisions 3--6. Known used entries and their
ancestors are compared when supplied, missing entries tolerated, unused
entries ignored. Exact remains the default. Preserve existing host class
allowlist and explicit unknown authorization. Named unknown roots recover
through ordinary tree/graph population handling; re-export describes only
the authoritative native base, never the placeholder or guessed logical
layout. A structurally valid counted inventory is required (may be empty).
Portable declarations are still eagerly installed; missing/unused layout
coverage does not yet relax their installation contract. Conflicting used
known shapes still reject. See design/roadmap for independent future
conflict, optional framing, selective runtime declaration and inference
policies. Strict Clang Debug schema suite including independent header
probe passed; see verification history. No default or physical revision
change.

### On-demand portable Text schema consultation

`TextRuntimeDeclarationPolicy::ON_DEMAND` through
`withRuntimeDeclarationPolicy()` is a separate installation policy; select
supplementary coverage first for revisions with layouts. Revisions/bytes and
legacy eager selection unchanged. The operation-local declaration index
checks unique names and aggregate bounds. Native/contextual classes and
host loaders take priority; a missing name selects its parent-first local
closure. Selected known runtime ancestors must match authoritative parent,
own property names/order/presentation and semantic descriptor equality.
Install through the original class-only savepoint within the outer asset
transaction. Unavailable codecs or missing parent/authorized bridge or
immutable/strict context leave the class unresolved for the existing host
policy. Invalid materializable selected schema or conflicts fail. No
native class mutation, no automatic mode change. A selected declaration
that cannot be materialized is not yet retained as metadata on the
recovered object; ordinary unknown observations and host candidate probes
remain available. See verification-history for actual tests. Follow-up:
retained/provenance-tagged metadata and safe partial-schema inference,
advisory mismatch policy, optional tagged grammar, reflected envelope
configuration, then remaining prepared mixed bit/byte execution and roadmap.


### Host-driven Text layout mismatch events

Revisions 3--6 accept `withClassLayoutMismatchHandler()` and independently
`withClassLayoutMismatchPolicy()`. Default `REQUIRE_MATCH` without handler
is unchanged. Event `CTextClassLayoutMismatch` includes the resolved class,
stored local layout, stored and selected parent names, and effective local
property descriptions. Trusted synchronous handler sees active context and
returns `RECHECK` (shim must now match), `ACCEPT` (specific effective layout
comparison waived), or `REJECT`. Matching selected profiles require no event;
explicit `ALLOW_MISMATCH` bypasses notification without waiving coverage,
identity, descriptor construction or actual decoding. Exact coverage checks
all entries; supplementary checks encountered known classes and ancestors,
including embedded values. Missing/unused supplementary layouts do not
notify. Mode transition and profile selection are application-controlled and
staged with the enclosing read. No native mutation, no reentrancy, only stage
a shim for the reported class; borrowed event views expire after the call.
Resolved identity cannot be changed by the event. External callback effects
are not rolled back. Unknown names, unavailable shape descriptors and
portable installation conflicts remain distinct paths. No Binary/Wire event
integration, reflected policy declarations or default changes in this slice.

### Native event listener foundation

`lo6rs/event.hpp` declares polymorphic `CEvent` and `CEventListener` with
empty virtual `receiveEvent(const CEvent&)`. All CObjects inherit the
listener, including generated native unknown/runtime bridges. No reflected
base/property, implicit dispatch, subscriptions, ownership or script bridge.
Synchronous borrowed event; applications choose routing/type discrimination.
Native ABI changes, rebuild consumers. Keep existing trusted serialization
callback decisions separate from generic notification. See verification
history for focused test scope.

The existing `CTextClassLayoutMismatch` now derives from `CEvent`, so a
trusted mismatch callback may forward it to CObject listeners explicitly.
No automatic dispatch or changes to RECHECK/ACCEPT/REJECT, transactions,
physical bytes or permissions. The event retains its borrowed evidence and
positional construction but is no longer a C++ aggregate.

### Reflected Text envelope configuration

`lo6rs/text_schema_configuration.hpp` adds `CTextSchemaConfiguration` (record
version 1): existing envelope revisions 1--6 and coverage, declaration timing,
mismatch policy. Host strictly decodes using separate bootstrap format,
inspects/approves, calls `prepare(handler)` to copy/validate; callback and
asset context policy remain trusted separate inputs. Revisions 1--2 reject
non-default layout/mismatch policy or layout handler; on-demand is allowed
without layouts, otherwise requires supplementary coverage. Unknown versions,
revisions, invalid enum values and retained supplemental records reject.
No changes to existing profile schemas, format bytes or defaults. Remaining
optional metadata framing, partial-schema inference/provenance, other reader
knowledge events, mixed bit/byte execution and historical qualification remain.

### Tagged optional Text metadata

`CTextRuntimeSchemaEnvelope::withOptionalSchemaSections()` selects revision 7,
using revision 6 document-selected runtime declarations and layout evidence.
After mode magic: optional `schema\n` frame, optional `layouts\n` frame,
mandatory `payload\n` frame. Each uses existing indented framing. Writer
emits both metadata sections; reader may omit either, with unchanged exact
or supplementary coverage, eager/on-demand declaration and mismatch policies.
Strict required knowledge remains strict; no mode escalation. Inspection
returns empty metadata for omission, leaves next tag unconsumed; full read
rejects duplicate/reordered/unknown/truncated tags. `CTextSchemaConfiguration`
record version 1 selects revision 7. Earlier physical bytes/defaults unchanged.
Remaining: editable inner metadata, partial inference/provenance and retention,
other compatibility events, mixed bit/byte operations and qualification.

### Presence-aware Text metadata inspection

`CTextSchemaMetadata` exposes optional portable declarations and layout
inventory (absence versus explicitly empty). `inspectTreeMetadata()`,
`inspectGraphMetadata()`, `inspectForestMetadata()`, `inspectObjectMetadata()`
consume the prelude including revision 7's payload tag, not the payload frame.
One aggregate prelude byte limit; shared parser with complete reads. No
installation, native comparison, compatibility callbacks or payload validity
claim. Original inspection APIs retain their signatures and empty fallback.
For subsequent full read start at header. No new revision or default change.

### Read-only authoritative definitions

Owner clarified that compiled-in class/property definitions must be read-only
and manually editable inner schema grammar is not a priority. Existing
`CObjectView` definition-object flag, published class builder checks and
inspection-only metaclasses remain; all five base metaclasses now expose
`definitionReadOnly()` explicitly. `setDynamicProperties()` rejects definition
objects. `CProperty::readOnly()` still means instance field mutability, not
descriptor mutability. Detached portable records and reflected configuration
remain ordinary data, not native bindings. No physical format change.

### Independent Text writer metadata selection

`TextSchemaEmission` and `withMetadataEmission()` select ALL (default),
DECLARATIONS_ONLY, LAYOUTS_ONLY or NONE on the prepared revision 7 envelope.
Earlier revisions reject the option. Writer skips omitted metadata work;
identity-only capture preserves selected runtime ancestry without describing
layouts. No change to read policies, required knowledge, physical framing or
prior bytes. Existing reflected Text configuration v1 is unchanged; a
versioned declaration exposing the new choice remains outstanding.

### Reflected event base

Owner's complete bundle `3e2b4de27ba9802ceae0c29a7f145e5baad46013` includes
formatting and generated API documentation. `lo6rs/event.hpp` now defines
`CEvent : CObject`, a registered native descriptor with no local fields
and automatic native bridges. `lo6rs/event_listener.hpp` is the independent
lightweight interface (forward-declared event), included by the object base.
Applications declare derived event payloads with ordinary reflection macros.
Text/Binary/static Wire graphs can carry ordinary events; delivery remains
explicit and never occurs on decode. The borrowed `CTextClassLayoutMismatch`
has a distinct inspection-only, nonconstructible descriptor, preventing
accidental empty event serialization or reconstruction. Native consumers
need rebuilding. No automatic routing, new protocol or format defaults.

### Versioned reflected Text metadata emission

`CTextSchemaConfigurationV2` holds `m_version = 2`, embedded version 1
settings `m_base`, and `m_emission` (default ALL). Its prepare validates
both records, applies emission only on revision 7; ALL alone is valid for
older revisions. Version 1's class/property contract is unchanged. Both
records reject retained supplemental data. Bootstrap is independently
selected; host supplies handlers and contextual permissions. No changes to
physical document revisions/defaults.

### Independent IEEE floating representation

`CStreamValueConfiguration::m_pFloatingBits` and reflected `floating.bits`
are independent optional bindings to the existing unsigned representation
codec family. Native floating values transport their IEEE binary32/binary64
patterns rather than numeric integer conversions; a missing binding uses the
legacy native codec. Compiler validates representation and boundaries; custom
Binary revision rules and native semantic validation remain in force. Text
with a non-native floating binding cannot claim native opaque provenance.
Prepared plans remain immutable; no default changes. Shared bit/byte document
execution and approximate floating representations remain outstanding.

### Floating values on bit cursors

`CBitFloatingCodec<T>` (32/64-bit IEEE storage) wraps the existing unsigned
bit codec with exact bit casts and operates on both cursor families. No
implicit alignment or floating arithmetic conversion. Failed reads do not
change the result, while stream I/O errors remain terminal. Mixed bit fields,
floating fields and an explicitly aligned existing byte codec use one cursor.
This is a primitive, not integrated into reflected property traversal or
reflected bit-component configuration. See the current serialization status
breakdown for the remaining integration and release work.

### Preliminary GCC event-test repair

At `60a7207` the owner reported a GCC CI regression (logs pending). Local
strict GCC 14.2 Debug reproduced `-Werror=dangling-reference` in the event
fixture's runtime descriptor registration. Use its permanently registered
address instead of a reference bound to the ownership-transfer expression;
assert object descriptor identity. Five focused core CTest suites passed.
The first two-job local build hit the container's 4 GiB memory limit; serial
compilation succeeded without altering flags. No change to CI settings.
Investigate the actual CI logs when available; no full GCC SDK/Release/coverage
or external qualification is implied. Resume integration work only after
addressing confirmed CI failures.

### Confirmed GCC regression, discretionary naming and Boolean configuration

The owner-supplied log archive `logs_129995287885.zip` confirms the earlier
`07d14d36` event fixture repair addresses the only reported GCC source error.
No change to flags or long-double representation. All external qualification
of subsequent commits is pending. The style commit `862f20e1` makes p/b/s
and `_ptr`/`_bool`/`_str`/`_cstr` designations discretionary; scope/casing and
explicit marker correctness remain mechanically checked. Use five-character
base names only as a search heuristic. Prefer `ptr` over `p` outside lambdas
or tight loops and `cstr` over `cs` when termination is guaranteed. The first
reviewed naming tranche `780174ec` changes 70 C++ files, removes 518 `p_ptr`
tokens, clarifies predicates and strings, and leaves macro/SDK cases and the
remaining candidate review outstanding. Preserve reflected/serialized names.

Independent Boolean byte-stream values can now use `integer_boolean`,
`CStreamValueConfiguration::m_pBooleans` and the reflected `boolean` slot with
`CPhysicalBooleanDefinition`. Child integer dependencies, distinct checked
false/true patterns, representation and boundary validation, native fallback,
no native opaque provenance for custom Text and immutable prepared parameters.
This closes the initial Boolean byte/text representation item, not the
shared bit/byte property execution item. Next prioritize shared cursor
execution on a bounded real reflected fixture rather than expanding codecs
without an actual layout requirement.
The three new Boolean numeric/profile suites passed strict Clang 17 Debug
(0.10 s) and GCC 14.2 Debug (0.11 s) builds and CTest. Full external CI,
optional SDKs, pinned formatting and fresh Doxygen still pending.


### Owner-approved development order (2026-12-08)

Read [the governing roadmap](../roadmap.md#owner-approved-sequence-2026-12-08)
first for scheduling. Next implement a real mixed bit/byte reflected property
fixture and integrate it into prepared execution. The public-documentation scope
review is complete. Then implement enum-named configurable serialization modes
(library Text/Binary/Wire plus application enums using nonconflicting numeric IDs)
with an `unsigned int` dispatcher parameter/registry key, and virtual per-class
selection/redirection/refusal. Resolve physical plans before
I/O and use explicit nested boundaries. See the
[dispatch design](../serialization-design-2026-12-07.md#named-serialization-types-and-virtual-dispatch-2026-12-08).
After those features, raise both libraries independently above 20% on the
published non-throw branch-record metric, review documentation for current,
natural readable prose and navigation, then repeat source clarity refactoring
with a 200–250-line review heuristic. Subsequently raise coverage in roughly
10–20 percentage-point steps until both exceed 80%. Fresh baseline required;
no coverage claim based on a stale badge or failed CI. Keep other outstanding
serialization and acceptance obligations visible, but do not let speculative
feature expansion postpone this quality sequence. This checkpoint is
planning-only; no further C++ implementation changes.

### Roadmap clarification and documentation scope (2026-12-08)

The owner selected the shared `unsigned int` mode ID space instead of distinct
enum-domain keys. The public documentation now focuses on general library
capabilities. Keep application-specific observations out of tracked guides.
The proposed coverage compromise is recorded in the governing roadmap for
owner review; thresholds remain above 20% initially and above 80% eventually
for each library. Public-name audit tests include an ignored local-notes
exclusion. No serialization feature, coverage or external CI claim is made.
Resume phase 1 next.

### Shared bit/byte direct-object checkpoint (2026-12-08)

The phase-1 fixture is implemented using `CStreamConfiguration::m_bitObject`,
`CStreamBitObjectConfiguration`, and the existing `CCompiledStreamFormat`
(and common `CCompiledDocumentFormat`) direct-object operations. Two-bit
Boolean patterns share a cursor with independently selected byte integer
encodings. Explicit internal alignment and final padding are independent;
frame prefix counts meaningful bits and has its own index codec. The read
validates exact frame and caller-supplied byte extent before applying staged
values. Unknown layouts, Text, byte Boolean conflicts and other document
shapes are rejected under this opt-in plan. Normal profiles are unchanged.
The portable reflected registry does not yet expose this mixed-object option;
property-specific, graph and nested bit execution remain outstanding. Next
implement the application-defined unsigned-int mode registry (phase 2),
then virtual class-specific selection (phase 3). Do not let unrelated codec
expansion postpone the quality phases. Keep application-specific research in
the separately maintained local notes only.

### Named serialization modes and class-specific selection (2026-12-08)

Owner baseline `f41444b` includes pinned formatting and regenerated API docs
for the mixed-object checkpoint; CI was running when supplied. Registry
checkpoint `890461d` establishes shared unsigned IDs, built-in Text/Binary/Wire
IDs 0–2, independent application registries, explicit replacement, immutable
owning snapshots and rejection of invalid, duplicate or unknown modes.
`CObject::selectSerialization` is an inherited virtual hook with no new
reflection/macro dependency. Named `serialize` and bounded `deserialize`
select once before I/O; `registry.select` can select a root tree/graph plan.
New-root reads require a host-known plan, and nested independent payloads
require explicit application framing. Automatic nested selection and
newly allocated class policy discovery are not implemented; do not silently
switch a grammar during traversal. This changes the native CObject ABI;
rebuild consumers. Explicit compiled APIs remain unchanged.

Next: establish a fresh comparable GCC coverage baseline for LO6RS and ILCPL,
then add meaningful branch tests until each independently exceeds 20%.
Proceed to documentation and source clarity, then later 10–20 point
coverage tranches toward >80%. The proposed interleaving of later coverage
and acceptance work still awaits owner approval. Retain broader serialization
integration as explicit follow-up work and address concrete prerequisites as
needed. Keep application-specific research in the separate local archive.

### Initial coverage recovery checkpoint (2026-12-08)

Phase 4 is active. See [coverage recovery](coverage-recovery.md) for exact
workloads, counts and scope. GCC 14.2 exposed a dispatch narrow-header
regression, repaired in `e4c1533` with explicit default-registry convenience
overloads. Test tranche `0bb0d97` adds meaningful conversion, native class
and bit-stream failure tests. The fixed native ILCPL workload improves from
38.31% to 38.73% (35/35 suites); selected LO6RS from 17.06% to 17.12%
(11/11 suites), with unchanged denominators. Optional SDKs and the full
LO6RS workload are absent from these local reports. Obtain complete CI
coverage artifacts; prioritize additional reader/rollback, resource and
class/codec tests. Do not claim the >20% milestone yet. Retain the private
acceptance roadmap separately; do not advance to the clarity phase until
both libraries meet the agreed initial coverage criterion.

### Second coverage tranche (2026-12-08)

`60ef121` adds behavior assertions to reader knowledge, recovered scalar
ranges (all ten supported storage types) and indexed resource mappings.
Three changed strict Clang suites and eighteen selected instrumented GCC core
suites pass. The expanded GCC workload measures 24787/126944 non-throw
records (19.53%), 25195/163683 raw records (15.39%) and 10640/14099 lines
(75.47%). Its denominator differs from the earlier eleven-suite workload;
do not describe the increase as a controlled test-only gain. Isolated
reader-knowledge non-throw records improve 103/109 to 108/109. ILCPL's prior
native 38.73% is unchanged as the latest measurement. No full external CI
coverage claim; phase 4 remains open. See [coverage recovery](coverage-recovery.md)
for exact scope. Next obtain full CI reports, expand missing workload coverage
and target native values, reference binding, graph and schema failure paths.
Preserve the separate local acceptance roadmap and original research archive.

### Third coverage tranche (2026-12-08)

`f088d38` strengthens independent native value lifetime, descriptor interning
and validated assignment versus rollback restoration. Strict Clang and GCC
pass. Expanded instrumented core workload passes 24/24 (0.46 s), including
resource properties, reflection value-only/layout, runtime values/native
probe and reconstruction factories. It measures 27931/153755 (18.17%)
non-throw records, 28383/198263 (14.32%) raw and 10905/14339 (76.05%) lines.
The lower rate reflects a different denominator, not a like-for-like
regression. Isolated native type header improves 30/153 to 49/153. See
[coverage recovery](coverage-recovery.md) for exact scope. ILCPL's last
native result remains 38.73%. Phase 4 stays open: obtain the full CI reports,
then use stable workload comparisons and focus on meaningful missing
behavior. Keep the separate private roadmap and research archive; do not
advance to clarity work on the basis of partial coverage alone.

### Fourth coverage tranche (2026-12-08)

`1f20ac3` strengthens reconstruction factory validation, parameter stream
boundaries and resource-reference rollback after callback rejection. Strict
Clang 17 passes both modified suites. Strict GCC 14.2 instrumented runs pass
24/24 (0.55 s), the same test invocations and identical measured denominators
as the third tranche: 28262/153755 (18.38%) non-throw records,
28716/198263 (14.48%) raw and 10908/14339 (76.07%) lines. An additional
331 non-throw records are exercised; object construction improves 54/288
to 82/288. See [coverage recovery](coverage-recovery.md). Phase 4 remains
open; acquire the full CI coverage artifacts, keep comparisons stable and
focus next on direct reference resolver/discovery contracts, schema and graph
failure cases. ILCPL last native result is 38.73%, not remeasured. Keep
private acceptance objectives in the local archive and public docs generic.

### Fifth coverage tranche (2026-12-08)

`d5d67f3` adds direct shared-reference discovery, resolution, ownership and
document edge hook regression cases across Text, Binary and Wire within
the existing graph rollback suite. Strict Clang 17 passes 1/1; GCC 14.2
Debug coverage passes the same 24 invocations (0.48 s) with identical
denominators and 51 measured/executed object reports: 28475/153755 (18.52%)
non-throw, 28933/198263 (14.59%) raw, 10932/14339 (76.24%) lines. The
reference codec header improves 174/5580 to 341/5580 non-throw records.
See [coverage recovery](coverage-recovery.md). Phase 4 remains open; get
complete CI coverage artifacts and prioritize portable schema validation,
reference ownership and graph failure paths. Native ILCPL last 38.73%,
not remeasured. Keep the local acceptance roadmap separate.

### Sixth coverage tranche (2026-12-08)

`cf04b01` exercises borrowed, const and weak reference contracts and bounded
stored class dictionary validation in two existing suites. Strict Clang 17
passes 2/2 (0.17 s); GCC 14.2 Debug coverage passes the same 24 invocations
(0.46 s). New inline/template instantiations change measured denominators:
28550/153894 (18.55%) non-throw, 29016/198455 (14.62%) raw, 10952/14350
(76.32%) lines. Non-throw hits increase by 75, measured records by 139; both
reports contain 51 measured/executed objects. Reference codecs improve to
384/5696 and stored class dictionary storage to 124/146. See [coverage
recovery](coverage-recovery.md). Phase 4 remains open; prioritize complete
CI coverage evidence and substantial genuine behavior gaps. Native ILCPL
last 38.73%, not remeasured. Keep private application acceptance separate.
