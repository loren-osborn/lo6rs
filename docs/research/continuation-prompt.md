# Prompt for resuming LO6RS development in a new conversation

Copy the text below into a new ChatGPT thread and attach the latest full LO6RS Git bundle (including subsequent owner commits if available). The bundle contains the actual project history and docs; this prompt is a handoff, not a replacement for reading them.

**Naming-policy update:** this handoff records an earlier development state. The current
shared [coding standard](../development/coding-style.md) and the current source
supersede any older C++ spellings below; use the bundle's actual HEAD and release
status, not the historical checkpoint IDs in the prompt.

---

I want to resume development of **LO6RS — The List Oriented Rich Resource Reflection Retention Revision and Reconstruction System for C++** (six R words; `lo6rs` namespace/package, `LO6RS_` macros). I am the project owner. Please inspect the attached Git bundle, confirm its branch/HEAD and cleanliness, and treat it as the authoritative starting repository rather than guessing at the state from this prompt. Preserve all history and my commits. If I supply a newer bundle, integrate it before development. The histories were reconciled in merge `7ff3b8c` (parents `4f182a1` and `b531985`); subsequent code checkpoint `3f8c500` hardens the strict reader. Check for newer owner commits before working.

## How we are working

- Use TDD: write failing tests for new or corrected behavior before implementation, show the relevant failure, make the smallest coherent change, rerun the tests and relevant regressions. Characterization tests for existing correct behavior need not be artificially red. Test normal and error paths, allocation/rollback/ownership, and document actual verification. Do not claim a full regression or a platform/adapter run that was not performed.
- Prefer native C++20, ordinary native members/access, disciplined macros/templates/concepts, a header-only independent core. Minimize unrelated changes and gratuitous renaming. Keep good public documentation and examples, CMake and GNU Make working. Formatting tools must not make the repo unusable where clang-format is absent. My actual clang-format passes and artwork should be preserved. Keep authorship/committer for your commits `ChatGPT <chatgpt@openai.com>`; do not rewrite my history. Deliver a verified full Git bundle including new commits, not just snippets. Record limitations and decisions made without my guidance.
- Our current goal is a **stable, complete release against the agreed scope**, not endless feature expansion. Read `docs/design-decisions-2026-11-25.md` (normative), `docs/release-plan.md`, `docs/roadmap.md`, `docs/status.md`, `docs/verification-history.md`, `docs/text-format-revision.md`, and the newly added `docs/research/` files. Code and actual tests establish current behavior; guides may lag. Don't silently promote research ideas to requirements or assume prior suggestions were approved.
- Alongside development, present two or three older consequential design decisions at a time for review: existing behavior, concrete consequences, recommendation or alternatives, and my disposition. Silence is not approval; don't stop unrelated work waiting for answers. First batch R01–R03 is resolved; follow the updated normative specification and release plan. R01 strict tree semantics; R02 canonical asset names and same-name reinstatement; R03 distinct strict/permissive entry points and automatic native runtime/unknown derivative generation. Ask about decisions that actually matter rather than reopening resolved ones.
- ALife (`examples/alife`) is an ongoing meaningful acceptance application, not a second engine project. Keep it up to date; use small integrated features to demonstrate LO6RS rather than lots of game development. Each major feature should have unit/negative tests and a representative integrated example where practical. Never substitute hand-written ALife serialization for library functionality.

## Agreed architectural context — preserve these decisions

**Lists/resources:** Distinguish fixed compile-time lists (enum names), startup-static catalogs, dynamic catalogs and ordinary object/value collections. Resource catalog entries have stable names and execution-local typed integer indices. Never serialize a process-local list index as persistent identity. Names identify resources, including prototypes; resolve by name or explicit external mapping to the current index. Index 0 may be valid. Deleted resource indices are reinstated only for the same canonical human/resource name; never reassigned to a different name. Ordinary asset names have one canonical identity; reflected class/property/enum naming remains distinct. Lookup/iteration/retention are non-loading; dereference or explicit preload loads. Acquire/copy/assign retain without loading; release does not purge; explicit purge unloads zero-count resident resources without deleting names. Resource catalog owns payloads exclusively. Ordinary owned object lists commonly use shared_ptr, and weak/raw references have distinct lifetime semantics. Per-list enumeration and master list ordering reflect dependencies; class descriptors are permanently resident and registered parent before child. Resource defaults must retain correctly without actualizing payloads. Consumer-linked PMR/allocation provider must remain usable.

