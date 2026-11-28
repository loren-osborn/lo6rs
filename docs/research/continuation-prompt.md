# Prompt for resuming LO6RS development in a new conversation

Copy the text below into a new ChatGPT thread and attach the latest full LO6RS Git bundle (including subsequent owner commits if available). The bundle contains the actual project history and docs; this prompt is a handoff, not a replacement for reading them.

---

I want to resume development of **LO6RS — The List Oriented Rich Resource Reflection Retention Revision and Reconstruction System for C++** (six R words; `lo6rs` namespace/package, `LO6RS_` macros). I am the project owner. Please inspect the attached Git bundle, confirm its branch/HEAD and cleanliness, and treat it as the authoritative starting repository rather than guessing at the state from this prompt. Preserve all history and my commits. If I supply a newer bundle, integrate it before development. The previous release-plan checkpoint was `0aee08b`, extending `b00fb53` and `c93f7e1`; the research-only commit follows it.

## How we are working

- Use TDD: write failing tests for new or corrected behavior before implementation, show the relevant failure, make the smallest coherent change, rerun the tests and relevant regressions. Characterization tests for existing correct behavior need not be artificially red. Test normal and error paths, allocation/rollback/ownership, and document actual verification. Do not claim a full regression or a platform/adapter run that was not performed.
- Prefer native C++20, ordinary native members/access, disciplined macros/templates/concepts, a header-only independent core. Minimize unrelated changes and gratuitous renaming. Keep good public documentation and examples, CMake and GNU Make working. Formatting tools must not make the repo unusable where clang-format is absent. My actual clang-format passes and artwork should be preserved. Keep authorship/committer for your commits `ChatGPT <chatgpt@openai.com>`; do not rewrite my history. Deliver a verified full Git bundle including new commits, not just snippets. Record limitations and decisions made without my guidance.
- Our current goal is a **stable, complete release against the agreed scope**, not endless feature expansion. Read `docs/design-decisions-2026-11-25.md` (normative), `docs/release-plan.md`, `docs/roadmap.md`, `docs/status.md`, `docs/verification-history.md`, `docs/text-format-revision.md`, and the newly added `docs/research/` files. Code and actual tests establish current behavior; guides may lag. Don't silently promote research ideas to requirements or assume prior suggestions were approved.
- Alongside development, present two or three older consequential design decisions at a time for review: existing behavior, concrete consequences, recommendation or alternatives, and my disposition. Silence is not approval; don't stop unrelated work waiting for answers. First batch R01–R03 is resolved; follow the updated normative specification and release plan. R01 strict tree semantics; R02 canonical asset names and same-name reinstatement; R03 distinct strict/permissive entry points and automatic native runtime/unknown derivative generation. Ask about decisions that actually matter rather than reopening resolved ones.
- ALife (`example/alife`) is an ongoing meaningful acceptance application, not a second engine project. Keep it up to date; use small integrated features to demonstrate LO6RS rather than lots of game development. Each major feature should have unit/negative tests and a representative integrated example where practical. Never substitute hand-written ALife serialization for library functionality.

## Agreed architectural context — preserve these decisions

**Lists/resources:** Distinguish fixed compile-time lists (enum names), startup-static catalogs, dynamic catalogs and ordinary object/value collections. Resource catalog entries have stable names and execution-local typed integer indices. Never serialize a process-local list index as persistent identity. Names identify resources, including prototypes; resolve by name or explicit external mapping to the current index. Index 0 may be valid. Deleted resource indices are reinstated only for the same canonical human/resource name; never reassigned to a different name. Ordinary asset names have one canonical identity; reflected class/property/enum naming remains distinct. Lookup/iteration/retention are non-loading; dereference or explicit preload loads. Acquire/copy/assign retain without loading; release does not purge; explicit purge unloads zero-count resident resources without deleting names. Resource catalog owns payloads exclusively. Ordinary owned object lists commonly use shared_ptr, and weak/raw references have distinct lifetime semantics. Per-list enumeration and master list ordering reflect dependencies; class descriptors are permanently resident and registered parent before child. Resource defaults must retain correctly without actualizing payloads. Consumer-linked PMR/allocation provider must remain usable.

**Reflection:** CObject-derived native types are intentionally generally POD-like in usage (not a claim of C++ standard-layout): default constructors, copy constructors, assignment operator (not equality operator as a class requirement); reflection may intentionally access private members. Property = CType (size/storage/semantics), native offset where applicable, internal and human-readable name. Function parameter = CType and internal name, no member offset/human label, optional default independent of CType's preset. CType default conceptually resembles Go zero value in purpose, not necessarily the numeric value zero. `CEnumeratedType` supports independent internal/human labels; default human spelling may title-case camelCase; enums are compile-time named choices, not persistent native ordinals. `CBitfieldType` partitions fields into bool/signed/unsigned/enum values. Ordinary editing has normal/read-only/hidden properties and composite editors editing multiple fields, toolkit-independent backend and optional contextual editors. Don't imply noncopyable arbitrary C++ classes are required. Preserve normal native access. Consumer-defined required/optional per-class and per-property metadata contracts are supplied early (analogous to allocator provider), enforced when class definitions register including later runtime definitions. Previous property/class names and version numbers are examples, not the full metadata vocabulary.

