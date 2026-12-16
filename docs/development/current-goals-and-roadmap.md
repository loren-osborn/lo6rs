# LO6RS project goals and current roadmap — December 10, 2026

**Owner follow-up (December 16):** repair Doxygen configuration, document compiler-
and policy-dependent throwing APIs, regenerate and qualify the reference, and
track the separate matched registration macro generalization in the
[roadmap](../roadmap.md#doxygen-and-native-class-declaration-consistency--owner-direction-2026-12-16).
Preserve the exception/RTTI migration priorities and defer architectural macro
refactoring until its registration and linkage contracts are understood.

**Latest owner direction (December 14):** prioritize mandatory exception removal
using the [agreed design migration](../design-migration/decisions.md); monitor
CI performance rather than repeatedly diverting to speculative optimizations.
Root compatibility mapper owns global state; layered child mappers stage
changes for application-approved publication. Prefer constructing replacement
objects/graphs. Named configurable stream block dispatch, with application
policy for automatic versus deferred execution, is a roadmap requirement, not
an interruption of this migration. Request fresh CI logs when owner pushes.
Owner now recommends starting with the highest concentration of `try`/`catch` boundaries, then active `throw` diagnostics.
See [exception migration sprint 36](../design-migration/sprint-36.md) for the
latest implemented scope, verification and next blockers.
Use the [fresh exception-migration continuation prompt](exception-migration-continuation.md)
for the next engineering handoff.

**Purpose:** one current entry point for continuation, not a replacement for the
agreed design or permission to narrow release scope. This document reconciles
existing owner decisions with the completed bounded-transform increment and the
owner's latest CI report, the R12–R19 consumer addendum, and the subsequent
mixed-string and selected-region digest increment. Its starting bundle HEAD
was `5bcb49e1c0121f6d110a806e1fd5f5a27a67e83b`; see the
[mixed representation handoff](mixed-representation-handoff.md) for the new
qualification and limitations. The next [binary object checkpoint](binary-object-handoff.md)
starts from owner bundle `d3378057`, including the formatting/reference and
logo commits. Determine the actual `main` HEAD using Git.

**Owner follow-up (December 13):** record the low-priority GNU Make target for
local multi-compiler CI prequalification (GCC, Clang, MSVC via Wine on
non-Windows hosts) in the [roadmap](../roadmap.md). Continue build efficiency
first and compiler exception independence in parallel. Optional API throwing
conveniences remain controlled by `LO6RS_ENABLE_EXCEPTIONS` (default off).
The owner bundle `aa067df0` preserves `6e112c73` and adds formatting/reference
updates; do not treat it as externally green without new CI evidence.

**Current owner direction (December 13):** follow the [near-term engineering priorities](near-term-engineering-priorities.md): restore green CI, prioritize build and test efficiency in current development, and continue foundational RTTI/exception independence in parallel. Retain the original 45-second comparable behavioral test-execution aspiration; the owner now sets 45 minutes as an interim full-CI target and 10 minutes as the longer-term target. Repurpose existing CI jobs rather than add full builds for feature combinations. See [build efficiency](build-efficiency.md) for the latest local measurements, compiler-cache rollout and remaining qualification.

**Current qualification:** `c00835f1` is owner-confirmed green; later development
checkpoints have targeted local verification only. GCC Debug coverage is the
critical path (114m51s job, 98m59.85s instrumented build). Latest rollout enables
reviewed unity cohorts on GCC Debug/Release/coverage plus MSVC Release, with
opt-outs. Bounded parallel gcov processing preserves all existing metrics.
`-g1` remains opt-in. The measured pilot preserves the same 6720 source-line
inventory; five more covered lines and none lost. The full coverage comparison
and exact-candidate CI remain outstanding. See [build efficiency](build-efficiency.md)
and [continuation prompt](continuation-prompt.md).

**December 13 coverage follow-up:** exact report comparison tooling now checks
source-line identities and branch evidence. A four-suite GCC probe experiment
on `661e83e5` retained the complete parsed report but did not reduce compilation
time (48.22 to 50.38 seconds). The experimental flag changes were not adopted;
all independent probes remain instrumented. Coverage tooling passes 31 tests.
See [build efficiency](build-efficiency.md) for the measurements and the
remaining cache and full-report qualification. No new external CI result.

**December 13 stream/checksum consolidation:** a reviewed eighth cohort adds
four independent behavioral suites to existing consolidation-enabled lanes.
GCC coverage pilot 16.52 to 10.82 seconds; all 1377 measured and 1013 covered
LO6RS source lines identical, six probes independent and instrumented.
Four Clang separate tests and five GCC consolidated invocations pass.
See [build efficiency](build-efficiency.md); no full-CI speedup claim.

**December 13 scalar follow-up:** native Binary/Wire scalar read and write
operations now share a result-first implementation, including signed and IEEE
floating values. Both legacy formats delegate. Clang targeted CTest 14/14;
GCC/Clang standalone enabled and disabled compiler-feature modes plus disabled
ASan/UBSan pass. Two new isolated header probes supplement the previous 226;
no existing tests or coverage instrumentation removed. See
[portability restoration](portability-restoration.md). Full-core compiler
independence and exact-candidate external CI remain unqualified; no change to
immutable results, recovery authority, allocator/bootstrap or rollback policy.

**December 13 lexical result follow-up:** Text optional/required names, name
output and canonical decimal graph identity now have independent result-first
APIs, with legacy internal adapters delegating. No change to identity policy,
physical grammar, recovery authority or immutable ownership. Clang targeted
CTest 16/16, strict GCC/Clang enabled/disabled standalone suites and disabled
ASan/UBSan pass. Four new mode-specific independent header probes supplement
existing checks. See [portability restoration](portability-restoration.md) and
[error handling](../error-handling.md). Full exception independence remains
open; prioritize compound staging, explicit transactional restore/commit,
allocator policy and metadata early publication. Optional API throwing wrappers
remain governed by `LO6RS_ENABLE_EXCEPTIONS`, off by default. No new external
CI result; do not relax exact-object checks or coverage gates.

**Latest owner direction (December 13):** `CValueOrError<T, Err = CError>`
is an immutable typed outcome. Its private `std::variant<T, CFailure>` holds
an inline success or shared `const Err` with immutable per-result context.
`Err` must publicly derive from CError or be CError. `CResult<T, Err>` remains
an alias. Publish exclusively owned errors through `failure()`; share the
original typed error through `propagateFailure(child, frame)` without consuming
or modifying either outcome. `getValue()`/`getError()` return const borrows,
`value()` returns a checked const lvalue reference, and `shareError()` copies
an immutable diagnostic owner. Use result `context()`/`describeError()` for
full propagated context; the original error retains its own context. No public
variant, assignment or `takeError()`. Copy construction follows T's semantics;
whole-result moves may move a successful payload but preserve failures. Keep
move-only success inspectable, not extractable. Optional `valueOrThrow()` copies
success and shares failure; internal legacy bridge may move its local temporary.
Do not treat shallow const as deep const for pointer payloads. Local
64-bit scalar results now occupy 40 bytes instead of 16; string results remain
40 bytes. Reassess representation and performance without relaxing immutability.
See portability restoration for the targeted 15/15 Clang CTest checks, four
GCC/Clang modes, and disabled-feature sanitizers. Exact-candidate full CI
remains unverified.
The direct object/diagnostic header cycle has been removed; sprint 11 implemented
reflected CError inheritance and lazy metadata bootstrap. Native primitive,
Text, Binary/Wire output, strings and opaque edits already use owned results.
See [error handling](../error-handling.md) and [portability restoration](portability-restoration.md).
The final CNativeType versus extensible CNativeTypeBase split removes descriptor
RTTI; exact inline-object checks now use declared native identity and only
use `typeid` when compiler RTTI is already available. Core umbrella syntax
has passed GCC and Clang with RTTI disabled and exceptions enabled; the
existing reflected integration test is a no-RTTI gate for qualified non-MSVC
standard-any builds. An undeclared dynamic subclass through a declared base
reference cannot always be detected without RTTI. Causal errors and composed
exception carriers now exist; sprint 11 implemented the reflected CObject base
and diagnostic serialization. Metadata vocabulary construction/lookup now
has result APIs; full CType validation and class publication still require
migration. Continue complete result-first call chains, preserve application
compatibility authority, and establish explicit nonthrowing rollback/commit
contracts. Full compiler-exception independence and external matrix
qualification remain incomplete.

**Previous owner priority (December 11):** restore the original RTTI-independent,
exception-independent architecture with optional throwing convenience wrappers.
See [portability restoration](portability-restoration.md) for implementation
and mandatory release gates. Pause additional feature work during this correction.
The owner clarified that native CObject identity and casts belong to LO6RS,
not ILCPL. The second casting increment replaces the ILCPL casting token with
an initialization-independent LO6RS class token generated by native reflection
declarations, introduces purpose-specific capabilities for five non-CObject
cast sites and the private runtime storage query, and adds compiler capability
probes and opt-in verification. Complete-object offset semantics, remaining
native/format identity and checked type erasure, structured-result migration,
and full disabled-runtime qualification are outstanding.

**Prior owner priority (December 11):** implement the consolidated
[R20–R25 packed-stream requirements](packed-stream-requirements.md), preserving
all original goals, R01–R19, the pre-alpha policy and comprehensibility work.
The [packed-stream assessment](packed-stream-assessment.md) tracks implemented
subsets and open acceptance gates. The prior documentation-review sequence below
is historical context, not a prohibition on this expressly authorized feature work.

**Previous owner priority (December 10):** finish the bounded named-slot
increment, then pause feature development for the
[documentation and comprehensibility review](documentation-review.md).
The [named-slot handoff](named-record-slots-handoff.md) records the new
qualification. All technical requirements and release gates remain in force;
the continuation order below applies when the owner resumes feature work.
The December 11 review pass improves first-use paths and persistence choices;
see the [review findings](documentation-review.md#december-11-pass-first-use-and-conceptual-navigation).
The subsequent [advanced workflow pass](documentation-review.md#december-11-pass-advanced-programming-workflows)
adds a task-oriented guide, a compiled core-only transformation example and
updated contracts/source maps. All registered documentation examples passed.
The [interface comprehensibility pass](documentation-review.md#december-11-pass-interface-comprehensibility)
reorganizes `CReflectedRecordLayout` and exposes explicit class-policy choices
and the subsequent [pre-alpha cleanup](pre-alpha-policy.md) removes old
source entry points and moves historical geometry adapters into example-owned
qualification. The initial [options/context separation](../serialization-options.md)
now provides grouped caller configuration and fresh independent execution state.
Continue the wider public-interface and source/reference review
before further feature development.

## 1. Evidence and authority

- **Last owner-confirmed external CI green:**
  `684d0a2df764f3164387606e9a30e09aa968de13` (December 10 owner report).
  It contains the metadata snapshot fix, scoped external schemas and fixed-tag
  nested/nullable blocks, plus the owner's format/reference regeneration.
  No new individual job logs or run inventory accompanied this confirmation;
  do not infer additional configurations or publish unsupported claims.
- Subsequent implementation commits are `0ba0fc94` (approved polymorphic
  child definitions and counted sequences), `7472d2f9` (exact-extent/count-free
  sequences) and `9bf8a193` (bounded transforms and computed framing). They are
  all ancestors of the recovered `f299f098` baseline. Their recorded focused
  Clang, GCC, sanitizer, header-probe and historical fixture checks are useful
  evidence, not a complete external run. The last slice's archived CTest logs
  show 6/6 selected Clang tests with zlib enabled and 3/3 core/checksum tests
  with it disabled. The handoff records GCC 4/4, sanitizer 3/3 and 65/65 frozen
  checksums; this documentation update does not rerun those tests.
- The normative sources are [agreed design](../design-decisions-2026-11-25.md),
  [December 6–8 serialization design](../serialization-design-2026-12-07.md),
  [application authority and exclusive shims](../asset-contexts.md),
  [owner-approved roadmap](../roadmap.md) and [0.1.0 release plan](../release-plan.md).
  Later owner clarifications supersede conflicting older descriptions. The
  [implementation checklist](serialization-roadmap.md), [first consumer
  worklist](consumer-format-feedback.md), [derived consumer assessment R01–R11](derived-serialization-feedback.md),
  [historical object consumer assessment R12–R19](historical-object-consumer-feedback.md),
  and [supplementary metadata worklist](supplementary-metadata.md) expand their
  technical detail. They must not silently create or remove release gates.
  Consumer recommendations, proposed implementations and historical checkpoints
  are not new normative owner decisions. R01–R11 in the derived assessment
  are distinct from earlier review numbering such as native-bridge R04.

## 2. Durable project goals (traceability index)

LO6RS is the **List Oriented Rich Resource Reflection Retention Revision and
Reconstruction System for C++**. The objective is one extensible, application-
controlled infrastructure layer for native objects, reflected and runtime class
definitions, resource retention, serialization, reconstruction and editing.
The important demonstration is one native class model serving multiple games
with overlapping but divergent class descriptions, not just successive
versions of one game. LO6RS is not a game engine or a repository of historical
Velocity/Zax format knowledge. Maintain the following requirements together;
none is marked complete merely by being listed here.

| Goal | Contract and source of detail |
|---|---|
| Native model and semantic reflection | Ordinary C++20 members and direct access; static registration, single inheritance, semantic CType families, defaults, constraints, arrays, lists, maps, optional/variant, named enums and packed fields, native and contextual metadata; separate interaction and physical bindings. Read-only live descriptor self-reflection; portable trusted runtime declarations. See agreed design §§7, 9, 13–15, [semantic types](../semantic-types.md), [self-reflection](../self-reflection.md), [schema declarations](../schema-definitions.md). |
| Collections and resources | Separate ordinary value/owning/weak collections from named static/dynamic catalogs. Stable in-run indices and canonical named persistent identity, tombstones and same-name reinstatement, nullable/nonnullable retaining indices, checked shared setters and callbacks, retention independent of load/residency; explicit purge, supported intra-list cycle collection and cross-list dependency DAG. Successful prerequisite loading is not rolled back merely because a dependent fails. See agreed design §§1–5, [catalogs](../catalogs.md), [collections](../collections.md). |
| Application authority and multi-game shims | The application alone chooses validity permissions, profile and transitions. Already-permitted recovery needs no redundant approval; report outside-policy mismatches and reject if not authorized. Permissiveness is not authorization to replace the selected definition or ignore corruption. A per-class shim exclusively replaces the native class description in its context, across persistence and editing, including inheritance and repeated/nested encounters; no native retry/fallback. Different games need not be ordered by age. Do not mutate ordinary native reflection; preserve omitted state. See [asset contexts](../asset-contexts.md) and [authority clarification](compatibility-authority-2026-12-09.md). |
| Editing and localization | Backend-neutral property enumeration, five-tier override resolution, constraints, checked transactions, undo/redo, nested/compound navigation, contextual names/order/controls and safe mapped/synthetic edits; display localization separate from persistent/programmatic identity. Optional terminal, Qt, ncurses and Dear ImGui integration where supported. Read-only projection when a safe edit is not established. See agreed design §§6, 10, 14 and [editing](../editor-scripting.md), [localization](../localization.md). |
| Default persistence and identity | Useful merge-friendly Text, dictionary Binary (string/class information plus object data) and externally described Wire, alongside explicitly selected historical/packed profiles. Paired read/write, direct object, tree/forest (reject unsupported aliases/cycles), graph (shared identities and supported strong/weak/borrowed relationships and cycles), polymorphic factories, named resource mappings, exact boundaries and validation. Current native formats are provisional; retain independent historical fixtures for meaningful qualification under the [pre-alpha policy](pre-alpha-policy.md). Product and format revisions are independent. See agreed design §7 and [serialization](../serialization.md), [configured Binary](../configured-binary.md). |
| Extensible physical grammar | Compose encoding, framing, length/count units, bit/byte packing/order/alignment, character encoding and escaping, text-friendly or binary-only representations, dictionaries, independent buffers/files/sections, class/field and graph token representations. Keep physical plans fixed for an operation; named serialization modes and per-class selection may bind explicitly scoped nested plans. Prepare typed portable declarations through approved registries, not arbitrary executable input or runtime code generation. Default workflow stays simple; custom consumers can reuse components without editing core. See [serialization design](../serialization-design-2026-12-07.md), [stream formats](../stream-formats.md), [physical profiles](../physical-profile-guide.md), [record layouts](../record-layouts.md). |
| Unknown/recovered data and knowledge | Distinguish authoritative runtime definitions, inferred classes/properties, typed generic values and raw opaque bytes; require explicit policy and provenance for recovery, promotion and replay. A hash/selector cannot supply missing schema or dictionary data. Identify required versus optional information, scope, availability order, provided/derived/verified/approximated facts, and external high-fidelity sources. Distinguish exact semantic, structural and byte-exact recovery. Unknown unframed boundaries cannot be guessed. See [unknown recovery](../unknown-recovery.md), [fallback values](../fallback-values.md), [serialization design](../serialization-design-2026-12-07.md). |
| Retention of physical representations and supplementary metadata | Primary format remains independent of opt-in carrier; preserve primary bytes, provenance, typed destination paths, graph-node identity, schema applicability and transactional publication. Retain original physical fragments separately from ordinary semantic properties, with explicit dependency invalidation and regenerate/reject/archive policies. Multi-artifact publication and external data are application controlled. Never promise exact reconstruction from lossy data without adequate evidence. See [supplementary metadata](supplementary-metadata.md), derived assessment R09–R11. |
| Runtime classes and interlanguage invocation | Trusted authoritative runtime definitions and generated native unknown/runtime bridges, registered virtual method signatures and defaults. ILCPL remains independently usable and owns native type identity, signatures, overload matching, conversions, lifetime and invocation; CType owns semantic reflected values. Opaque checked script handles, methods/functions, optional Node/V8, Duktape and Lua adapters, no-engine core. See [runtime classes](../runtime-classes.md), [ILCPL integration](../ilcpl-integration.md), [ILCPL roadmap](../../embedded/ilcpl/docs/roadmap.md), [scripting](../scripting.md). |
| Compound migration | Reflected point/line/rectangle/polygon/color and general list/map/byte-buffer mechanisms; preserve historical bytes, constraints, dynamic metadata, editing and invocation. Concrete image/frame codecs and pixel/color conversion/dithering semantics belong to application/example or optional adapters, not core. Keep meaningful historical profiles as application/example qualification; no obligation to retain obsolete core adapters. See [legacy geometry](../legacy-geometry.md), [image extraction](image-extraction-2026-12-09.md). |
| Portability, allocation and dependencies | C++20, CMake >=3.20, optional GNU Make launcher, directly embeddable core, one linked allocator and consumer metadata provider, static-init/teardown and PMR boundaries. No intended permanent mandatory third-party library; temporary MSVC Boost.Any workaround remains until qualified removal; optional UI, engines, PhysicsFS, zlib. Initial single-threaded contract, no unsupported concurrency or real-time guarantee. Core umbrella has passed local RTTI-disabled compilation; the full core still requires compiler exceptions and external matrix qualification. ILCPL separately supports disabled variants. The owner reaffirmed RTTI and exception independence as mandatory, with optional throwing wrappers off by default. Both native-casting increments are scoped; qualify full disabled configurations before release. See [build](../build.md), [memory](../memory.md), agreed design §11 and ILCPL build/roadmap. |
| Engineering, examples and release | Strict TDD, no known-red commits, no relaxed warnings/assertions or silently rewritten expected fixtures, meaningful success/error/boundary/rollback tests, understandable cohesive sources and accurate docs, compiled examples, independent installed consumer, actual ALife and scene acceptance, independent historical/consumer format qualification within agreed scope, clean platform/SDK/optimized/sanitizer/fuzz matrix, pinned clang-format/Doxygen, license review and provisional MIT attribution. 45-second comparable serial-test goal remains visible, not a settled hard publication gate. Numerical 20%/80% branch coverage targets are explicitly deferred by the owner; retain tests and coverage diagnostics. Initial public release target is 0.1.0, not 1.0.0 or stable ABI/API promise. See [testing](../testing.md), [CI](../ci.md), [release plan](../release-plan.md), agreed design §§11–12,15. |

Research into joint recovery from JPEG/dithered representations, arbitrary 3D
reconstruction, additional codecs, arbitrary native vtable synthesis, general
concurrency, networking/replication and other new integrations must not become
unapproved release prerequisites. Distinguish existing negotiated-Wire protocol
work and current static Wire behavior from a commitment to a networking stack.
Keep consumer-specific historical research, proprietary fixtures and format
constants in the consumer repositories. Public acceptance uses neutral,
distributable fixtures, plus authentic consumer-side qualification where authorized.

## 3. Where we are on the original roadmap

No percentage is defensible: gates overlap and their remaining difficulty is not
proportional to their count. Current position is **pre-alpha: active
cross-subsystem implementation and qualification**, with the later release
candidate gate still ahead. The old phase/checkpoint records remain historical.

| Workstream | Current position and remaining scope |
|---|---|
| Gate A: default persistence | Initial exit evidence met at the recorded earlier full run, with explicit legacy migration, named enums, merge-friendly Text and polymorphic tree/graph operations. Preserve and requalify on exact final candidate. |
| Gate B: recovery/reflection | Substantial foundations verified; remaining contextual ownership, synthetic/managed/compound changes and audit of custom/recovery paths. No general context-leak or rollback claim yet. |
| Gate C: extension boundaries | Initial independent synthetic formats, named modes, mixed bit/byte reflected fixture, nested structural selection, records and portable components are implemented. Broader mixed/portable structural declarations, contextual evidence, retained representations and real consumer integration remain open. |
| Gate D: integrated acceptance | Significant ALife, scene, resource, real engine and historical test history, with the metadata fix now covered by owner-green CI at `684d0a2`. New opt-in codecs are focused-tested, not fresh full-candidate qualification. Cross-subsystem ownership/preservation, geometry bridges, installed and SDK qualification still required. |
| Gate E: release candidate | Not ready. Complete agreed open implementation and integration, review support/stability scope, regenerate pinned tools, then qualify exact candidate and publication materials. |

Owner-approved December 8 phases 1–3 have their initial scoped implementations
(mixed cursor fixture, mode registry, root/direct and selected nested dispatch);
remaining combinations stay on the serialization checklist. Phase 4's numeric
coverage gate is suspended, not failed or achieved. Earlier clarity closeout
is recorded, but renewed phases 5–6 documentation/cohesion review continue
alongside new functionality. Phase 7 behavioral testing is ongoing, with the
numeric coverage goal deferred. The prior invocation Phase D was closed for
its initial integration scope at `57383e4`; independent ILCPL follow-ups are
not a restart of that work. See the original roadmap for exact boundaries.

## 4. Current consumer functionality and remaining work

The first consumer worklist has delivered unity registration, multi-local and
semantic-header dependencies, split fixed arrays, conditional framing, direct
contextual structural bindings, ordered lexical grammar and direct typed fields,
scoped external schema-provider preflight, fixed-tag nested/nullable records,
approved uniquely owned polymorphic children, counted collections and exact-
extent/count-free collections in native record plans. These are experimental
scopes, not proof that arbitrary historical graphs or editor mappings are supported.
Ownership-bearing reflected parent fields and unframed optional occurrence
lookahead remain open. Do not weaken the existing value-only eligibility guard
merely to use a new child codec directly.

The following table is a compact view of the latest **derived** consumer
assessment. Use its detailed acceptance and dependency notes as the worklist;
none of these features changes the application-authority contract.

| Request | Current supported scope | Remaining scope |
|---|---|---|
| R01 (P0) bounded bidirectional composition | `CByteTransformPipeline`, `transformed_field`, exact consumption, independent stage budgets and Base64/field composition | Typed/stateful/streaming variants and portable declarations as qualified; not a universal zero-copy pipeline. |
| R02 (P0) compression | Optional zlib `deflate_transform`, RAW/ZLIB/GZIP, levels, strict single-stream, exact decoded size | Dictionary policy, explicit permitted concatenation/other stream policies and portable unavailable-backend diagnostics; optional future codecs. |
| R03 (P0) prediction | `modular_byte_delta`, per-call state and explicit positive reset offsets | Additional integer widths and predictors only with explicit arithmetic. |
| R04 (P0) array layout | `planar_byte_transform`, checked shape/permutation, fixed-width elements, padded rows preserved | General views, additional stride/padding/bit layouts and consumer-driven use. |
| R05 (P0) extents and derived metadata | Earlier typed dependencies and fixed-width self-inclusive length frame | Later dependencies, checked staged derivation/cycle rejection, retained arbitrary padding and redundant lengths; variable-width self-inclusive framing only with qualified solution. |
| R06 (P0) computed evidence | CRC-32, Adler-32, contiguous checksummed field, prefix/trailer and digest byte order; explicit bounded selected regions across available buffers | Automatic record-range capture/placement, external provider integration, schema-stamp callbacks over effective metadata, collisions, portable evidence and incremental processing. |
| R07 (P0/P1) indexed subregions and coupled streams | `checked_byte_region`, offset units/base/alignment, overlap, repeat, empty region | Coordinated control/data cursors, shared logical count, checked coverage, bounded assembly/writing and paired streams. |
| R08 (P0) contextual variants | Explicit exclusive contexts and direct field bindings, approved variant selection building blocks | Grouped mask choices/unknown bits, reflected ownership, synthetic/mapped/managed transactions, contextual editor controls and physical schema evidence. |
| R09 (P1) external knowledge and retained wire | Knowledge analysis, scoped external schema, sections, existing opaque and standalone supplementary preservation | Typed fragment identity/provenance/dependencies, exact original replay, selective invalidation, regenerate/reject/archive, external lookup/fidelity integration. |
| R10 (P1) named text/multi-artifact | Ordered lexical and typed nested grammar, separate bounded sections | Semantic lexical evidence, optional lookahead, declared artifact dependencies/destinations and staged application-controlled publication. |
| R11 (P2) candidate selection | Application-controlled plans and staging foundations | Explicit bounded deterministic candidate policy, fidelity, selected identity, unavailable candidates, cache invalidation, after R09. |

R01–R04 are implemented in the initial byte-buffer scopes. R05–R07 have useful
partial implementations; R08–R10 have existing foundations but substantial
integration still open; R11 is primarily follow-on. Do not call all eleven
complete. The consumer's own CFrame results do not qualify LO6RS's new API.

### Historical object composition addendum (R12–R19)

See the [historical object consumer assessment R12–R19](historical-object-consumer-feedback.md) for the complete neutral requirements,
acceptance cases, public API candidates and preliminary feasibility assessment.
All eight remain roadmap objectives. R12 has focused binary name/null
qualification with private unique and shared ownership; R16 has prepared typed
recursive record references and initial direct reflected shared-owning parent
bindings, including contextual native fields. R14 has focused neutral typed and
direct contextual record qualification. The R12–R19 integration milestone remains open. Priorities are the consumer's, not independent release mandates.

| Request | Priority | Next scope |
|---|---|---|
| R12 | P0 | Binary name/null and exact unique factory body qualified in native staging records; shared-owning reflected fields and native vectors now support recursive tree bodies, approved polymorphism and contextual native profiles. Unique reflected fields, other ownership-bearing containers, graph reference representations and aggregate allocation limits remain. |
| R13 | P0 | Named nullable slots with independent codecs, explicit duplicate policy, preceding local counts in native staging and direct reflected parallel name/shared-owning vectors are qualified. Remaining: catalog name-to-index policy, reflected local-dependent pairs, unflagged named arrays and broader storage/consumer acceptance. |
| R14 | P0 | Mixed plain/NUL-terminated length strings, fixed signatures, Boolean patterns and explicit enum mapping qualified in neutral records. Continue authentic use, portable descriptions and broader recursive composition. |
| R15 | P0/P1 | Context-selected dynamic entry placement, name/type resolution, order and collision policy. |
| R16 | P0 | Typed recursive structural declarations and initial recursive effective native reflected tree bodies are qualified. Broader contextual fields, inherited/custom placement, derived metadata and independent schema verification remain. |
| R17 | P1 | Typed nested editor projections, canonical validation/undo and rich contextual presentation metadata. |
| R18 | P1 | Context-scoped resource name codecs, catalog identity, explicit unknown/null/default and retained evidence. |
| R19 | P1 | Checked aggregate records, terminal repetition policy and cross-record indexed relationship validation. |

## 5. Recommended continuation order (not a new scope decision)

1. **Keep CI green.** Verify the new baseline's ancestry, consume any supplied
   new CI logs first, fix causes with targeted regression and strict builds.
   Run fresh core and application acceptance on subsequent changes; distinguish
   confirmed `684d0a2` from later focused checkpoints. Preserve owner-generated
   formatting/reference commits and regenerate on the new candidate.
2. **Finish contextual ownership and transaction contracts.** Build on the qualified direct shared-owning reflected-parent tree subset
   (explicit field eligibility, type/class checks, private construction,
   alias/cycle rejection, replacement and scoped profile rollback). Extend
   ownership eligibility to additional safe storage shapes, qualify resource
   retention and aggregate allocation limits, and retain the existing
   rejection of unsupported relationships. Keep weak/borrowed/graph behavior separate unless proven.
   Then qualify mapped/synthetic/managed/compound editing and contextual
   metadata/control/navigation without native fallback. If this needs a design
   decision, work on independent bounded R05–R07 increments without removing
   the ownership blocker from the roadmap.
   Integrate R12/R14 first, then R13/R16 with R06 schema evidence; qualify
   recursive class bodies and named slots using public APIs. Reuse the prepared
   typed references and the new shared-owning parent bindings; extend actual
   consumer qualification beyond these neutral tree fixtures. Advance R15/R18
   and R19 with existing R05/R07 mechanisms; R17 can proceed alongside safe
   contextual access. Build a neutral historical-format integration fixture
   covering these combinations, not a new mandatory release gate.
3. **Develop against independent consumer acceptance.** The owner clarified
   that ZaxReadTest helps determine whether LO6RS is finished, rather than
   waiting for a finished library. In the separate project, attempt whole-asset
   loads with the recovered class catalog and authorized fixtures throughout
   development. Route actual generic failures into small LO6RS regression tests
   and format-specific corrections into the consumer. Track complete loads,
   semantic edits, valid output and preservation; prefix traversal is not
   acceptance. Keep historical definitions and assets out of core; use neutral
   equivalent library fixtures alongside, not instead of, authentic consumer
   acceptance. Implement the smallest
   needed coordinated-cursor and staged derived/checksum metadata increments.
   Explicitly document unsupported byte/bit/element units, bounds and policy.
4. **Finish preservation.** Establish retained-fragment identity and dependency
   invalidation/re-generation (R09), preserving original padding/compression
   when unaffected and recomputing dependent lengths/checksums on edits.
   Resume the already agreed supplementary direct Binary/Wire document carrier
   before dictionary/graph carriers; validate association and typed paths,
   contextual applicability, duplicate/missing/stale/invalid data, rollback.
   Do not conflate the two preservation mechanisms or silently append new data
   to existing default/historical formats. Continue external/multi-artifact
   metadata and semantic lexical preservation (R10). Candidate selection (R11)
   and optional neutral PNG example follow demand and qualified preservation;
   do not implement PNG/JPEG or engine heuristics in core.
5. **Complete agreed integration and clarity.** Geometry bridge retirement
   only where replacements are proven; portable structural/physical component
   descriptions and actual reader-knowledge/negotiated Wire gaps; independent
   custom-format and multi-game editor acceptance, ongoing documentation/source
   comprehensibility, native/runtime/ILCPL/resource audits and performance
   evidence. Follow the original release plan and serialization checklist for
   detailed exit criteria; no release obligation is waived here.
6. **Freeze and qualify 0.1.0.** Clean full core Debug/Release, supported compiler
   and standard library configurations, optional adapters separately, real
   ALife and scene, fuzz/sanitizers and allocation failure where relevant,
   installed/source consumers, compiled docs, format/reference generation,
   license/attribution and version/stability review. Record exact candidate
   status; classify unmet obligations and obtain owner agreement for deferrals.

Update the relevant worklist, docs and verification history with each green
increment. Export a complete `main` bundle and patch from the actual starting
revision; verify independent clone, clean working tree and ancestor continuity.
No automatic pushes, unrequested branch rewrite or new mandatory SDKs.

## Active architecture design review

See [design migration review](../design-migration/README.md) for the permanent question register and owner decision log. Review unresolved design choices before the large-scale error and class-information migration.

## Sprint 21 qualification checkpoint

Erased enumeration conversion and runtime definition validation now use native
results. Global and asset-local runtime class publication share staged metadata
validation; rejected registrations do not publish a class. The legacy static
registration contract and metadata accessor in `reflection/type.hpp` remain
mandatory exception dependencies. Prioritize these and consuming capability
operations, then configured documents, reference traversal and full object/graph
transactions. No release gate is waived. See [sprint 21](../design-migration/sprint-21.md).

## Sprint 22 qualification checkpoint

Checked ordinary named-list descriptors, Binary indexed-resource name access,
retaining catalog operations and checked retaining-index construction and
replacement are locally qualified. Built-in retained-resource name codecs use
these contracts. Native static registration and remaining erased capabilities,
retained descriptor/managed setter/collection ownership operations, loader and
purge, configured document sections and full object/graph transactions remain.
Actual full-core exception-disabled compilation still fails; no release gate
is waived. See [sprint 22](../design-migration/sprint-22.md).

## Sprint 23 qualification checkpoint

Prioritize completing the owner-directed uniform static class initialization
architecture and removing fallible metadata access. The constructor and
registry changes are qualified in targeted tests, but the narrow linkage and
provider problem remains. Actual compiler-exception independence is not yet
achieved. See [sprint 23](../design-migration/sprint-23.md).

## Sprint 29 qualification checkpoint

Recovered property populations use accessor-backed class identity. Checked
reconstruction policy, graph planning and inline record acquisition are locally
qualified in both compiler modes. The scratch diagnostic-foundation experiment
exposes a real linkage-contract tradeoff; the production bootstrap hooks remain.
Resolve that architecture before claiming complete compiler independence. See
[sprint 29](../design-migration/sprint-29.md).

## Sprint 30 qualification checkpoint

[sprint 30](../design-migration/sprint-30.md) removes separate allocation of fixed foundation class-info objects,
migrates graph class resolution/authorization, Binary class references and
physical positional graph acquisition. Full disabled reflection and the
metadata hook/linkage contract remain critical; no release, R01–R25 or
consumer requirement changes. The proposed narrow linked-foundation contract
requires owner approval. Continue through graph bodies, rollback/publication,
section/document boundaries and semantic reflection capabilities.

## Sprint 31 qualification checkpoint

[The current report](../design-migration/sprint-31.md) documents result-native
configured graph envelope reads, population preparation and snapshot rollback, with explicit
remaining legacy body and custom-format paths. The existing narrow-header
linkage contract remains intact pending explicit Q11.06 owner approval. The
full disabled gate is still red; retain complete reflection, ALife and
ZaxReadTest acceptance scope and request fresh CI evidence.

## Sprint 32 qualification checkpoint

[Current report](../design-migration/sprint-32.md): direct snapshot restoration,
ordinary reflected body results and graph scheduling/completion. See the
[remaining blocker inventory](exception-migration-blockers.md). Keep full
R01–R25 and private acceptance scope; Q11.06 remains open.

## Sprint 33 — concentration-driven migration

Owner recommends starting with the headers with the highest concentration of
compiler-rejected `throw` and `try` operations. Four implementation commits
address structural record publication, the complete ordered-line lexical
algorithm, Binary class dictionary sections and Binary configuration planning /
default headers. The actual-disabled probe still fails at `reflection/type.hpp:30`.
The same uncapped scan now identifies 982 throw and 49 try sites (previously
1,079 and 49); this is diagnostic evidence, not a completion percentage. See
[sprint 33](../design-migration/sprint-33.md) and the [remaining blocker inventory](exception-migration-blockers.md).
Prioritize complete high-density consuming contracts rather than merely hiding
legacy APIs or eliminating keywords. Q11.06 remains open; no linkage change.

## Sprint 34 — try/catch-first migration

Structural append checkpoints, shared retained-index cleanup and native
speculative Text/Binary reads reduce the full scan to 35 try and 972 throw
sites (was 49/982). Full disabled core still fails at `reflection/type.hpp:30`.
See [sprint 34](../design-migration/sprint-34.md) and [blockers](exception-migration-blockers.md).
Prioritize editor history, object read, editor command model and graph read
session. Preserve Q11.06 and full R01–R25/private acceptance goals.

## Sprint 35 — result-driven editor and reflected rollback

Editor snapshots, replay, group rollback and direct/structural reflected
publication use result-native failure handling. The full scan now identifies
22 try and 960 throw sites (was 35/972). See
[sprint 35](../design-migration/sprint-35.md) and [blockers](exception-migration-blockers.md).
Prioritize command model, graph read session, stream layout and bit record
values next. Preserve Q11.06 and full acceptance scope.


## Sprint 36 — graph reconstruction and terminal command outcomes

Graph population and completion use the shared transaction rollback contract.
Terminal command operand grammar and native field/composite rendering use
results; legacy session action/lookup/codec interfaces are still transitional.
See [sprint 36](../design-migration/sprint-36.md) and
[blockers](exception-migration-blockers.md). Prioritize stream record layout
and bit-record values next, without losing the foundation and virtual contract
critical path.