**Reflection:** CObject-derived native types are intentionally generally POD-like in usage (not a claim of C++ standard-layout): default constructors, copy constructors, assignment operator (not equality operator as a class requirement); reflection may intentionally access private members. Property = CType (size/storage/semantics), native offset where applicable, internal and human-readable name. Function parameter = CType and internal name, no member offset/human label, optional default independent of CType's preset. CType default conceptually resembles Go zero value in purpose, not necessarily the numeric value zero. `CEnumeratedType` supports independent internal/human labels; default human spelling may title-case camelCase; enums are compile-time named choices, not persistent native ordinals. `CBitfieldType` partitions fields into bool/signed/unsigned/enum values. Ordinary editing has normal/read-only/hidden properties and composite editors editing multiple fields, toolkit-independent backend and optional contextual editors. Don't imply noncopyable arbitrary C++ classes are required. Preserve normal native access. Consumer-defined required/optional per-class and per-property metadata contracts are supplied early (analogous to allocator provider), enforced when class definitions register including later runtime definitions. Previous property/class names and version numbers are examples, not the full metadata vocabulary.

**Unknown vs runtime-defined:** Keep CUnknownObject/CUnknownClass and CRuntimeDefinedObject/CRuntimeDefinedClass conceptually separate (actual names in headers). A valid script/runtime-defined schema is authoritative; missing class/property encountered while reading is a soft-error recovery situation when preservation enabled. Unknown field should preserve uninterpreted bytes (in old line-oriented syntax from end of name through value/end-of-line; in nested/binary framing preserve full delimited span). Collect samples of the same unknown property by containing class across objects, infer best compatible type after reading, promote values consistently when appropriate, retain originals for lossless reconstruction. On-demand trusted class definition callback can load a class, not tied to JS. Only permissive reconstruction requires compatible unknown-placeholder factories for applicable native targets; every reflected native class needs an authoritative runtime derivative and should automatically receive both native derivative types through class declaration macros. Reuse a single method list via X-macros or independent techniques inspired by Boost.Preprocessor (no required Boost dependency); inheritance, native fallback, abstract and final classes need validated contracts. Separate strict/permissive public entry points and dependency contracts rather than merely a runtime modal switch. For permissive recovery, narrow to the most specific compatible native base across constraints for all instances of an unknown class, reject incompatible sibling constraints. Reread with authoritative definition reconstructs real classes. Instance-scoped promoted-property reflection and owning-tree recovery are implemented for supported formats; arbitrary specialized framing still requires explicit supported reconstruction. Runtime-owned typed storage, defaults, actual class layouts, class-specific native virtual dispatch and engine-neutral declarations exist; Duktape is only optional verification adapter. No JS engine at all is first-class and must not disable native/runtime reflection, persistence, editing or on-demand C++ class loading. No mandatory scripting context or Qt/SDL core dependency. Don't bind API to a particular JS engine. No arbitrary generated C++ vtables.

**Serialization — recent course correction:** The historical Velocity format was deliberately withheld so the LO6RS core would not bake in that grammar. Useful default formats are welcome but must be heavily customizable, including structural framing, not merely scalar codecs. LO6RS does ordinary traversal/serialization/deserialization, not the application. All ordinary reflected objects in self-describing tree Text have class names and nested indentation, no pseudo-addresses, no collection counts, and actual polymorphism; no Kind/Parameter workaround. Tree is the mode important for hand editing, line-based three-way merging and deterministic localized diffs. In graph/DAG mode first encounter of an independently addressable object emits its class, pseudo-address and full inline body at the location of encounter; subsequent references emit class and same pseudo-address without another body. Real Velocity writes actual native addresses; LO6RS address32 candidate uses native 32-bit address or XOR-folded wider address with collision resolution and eight-digit `0x` hex spelling in revised text. Read tokens are document-local lookup keys, never dereferenced. Fresh normal save uses current native addresses; **do not stabilize them across writes**, store history on objects, or try to make graphs text-mergeable. Sequential IDs useful for canonical semantic testing. Exception: explicit recovery re-export of opaque values may need original graph identity mapping to avoid corrupting uninterpreted references. Keep that separate. Embedded native values currently have class headers but no independent graph ID; subobject identity aliases unsupported, not silently fixed by fake wrappers. Named enum identities are persisted by name in semantic Text/Binary/Wire (legacy explicit external numeric mapping allowed); packed enum fields likewise. Binary formats may use counts. Physical naming/aliasing/metadata selection and construction differ by format; core reusable validation/ownership/reconstruction must be format-independent.

**ALife:** Several generated levels with obstacles, terrain and populations, deterministic seeded RNG, mixed grazers/hunters and named prototypes for walls/living types. Instance values (position/current HP/hunger etc.) distinct from prototype values; actual terrain subclasses replace legacy discriminator records. Level is original baseline tree, save is a **superset** containing baseline independently of mutable world and population; references between creatures/food/etc. demonstrate graph sharing. No separate external level dependency required. Paused interactive inspection/editing exercises reflection, resource selection, composite fields and undo. Engine-neutral runtime creatures and optional Duktape behavior tested; missing definition recovery is explicit and non-simulating. Keep all six normal assets on revised grammar and two old Maze fixtures isolated under `tests/fixtures/alife-legacy/` for explicit migration. Use canonical comparison for 400+100 versus 500 replay, not pseudo-address bytes. Reproduce and test meaningful behavior, not just successful parse.