**Unknown vs runtime-defined:** Keep CUnknownObject/CUnknownClass and CRuntimeDefinedObject/CRuntimeDefinedClass conceptually separate (actual names in headers). A valid script/runtime-defined schema is authoritative; missing class/property encountered while reading is a soft-error recovery situation when preservation enabled. Unknown field should preserve uninterpreted bytes (in old line-oriented syntax from end of name through value/end-of-line; in nested/binary framing preserve full delimited span). Collect samples of the same unknown property by containing class across objects, infer best compatible type after reading, promote values consistently when appropriate, retain originals for lossless reconstruction. On-demand trusted class definition callback can load a class, not tied to JS. Only permissive reconstruction requires compatible unknown-placeholder factories for applicable native targets; every reflected native class needs an authoritative runtime derivative and should automatically receive both native derivative types through class declaration macros. Reuse a single method list via X-macros or independent techniques inspired by Boost.Preprocessor (no required Boost dependency); inheritance, native fallback, abstract and final classes need validated contracts. Separate strict/permissive public entry points and dependency contracts rather than merely a runtime modal switch. For permissive recovery, narrow to the most specific compatible native base across constraints for all instances of an unknown class, reject incompatible sibling constraints. Reread with authoritative definition reconstructs real classes. Inferred ordinary reflection/tree recovery still need work. Runtime-owned typed storage, defaults, actual class layouts, class-specific native virtual dispatch and engine-neutral declarations exist; Duktape is only optional verification adapter. No JS engine at all is first-class and must not disable native/runtime reflection, persistence, editing or on-demand C++ class loading. No mandatory scripting context or Qt/SDL core dependency. Don't bind API to a particular JS engine. No arbitrary generated C++ vtables.

**Serialization — recent course correction:** The historical Velocity format was deliberately withheld so the LO6RS core would not bake in that grammar. Useful default formats are welcome but must be heavily customizable, including structural framing, not merely scalar codecs. LO6RS does ordinary traversal/serialization/deserialization, not the application. All ordinary reflected objects in self-describing tree Text have class names and nested indentation, no pseudo-addresses, no collection counts, and actual polymorphism; no Kind/Parameter workaround. Tree is the mode important for hand editing, line-based three-way merging and deterministic localized diffs. In graph/DAG mode first encounter of an independently addressable object emits its class, pseudo-address and full inline body at the location of encounter; subsequent references emit class and same pseudo-address without another body. Real Velocity writes actual native addresses; LO6RS address32 candidate uses native 32-bit address or XOR-folded wider address with collision resolution and eight-digit `0x` hex spelling in revised text. Read tokens are document-local lookup keys, never dereferenced. Fresh normal save uses current native addresses; **do not stabilize them across writes**, store history on objects, or try to make graphs text-mergeable. Sequential IDs useful for canonical semantic testing. Exception: explicit recovery re-export of opaque values may need original graph identity mapping to avoid corrupting uninterpreted references. Keep that separate. Embedded native values currently have class headers but no independent graph ID; subobject identity aliases unsupported, not silently fixed by fake wrappers. Named enum identities are persisted by name in semantic Text/Binary/Wire (legacy explicit external numeric mapping allowed); packed enum fields likewise. Binary formats may use counts. Physical naming/aliasing/metadata selection and construction differ by format; core reusable validation/ownership/reconstruction must be format-independent.

**ALife:** Several generated levels with obstacles, terrain and populations, deterministic seeded RNG, mixed grazers/hunters and named prototypes for walls/living types. Instance values (position/current HP/hunger etc.) distinct from prototype values; actual terrain subclasses replace legacy discriminator records. Level is original baseline tree, save is a **superset** containing baseline independently of mutable world and population; references between creatures/food/etc. demonstrate graph sharing. No separate external level dependency required. Paused interactive inspection/editing exercises reflection, resource selection, composite fields and undo. Engine-neutral runtime creatures and optional Duktape behavior tested; missing definition recovery is explicit and non-simulating. Keep all six normal assets on revised grammar and two old Maze fixtures isolated under `tests/fixtures/alife-legacy/` for explicit migration. Use canonical comparison for 400+100 versus 500 replay, not pseudo-address bytes. Reproduce and test meaningful behavior, not just successful parse.

## Where we left off

After research checkpoint `2106e61`, the owner asked us to take point on
all release milestones, using NuVelocity formats as acceptance targets. Commit
`560ff27` isolated `LegacyText`; the next checkpoint makes revised `Text` the
ordinary default, with `MergeText` a source alias (same identity, not another
configuration entry). ALife, scene, localization and ordinary editor inputs
have been migrated; explicitly counted fixtures use LegacyText. Actual Git
three-way merging of independent ALife reflection edits now passes as well as
the insertion/edit unit fixture. See verification history for the 59 selected
passing CTest entries; full regression qualification is still required.
No exact NuVelocity codec has been implemented. The binary decoder survey
establishes mixed text/binary asset envelopes in Mode 3/4, not a verified
general binary CObject format. Upstream pin/checkout was unavailable on this
host, and authenticated fixtures and an executable oracle remain outstanding.
Continue the remaining Gate A verification and Gate B/C work, independently
implementing general capabilities against documented external requirements.
R01–R03 are approved as updated above; current code still requires migration.

