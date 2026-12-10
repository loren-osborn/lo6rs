# LO6RS development status — December 8, 2026

> **Current direction (December 8, 2026):** The owner approved application-controlled class representation, migration of geometry/color to ordinary reflected objects with preserved default representations, and eventual extraction of the image type into an application example. Direct scalar and initial compound integration is implemented, including reflected metadata, complete-record checks and explicit exact-class inline bodies. The former image implementation is now in a deprecated header with compatibility forwarding. Follow the [governing migration roadmap](../roadmap.md#owner-approved-class-representation-and-value-class-migration-2026-12-08). Continue clarity alongside features; numerical branch gates and new coverage machinery remain deferred. Older checkpoints below are historical.

This is a snapshot of the current implementation, not a replacement for the
[governing design](../serialization-design-2026-12-07.md),
[serialization roadmap](serialization-roadmap.md), or
[verification history](../verification-history.md). The latest owner starting
commit for the clarity pass is `2ab1e3b`; last owner-confirmed full external CI is `7d9ebdc`.
The current branch is an advanced alpha toward 0.1.0. No new default was
promoted. Implemented means a working capability with tests in the scope
specified, not a production-ready or externally qualified release.

## Latest checkpoint: bounded Binary/Wire traversal (December 9)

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

From `f607bac2`, two implementation commits establish qualified direct-object
selection in sectioned dictionary Binary. `71e49e72` supplies optional stable
physical record shapes for native scalars, positional/counted record framing,
explicit nested bodies and recognized counted collection codecs. Other
callbacks may declare a trusted exact description; undescribed executable
records remain valid for existing standalone use. `2d078dd7` encodes selected
body evidence in containing class and collection schemas, using operation-local
cache and exact schema reconciliation. Prototype selection is independent of
unread values and each actual selection is checked; explicit class overrides
remain authoritative. No new document envelope, dictionary or historical
encoding is introduced. The complete class description can be inspected
without executing native factories or body codecs.

The focused dictionary suite covers all five modern reflected geometry
classes, sequences and optionals, stable string dictionary services, repeated
strings and root metadata, incompatible physical field order, empty collection
schema, value-dependent selection, source metadata refusal, malformed late
body length with rollback, truncated input, byte budget, and registry snapshot
stability. Unsupported traversal/recovery contexts remain fail-closed. See
[named serialization](../named-serialization.md#opt-in-bounded-binary-and-wire-embedded-bodies).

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

The next milestone is Binary/Wire traversal identity and ownership integration
with the same bounded body and schema contracts. Do not enable graph/tree
selection until discovery, references, aliasing, ownership, and failure
atomicity are independently demonstrated. Additional record component evidence,
legacy bridge retirement, image extraction, supplementary metadata, portable
declarations and external release qualification remain open.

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

From `a8a1dbaf` through `e6700ee0`, add a reusable explicit historical field
projection (`legacy_geometry_field()`) for all five modern reflected geometry
classes and optional/vector composition. Twelve immutable historical complete
object/tree/graph documents from the pre-migration revision are accepted in
Text, packed Binary, Wire and dictionary Binary. Fifteen additional original
value bodies are accepted using generic structural layouts, without the field
projection. All exact re-encodings, constraints, metadata refusal, truncation
and explicit modern-format upgrades pass. Tests are synthetic old LO6RS
fixtures, not commercial title assets. No existing format or dependency change.
Historical constraints apply to the selected profile, not automatically to
modern editor constraints; native legacy geometry and existing ALife bridges
remain. Automatic nested Binary/Wire selection, actual consumer migration and
image extraction remain open. See [legacy geometry](../legacy-geometry.md).

Strict Clang 17 selected CTest 35/35 (0.49 s), nine compiled examples; strict
GCC 14.2 expanded compatibility suite; fixture SHA-256 checks, independent
header probe, public naming audit and 27/27 naming/style/reference tooling.
No claim of full external CI, full configured Binary rebuild, ALife, optional
SDKs, sanitizers, installed-package or pinned generated documentation checks.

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

Five feature/test commits from `4f875a15` through `633e45e8` establish the
separate `CVirtualMap`/`CMap<K,V>` hierarchy and ordinary reflection descriptor
`map_value_type()`. Native ordered map codecs and associative capabilities
supply existing wire bytes, editor/scripting operations, typed constraints,
resource and mapped graph traversal. Shared identity and dynamic properties
round-trip. Exact positional CObject lists can compose selected child layouts,
with an exclusive complete native Text list body and optional suffix.
`CPolygon<T>` is reflected, owns `CVariableList<CPoint<T>>`, and its direct
undecorated defaults match the old polygon bodies. Text can retain polygon
and vertex dynamic properties; fixed Binary/Wire reject unsupported metadata.
Application-selected vertex bodies are prepared independently of the polygon
class identity. Existing native polygon fields, including ALife, remain.
Ordinary nested dispatch, exact portable collection wrappers, generalized
structural collection bindings, image extraction and Binary/Wire supplementary
metadata remain outstanding. See [collections](../collections.md),
[reflected polygons](../semantic-types.md#reflected-polygons), and
[structural list composition](../record-layouts.md#compose-positional-reflected-lists).

Strict Clang 17 selected CTest 21/21 (0.14 s), seven compiled examples,
strict GCC 14.2 new suites 3/3, independent installed-package consumer and
header probes pass. Naming/style/reference tooling 27/27 and public type-name
audit pass. Full external CI, full ALife, sanitizer, optional SDK and pinned
format/generated reference qualification remain outstanding.

## Previous checkpoint: specialized Text objects (December 9)

Five feature/test commits from `2a9f2c5c` through `b84c5c5a` add configurable
punctuation framing, `tag(value)` extension entries, exact known-class Text
name envelopes, standalone canonical factory definitions and known-type native
vector element envelopes. The compiled example expresses the owner's line
syntax with an independently decorated point and line, no custom geometry
parser. Omitted class names are accepted for definite embedded values;
mismatches reject. New standalone definitions require the canonical class
name, compatible base and authorized factory. Names, body layout and metadata
are separate components. No default change, no ordinary document grammar
change, and no binary extension. Factory short aliases, pointer/graph identity
integration, configured lexical profiles, LO6RS-native list structural bindings
and polygon remain pending. See [specialized Text objects](../record-layouts.md#punctuation-delimited-text-bodies-and-object-identification).

Strict Clang 17 selected CTest 14/14 (0.11 s), GCC 14.2 structural Text suite,
independent header probes and naming/style/reference tests 27/27 passed.
No full external matrix, installed-package, sanitizer, optional SDK, or pinned
formatter/generated-reference qualification. Continue native maps, polygon,
ordinary nested dispatch and other roadmap items in small green increments.

## Previous checkpoint: optional typed Text dynamic extension (December 9)

Recovered `a4912207`, including the completed `CVirtualList` hierarchy and
positional list reflection (`4afd4ee`). The next five implementation/test
commits (`9928293`, `464739c`, `379d4e0`, `f9cac96`, `4a28ab0`) add bounded
record suffixes, the typed native Text extension, compositional metadata
coverage and transactional publication, default geometry adoption and
nonseekable/managed-setter rollback tests. A compact Text body can now end
with `+ { "name" = "tag" value; }`; undecorated bytes remain unchanged.
The default Text color/point/line/rectangle layouts opt in, including
explicitly selected nested points. The legacy array-shaped bridges and
ordinary nested dispatch have not been extended. Compact Binary/Wire and
retained generic metadata still reject when unsupported.

Strict Clang 17 CTest 12/12 (0.09 s), strict GCC 14.2 extension regression,
header probes, public name audit and naming/style/reference tests 27/27 pass.
Debug symbols suppressed locally after a build timeout; warning policy and
assertions unchanged. Full external CI, SDKs, sanitizer, installed-package,
pinned format/reference qualification remain open. Next native maps,
reflected polygon and nested selection, with explicitly configured
Binary/Wire supplementary representation to be designed separately. See
[Text extension guide](../record-layouts.md#optional-text-dynamic-property-extension).

## Previous checkpoint: reflected geometry (December 9)

`1e76d05` introduces reflected `CPoint<T>`, `CLine<T>` and `CRectangle<T>`
with ordinary coordinate/point descriptors and generic prepared structural
defaults. The integer direct Text, packed Binary and Wire bodies match the
old golden fixtures; double point bodies match the native descriptor.
Lines and rectangles prepare point-body selections against the active
registry, preserving snapshots, metadata rejection and transaction bounds.
ALife's optional waypoint uses the reflected point through a constrained
legacy array-shaped property descriptor, retaining its existing value body.
The native geometry types remain available. Ordinary nested document
traversal and reflected polygons, unified lists/maps, geometry presentation,
legacy bridge retirement and full image extraction are outstanding.

Strict Clang 17 selected CTest 3/3 passed (0.04 s); strict GCC 14.2 geometry
suite and independent installed-package consumer passed. Changed ALife ecology
scenario/test and steering sources compiled. The independent ALife model
contract checks the actual migrated optional property. Full ALife simulation,
external CI, SDKs, sanitizer qualification and pinned formatter/Doxygen
regeneration remain open. Numerical coverage machinery remains deferred.
See [reflected geometry](../semantic-types.md#reflected-points-lines-and-rectangles).

## Previous checkpoint: object-body preservation (December 9)

Starting from the reflected color checkpoint `248c6c4`, `3408616` adds
prepared `metadataCoverage()` and a shared rejection contract for fixed
bodies. Dynamic-property capability is determined by the presence of ordinary
tagged reflected traversal versus fixed ordered bindings. Ordinary traversal
requires the registered type vocabulary; fixed bodies, including nested
layouts and the legacy color descriptor, reject unsupported instance metadata.
Conditional retained-data replay is distinct from dynamic property support.
No implicit fallback, new default representation, or numerical coverage
machinery. The analysis is per body, not a graph-wide or arbitrary callback
fidelity proof. The reader must know the same selected layout and vocabulary.
The [programming guide](../record-layouts.md#object-metadata-preservation)
and compiled color example describe this contract.

Selected strict Clang 17 CTest 7/7 (0.04 s), strict GCC 14.2 expanded metadata
suite, independent header probe and naming/style/reference tools 27/27 pass.
Full CI, sanitizer, installed package, pinned formatter/Doxygen and optional
SDK qualification remain open. Continue actual geometry migrations and
collection consolidation under the preservation rule.

## Serialization and configuration

| Area | Current state | Work still needed |
| --- | --- | --- |
| Native object persistence | Established: direct object, tree, forest and graph, identity, cycles, transactional reconstruction; Text/Binary/static Wire | Broader configurations, actual legacy assets, full regression on final candidate |
| Semantic reflection | Established: read-only live class/property/type descriptors, semantic constraints, runtime classes and portable schema records | Complete portable semantic vocabulary, attributes/custom descriptors, durable context definitions |
| Physical representation | Substantial: independent integer, string, Unicode, index, framing, Base64, graph and structural policy components; reflected typed registry and immutable preparation | Remaining scalar/compound families, arbitrary property-level selections, nested plan binding, complete grammar composition |
| Floating point | Exact IEEE binary32/64 patterns in the prepared byte-stream value layer and memory/stream bit cursors | Approximate formats with explicit rounding/fidelity; actual shared bit-cursor property bindings |
| Boolean representation | Independent checked integer-pattern byte/text component and reflected definition; fixed bit patterns also implemented | Known-layout fixed-bit Boolean binding implemented; general per-property bindings, other encodings only as needed |
| Ordered structural layouts | Trusted native typed field plans, independent scalar/optional/sequence/nested values, existing count/marker boundaries, dependent raw extents, field-plan snapshots, shared byte budgets and initial typed local/derived metadata with checked earlier dependencies | Additional compound families, inline objects, multi-local dependencies and retained physical evidence, portable prepared profiles, generalized mixed bit/byte and nested selection |
| Reflected structural records | Native and runtime scalar, string, blob, sequence and optional bindings; exact class identity; derived locals and complete-record invariants; direct bounded read/write and property rollback; explicit known native inline bodies and vectors | Fixed arrays, associative containers, variants, automatic nested traversal, inline runtime-defined class storage and portable declarations |
| Geometry and image migration | Existing five geometric value families frozen in fifteen golden body fixtures; generic byte-buffer header and application frame example; image implementation relocated to deprecated header | Qualify compound/nested machinery before geometry conversion; migrate ALife and legacy image evidence before core removal |
| Mixed bit/byte execution | Working primitives and first prepared reflected direct-object integration: fixed-bit Boolean fields and ordinary byte properties share one bounded cursor; transactional read and exact bit extent | General property-specific bindings, portable configuration, graph and nested execution |
| Named serialization modes | Independent registry, built-in enum IDs 0–2, application enums, exact-class application overrides, virtual root/direct selection, explicit prepared inline structural selection, bounded direct restoration | Automatic nested selection and new-root class-policy discovery; full external qualification |
| Text schema | Opt-in revision 7; document-selected layouts/declarations, optional sections, configurable writer emission and reader coverage, all four modes, reflected configuration V2 | Partial-schema inference, preserving unresolved historical declarations, general provider integration and candidate qualification |
| Binary schema and dictionaries | Sectioned self-describing revision-5 candidate; embedded/external class and string dictionaries; ordered/indexed mappings and independent digest evidence | Complete semantic evidence, contextual compatibility callbacks, qualification and explicit default decision |
| Compatibility/recovery | Strict/translated/permissive contexts, transactional historical shims, named-field recovery, on-demand portable definitions, host Text mismatch event | Retain and consult partial/unmaterializable definitions; declaration, Binary and Wire conflict events; wider automatic compound inference |
| Resources | Named references follow current catalog identity, not contents; verified indexed mappings to native slots; stable slots/sorted traversal | Native catalog installation, wider contextual knowledge; optional content revision evidence where useful |
| Reader knowledge | Static scoped facts, derivation and dependency analysis for prepared Binary; Text metadata inspection distinguishes absence from presence | Actual read-time knowledge, provenance and alternatives across all formats; minimal required external knowledge |
| Physical placement/storage | Named buffers for all Binary modes, explicit routes, host publication transaction, segmented input | Concrete storage adapters, atomic cross-file publication implementation, fully streaming multi-source operation and explicit nested profiles |
| Wire | Static format plus explicit full/delta dictionary negotiation, fixed mixed sessions, gated providers, LWN1/LWR1/LWG1 frames, bounded capture/replay including LWM1 | Reflectable protocol/authority/strategy, adaptive full transfer, fragmentation, stronger digest, live transport/recovery, final protocol and replay contract |
| Events | CEvent is a reflected CObject; every CObject has a listener interface; cyclic application events travel through all three static formats and are delivered explicitly | Negotiated live event transport/routing when appropriate; broader compatibility event family. Borrowed diagnostics remain inspection-only |

The most consequential outstanding work is integration, not the number of
individual codecs. The library has reusable physical and semantic building
blocks, but no single prepared general-purpose document execution model yet
composes every one of them. The recent numeric commits advance exact float and Boolean configuration
and bit transport without claiming that final integration.

## Wider LO6RS and release readiness

| Area | Status |
| --- | --- |
| Native reflection, catalogs, editor foundation | Established in earlier checkpoints; scope and lifetime limits in [status](../status.md) |
| ILCPL | Production native invocation/overload/handle/callable integration implemented and historically qualified for its initial scope; independent engine work and full current regression remain separate |
| Optional scripting/UI/storage integrations | Node/Duktape/Lua and headless/stream/ncurses exercised historically; SDK/platform-specific qualification, Qt/ImGui and optional storage remain distinct |
| ALife | Existing integrated terminal acceptance app, not a new passing run for this checkpoint; rerun with current configured formats and adapters |
| Historical interoperability | Synthetic compatibility tests are not real external acceptance; obtain and exercise actual assets |
| Build portability | C++20 and minimal dependencies, temporary MSVC Boost.Any workaround retained; RTTI/exception-free library-wide qualification outstanding |
| Release | Advanced alpha, not a release candidate. Last confirmed external green `7d9ebdc`; owner formatting/Doxygen checkpoint `f41444b` and later commits unqualified as a complete matrix |

## Current development order (owner-approved December 8)

The [governing roadmap](../roadmap.md#owner-approved-sequence-2026-12-08)
recorded the following earlier priority sequence; the active migration roadmap above now governs:

1. Completed initial shared reflected bit/byte fixture using prepared direct-object operations.
2. Completed application-defined enum-named serialization types and unsigned registry lookup.
3. Initial virtual root/direct dispatch implemented, including explicit nested boundaries. General automatic nested selection and new-root reader policy discovery remain open.
4. Numerical GCC branch-record targets suspended; tests and diagnostic reports retained.
5. Documentation comprehensibility (active), including current reference generation.
6. Source comprehensibility refactor, reviewing files over roughly 200–250 lines.
7. Behavioral qualification alongside feature work; a validated coverage metric and numerical targets deferred.

The initial mixed-object fixture and named root/direct dispatch are implemented;
all remaining integration, storage, Wire and historical acceptance obligations
remain open. The owner approved moving beyond coverage machinery. See the
[governing roadmap](../roadmap.md#owner-approved-sequence-2026-12-08).

## This iteration's verification

Strict Clang 17 Debug: physical profiles and stream profiles rebuilt in the
first increment; numeric, bit cursor, bit stream, bit component and bit frame
suites rebuilt in the second. Seven selected CTest suites passed (0.13 s).
Focused numeric suite passed GCC 14.2 and Clang ASan/UBSan. Missing APIs failed
in test-first compilation. Independent header probes passed. Fresh pinned
clang-format 23.1.1 and Doxygen 1.18.0, all other current regression targets,
optional SDKs and external CI were not run. See the detailed verification
history for scope.

## Follow-up: naming policy, GCC repair and Boolean representation

The latest supplied GCC log archive confirms the already repaired event
fixture diagnostic (commit `07d14d36`). The three GCC configurations in
that archive failed; the other logged compiler jobs passed at `3e2b4de`.
The local GCC event test passed after the repair; full matrix qualification
remains outstanding. The style policy no longer mandates type markers;
first naming tranche `780174ec` is syntax-checked and focused-tested, but
not a complete review of every candidate. The independent Boolean binding
and reflected component have passed the strict Clang numeric and profile
suites. The immediate next implementation milestone is a bounded mixed-bit
reflected property plan with real reconstruction and transactional failure
checks, not a new default format. See verification history for exact scope.

The same three Boolean/profile targets also passed a strict GCC 14.2 Debug
rebuild and CTest run (0.11 s); complete matrix qualification remains open.

### Latest verification: shared bit/byte direct-object fixture

Strict Clang 17 Debug rebuilt and passed the bit-frame, stream-profile and
physical-profile suites (3/3, 0.12 s). Strict GCC 14.2 Debug rebuilt and passed
stream profiles (1/1, 0.03 s). The first-fixture phase criterion is met; the
next scheduled work is the numeric mode registry, then virtual dispatch.
Neither general bit-aware documents nor new external qualification is claimed.
See [verification history](../verification-history.md).

### Named-mode checkpoint verification

On owner baseline `f41444b`, strict Clang 17 Debug and GCC 14.2 Debug each
passed the two new named-mode suites (0.01 s each), with independent header
compilation. Clang also passed the rebuilt stream-profile and lightweight
reflection suites (0.03 s). Fresh pinned formatting and API regeneration,
external SDK/compiler CI, sanitizers and the branch-coverage baseline are
outstanding. No existing default profile is promoted or changed by the named
registry. See the verification history for the exact scope.

### Initial coverage recovery

Phase 4 is in progress; see [coverage recovery](coverage-recovery.md).
The narrow-header GCC dispatch failure is repaired. The first test tranche
raises selected LO6RS non-throw coverage from 17.06% to 17.12% and native
ILCPL from 38.31% to 38.73%, with fixed denominators. Eleven selected core
and all 35 native invocation suites pass. These are limited local workloads,
not complete CI coverage. The next phase remains contingent on comparable
full reports above 20% in each library.

### Second coverage tranche

Three existing core suites were strengthened at `60ef121`. All eighteen
selected GCC coverage suites pass; the expanded workload measures 19.53%
non-throw records and 75.47% lines. The earlier 17.12% core measurement uses
an eleven-suite denominator and is not directly comparable. Isolated
reader-knowledge coverage increases 103/109 to 108/109 non-throw records.
Three changed Clang suites pass. ILCPL's latest local native result remains
38.73%. See [coverage recovery](coverage-recovery.md). Full comparable CI
reports and the initial >20% milestone remain outstanding.

### Fourth coverage tranche

The same 24 selected instrumented GCC invocations pass after strengthening
reconstruction factory and resource rollback tests (`1f20ac3`). Non-throw
coverage improves from 18.17% to 18.38% with identical denominators; strict
Clang passes both modified suites. Full CI and the initial coverage milestone
remain outstanding. See [coverage recovery](coverage-recovery.md).

### Fifth coverage tranche

The fixed 24-invocation GCC workload passes after reference discovery and
ownership-aware edge service tests (`d5d67f3`). Non-throw coverage rises
from 18.38% to 18.52% (+213 records), with identical denominators. The
modified strict Clang suite passes. Full CI coverage and the initial
milestone remain outstanding. See [coverage recovery](coverage-recovery.md).

### Sixth coverage tranche

Two existing suites gain non-owning reference and stored class dictionary
validation tests (`cf04b01`). Strict Clang passes both; the same 24 selected
GCC instrumented invocations pass. Non-throw coverage is 18.55%, with 75
additional exercised and 139 additional measured records. The denominator
is not fixed because new inline/template operations are instantiated. Full
CI qualification and the initial coverage milestone remain outstanding.
See [coverage recovery](coverage-recovery.md).

### First documentation clarity tranche

The coverage-policy decision is recorded in `5c21d96`. `cbac373` adds a
compiled named-mode example and updates persistence, status, reference and
source navigation. Five strict Clang suites pass; the exact final example
also passes a strict GCC 14.2 standalone build. `44b45ca` adds ILCPL
control-block conflict rejection tests and clarifies the ownership contract;
strict Clang/GCC ordinary and no-runtime variants pass. No production C++
behavior, coverage instrumentation or warning policy changed. The current
[source cohesion inventory](source-cohesion-review-2026-12-08.md) prepares
phase 6, but documentation phase 5 remains active.

### Second clarity tranche

`afa2499` adds a compiled [physical profile guide](../physical-profile-guide.md)
and clearer boundaries between encodings, named modes, asset compatibility,
portable schemas and unknown recovery. `5f4e041` extracts the existing
Text/Wire execution from the common facade without altering definitions or
legacy includes. Strict Clang passes seven selected suites; strict GCC and a
separate installed-package Clang consumer pass the new example. Phase 5
remains active with the first bounded source-cohesion extraction complete.
Pinned reference generation is required because source locations moved.

### Third clarity tranche

`bea8e3d` characterizes persistent profile declaration schemas and factories.
`06ff9dd` separates declarations and registration from executable preparation,
with the original physical-profile include retained. The new narrower header
works independently, including an installed-package consumer. Seven selected
strict Clang tests and a standalone strict GCC declaration consumer pass.
No serialized identity, field order or implementation definition changes.
Documentation/source clarity remain in progress; coverage machinery remains
deferred. See [current cohesion review](source-cohesion-review-2026-12-08.md).

### Fourth clarity tranche

`7fbdcc5` adds exact embedded class layout comparison, `d73c2be` separates
physical class metadata encoding from dictionary state and reconciliation,
and `e9c380d` adds a compiled portable runtime-schema example and recovery
selection guide. Two baseline and four selected post-change strict Clang
suites pass. Both compilers accept the new narrow header with `CObject`
incomplete; the standalone installed-package GCC consumer passes. Clarity remains active; no format behavior or coverage rules
changed. See [current cohesion review](source-cohesion-review-2026-12-08.md).

### Fifth clarity tranche

Prepared adapter invocation, common native call machinery and free-function
registration have separate headers in ILCPL (`3539dcc`). Characterization
and native regression tests pass, including real RTTI/exception-disabled
variants; `31108aa` improves invocation guide navigation and ownership/error
contracts. No native call behavior or serialization policy change is intended.
Both clarity phases remain open, and numerical branch work remains deferred.
See the [current cohesion review](source-cohesion-review-2026-12-08.md).

### Sixth clarity tranche

Binary reader knowledge is now an independent configuration/section-plan
algorithm, not part of reconstruction traversal. The existing public method
forwards to it; the actual document/session ownership contract is unchanged.
New characterization verifies provider-free static analysis, logical section
dependencies and reusing the same profile and caller context after failure.
The compiled Binary guide distinguishes knowledge analysis, actual inspection
and reconstruction. Two baseline and four rebuilt strict Clang suites pass;
the exact guide example passes Clang CTest, GCC 14.2 and an installed Clang
consumer. Both independent header probes pass. Both clarity phases remain
active; numerical coverage remains deferred. See the [current cohesion
review](source-cohesion-review-2026-12-08.md).

## Ordered structural layout checkpoint

`09ef95a` adapts a concrete independent-consumer contribution into a general
structural value and ordered field layer. The original API and golden bytes
remain supported. Child builder alias mutation and root zero-depth acceptance
are corrected; exact-buffer reads and nested output share the remaining
physical byte budget. Standard, LO6RS and PMR strings/vectors are supported
within tested native bindings, including a non-default PMR resource for
nested sequence elements. The supplied count may come from a preceding field,
a fixed count, or the existing counted/marked collection codec. No default
format or automatic reflected dispatch is changed. See the
[guide](../record-layouts.md) and [verification history](../verification-history.md).

The owner approved functional integration as the next main workstream;
clarity remains ongoing, coverage machinery stays deferred and the
application-specific reader stays separate.

## Record-local metadata checkpoint

`fbcb9af` connects ordered layouts to the public header map, curated API
reference and physical profile guide. `a053ca0` adds typed local identities,
private read/write frames and explicit earlier-local dependencies for native
ordered layouts. A derived length/count no longer requires a semantic member.
A discriminator can select a value codec. Key copies identify the same local;
missing/forward/duplicate/moved-from keys are rejected before execution.
Nested records and repeated operations have independent frames. No portable
identity, automatic expression analysis, multi-local consumer, retained
physical evidence or reflected binding is claimed. Derived metadata can
normalize noncanonical representations.

The two [compiled ordered record examples](../record-layouts.md), strict Clang
8/8 selection, strict GCC record suite and focused sanitizer run pass. A
separate GCC installed consumer passes, including independent repeated
`record_locals.hpp`, `record_values.hpp` and `record_layout.hpp` inclusion.
The next concrete fixture is bounded reflected native property binding, then
runtime property binding with the same semantic validation and transactional
publication. The [roadmap](../roadmap.md#ordered-structural-layouts--active-feature-development)
now defines exit criteria through portable declarations, mixed transport,
nested selection, external knowledge, independent acceptance and release.
Full external CI and fresh pinned generated references remain outstanding.

## Latest checkpoint: application class representation

The three feature commits `9ce3bc9`, `3f4ae20` and `129c1ee` establish
application class policy, native/runtime scalar reflected records, independent
byte buffers and legacy geometry golden fixtures. The two new compiled guides
explain reflected coordinates and application-owned frames. Geometry remains
lightweight and legacy CImage remains available until the compound/nested
migration is qualified. Next: compound bindings, metadata and cross-field
validation, then nested representation selection. Strict Clang selected
CTest 9/9 (0.11 s); GCC 14.2 reflected-record suite passed; naming/style/reference
unit tests 27/27 passed. Full external CI, installed-package, sanitizer and
fresh pinned formatting/reference generation not qualified for this checkpoint.


## Reflected compound layouts (December 9)

`5939c11` extends direct exact-class structural plans to value-only strings,
byte buffers, sequences and optionals (including recursive compositions).
Semantic shape and native storage are checked together; ownership-bearing
properties remain rejected. The new blob value factories use a fixed extent or
an independent index encoding and check both the blob limit and remaining
physical bytes before resizing. Native and runtime PMR values use existing
assignment and snapshot contracts. Reflected typed local metadata and
complete-record `checkValues()` callbacks work without adding semantic
properties. Invalid complete values reject before setters; invalid final
values after managed setters follow snapshot restoration. Arbitrary setter
side effects are not transactional.

Final strict Clang 9/9 selected CTest invocations passed (0.05 s), including
existing image/geometry golden tests, named dispatch, reflected/native layouts
and three documentation programs. Strict GCC 14.2 suite and exact new guide
passed before the final const-reference callback adjustment; final Clang
verified that adjustment. An independent installed-package Clang consumer
passed the frame example and both repeated-header probes. 27 tooling unit tests passed. No default format,
legacy geometry/image type, dependency, coverage machinery or warning policy
changed. Nested object bodies and class selection remain the next milestone.
Pinned formatting, generated reference freshness, full external CI and
sanitizer qualification remain outstanding.

## Unified list checkpoint (December 9)

`4afd4ee` introduces `CVirtualList`, retains `CListBase` as the named-list
specialization, and adds fixed/variable positional value lists with ordinary
reflection descriptors that delegate to the existing array/vector machinery.
The [collection guide](../collections.md) documents index identity, edit
capabilities, descriptor compatibility and a compiled example. The new suite
checks polymorphic fixed/variable/named/resource access, negative and invalid
indices, semantic defaults and constraints, read-only resources, deletion and
reinstatement, exact native bytes, bounded/truncated reads, reflected property
round trips and ordinary metadata-preserving reflected point lists.

Strict Clang 9/9 selected CTest invocations passed (0.06 s); strict GCC 14.2
expanded suite and installed-package example and probe passed. Naming/style/
reference tooling unit tests passed 27/27. No default representation, dependency,
coverage machinery or warning policy changed. Initial storage requires copyable
assignable elements; list-specific ordered-layout binding, exact portable
storage reconstruction, broader ownership and editor/script qualification
remain open. `CVirtualMap`/`CMap` is the next milestone, then polygon migration.
Full external CI, sanitizers and pinned formatting/reference regeneration remain
outstanding.
