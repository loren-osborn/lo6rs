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

## Owner review and resource identity checkpoint (2026-11-27)

R01–R03 are resolved as recorded in the normative specification and release plan.
R02: dynamic catalog tombstones retain the canonical human/resource name hash
entry; same-name revival reuses the slot, never a different canonical name.
Normal asset codecs persist canonical names; `append_named` and `find_canonical_id`
provide exact single-name registration/lookup. `Context::legacy_resource_name_domain`
is explicit migration of older Binary/Wire asset references; no guessing between
name domains. Class resources and non-resource list descriptors are unchanged.
The old dual-name API and alias storage still exist pending migration. Tests cover
undo retention, repeated revival and legacy encoding. ALife tests same-name
prototype reinstatement.
R03: see `docs/research/automatic-native-derivatives-2026-11-27.md` and the executable
standalone inheritance experiment. It was red for local-only runtime method
generation and passed after layer composition with GCC/Clang. This is research,
not production class-generation or strict/permissive loader separation. Prioritize
actual single-source metadata and native derivative generation, plus strict-only
positive build/negative permissive factory contracts. Keep previous release gates,
including tree-wide inference, maps, dynamic properties, images, and verified
NuVelocity compatibility. No pending approval remains for R01–R03.

### R03 explicit loader contract checkpoint

Ordinary pointer reflection no longer imposes an unknown-factory link
obligation. Explicit `read_{object,tree,tree_section,graph}_strict` and
`*_permissive<Bases...>` entry points are available. Permissive base packs
validate the explicitly named factory registrations before I/O; dynamically
encountered bases still require registered factories. Existing Context-based
entry points remain for migration. ALife uses named strict and permissive
paths. The strict-only consumer and split-TU positive/negative contracts plus
all three ALife acceptance tests passed (6/6, GCC Debug). This is a first
slice: shared modal implementation, complete isolation, automatic schema
coverage and production macro generation remain outstanding. Continue the
method-list/inheritance experiment into production via TDD. Also explicitly
confirmed to the owner: LO6RS Text/Binary/Wire are independent defaults, not
NuVelocity encodings. Implement separate external codecs, verify genuine
fixtures and both directions where an upstream writer/reader is available.

### Original Velocity three-format research follow-up

The owner recalls Ricochet used Wire for recorded gameplay played in
interstitial ads and Binary for images; all three original formats (Text,
Binary, Wire) are compatibility targets, not just what the reimplementations
currently decode. See `docs/research/velocity-three-format-acceptance-2026-11-27.md`.
FreeRS42's public gitlink pins the engine at
`814f9c879de343bd57b5d875dc9119eb57496269`; selected raw engine sources at that
SHA were inspected. FreeRS42 itself remains unpinned and the full tree was
unavailable. `CBrickLayout` is a concrete integrated Text acceptance target
with named collections, ordered map, image and nested objects. `Stats.dat` is
a bidirectional compressed-text envelope, not evidence of generic Binary/Wire.
Current scoreboard ads use standalone images; this neither confirms nor
contradicts the original interstitial recording recollection. No Wire decoder
or byte-level fixture was located. A third-party original-game run reports
`.frm16`/`.seq16` caches; their encoding remains to be established. Maintain
separate external acceptance gates for historical Text, Binary and Wire;
ALife native Wire record/playback is a proposed controlled acceptance workload,
not proof of external compatibility. No source code changed, no tests run,
no upstream execution or authentic fixtures acquired in this research slice.