The code at `c93f7e1` introduced count-free indented `MergeText`, `tree.hpp` polymorphic tree I/O (also Binary/Wire), inline graph framing, semantic named enum persistence including packed fields, and actual ALife polymorphic level/save migration. `b00fb53` removed an unnecessary weak graph-identity snapshot API and ALife history field after my clarification about tree-only merges. Eight focused GCC Debug tests passed at that checkpoint (tree/graph, address identity, framed unknown recovery, graph and three ALife suites); no new full regression since the larger serialization revision. `0aee08b` is a planning-only commit. The last full owner-supplied native Mac Debug regression at `3f6c387` was 149/149 in 145.35 s, before these revisions. Keep the target of serial test runtime <=45 s visible, eliminate redundant testing work without reducing effectiveness, not just parallelize; do not make this an unapproved hard release gate. Full current Debug/Release tests, native Mac, independent source/installed consumers, sanitizers/fuzz, optional adapters and supported platforms are still needed. Real clang-format was unavailable on prior assistant host; recheck now.

Commit `19ade61` after `ab4655c` added optional
`sequence_item_prefix_write/read` hooks, borrowed `Context::field` schema
information and collection depth/ordinal. Synthetic independent binary and
count-free text fixtures demonstrate different item labels on the same
collection type, historical aliases, child scope, nesting and rejection.
See `docs/serialization.md` and verification history. This is partial C.3
progress, not exact NuVelocity compatibility. This was implemented before the subsequent owner review. Commit `770d071` added
`encode_tree_section` / `read_tree_section` for byte-bounded multi-root
forests, including mixed text/binary stream acceptance and an ALife level +
bookmark test. The subsequent checkpoint adds optional paired contextual
collection opening/count hooks and contextual tree class header hooks. Both
were driven by initially failing synthetic exact-byte tests; the latter
receives the declared native descriptor (null for roots) and preserves
ordinary class resolution, authorization, ownership and validation. The hooks
are tree-only for class headers, not graph envelopes; collection hooks work
in known-schema graphs as well. See serialization and verification history.
The next checkpoint adds three optional tree construction-header hooks for
fresh owned values and staged embedded values, after core class resolution
and before ordinary reflected body reconstruction. The native default factory
contract is retained, and returned objects undergo class/runtime bridge
validation. The new synthetic `ParameterizedTree` contract was red before
implementation; ALife also exercises non-default level dimensions in a header
with an explicit profile that omits the dimensions from the reflected body.
Initial named-field nested tree recovery now shares population inference for
allocated objects; automatic class-wide base narrowing, embedded aggregation,
ordinary inferred-property reflection and reflected constructor-signature
metadata remain outstanding. Paired tree body
framing hooks now allow specialized bytes before/after the mandatory ordinary
reflected continuation; synthetic raw pixel and ALife occupancy-preview
fixtures demonstrate the pattern. Arbitrary body replacement/interleaving and
first-class image descriptors remain open.
Arbitrary sectioned graph reconstruction, exact external metadata/pixel
grammars and authentic external fixtures remain open.

The next development priority is to finish Gate A qualification (including
remaining consumers, semantic enum migration and full regression), then
complete automatic class-wide tree base narrowing and embedded aggregation,
and integrate inferred property reflection/editing. In parallel, build
independent acceptance fixtures for
context-dependent structural labels, bounded multi-root sections, and
parameterized tree construction (now available); extend specialized body
codecs as evidence requires, then associative containers, legitimate title-mode
dynamic properties and image/bulk data. The external evidence must determine
specific physical syntax and binary details; synthetic tests alone cannot prove
exact external compatibility. Continue runtime resource retention, callable
ownership/lifetime, consumer metadata and integrated ALife tests; harden against
malformed input and failures, run full candidate verification, review public
contracts/licenses. Consult the actual release gates rather than assuming all of
this is implemented. Avoid silently dropping incomplete agreed obligations. No
general networking synchronization, arbitrary vtable synthesis, hot unloading,
renderer or GUI SDK core dependency is necessary to first stabilize this
independent library. Exact supported platform/version/publication policy remains
to be reviewed.

The named-field recovery checkpoint after `2ae9df3` passed 15/15 selected
GCC 14.2 Debug engine-free tests, including all three ALife suites. It shares
read-scoped inferred definitions and candidate promotion across allocated
tree/forest objects; preserves missing class labels, inherited-field presence
and opaque values; and rejects graph-origin opaque data in tree exports.
The test was red before implementation. Mixed native-base constraints require
a consistent explicit hint until tree structural discovery/narrowing is
implemented; do not treat this limitation as a reduction of the specification.
ALife exercises inspection-only missing terrain recovery. See verification
history for details.

## Newly discovered NuVelocity research (not an approved replacement roadmap)

Public repo: https://github.com/NuVelocity/NuVelocity. I believe its property system and formats are informed more directly by reverse engineering game executables/assets, so observed capabilities are important compatibility evidence. We should support the equivalent property capabilities (including image data); distinguish original title behavior from NuVelocity additions, TODOs and implementation quirks. **Do not** make its grammar the default or copy its code into LO6RS. See `docs/research/nuvelocity-compatibility-2026-11-27.md` and `docs/research/nuvelocity-dynamic-properties-and-images.md` for the static survey, source references, gaps, owner interpretation and candidate acceptance tests. Upstream MPL-2.0 and AGENTS.md disallow AI-generated code contributions; respect that. No upstream contributions requested. No verified upstream SHA or complete checkout was available for that survey; verify original fixtures/title behavior and pin sources when practical. Research is non-normative; review implications before changing code/direction. ALife remains our controlled acceptance application; NuVelocity is a potential independent consumer after stabilization, not the new development project.