## Authoritative current checkpoint (supersedes older handoffs)

**Do not reopen R01–R04.** All four design decisions are resolved. On Nov 28 a divergent bundle omitted the Nov 27 owner-review work; both branches have now been merged without rewriting either history. Common ancestor `2ae9df3`; recovered commits `a876668`, `fe108b0`, `e4ed07b`, `b531985`; qualification parent `4f182a1`. Both parents are ancestors of the merge `7ff3b8c`. The previous chronological handoff remains in Git history, and its individual verification records remain in `docs/verification-history.md`; do not resurrect obsolete status statements from it.

- R01: strict trees reject repeated object identity, cycles and non-null borrowed raw/weak relationships rather than silently duplicating; use graph persistence for relationships. Named resources are not graph object aliases.
- R02: ordinary asset canonical identity is the exact human/resource-path name; a zero-count deletion reserves the name and index, same-name revival reinstates the original index with new loader, zero count and no payload; never reassign to another name. `append_named`, `find_canonical_id`, canonical Text/Binary/Wire asset names and custom file-local resource dictionaries work together. `Context::legacy_resource_name_domain` is explicit older-name migration, not fallback lookup. Existing legacy dual-name registration/storage remains transitional; do not remove until consumers and migration tests are updated. Class/property/enum naming stays separate.
- R03: distinct `read_{object,tree,tree_section,graph}_strict` and `*_permissive<Bases...>` APIs; strict rejects recovery options and direct recovery-only/unresolved destinations before I/O. Strict-only pointer reflection does not require exceptional unknown factories, including maps/optionals. Explicit permissive base packs check factories before I/O; disabled targets compile-reject, missing custom factory links fail, dynamic targets validate at use. Both support trusted authoritative runtime definitions. Legacy Context API and shared implementation retained; full strict/permissive binary isolation and automatic schema base enumeration remain open.
- R04: ordinary `LO6RS_END_CLASS()` automatically generates both internal native bridge families. Scoped `DEFINE_EACH_METHOD_FOR_LO6RS(X)` follows properties and is undefined afterward. First parameter is bare `required` or `fallback_allowed`; registration supplies `lo6rs::RuntimeOverride::` and token-paste selects different runtime expansion. Required runtime methods must bind before publication and omit fallback checks; unknown bridges use explicit fallback bodies for both policies. Use `LO6RS_DECLARE_INHERITABLE_METHODS(Class, List)` to make the same single X-list visible across translation units for base-first inheritance; do not duplicate signatures. Ordinary examples never name/cast/authorize generated classes. Exceptional native classes may declare custom bridges or opt out; their unknown linkage obligation occurs only at explicitly applicable permissive entry points. Keep runtime definitions and recovery distinct, engine-neutral. See `docs/runtime-classes.md` for exact syntax and `tests/generated_bridges.cpp`, `tests/build_contracts/unknown_*` for executable examples.

The merge retains the more advanced tree/graph/direct-object population finalizer, class-wide native narrowing, embedded aggregation, typed promotion, metadata evidence, editor/scripting access, maps, geometry, images, safe C strings, dynamic properties, staged graph envelopes, contextual tree/graph framing and resource dictionaries. It restores graph-origin opaque identity provenance; a tree export cannot silently strip graph identity context. ALife retains generated bridges, all four acceptance suites, and same-name prototype revival. No simulation of unresolved objects.

## Release and research boundaries

Previous source `baa6943` had 172/172 Linux GCC Debug CTest entries pass, optional Duktape/ncurses 3/3, Duktape ALife 4/4; `4f182a1` added expanded object/graph/tree/forest fuzzing, fatal UBSan and selected optimized/consumer verification. Those runs belong to their original revisions, not the merge. The integrated selected regression passed 20/20 (21.90 s), including all four ALife suites and fuzz smoke. Consult the last entry in `docs/verification-history.md` for precise build boundaries; a selected suite is not full qualification. The subsequent documentation audit ran the complete reconciled 173-entry engine-free Debug suite (173/173) and 11 new executable documentation tests (11/11) separately; the configured inventory is now 184. See `docs/documentation-audit-2026-11-28.md` for file-by-file findings and overlooked requirements. Keep serial runtime goal <=45 s visible without making it an unapproved publication gate. Native Mac/other supported platforms, optimized/sanitizer matrix and final license/publication policy remain separate. Do not publish or freeze APIs without owner approval.