Key discoveries:
- NuVelocity lists object, signed/unsigned integer (including 64-bit), float/double, bool, string/C-string, enum, arrays, ordered and unordered maps, color, polygon and point descriptors. Many primitive equivalents exist; generic map editing/serialization is a real gap. Reusable geometry/color descriptors and lifetime-safe C-string support need evaluation (not necessarily built into core). A font color is still text in one external class; don't claim perfect external roundtrip coverage. Old field labels, named collection items, counted historical lists, omitted child class labels and title-dependent enum mappings require independent custom format tests. Existing aliases and compatibility profiles may suffice for part of this.
- **Dynamic properties are probably historical legitimate instance data, distinct from unknown ordinary fields and runtime class layouts. My expectation: optional on a title-by-title basis, but globally enabled for all CObject-derived objects in a title that supports them.** This is a global/modal title setting, not per-class opt-in and not restricted to JS or unknown objects. Bags may be lazily allocated per instance. Need to determine if early linked configuration or title context is appropriate for multi-title editors, how names/types/ownership/retention/editing/copy/assignment interact, and test actual supported historical title data. The observed external code has a per-instance named bag on ObjectBase, with string/object values and explicit Dynamic Properties section; ordinary unknown fields are rejected. Treat intentional dynamic values as legitimate, not soft errors merely for being dynamic. Do not equate this to changing a shared authoritative class layout. Keep unknown-field preservation separate. No JS requirement.
- Image: external CFrame has a specialized header with dimensions/bits-per-pixel and a bulk pixel body, with pitch and palette/image concerns (not literally an Image enum in PropertyType). I expect an image-property capability as well, not just an arbitrary raw pointer. Consider generic typed image/bulk-byte descriptors with pixel format, stride, ownership, limits and optional specialized editor, independent of SDL and renderer; also reusable parameterized class construction / custom whole-object body framing. Do not finalize grammar/storage before review. Tests should cover multi-byte pixels, row padding, malformed/truncated/overflow payload, constructor validation and undo/retention. Research flagged an unverified possible within-pixel addressing issue in external code; do not file or repeat as established defect.

## What to do in the new conversation

First acknowledge the context and inspect the attached latest bundle. Report current HEAD and whether it is the expected research checkpoint or a newer owner update. Summarize the next release-critical slice, explicitly distinguish approved requirements from research proposals, and offer a short incremental design review (including any pending decisions that genuinely affect the next slice). Do not spend a turn just re-planning if you can proceed with unambiguous work. Continue toward a stable release with TDD, keep ALife and docs current, and provide the verified updated bundle after completing the slice. If I correct a previous assumption, update the normative spec and tests rather than leaving contradictory guidance. Do not claim work occurred in the background or promise future delivery.

## 2026-11-28 owner observations and initial tree recovery checkpoint

Read `docs/research/velocity-owner-source-observations-2026-11-28.md` in
addition to the public NuVelocity surveys. The owner found original Velocity
`ReadBin` / `WriteBin` (Zax model use) and apparently unused `ReadXML` /
`WriteXML` methods, and confirmed named list references in `WriteBin` versus
numeric list references in `WriteDeltasToNetwork`. The owner suspects delta
writing assumes synchronized mappings, not that it maintains them. The
reported candidate CFrame header may be specialized native-layout resource
persistence; exact layout/payload semantics unverified. Preserve separate
research provenance and do not add XML, networking synchronization or a
canonical delta protocol to the release scope. All existing LO6RS built-in
formats (including Wire) persist resource names. Consumer numeric network
references require compatible mappings; see normative §8. No original code or
verified external fixtures were imported.

Following `2ae9df3`, initial explicit unknown-class tree fallback/re-export
now works for owning roots/children in ordinary named-field formats. It
retains the original class name, native fields and opaque fields using
registered compatible placeholders, applies symmetric authorization, and
rejects conflicting bases across roots unless a suitable trusted hint is
provided. Specialized construction/body formats and incompatible embedded
classes reject recovery. Whole-tree automatic narrowing and class-qualified
population inference/promotion (including metadata and ordinary reflection)
remain open, as do maps, image properties, legitimate title-wide dynamic
properties, exact historical format acceptance and full release qualification.
ALife exercises a missing wall definition without simulating the recovered
level. See serialization, unknown recovery and verification history.
R01–R03 were resolved on the recovered branch.

## 2026-11-28 owner formatting and fuzz corpus repair

Resume from the latest bundle, which includes the owner's formatting commit
`511e682` after `4a657cd`. The owner reported a clean native macOS build and
154/155 passing CTest entries; `lo6rs_serialization_fuzz_smoke` alone failed
with `valid corpus rejected`. Reproduced on GCC/Linux. The default Text
migration made graph class labels part of every typed reference, but the
old valid unknown-class seed changed only the definition. Repair the corpus,
not the parser: consistently rename one identity (including its weak and
shared aliases), retain the other known node, require strict rejection, and
retain the inconsistent seed as a negative test for both identity encodings.
No library code, public contract or research conclusion changed. See testing
and verification history. The next feature milestone remains population-aware
tree recovery; do not infer native macOS re-verification or a full release
qualification from focused Linux regression results.

## 2026-11-28 owning-tree population checkpoint

Resume from the latest bundle; the owner's formatting commit `43641ae` follows
`f7e5fbc` and the owner confirmed the fuzz repair on their machine. The new
shared internal population finalizer uses the same class qualification,
required metadata diagnostics, candidate ranking, coordinated promotion and
opaque-value editing for owning trees/forests as graphs. Both single-root and
bounded-section readers finalize before returning. Known owning objects with
no opaque fields count in the denominator without allocating GenericData.
ALife exercises recovery-only wall HP promotion. The first selected native
base still must fit all instances; embedded values and opaque nested objects
are not collected by this slice. Automatic structural whole-tree narrowing
and ordinary reflected inferred-property descriptors remain Gate B work.
Keep the fuzz smoke in serialization regression selections. See verification
history for actual tests. No new original Velocity or NuVelocity evidence;
research conclusions, named Wire persistence, and resolved R01–R03 are unchanged.

## 2026-11-28 structural tree discovery and embedded population checkpoint

The latest recovery work starts from `f1628aa`. A bounded discovery pass for
Text and compatible named-field formats (`generic_reference_scan`, ordinary
class/sequence framing, no specialized construction/body hooks) captures root
bytes, infers most-specific compatible class-wide native bases via a worklist,
and replays through the ordinary reader only after inference stabilizes.
Nonseekable inputs and bounded section payload boundaries are preserved.
Incompatible sibling constraints and incompatible explicit base hints reject;
unknown-root constraints and trusted loaders are respected. Formats lacking
this capability retain the earlier single-pass/hint behavior. Graph and tree
populations also collect final physically embedded native objects through
selected ordinary reflected properties and array/sequence/optional elements.
No guessing opaque data or custom adapter destinations; profile-omitted fields
are not counted. ALife exercises its embedded original Level and owned running
Level in one inferred population. Ordinary inferred reflection, direct-object
aggregation, broader preservation and property families remain open. Continue
TDD and include the serialization fuzz smoke in regression selection. No
new external-format evidence or review approval; R01–R03 were resolved on the recovered branch.

## 2026-11-28 instance-level promoted-property reflection

Starting after `8ab3133`, `property_view.hpp` introduces `ReflectedPropertyView`
and `reflected_properties` / `reflected_property`. Present promoted fields
use original logical keys and shared definition evidence without registering
speculative CProperty members. Native descriptors remain unchanged. Views
check object lifetime, constness and current field/type availability; typed
assignment uses the originating codec and preserves the existing opaque/typed
edit contract. Ordinary editor fields/text/edits/collection paths and the
engine-neutral scripting session use the view. The editor marks provenance,
retains descriptor lifetime in field snapshots, allows quoted field names,
and rejects inferred semantic defaults. ALife edits an inferred recovered
wall HP through the ordinary command model and undoes before re-export.
Direct-object aggregation, inferred metadata, property families (maps, images,
intentional dynamic fields) and broader structural codecs are still open.
Do not turn inferred views into authoritative global schema or silently drop
opaque preservation. No historical format evidence or review approval changed.
The Duktape adapter now provides explicit `lo6rsProperties` typed access
when an inferred key coincides with a native method name, preserving native
method dispatch. Duktape 2.7/ncursesw 6 optional runtime ABI regressions passed
after repairing the old counted Text input in the ncurses collection fixture.
See verification history for exact selected results. Qt/ImGui remain unverified.

## 2026-11-28 direct-object recovery checkpoint

After `1d81f3f`, the shared population finalizer moved from graph.hpp to
serialization.hpp. An ordinary direct `read_object` with recovery enabled
finalizes the root and its selected physically embedded values after staging
assignments, within the existing rollback boundary. Graph and tree readers
defer to their larger document population; independent raw collection codec
reads are not implicitly grouped and external pointers are not followed.
A failing candidate callback restores native and opaque/typed state. See
verification history for actual tests. No default encoding, historical format
evidence or pending review decision changed. Inferred metadata capture, broader
format preservation, new property families and release qualification remain open.

## 2026-11-28 associative-property checkpoint

After `20c4e7d` (full Linux Debug engine-free 155/155), the map milestone
implements `map_type` / `unordered_map_type`, native and PMR storage, paired
entry framing, deterministic hash-map output, validation, editor insertion,
erasure and key rename with undo, and array-of-pairs scripting. Maps participate
in graph/tree discovery, population aggregation and resource visitation. ALife
verifies named level references retain without loading and release correctly.
Initial supported keys and comparator/allocator restrictions are documented in
semantic-types.md; key navigation and specialized UI remain open. The expanded
47/47 and final 5/5 regression runs are documented. Continue Gates A–D, not a
release candidate. Images/bulk bytes, dynamic properties, metadata capture,
geometry, C-string semantics and broader format organization remain open.
Exact historical codecs still require verified authorized evidence. R01–R03 were resolved on the recovered branch. No default encoding changes for existing types.

## 2026-11-28 image and bulk-value checkpoint

After `de0b181`, `Image` and `ByteBuffer` provide owned provider-backed native
storage and semantic descriptors. Supported layouts: indexed8, RGB565 LE,
RGB8, RGBA8; inline RGBA palette; strided import strips row padding. New blob
codec uses bounded hex or built-in Binary/Wire raw bytes. See semantic-types
and serialization guides. `max_blob_bytes` is separate from string and graph
budgets. ALife roundtrips a real level's separate terrain-preview image and
checks edit/undo; LegacyText uses direct object I/O. Selected final 12/12
passed, including fuzz and all ALife tests. No SDK preview widget, original
CFrame codec, or authenticated external fixture yet. Dynamic properties,
geometry, C-string and broader structural/metadata/hardening work remain.

## 2026-11-28 geometry and safe C-string checkpoint