External acceptance: read `docs/research/nuvelocity-compatibility-2026-11-27.md`, `nuvelocity-dynamic-properties-and-images.md`, `nuvelocity-binary-formats-2026-11-27.md`, `velocity-owner-source-observations-2026-11-28.md`, and recovered `velocity-three-format-acceptance-2026-11-27.md`. Original Velocity Text, Binary and Wire are independent compatibility targets; LO6RS built-in defaults are not historical encodings. The owner believes reimplementation evidence reflects original title requirements. NuVelocity has historical-looking instance dynamic properties (global title setting, independent of script/unknown recovery), image/frame specialized payloads, maps and geometry; these informed generic capabilities, not copied code or verified original grammar. FreeRS42 engine gitlink `814f9c879de343bd57b5d875dc9119eb57496269` and selected sources were examined; `CBrickLayout` is a candidate integrated Text acceptance target and compressed Stats.dat is a text envelope, not proof of general Binary/Wire. Owner reports original `ReadBin`/`WriteBin` used for Zax model data, named asset references in Binary, Wire for Ricochet replay advertising and numeric network deltas in a separate path. Do not conflate default Wire with network mapping synchronization; no XML/network protocol expansion approved. No authentic historical fixture or verified independent execution oracle yet. Respect NuVelocity MPL-2.0 and AGENTS.md restrictions on AI contributions; no upstream contribution or copying requested. LO6RS remains independent.

## Next work

1. Confirm actual HEAD and both branch ancestors, clean build and regression status. The reconciled full Debug and documentation test runs now pass. Run optimized, sanitizer and applicable optional adapters, and rerun full regressions after further changes; do not claim old results qualify current revisions. Keep fuzz smoke in relevant selections; expand to specialized values and custom codec boundaries.
2. Continue borrowed-resource lifetime safety, R02 migration toward one canonical resource name (retaining explicit old alias migration), and R03 separation as evidence requires. Write tests first; maintain compatibility and do not reopen the decisions. Do not invent a new feature scope or replace generated X-macro bridges with manual implementation types.
3. Continue authorized, independently authored external codec acceptance with real source revisions and fixtures as available; all three original formats remain targets. Keep specialized UI and external format work separate from generic A–D evidence.
4. Present only genuinely unresolved policy decisions (resource borrowing, class registration, metadata and publication), a few at a time. Do not stop independent development waiting on approval. Deliver verified full Git bundle and up-to-date handoff. Document actual tests, unsupported platforms and limits; never promise asynchronous completion.

## Documentation audit checkpoint

All tracked Markdown guides/research/history were reviewed; correct outdated
examples by compiling actual marked fenced C++ translation units via
`tests/documentation/examples.cmake`. See `docs/documentation-audit-2026-11-28.md`
for file-by-file dispositions and undertracked requirements: lossless candidate
inference (not merely byte preservation), borrowed-resource payload lifetime,
combined physical-format evidence, script-originated generated native dispatch
and persistent engine callables. Do not reopen R01–R04. No core code changes in
this audit. 173 original + 11 documentation tests passed separately; remaining
qualification and owner-policy boundaries are explicit in the audit.

## Current lossless inference checkpoint (2026-11-28)

Source `1ce962c` follows the documentation audit `a0713fe` and preserves both
reconciled branches. §7 population inference now requires both a complete
bounded decoder and a format-specific `candidate_value_equivalent` proof.
Text/LegacyText compare exact decimal representations of binary floating values
and lexical/semantic equivalent decimal and quoted spellings, with negative zero
preserved. Rounded candidates are rejected for the whole population, including
suggestion-only mode and nested values; valid candidates are staged once and
promoted transactionally. A nonrepresentable decimal such as `0.1` may stay
opaque rather than be guessed as a float. Ordinary known-schema codecs and
ordinary shortest decimal writing are unchanged. Independent formats must
explicitly supply an equivalence proof, even when exact byte equality is their
contract; absence of proof disables inference, not opaque capture. Custom proofs
are trusted, not universal semantic guarantees. Witnesses are bounded by the
smaller of `max_string` and `max_graph_bytes`. Ranking and cross-read inference
reconciliation remain open policies. See `docs/unknown-recovery.md`,
`tests/unknown_definitions.cpp`, `tests/unknown_framed.cpp`.

Final focused GCC Debug regression passed 15/15, including all four ALife suites,
provider rollback, two executable documentation programs and expanded fuzz smoke
(19,870 reader invocations). Clang 17 ASan/fail-fast UBSan/leak detection libFuzzer
passed 10,000 runs. See verification history for exact configurations; the full
184-entry regression has not been repeated since this code change. Continue with
borrowed-resource lifetime safety (§1; establish the precise scope without
introducing shared payload ownership), canonical-name API migration, loader
isolation, persistent script callable lifetime and combined external format
acceptance. Preserve R01–R04; do not claim historical compatibility or complete
Gate E. Keep the actual published examples under test as the API evolves.

## Scoped resource and retained callable checkpoint (2026-11-28)