Reusable point, polygon, RGBA and nullable owned C-string descriptors now use
ordinary reflection, validation, serialization, scripting and undo. ALife's
independent preview fixture uses actual level-boundary geometry. TDD red
(compilation) then green; final 8/8 including fuzz and all ALife suites. No
historical struct encoding inferred. Intentional dynamic properties remain
next, plus metadata/structural gaps and Gate D hardening. Gate E not requested.

## 2026-11-28 intentional dynamic-property checkpoint

Process-wide startup vocabulary, explicit registered tags, lazy CObject bag,
ordinary reflection/edit/script get/set, structural editor CRUD/undo, shared
graph identity, tree discovery, embedded population and resource retention.
Default disabled-title encoding unchanged. Enabled named formats use a sorted
triple section; positional append section requires matching title mode. The
implementation is not the exact historical section grammar. ALife has an
isolated `dynamic-self-test` process checking actual wall-reference retention
and edit/undo. Focused 14/14 then added disabled-section and failed owning-cycle
checks (red then green). Broader format organization, metadata capture and
Gate D hardening and exact external evidence remain; R01–R03 were resolved on the recovered branch.

## 2026-11-28 inferred metadata checkpoint

`Context::capture_unknown_metadata` accepts raw bounded source records and
optional trusted independently decoded values per inferred definition. The
linked consumer contract validates values; raw invalid/unknown/duplicate
values retained without publication. Valid values satisfy missing-required-key
checks. `metadata::Snapshot(recovered)` projects provisional typed evidence
and raw source values. No default metadata placement or automatic external
envelope export. TDD metadata contract test red/green, including tree/graph,
projection, invalid/duplicate entries, custom metadata type, limits and direct
transaction rollback. Broader external grammar and structural organization
remain open; Gates A–D target, not Gate E.

## 2026-11-28 sectioned graph and Gate D turnover checkpoint

Independent paired graph envelope hooks exchange root-first staged records,
allow physical sections in a different order, and optionally use format-defined
logical IDs and physical reference codecs. Existing graph allocation,
authorization, binding and reflection machinery is retained. SectionedGraph
synthetic binary fixture is red/green and checks exact bytes, cycles, aliases,
identity provenance, truncations, invalid slots, duplicate IDs and budgets.
General field interleaving and contextual graph factories remain open.
ALife runtime behavior test reproduced a dead tracked creature retained by an
external owner; tracking is now cleared/reselected on death, not only weak
expiration. Controlled repeated runtime birth/death waves exercise class
defaults, weak expiration and prototype counts. Exact historical compatibility
and pending review decisions remain open. Gate E not requested.

The fresh selected regression run passed 12/12 in 20.06 s, including all
four ALife suites. Runtime turnover checks 128 waves / 256 generations and at
least 384 constructed creatures. Full current suite remains to be run.

## 2026-11-28 further Gate B/C structural and recovery checkpoint

Working implementation from `f666c76` adds staged graph factory and body
hooks, per-field continuation framing, `Context::format_state`, paired
resource-name codec hooks, revised Text opaque layout capture, and staged
framed binary opaque-context checks. Dedicated sectioned graph, merge Text
and unknown framed regressions pass; fuzz smoke also passes. Exact historical
compatibility is not verified. Unknown classes with custom body/factory
grammars still reject; specialized graph/field combinations require more
coverage.

Owner raised a new design concern: ordinary examples should not need explicit
unknown or runtime implementation classes. Current §7 explicitly mandates
per-base unknown factories, and examples expose this via
`LO6RS_DEFINE_UNKNOWN_OBJECT`. Proposed R04: automatically generate internal
placeholders for eligible concrete bases, preserve explicit native bridge
requirements only when construction or abstract virtual behavior requires
application code, and avoid exposing generated placeholder identity to normal
consumers. This is pending review, not implemented. Preserve distinction
between unresolved classes and authoritative runtime classes.

Final focused regression: 12/12, GCC 14.2 Linux engine-free Debug, 15.77 s
with CTest parallel 2, including serialization fuzz smoke, graph rollback,
unknown classes, sectioned graph, revised Text, framed recovery and all four
ALife suites. No full suite, native macOS, sanitizer or historical compatibility
claim. The placeholder abstraction issue additionally includes ALife's explicit
allowlisting and casting of its placeholder descriptors; the proposed review
should eliminate those from ordinary consumer code while preserving native
compatibility and explicit authorization of unknown logical classes.

## Owner clarification: internal native bridge generation (R04)

The owner clarified that both unknown and runtime-defined native bridge
implementations should be hidden in the ordinary CObject class-definition
terminator (`LO6RS_END_CLASS()`), with implementation-only names such as
`CUnknown_Internal_CWall` and `CRuntimeDefined_Internal_CWall`. Do not
require separate declarations, registrations, casts or allowlist entries
for ordinary concrete classes. Keep unknown recovery and authoritative
runtime definitions separate, preserve native type safety, explicit policy
authorization, and engine independence. Abstract/exceptionally constructed
bases and native virtual behavior still need typed customization when
necessary. Use TDD and ordinary examples as acceptance fixtures; the
current `RuntimeCreature` behavior override is a special case to migrate
without losing actual native dispatch. The existing terminator is
parameterless and uses `lo6rs_self`; a collision-free internal template
implementation is a candidate, not a public naming contract. Design §§7
and 9 and release-plan R04 now record the clarified requirement. R04 is
resolved as a design direction, not yet implemented. R01–R03 were resolved on the recovered branch.


### R04 follow-up: single-source extensible method declarations

The owner clarified the missing virtual-dispatch wrinkle: define an X-macro list `DEFINE_EACH_METHOD_FOR_LO6RS(X)` immediately after the ordinary reflected property definitions, invoke `LO6RS_END_CLASS()`, then `#undef DEFINE_EACH_METHOD_FOR_LO6RS`. The terminator should emit both internal bridge families with their required overridable methods. Do not require the consumer to hand-write separate unknown and runtime overrides. The previous template-only suggestion does not solve named C++ override generation. Inspect `tests/runtime_dispatch.cpp` (manual `Bridge`, pure `score`, concrete `adjust` and `resting_score`) and `example/alife/main.cpp` (manual `RuntimeCreature`) as concrete migration targets. Test method registration, native dispatch through base pointers, unknown safety, qualified native fallback, inherited method composition, signature/overload preservation and engine independence. The exact X-list row syntax, fallback defaults, and mechanism for preserving inherited extensible methods across native subclasses remain open implementation choices; document them rather than silently selecting behavior. This is a design-only follow-up, not implemented or tested. See design §9 and release-plan R04.


## Generated native bridge checkpoint (2026-11-28)

Parent: `4dd369e`. Owner's R04 X-macro direction is now implemented in the
engine-free core. `LO6RS_END_CLASS()` generates ordinary concrete unknown and
runtime bridges, or consumes `DEFINE_EACH_METHOD_FOR_LO6RS(X)` to generate
both virtual override sets and register the reflected methods. See
`docs/runtime-classes.md#generated-native-bridges` and
`tests/generated_bridges.cpp` for the exact entry contract. Composed effective
lists cover inherited methods; do not silently manufacture incomplete
trampolines. Exceptional explicit factories remain supported. No JavaScript
or platform SDK dependency was introduced. Internal types are not ordinary
registered classes. Recovery-only legacy descriptors and the built-in
CUnknownObject are non-authorable via public default creation. Unknown
read/write authorization now uses logical name and inferred native base;
editor duplication reconstructs through the compatible recovery factory.
All four ordinary examples and ALife were migrated; runtime dispatch and
split-TU tests now use generated bridges. Archive anchor testing exercises
the generated factory. See verification history for actual runs.

Important open conformance issue: earlier unconditional compile/link-time
requirement for unsupported pointer-target native types was not restored by
this implementation; a missing compatible generated or exceptional factory
fails at recovery or runtime registration. The normative design retains the
build-time requirement, so do not declare this resolved without owner review.
Inherited virtual lists must be explicitly composed from reusable descriptions;
there is no automatic cross-TU synthesis of arbitrary named C++ overrides.
Legacy explicit custom factories remain valid. Final methods, reference
signatures and incomplete abstract lists have negative compile coverage.

Gate A persistence implementation remains in place; Gates B/C generic bridge
and extension coverage advanced, but broader independent recovery layouts,
specialized presentation work and the authenticated external C.1/C.2/C.5
compatibility workstream remain open. Gate D has focused ALife acceptance,
not a new complete 168-test regression or comprehensive audit. The
previously unexported allocation failure sweep has been reproduced as
`tests/memory/owned_value_failure.cpp`, a permanent test exercising five
configured codecs with destination rollback and provider-allocation balance.
Gate E was not requested. R01–R03 were resolved on the recovered branch. Do not claim full Gates A–D completion from this checkpoint.

### Owner clarification: descriptive policy parameters

Prefer domain-specific scoped enums to generic Boolean policy parameters when
they communicate intent more clearly. The generated X-macro's first argument
was initially `lo6rs::RuntimeOverride::required` or
`lo6rs::RuntimeOverride::fallback_allowed`; the owner has since clarified that
the macro should accept bare `required` or `fallback_allowed` tokens and supply
qualification itself. Unknown behavior always uses the
explicit fallback body. A required authoritative runtime method must be
bound before publication; a fallback-allowed runtime method uses an override
if present and otherwise executes the same explicit fallback. The fallback
may throw or call a qualified native implementation. Boolean arguments and
out-of-domain enum constants are deliberately compile-rejected. This is not
a blanket conversion of unrelated existing Boolean APIs. See design §9, the
runtime-class guide and the generated bridge/negative compile fixtures.

### Owner clarification: bare policy tokens and preprocessor dispatch

Starting from `7d033b6`, method rows now use `X(required, ...)` or
`X(fallback_allowed, ...)`. The registration pass qualifies the scoped enum;
the runtime pass uses a two-stage token paste to select distinct expansions.
Required runtime dispatch contains no fallback body or binding-presence test;
the unknown bridge still emits the explicit fallback for either policy.
Fallback-allowed runtime dispatch checks for an implementation, otherwise
executes that same fallback. Policy aliases expand before token pasting.
The ordinary example and split-TU method lists use the new syntax. Invalid
policy tokens and generic Booleans are compile-rejected. This is an intentional
source change to the new, not-yet-released X-macro interface; serialized bytes
and method keys are unchanged. R04's inherited-list composition and exceptional
factory build-time enforcement issues remain open; no change to release scope.

The direct C++ descriptor API also accepts the scoped policy in
`CClassInfo::mark_runtime_extensible(name, RuntimeOverride::required)` (or
`fallback_allowed`). Invalid enum values are rejected transactionally; the
legacy Boolean/defaulted overload forwards to the typed implementation.
The generated registration pass supplies the enum directly. The macro
contract is tested with aliases for both policy tokens and an unknown-only
required fallback that cannot compile into an authoritative runtime bridge.