Source `c39624c` after `d9407ab`, with both branch histories intact. New
`ResourceBorrow<List>` / `list.borrow(index)` / `ResourceIndex::borrow()`
provide move-only, scoped retaining payload access across purge, deletion
attempts and originating-index reassignment. Failed loads restore counts;
cycle collection treats external borrows as roots. No shared payload ownership,
change to thin index size or automatic unload. Raw escaped references and
catalog lifetime remain caller preconditions. See catalogs guide.

Duktape `retain_global_callable(name)` retains the current actual function
object and closure; copies share one root, final owning-thread handle release
removes it, engine destruction invalidates calls. The JavaScript class
fixture uses generated native bridges and strict persisted tree reconstruction
across normal formats. Optional ALife uses retained behavior handles. Engine
neutral core unchanged; not a sandbox, general reentrancy or arbitrary function
value marshaling contract. Closure state itself is not persisted. Filesystem
discovery accepts optional canonical strings, examples and ALife use canonical
asset registration/lookup, legacy dual-name migration APIs remain supported.

Focused engine-free GCC Debug 18/18 and optional Duktape/ncurses 7/7 passed;
standalone Clang ASan/UBSan catalog and Duktape tests passed with leak detection.
Read verification history. A full current 184-entry regression is still due.
Next priorities: complete R02 internal alias/name migration without losing
explicit legacy conversion, R03 dependency isolation, combined independent
format acceptance, metadata and provider audits, and clean release matrix.
Do not silently change the conservative exact-decimal witness policy; owner
confirmed lossless round-trip but the precise format-equivalence versus exact
mathematical-value semantics are still a clarification. Historical Text,
Binary and Wire require authentic lawful fixtures and independent evidence;
Qt/ImGui actual SDKs and native platform qualification require environments.
Do not treat the new lifetime mechanisms as a guarantee for arbitrary raw
pointer escape or general engine concurrency. Keep all four owner decisions
resolved, preserve history, update docs and tests. Gate E is not closed.

## Application-driven stabilization checkpoint (2026-11-28)

Owner wants innovative features in ALife to push LO6RS's actual limits while
away from the computer containing original Velocity fixtures. This is an
acceptance strategy alongside release stabilization, not a mandate to develop
a separate full game engine or silently drop outstanding requirements. Begin
from this latest bundle. CooperativeCreature adds an opt-in native subtype,
reflected ordered map of weak ally pointers, energy sharing, edit/undo and
native offspring class preservation. Its arrival exposed an inherited method
registration error with Creature's scoped X-list, corrected using the existing
header-visible LO6RS_DECLARE_INHERITABLE_METHODS declaration (same TU also
requires it). No library headers or existing native serialized layouts changed.

The new acceptance exercises 48 all-to-all members (2,256 weak edges) in
Text/Binary/Wire and 140 (19,460) in Binary/Wire. Full-density inline Text
exceeded the default depth and even an exploratory 64 MiB byte allowance;
ALife retains its 8 MiB limit, explicitly budgets depth and tests atomic
rejection. Investigate indentation amplification, useful diagnostics and
stack safety without silently changing the agreed first-encounter grammar or
unbounded limits. Both five-suite ALife selections passed (engine-free and
Duktape/ncurses); CLI create/resume/inspect passed. Full current 185-entry
engine-free regression and release qualification still outstanding. Read
verification history for exact results. Next candidate ALife experiments:
script-defined terrain, evolving typed genomes, environmental heatmaps,
branching simulation and richer networks. Prioritize actual core issues
revealed, TDD, documented changes and continued release scope, including
canonical resource API, strict/permissive isolation and authentic external
format acceptance once owner supplies files. No final publication decision.

## Genome and branching evolution checkpoint (2026-11-28)

Parent `fc98f50` (cooperative colonies). Continuing the owner's instruction
to deliberately stress LO6RS through ALife rather than add isolated speculative
mechanisms. Native `GeneticCreature` embeds `Genome`, a map of bounded allele
pairs and a nested map of retaining prototype-index sequences. Offspring copy
the value genome, mutate at the level rate and express thrift. No change to
existing native or runtime creature schema or behavior. `EvolutionExperiment`
persists a map of independent full Game graphs, archived embedded genomes and
a weak selected world. The three branches fork a single checkpoint; their
internal aliases are preserved, mutable worlds are not aliased, catalog
resources are still application-global. `genome-demo`, `experiment-demo` and
`experiment-resume` demonstrate normal Text/Binary/Wire persistence without
a new codec. Two new acceptance entries exercise nested editor undo, invalid
alleles, resource retention (including archive history), 0/100% mutation,
phenotype, replay, alias rejection and destruction. No new graphical UI or
script-defined genetic type in this slice.

The new experiment exposed a concrete core error: table graph writers accepted
a reference to an embedded Genome and emitted a separate identity, unlike
Text. `e273c9c` records the fix and focused unit tests (both property encounter
orders and valid separate object control) in `tests/graph.cpp`. The ALife
probe with a cross-node pointer into an archived map value failed before the
fix (`embedded archive alias accepted by binary`). Table graph writing now
tracks addresses of embedded objects through ordinary object-value codecs
across staged bodies and rejects conflicts before envelope emission. The
physical representation of valid objects is unchanged; arbitrary custom
handwritten bodies must still uphold the identity contract. The test-only
invalid pointer class is not a member of the experiment save schema.

See `docs/verification-history.md` for the final selected regression and
sanitizer results, not a claim of full release qualification. Continue
application-driven stabilization: environmental image/bulk fields, native and
runtime-defined genetic traits, terrain behavior, and resource/history stress
are useful candidates. Keep R01–R04, canonical resource migration, strict /
permissive loader isolation and external historical compatibility requirements
intact. The owner intends to supply authentic Velocity files when back at
the computer; no historical compatibility claim, release freeze or publication
authorization has been added.

## 2026-11-28 ecology property coverage checkpoint

The owner requested actual gameplay use of diverse reflected properties:
entity pointers, fertile polygons, predator color sensitivity, points and
bitfields. The previous creature already used weak creature/food targets,
separate integer X/Y (composite editor), and a packed bool/enum/signed/
unsigned status. The opt-in `FertilityZone` and `EcologicalCreature` add
`polygon_type`, `rgba8_type`, optional semantic `point_type`, a raw
`object_pointer_type<Creature>` companion and a named Boolean bitfield.
Food bonus is additive within bounded, overlapping polygons; target choice
considers RGB distance, and enabled waypoint/companion senses steer motion.
Offspring inherit value traits but not the live raw alias. World ownership
is checked before ObjectGraph detachment; dead aliases are cleared before
population erasure. Raw pointer use outside the owning world's lifetime is
unsupported. No changes to core headers or existing saved class layouts.
The CLI `ecology-demo`, `ecology-self-test` and paused `edit-zone INDEX`
expose the scenario. See the ALife README and verification history.

Final selected GCC Debug 14/14 (including all eight ALife tests and geometry,
static enums, editor navigation, graph/rollback and fuzz smoke); optional
Duktape-enabled ALife 8/8. Independent 40-generation Text -> Binary -> Wire
resume matched a direct run's canonical state. Full 188-test regression,
optimized/sanitizer qualification and authentic Velocity compatibility
remain outstanding. Continue application-driven stabilization, especially
mutable image/bulk fields and script-defined inherited behavior. Do not
change R01–R04, the existing default persistence formats, or the outstanding
release requirements without owner approval.

## 2026-11-28 mutable environmental fields and learned preferences

Starting at `58be14d`, `916605d` fixes a real editor crash: reset of an
intentional dynamic field dereferenced its absent native CProperty. Reset
now uses ordinary transactional property-view editing with the authoritative
registered semantic default; inferred fields still reject reset. Red was
exit 139; green covers undo/redo, missing and const selection rejection.
`cdec07a` adds an opt-in TrailGame derived save root with mutable indexed8
Image pheromone concentration, 256-sample ByteBuffer history, nested 3x3
integer diffusion kernel, float sensitivity quantized for steering, named
enum policy and nullable CString. A separate learned-trail-self-test
configures a title-wide dynamic vocabulary and exercises acquired signed
preferences (not inherited by newborns), editor reset and replay. Actual
food/hazard effects change the instance preference. Existing layouts are
unchanged; learned-trail title mode is an isolated acceptance command,
not enabled by normal CLI loading. `trail-demo`, `resume`, `play` and
`trail-self-test` exercise ordinary trail saves. The model is deliberately
unbalanced: a 100-generation trail run reached extinction, whereas its
original ecology control had 117 grazers. Direct and cross-format resumed
canonical state matched. Tests also cover exact convolution, decay,
steering, invalid raster/kernel, image snapshot undo, null versus empty
labels, nested edits, independent branches and bounded history.

Engine-free GCC Debug selected 18/18 (15.34 s) including all ten ALife
suites and focused editor/image/dynamic/inference regressions; optional
Duktape-enabled ALife 10/10 (15.22 s). Engine-free inventory 190; full
current regression and historical/optimized/platform qualification remain
open. Simultaneous large ALife builds exceeded the host's memory budget;
use serial compilation of the two configurations. Continue application-
driven stabilization with script-defined species/terrain and runtime
heritable traits, preserving all approved R01–R04 and default formats.
The focused Clang 17 ASan/UBSan dynamic-property suite also passed with
leak detection and fail-fast UBSan; no complete sanitized ALife run is claimed.

## 2026-11-28 independently authored JavaScript species