Verification: the bare-token, prefix-only structural and direct enum API
regressions demonstrated their intended compile failures before the respective
fixes. Final GCC 14.2 Linux Debug selected CTest passed 15/15 (28.92 s),
including ALife's four suites, fuzz smoke, allocation-failure testing and
five negative compile tests. Clang 17 generated-bridge and runtime-dispatch
fixtures also passed. See `docs/verification-history.md`. Full 168-test
regression, unconditional build-time factory enforcement for unsupported
polymorphic targets, explicit inherited-list composition, independent-format
coverage and Gate D audits remain outstanding. Keep the complete scoped method
list contract rather than attempting to infer named virtual signatures from
member pointers across translation units. R01–R03 were resolved on the recovered branch.

### Header-visible inherited bridge contracts and factory enforcement

Starting from `f95075a`, retain `LO6RS_END_CLASS()` and bare policy tokens.
For a native base whose signatures must be inherited across TUs, the new
`LO6RS_DECLARE_INHERITABLE_METHODS(Class, List)` declaration in the complete
native class's header consumes the same single X-macro list, not a second
method registration. The list may be undefined immediately. Base-first
internal layers provide both bridge families for a descendant; its ordinary
terminator registers its own header contract and optional scoped new methods.
Inherited descriptors retain their identity; qualified fallback uses the final
native base. Header visibility is a C++20 necessity. Final classes cannot expose
generated contracts and non-extensible descriptor shadowing of inherited
extension keys is rejected before a factory is installed.

Ordinary non-final native macro definitions now require constructible automatic
bridges; exceptional classes declare `LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES` and
provide a typed `LO6RS_REGISTER_UNKNOWN` factory (missing symbol fails linkage).
`LO6RS_DECLARE_CLASS_NO_BRIDGES` permits intentionally nonrecoverable native
classes, but reflected non-final pointer targets, including nested maps and
optionals, reject such opt-outs at compilation. Explicit recovery-only
placeholders also use that declaration. Retain explicit authoritative runtime
factory registration for exceptional behavior. Dynamically selected root hints
and custom descriptors still require runtime validation. The original scoped
list can be composed explicitly for legacy contracts hidden from descendants.

The current changes add cross-TU inherited abstract and optional fallback tests,
new missing-factory compile/link rejection tests and final/inherited descriptor
shadowing checks. Check the latest verification history and gate audit for
actual completed runs; never infer a full suite pass from a build or focused run.
No external historical format evidence has been added; R01–R03 were resolved on the recovered branch.


### Current verified A–D integration checkpoint

Source commit `baa6943` (subsequent documentation commit records results).
The final clean Linux GCC 14.2 engine-free Debug build passed all 172 CTest
entries, 100.37 s. Separate Duktape/ncurses tests passed 3/3; Duktape-enabled
ALife passed 4/4. Final split-TU fixture passed Clang 17 and optimized/LTO
GCC; the missing custom factory was rejected under LTO. Direct failure
sweep passed 179 injections across five codecs. See the gate audit and
verification history. The generic A–D acceptance evidence is now recorded;
do not claim exact Velocity/NuVelocity compatibility or specialized GUI
coverage. C.1/C.2/C.5 external work remains open until authorized evidence
is available. R01–R03 were resolved on the recovered branch; R04 has implementation and regression
evidence. Gate E final publication qualification, native macOS rerun,
real clang-format normalization, full optimized/sanitizer/platform matrix
and final license audit have not been undertaken in this checkpoint.

### Initial Gate E qualification after owner formatting (2026-11-28)

Resume from the newest bundle, preserving owner formatting commit `ad79a71`.
Generic Gates A–D remain supported by the preceding full 172-entry run. The
new work begins incremental Gate E verification, not a public API freeze or
publication decision. The deterministic serialization harness now covers direct
objects, graphs, owning trees and bounded forests, including Text unknown-child
recovery and explicitly rejected partial second roots. It uses ordinary native
bridge generation. The libFuzzer target makes UBSan failures non-recoverable.
See verification history for the exact runs and limitations. No historical
compatibility evidence, platform support promise or R01–R03 disposition changed (they were resolved on the recovered branch).
Continue qualification and address any confirmed defects using TDD. Do not
claim the full optimized/sanitizer/native macOS matrix or final release readiness.
The new test checkpoint is `1303e09`. Final results: GCC 14.2 Release 9/9
selected CTest entries (including independent installed and source consumers),
Clang 17 final non-recovering ASan/UBSan libFuzzer 20,000 runs without a
reported diagnostic, and expanded smoke 19,028 reader invocations in the
recorded run. The local linker diagnostic and verification limits are in
`docs/verification-history.md`. The next slice should broaden the optimized
and sanitizer matrix and continue unresolved release decisions without
assuming any new approval.

## Reconciliation of divergent history

The current branch integrates recovered `b531985` and qualification `4f182a1` (common ancestor `2ae9df3`). Earlier statements that R01–R03 were pending reflected the divergence, not an owner decision. Follow the current normative design and release plan: reject non-tree relationships; same canonical asset name revives its original index; explicit strict and permissive loader contracts; automatic R04 bridges, with bare X-macro policy tokens and header-visible inheritance. Custom unknown factory linkage and opt-out rejection belong to explicitly named permissive targets, not strict-only reflected pointers. Dynamic targets are checked at use. Old dual-name asset storage and fully isolated strict/permissive code remain open. Prior branch-specific verification does not qualify the merge; consult the latest verification record.