From `f3e7252`, the new optional `--species SCRIPT` path uses Duktape and
engine-neutral ClassDeclarations with a generated GeneticCreature bridge.
`examples/alife/samples/scripts/genetic-species.js` declares RoamingGrazer
and AlertScout, their typed runtime properties, defaults, metadata and
native movement overrides. No per-class compiled code or core change;
ordinary --runtime/--js behavior and engine-free commands remain supported.
Explicit trusted startup selection only, class authorization is by exact
published descriptor, registration closes after evaluation, and runtime
slots initialize at defaults on reproduction (native Genome inherited).
Cross-process tests use an alternate script and reject missing definitions,
invalid types/defaults/bases, writes through const receivers and late class
registration. Text/Binary/Wire persist logical class/data, not closure state.

Optional GCC Debug 12/12 (11 ALife + existing Duktape test), native 11/11
ALife plus 2/2 rebuilt bridge and class declaration tests. Inventory 191,
not full qualification. A changed-script probe `self.genome.loci.length`
failed with `type has no JavaScript conversion`; investigate safe lifetime-
checked borrowed embedded-object views, preserving read-only policy and
avoiding views into temporary boxed copies. Broader script-defined terrain,
heritable runtime slots, arbitrary script CType semantics and user-script
permissive recovery are separate work; do not confuse a runtime-defined
CObject class with a fundamental CType. No historical evidence or new
release scope decision. See verification history for exact tests and limits.

## 2026-11-28 second JavaScript engine acceptance

The Node-hosted V8 adapter (`include/lo6rs/node.hpp`, `src/node.cpp`) uses
Node-API v8 and the existing engine-neutral Session/ClassDeclarations.
`src/script_bootstrap.hpp` shares wrappers with Duktape, and the same
`tests/duktape.cpp` conformance source runs in both. `LO6RS_WITH_NODE` is
OFF by default. Node is a native-addon host, not standalone embedded V8;
use a fresh exclusive realm/evaluator and owning-thread lifetime. ALife's
Node CLI uses the same native simulation, scripts and persisted layouts.
Both cross-engine replay orders match the 24-generation control through
Text/Binary/Wire in fresh processes. Selected GCC Debug 16/16 (16.75 s),
including both adapters, eleven Duktape ALife suites and three Node/cross-
engine suites. No full current regression, sanitizer, native macOS or
QuickJS qualification. QuickJS SDK and download unavailable.

External species loading is still eager; trusted core class resolution is
already on demand. Safe embedded native object navigation, broader
property factories, callable marshaling, and script-defined heritable
properties remain valuable ALife stress tests. Preserve R01–R04 and
engine independence; no default grammar or existing save layout changed.

### Lua language-independence research

The owner suggested Lua in lieu of unavailable QuickJS. The host has Lua
5.4.7 shared library but not the official SDK headers. A standalone
research executable (`docs/research/experiments/lua-class-probe.cpp`)
passed actual Lua-originated authoritative declaration, generated native
virtual dispatch, Session access and validation, const rejection,
retained closure and expiry, and strict Text/Binary/Wire reconstruction.
Built with temporary local ABI declarations outside the repository;
normal SDK compilation is not yet verified. No production Lua adapter
or Lua ALife integration exists. Read `docs/research/lua-integration-probe-2026-11-28.md`
for limitations, notably raw numeric probe tokens, restricted tables,
Lua nil and integer semantics, and nonlocal errors. Prefer an optional
proper SDK-backed Lua target and language-independent conformance
scenarios; do not change core policy without review. Engine-free CMake
configuration enumerated 191 tests, not a new build/run.

## 2026-11-28 experimental Lua adapter and ALife cross-language replay

From `80645ae`, add optional source-built `lo6rs_lua` (OFF by default;
matching Lua 5.4 SDK required), `include/lo6rs/lua.hpp`, `src/lua.cpp` and
`lo6rs_alife_lua`. This is no longer solely the standalone research probe.
ALife's `genetic-species.lua` supplies the same logical classes, defaults,
metadata and behavior as the JS file; its arrays are one-based. The same
ClassDeclarations and generated native bridges are used. Three-runtime
acceptance alternates Lua/Duktape/Node in fresh processes, with all three
formats; both orders match 24-generation canonical Lua state. The Lua
adapter uses checked userdata, registry-rooted callables, protected script
calls, dense plain tables and `lo6rsNull` for array nulls. Packed fields,
opaque edits and callable root lifetime tested. No core or save layout change.

Selected GCC Debug 20/20 (15.48 s), focused Clang ASan/UBSan with leak
checking pass; earlier Duktape/Node executables reused; Lua targets rebuilt.
Combined test inventory 201; engine-free configuration 191, not full runs.
Local runtime Lua 5.4.7 with temporary outside-repo ABI declarations; no
matching official SDK available, official host DNS failed. Normal SDK build
not established; no ABI declarations shipped. Lua internal allocation and
nonlocal OOM safety, coroutines, general reentrancy, full JS/Lua API parity,
full release matrix remain unqualified. `--species` is common; Lua-specific
executable retains historical `--js` option for built-in scripted behavior.
QuickJS unavailable. Next priorities: safe embedded reflected object views,
trusted on-demand external definitions (existing Context loader), broader
semantic type factories, script-defined terrain, and final stabilization.
Do not change exact integer or format semantics without review. R01–R04
remain resolved, preserve both histories and independent external workstream.

## 2026-11-28 evolutionary pheromone ecology

From `eaf5049`, ALife adds `evolving-trail-demo OUTPUT [SEED [abundant|lean]]`
with heritable response (−3..3) and scent production (0..3), bounded mutation,
energetic costs and existing protected food cells/area terrain. Same TrailGame
root, new EcologicalCreature subtype; prior layouts unchanged. Actual secretion,
trait edits/undo, inheritance, mutation and deterministic three-format replay
are checked by `evolving-trail-self-test`. CLI reports live trait histograms.
The lean world differs only by reduced fertility bonus; extinction remains
possible. At generation 600, 8/8 abundant and 7/8 lean seeds retained both roles
with ten-hunter cap, while a cap of 24 led to extinction for all tested seeds.
Final Duktape-enabled ALife 12/12 (15.39 s); three independent CLI 600-generation
replay comparisons matched. No full, fresh engine-free, Node/Lua or sanitizer
requalification. No core change. Continue the independent historical-format
workstream when actual fixtures become available; scripting subobject access
and lazy external definitions remain outstanding.

## 2026-11-28 reproductive ecology checkpoint

From `77245a8`, `reproduction-demo OUTPUT [SEED [clonal|facultative|sexual
[TRANSITIONS_PER_MILLION]]]` creates a separate ReproductiveGame root and
ReproductiveCreature native subtype in the existing abundant habitat. Native
mating-type and strategy enums, diploid emission and response allele arrays,
two indexed Image fields in a fixed array, parent IDs and weak parent arrays,
energy transfer and cooldown exercise the existing LO6RS type and ownership
contracts. Newborns cannot act in the same generation. Rare forward strategy
mutation uses a separate per-million threshold, nominal default 10 (one in
100,000 eligible births); clonal -> facultative -> obligate sexual allows an
initial mutant to retain clonal reproduction. Mating-type mutation can produce
compatible mates. No direct transition of an entire species, reverse mutation,
real biological claim or forced survival. Predators remain asexual. The
historical parent IDs outlive weak aliases; world membership is checked before
ObjectGraph detachment; deceased parents are cleared even with external
owners. Reproductive mode and mating alleles are editable; provenance counters
and parent IDs/references are read-only. No previous layout, core header or
approved R01–R04 changed. See the ALife guide and verification history for
actual regression results and comparative stress runs. Continue release
stabilization and independently authenticated historical-format work; no
additional mandatory release features inferred from this experiment.

Final source `326fed2`, GCC Debug 13/13 ALife CTests each in freshly rebuilt
Duktape-enabled (15.54 s) and engine-free (15.58 s) targets. Twelve 600-generation
runs across clonal/facultative/sexual/accelerated-clonal strategies; four seed-2
canonical cross-format comparisons matched. Facultative runs coexist; sexual
runs sometimes collapse. Accelerated clonal seed 1 has one sexual individual
at generation 600. A default-rate clonal seed 2 run through 40,000 generations
observed two strategy mutations among 184,827 grazer births, neither lineage
persisting to the final checkpoint. Full regression (193 engine-free, 203
all-engine inventory), sanitizers, Node/Lua fresh builds and platforms remain
outstanding. See verification history for details. No new release gate.

### Founder-brood side experiment (2026-11-28)

Owner suggested a deliberately artificial direct clonal-to-sexual mutation
producing 2–6 siblings with scrambled alleles and a less rare mutation rate
(approximately 0.1%). `founder-brood-demo OUTPUT [SEED [TRANSITIONS_PER_MILLION]]`
implements this as a separate `FounderBroodGame` root. The brood shares the
normal half-parent energy budget, receives complementary mating types and
independently randomized diploid mating alleles and scalar scent/thrift traits.
Only successful whole broods increment strategy mutations; if space/capacity
is insufficient, ordinary clonal reproduction is attempted. Previous
reproductive behavior, core headers and save layouts remain unchanged. Forced
brood acceptance was red then green. Fresh engine-free ALife: 13/13 (15.75 s).
Six seeds each at 0.1% and 0.5% for 1500 generations produced 10 and 71 founder
events and 1 and 2 two-parent births respectively; only one sexual grazer
survived at the higher rate, none at the lower. Both seed-2 cross-format replays
matched canonical state. No full/optional/sanitizer/platform rerun. Owner
explicitly regarded the evolutionary refinement as a side experiment; return
to LO6RS stabilization rather than making richer biology a release requirement.
