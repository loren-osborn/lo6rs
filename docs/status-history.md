# Historical implementation status snapshots

> Historical record: native identifiers in older examples and quoted findings refer to the source revision being discussed. For current C++ spellings, see the [shared coding standard](development/coding-style.md) and current API guides. Persistent file and script names are unchanged by the C++ naming migration.

This archive preserves the full implementation-status document from checkpoint
17 (`d632c0b`). Statements such as “current”, “latest” and “outstanding” below
refer to the time each original entry was written, not the current repository.
For the current capabilities, use [status](status.md); for exact verification
records use [verification history](verification-history.md) and the
[understandability progress ledger](development/understandability-progress.md).

---

# Current implementation status

This is an independently implemented C++20 development baseline, not a completed production engine or a reproduction of Velocity. No original Velocity source or assets were used. APIs remain provisional. The [agreed design decisions](design-decisions-2026-11-25.md) are governing requirements, not a list of shipped features. The [roadmap](roadmap.md) maps requirements to evidence and remaining work. This status includes the removal of the earlier eager-lease resource API; earlier behavioral verification is retained in the verification history.

## Implemented capabilities and explicit boundaries

| Area | Delivered | Outstanding / limitations |
|---|---|---|
| Class reflection | Macros, dual names, native access, single inheritance, eager parent/lazy cooperative accessor, static registration contracts, typed factory registration, live-object member offsets, named method parameters and validated optional defaults; permanently resident class catalog, eager built-in unknown placeholder, append-only runtime descriptor registration with an automatically generated or explicit native bridge factory, mandatory early consumer metadata provider and strict authoritative validation | Initial authoritative multi-property runtime layouts and ordinary reflected addressing implemented; explicit required/optional runtime method dispatch implemented; engine-neutral script-declared schemas implemented; instance-scoped inferred reflection implemented; authoritative native CProperty descriptors intentionally remain separate; independently owned runtime values implemented; live metadata self-reflection deferred |
| Types | Bounds, configurable semantic defaults, named packed bitfield descriptors, scalar and compile-time/runtime enumerated types with derived or explicit dual labels, custom codecs, arrays/vectors/optional, inline/pointer/reference semantics, shared/weak object pointers, retaining indices, semantic interning, nested native pointers, ordered/hash maps, owned images/bulk data, points/polygons/RGBA, nullable owned C strings, opt-in intentional dynamic instance properties | Arbitrary native type algebra, context-dependent reference defaults, inline subobject identity, full multiple inheritance |
| Lists | Separate ordinary native ordered collections and named stable slots; static/dynamic resource catalogs, hash lookup, policy iteration, stable tombstones, immutable name identity, name-based resolution across runs, permanent class list, registered topological master list, optional deterministic lazy directory discovery | Same-name reinstatement and single-name directory discovery implemented; ordinary examples migrated. Transitional dual-name API/storage removal; SDK-independent virtual discovery and optional PhysicsFS archive overlay adapter implemented, actual SDK integration passed on owner’s Intel macOS build at `c040afd` |
| Retention | Exclusive resource payloads, counted indices independent of loading, explicit preload/purge, checked sentinel arithmetic, owner-tag and runtime loader dependency restrictions, reflected publication and explicit resident dependency audits, same-list cycle reclamation, reflected edge discovery, independent loading with recursive dereference rejection and cached prerequisites, intrusive sparse purge/resident queues, scoped retaining payload borrows, model-based tests and microbenchmark | Unobservable native/manual changes outside typed/loader/audit paths, decrement-triggered cycle candidate tracking (optional optimization), concurrency, asynchronous loading |
| Allocation | Required link-selected default/custom provider, standard allocator adapters, `memory::String`, process-lifetime PMR resource, allocator-aware string and PMR-vector codecs and reflected values, provider-backed reflection/catalog names and preserved opaque field/layout text, localized text/context/translation storage, allocator-aware shared control blocks, principal library-owned registries/catalog/graph/editor storage, Duktape heap callbacks, first-use and failure tests | Remaining ordinary storage and temporary strings; arbitrary non-PMR stateful-allocator policies and standard PMR copy semantics; standard-library opaque/native allocations via application global replacements as applicable, other SDK hooks, no universal interception claim; see [memory.md](memory.md) |
| Ownership | Ordinary `shared_ptr`/`weak_ptr` properties and collections, common control blocks in graph reconstruction and editor | Application must break arbitrary shared-pointer cycles; resource collector is not general object GC; scoped resource borrows protect payloads across purge; escaped raw references, catalog shutdown and graph-wide external side effects remain application responsibilities |
| Serialization | Standard streams, three illustrative formats, fourth-format contract, per-class profiles, graph reconstruction, optional 32-bit address-derived identities, unknown-field reject/ignore/preserve/delegate, typed unknown-class placeholders with generated native bridges (explicit permissive base packs enforce factory contracts at compile/link time; dynamically selected descriptors are checked at use; strict-only reflection has no exceptional unknown-factory dependency), original graph ID preservation, opaque field-header spelling and optional named object layout, nested collection and field limits, symmetric unknown-class authorization, class-wide structural unknown-base inference in capable formats, shared graph- and owning-tree-scoped unknown class/property definitions, missing required metadata and opt-in ranked candidate suggestions and typed promotion/editing with byte-preserving undo, consumer framed binary recovery, contextual collection opening/count and item-prefix hooks plus implied tree class headers (synthetic binary/text fixtures), bounded multi-root tree sections on nonseekable mixed-format streams, opt-in parameterized tree construction and embedded header validation, specialized tree body framing with mandatory reflected continuation, initial owning-tree unknown-class recovery with compatible native base/hints and same-format export, known-class table and body-count preflight, nested opaque graph export guard, optional trusted on-demand class-definition callback, consumer-supplied inferred metadata capture/validation, independent staged graph envelopes and alternate identities, contextual staged graph factories and bodies, per-field payload wrappers, resource-name dictionary hooks, Text opaque layout and staged opaque-context preservation | Historical Velocity grammar and fixtures, broader exact preservation, opaque cross-format conversion, broader composition and recovery cases, hardened untrusted-input audit |
| Editor | Startup backend injection, headless/stream/curses, nested collection mutation and terminal commands, inline and smart-pointer navigation, grouped undo/redo and history clearing, reference selection, five-tier overrides, application-configured readable codec fallback (including configurations without Text), generic field editing, undoable generic field membership and duplication, semantic reset/default insertion, packed-field edits, read-only metadata, normal/non-editable/hidden property policies and class-level composite controls with grouped edits | Qt/ImGui SDK verification, rich native specialized controls, deletion/ownership and arbitrary native side-effect transactions |
| Localization | Source/context keys, language packs, source fallback, invariant serialization, opt-in extraction, separate executable/resource files and manifest, file-backed extraction example/test | Asset selection and application language selection remain application-defined; concurrent pack changes and atomic directory replacement not implemented |
| JavaScript | Optional engine-neutral bridge with explicit read-only bindings, session-local custom copyable value conversions, named packed-field access, optional method arguments and generic-field CRUD in originating codecs, synchronous typed native-to-script callables; optional Duktape named-global invocation and retained closure snapshots, generated native dispatch from script-declared classes and strict persistence reconstruction | Engine-neutral class declarations and Duktape are implemented; arbitrary function/object values in the bridge algebra, general reentrancy, engine choice and sandboxing remain unresolved |
| Networking | Format extension contract and illustrative wire codec | Synchronization, negotiation, delta encoding and protocol design deferred |
| Documentation and packaging | Current usage guides, complete quick-start examples, migration notes, typed placeholder instructions, compiled examples, relocatable header-only core CMake package, GNU Make launcher, direct-source optional adapter targets, source-consumer test with host C++ allocation replacements | Stable API, exhaustive signature-level reference, further tutorials; remaining allocator coverage and SDK-specific hooks as described above |

The core remains toolkit- and engine-independent and C++20. Initial single-threaded contracts apply; no real-time or general thread-safety claims. Qt and Dear ImGui sources are experimental: SDKs were not available in this Linux environment. Native Apple Clang Debug and real clang-format have been exercised by the project owner; Windows remains unverified. The standard MIT license is provisionally applied using the neutral notice `LO6RS contributors`; the project owner can choose the exact copyright attribution before publication. This is not a third-party dependency-license audit or a guarantee of acceptance into ScummVM. Existing format fixtures and demos are internal encodings, not claimed to be compatible with actual Velocity titles.

See [testing.md](testing.md) for verified compiler/test configurations and [catalogs.md](catalogs.md) for the current retention semantics and migration notes.

## Initial public release target

The owner selected 0.1.0 as the first public release, with alpha, beta and
release-candidate stabilization beforehand. This is not a 1.0 compatibility
commitment. See [release plan](release-plan.md).

## Composable stream formats (active migration)

The public `CCompiledDocumentFormat` facade and `CDocumentConfiguration` factories
select default Text, dictionary Binary and Wire, plus historical packed Binary.
They share the [stream component and boundary contracts](stream-formats.md).
Text punctuation/indentation and compact or indented count-free collections now
use a common grammar in the writer, scanner and reader. Binary and Wire use
public table or framed graph-envelope components. Native Text lexical recovery
is supported by the facade; altered punctuation or value encodings fail closed.
The facade supports bounded direct-object and multi-root tree-section I/O,
including pre-commit extent validation and shared forest dictionaries.
The legacy entry points retain their bytes; dictionary Binary remains explicitly
selected rather than silently replacing `format<CBinary>()`. Arbitrary tokenizer,
schema-provider components and verified Velocity compatibility remain
outstanding. Fixed-extent binary header components and empty auxiliary sections
are supported. Default dictionary Binary now preserves opaque fields of known
classes in direct objects, trees, bounded forests and graphs with retained
dictionary/identity provenance; direct recovery rejects external identity
contexts and opaque reference-dependent shapes;
unknown classes, editable recovery and broader profiles remain open. These APIs
are provisional. The latest focused Linux Debug run after owner formatting
passed 28 tests with seven optional scripting skips and zero failures; see
[verification history](verification-history.md). This is not a full regression.

## Implemented default serialization revision

The [merge-friendly format revision](text-format-revision.md) now has count-free indented `CText` (with `MergeText` as a source alias), named polymorphic tree I/O, first-encounter typed inline graph framing with fresh write-time address-derived IDs for normal saves, named Binary/Wire semantic enumeration persistence, and migrated ALife levels/saves. The old Maze fixture pair is read only through explicit migration commands using the independently selectable `CLegacyText` codec; normal ALife editor and scripting defaults select `CText`. The global default now selects the revised grammar; migration regression is covered by the integrated suite; initial named-field owning-tree class recovery/re-export with consistent native bases or trusted hints is implemented; owning-tree population inference/promotion, class-wide base discovery in capable named-field trees, and embedded population aggregation in selected ordinary reflected fields are implemented; instance-level inferred-property reflection and transactional direct-object population aggregation implemented. Binary/Wire graph envelopes remain counted. See verification history for the tested scope.

## Native object scope

Purpose-built CObject subclasses normally support default construction, copy construction and copy assignment (`operator=`); equality comparison (`operator==`) is not required. Copy assignment preserves destination identity. ALife implements checked assignment for resource-bearing classes and tests native copy/assignment, reference retention and lifetime. These are conventions with exceptions, not universal compile-time requirements. Copyable member snapshots are the current editor and rollback model. Arbitrary noncopyable reflected members are outside the agreed scope; noncopyable resource payloads are supported. See [design §14](design-decisions-2026-11-25.md#14-native-object-conventions-and-property-presentation-2026-11-26).

## ALife integration example

[ALife](../examples/alife/README.md) is a deterministic terminal simulator with three seeded environments, four runtime terrain classes, three named living-type prototypes and three named wall-type prototypes. The level is an inline reflected tree; a self-contained save embeds that tree and a separate mutable world graph, using address32 identities to preserve strong terrain aliases and gameplay-relevant weak creature/food targets. Hunters pursue retained prey intentions; grazers flee threats and seek shared food patches. The Text codec exercises both inline-tree and addressed-graph document modes, with exact restored target identity tested against owning collections. Named retaining prototype indices distinguish shared parameters from instance state, including wall HP and typed gate passage. Interactive play supports run/pause, coordinate selection, reflected edits and scoped undo/redo. The acceptance suite compares canonical generation-500 state against generation 400 + 100 through Text, Binary and Wire without the original level file, checks shifted prototype indices, exercises live editing and validates errors. The original level catalog is used only as a new-game source. Earlier ALife milestones required no core changes; the semantic-type checkpoint adds core APIs and uses them in ALife. See [verification history](verification-history.md) for tested configurations.

### Additional ALife exercises

Independent explicit gameplay seeds preserve the original default RNG behavior
and separate environment generation from population trajectories. The current RNG
state remains serialized. ALife also exposes a read-only metadata snapshot,
round-trips an illustrative alternative terrain schema using a compatibility
profile, and loads an external context-aware language pack for selected UI
strings without altering saves. See the [ALife guide](../examples/alife/README.md)
for commands and a feature coverage map. Core APIs and default fixtures are
unchanged for those ALife additions. ALife now links a counting application
provider, with optional end-of-command reports on stderr; the counts cover
provider requests rather than total process memory.

## Historical implementation checkpoints

The following dated and sequential checkpoint notes record how the implementation evolved; limitations stated within a checkpoint may be superseded by later work. For the current contract use the capability table above and the individual guides.

## Semantic types checkpoint

See [semantic defaults, parameters, enumerations and bitfields](semantic-types.md).
ALife now has a reflected 16-bit status property with movement, behavior,
metabolic modifier and target-drive fields. The preset reproduces the earlier
movement rules; individual edited fields affect gameplay. The paused editor
can reset and edit named fields with undo/redo. ALife exercises engine-neutral
method invocation with a parameter-specific default distinct from the type
default. The three level fixtures are unchanged; the three save fixtures have
been regenerated for the extended schema. Earlier experimental saves are not
automatically migrated.

## Integrated application and correctness checkpoint

The [file-backed scene tool](scene-tool.md) exercises directory discovery, lazy residency, native custom value composition, shared and weak identity, specialized editing and unknown-field/class preservation together. It is an integrated command-line example, not a complete real game/editor. The name publication boundaries now reject invalidated names in both domains without changing the public `CName` fields. Failed graph reconstruction attempts all captured property restorations even if a native setter throws and reports rollback failure with the original exception nested. Native side effects and arbitrary failing owning-edge restorations remain outside a guaranteed transaction.

## Late-bound class checkpoint

[Runtime class registration](runtime-classes.md) now permits a class absent from
reflection at the start of a graph read to be registered by trusted host code,
using a native bridge factory and a permanently resident descriptor. The graph
reader repeats lookup and enforces ordinary class authorization before native
instance creation. Unknown-class fallback and the serialized envelope were unchanged at that checkpoint. Authoritative runtime-owned property slots now support normal
reflection, editor and engine-neutral script property access; [script-declared classes](scripting.md#engine-neutral-script-class-declarations) now use the same authoritative builder through the engine-neutral `CClassDeclarations` interface. Class-specific native virtual dispatch
now supports required/optional bindings, inheritance and host-supplied JS behavior;
see the independent producer/consumer and optional Duktape tests.

## Historical design revision (2026-11-27; superseded implementation notes)

The [agreed design](design-decisions-2026-11-25.md) now separates inferred
`CUnknownClass`/`CUnknownObject` recovery from authoritative
`CRuntimeDefinedClass`/`CRuntimeDefinedObject` implementations. The former
report soft errors and retain original evidence; the latter are normal
application classes. Required unknown-base factories remain independent of
opt-in runtime-defined bridges. The intended reader collects class-wide
property samples and native parent constraints, preserves original spans in
capable codecs, promotes suitable property representations across instances
and allows later reconstruction with an authoritative definition. Current per-instance generic fields, shared class-qualified graph recovery snapshots,
class-wide structural base inference, ranked candidate suggestions and late
registration are foundations, not completion of those requirements.

The application now supplies an early linked metadata contract (including an
explicit empty one). Native and late-registered authoritative class definitions
are validated before publication; their typed values are available through
reflection and the C++ metadata snapshot projection. Internal and recovery-only
placeholder descriptors are exempt from missing required keys. Missing required keys are now exposed on graph-scoped inferred class and property
descriptors; read-scoped consumer metadata capture was subsequently implemented.
See [consumer metadata](metadata-contract.md) for the integration change and
limitations. No new historical version/alias vocabulary is mandated.

The independent source consumer now tests isolated signed 32-bit big-endian and
NUL-terminated string overrides, their combination, and unchanged Binary
framing using independent expected bytes and rejection cases. A test-only framed binary codec and opaque-only variant now exercise class-wide
recovery, byte-exact opaque replay and independent candidate capability gating.
Fully general structural customization remains outstanding.
Known-schema-only formats need not support unknown-data preservation. Velocity
format information remains deliberately withheld; its eventual consumer-side
integration is an acceptance exercise, not a built-in grammar requirement.
See [roadmap](roadmap.md) for next priorities. Default encodings and fixtures
are unchanged by this implementation.

## Shared recovery checkpoint

See [unknown recovery](unknown-recovery.md) for the read-scoped descriptors,
missing-required-key diagnostics and optional ranked whole-population type
suggestions. Optional population promotion now uses [runtime-owned values](runtime-values.md);
untouched bytes survive, typed edits encode through the originating codec and
undo restores the original field snapshot. The read-wide suggestion remains
historical after edits, and raw edits clear the instance interpretation.
Ordinary instance-level typed reflection of present promoted values now supports editor and engine-neutral script access via `property_view.hpp`. Native descriptors are not modified and inferred defaults are not invented. Direct-object reads now aggregate their ordinary embedded population transactionally; consumer-supplied inferred metadata capture and validation are implemented. No default encoding changed.

## Verification

The latest complete owner-supplied native macOS Debug regression at `1f392e5`
(AppleClang 21, Intel macOS) built successfully and completed 210 registered
CTest entries: **199 passed, 11 optional scripting skipped, zero failures**
(228.09 s serial). This confirms the resource-collection portability repair
on the owner's machine. Installing the three SDKs did not enable their opt-in
CMake flags in that historical checkpoint; standalone builds now default to AUTO discovery. Optional-engine qualification on native macOS is still outstanding. The earlier
`3f6c387` owner macOS baseline passed 149/149 entries in 145.35 s serial.
See [verification history](verification-history.md).

The authoritative runtime-layout checkpoint (`80f123c`) passed **13/13**
selected GCC 14.2 Debug CTest entries (0.10 s serial test execution), including
late-bound classes, runtime values, native and runtime editor/graph tests,
semantic defaults, metadata and startup error contracts, unknown definitions,
graph rollback and native resource collections. The new producer/consumer
suite also passed Clang 17 ASan/UBSan with leak detection; the standalone
runtime layout documentation example compiled and ran. The full regression,
Release matrix, optional adapters and macOS were not rerun. No default format
encoding or existing golden fixture changed. See [runtime classes](runtime-classes.md#authoritative-runtime-layouts)
for supported behavior and remaining limits.

The runtime-owned value and promotion checkpoint (`7f97be9`) passed **8/8**
focused GCC 14.2 Debug CTest entries in 0.05 s serial test execution,
including the tracking-allocator test. The three changed behavioral suites
passed Clang 17 ASan/UBSan with leak detection; both documentation examples
compiled and ran. No default encoding or existing serialized fixture was
changed. The full regression, optional adapters and macOS were not rerun.

The shared recovery checkpoint (`2b678df`) passed **15/15** focused GCC 14.2
Debug CTest entries in 0.16 s serial test execution; both independent consumer
builds passed in 19.98 s combined. Both new recovery executables passed Clang 17
ASan/UBSan with leak detection. No full current suite was run. See
[verification history](verification-history.md) for precise scope.

The consumer metadata, format characterization and class-wide inference checkpoint
(`e4c64ee`) passed **142/142** configured CTest entries in **68.31 s serial**
on Linux GCC 14.2 Debug after a full build, without reported compiler warnings.
Optional scripting/GUI adapters were disabled. The new metadata and expanded
inference executables also passed Clang 17 ASan/UBSan with leak detection;
optimized GCC metadata behavior and positive/negative provider linkage checks
passed. The standalone metadata guide example compiled and ran. No current
full Release, sanitizer, macOS or optional-adapter matrix was run; real
clang-format was unavailable in this environment. See the
[verification history](verification-history.md) for precise scope.

The project owner's native Apple Clang 21 Debug run on `7b4e3dd` passed
**135/135** configured CTest entries in **126.41 s serial**, with no reported
compiler warnings. Clean build plus test took 5m 37s. Actual clang-format
execution succeeded, followed by the five-file formatting commit `4002a60`;
that last formatting-only commit was not separately tested in the supplied log.
The prior Linux GCC Debug 135-entry inventory passed in 55.04 s on its different
host. The 45-second target remains unmet. Optional Duktape/ncurses and other
platform configurations were not included in the supplied Mac run. See
[verification history](verification-history.md) for earlier results.


The streamlined test checkpoint (`89b6165`) passed **139/139 CTest entries**
with GCC 14.2 Debug, Duktape and ncurses, in **68.27 s serial** after an
incremental build. All 193 named behavioral scenarios still execute, now
in four batches by default. ALife shares checkpoints without dropping
its nine independent-process codec/level replay comparisons. Clang 17
strict unused-capture checks passed. The formatter accepts version 18 or
newer; subsequent real clang-format normalization and native macOS verification are recorded below. The full-suite 45-second target was not achieved. See the
[verification history](verification-history.md) for scope and timing.

The latest property presentation/callable checkpoint (`2957e9c`) passed the
full GCC 14.2 Debug inventory: **328/328 CTest entries**, including Duktape,
ncurses, packaging and ALife acceptance. Four focused GCC Release entries and
two Clang ASan/UBSan entries passed; the bookmark-expanded Release ALife
acceptance also passed. A 10,000-iteration Clang sanitizer fuzz campaign and
focused GCC coverage measurement completed. Full optimized/Clang matrices and
canonical formatting remain outstanding; see the [verification history](verification-history.md)
for exact scopes and coverage counts.

Historical results below do not represent reruns on this revision.

The integrated scene and correctness checkpoint (`73b230d`) passed a fresh GCC 14.2 Debug build (`-O0 -g0`) and **323/323 CTest entries**, including Duktape and ncurses with their Debian ABI options, both packaging consumers and formatting-tool tests. All 320 baseline test names remain; three entries were added. Standalone Clang 17 ASan/UBSan with leak detection passed both new correctness executables and the scene acceptance test. No full Release or Clang regression rerun was performed. The 32-bit probe failed for missing C++ multilib headers; Qt/ImGui SDKs, macOS and Windows remain unavailable. The canonical clang-format executable remains unavailable; repository-wide normalization is still outstanding.


The resource API removal checkpoint (`15bdeda`) passed a fresh GCC 14.2 Debug build and **320/320 CTest entries**, with Duktape and ncurses enabled through the Debian ABI options and the optional formatter-tool tests enabled. The exact before/after inventories differ only by replacing `lo6rs_resources_tests` with `lo6rs_catalog_retention_tests`; no entries are disabled. The two affected catalog-retention and metadata test executables also passed standalone Clang 17 ASan/UBSan runs with leak detection. The clean install excludes the removed header. The historical demo's Text output was unchanged byte-for-byte. Full Clang, Release and other platform configurations were not rerun for this checkpoint.

The four compiler configurations below describe the historical rename checkpoint, not a rerun after the resource API removal or scene checkpoint.

The pre-rename PMR completion checkpoint (`bd5514a`) passed 34 targeted PMR tests on both GCC and Clang with sanitizers, plus eight affected GCC integration executables. The subsequent rename (`ff0b09b`) was verified in four fresh build trees.

| Configuration | Result | Scope |
|---|---:|---|
| Linux GCC 14.2 Debug | 319/319 passed | Core, examples, Duktape, both ncurses PTY tests, installed and source consumers, GNU Make launcher and negative build contracts |
| Linux Clang 17 Debug + ASan/UBSan and leak detection | 319/319 passed | Identical inventory and optional adapters |
| Linux GCC 14.2 Release (`-O3 -DNDEBUG`) | 319/319 passed | Full optimized regression |
| Linux Clang 17 Release (`-O3 -DNDEBUG`) | 319/319 passed | Full optimized regression |
| Qt Widgets, ImGui | Not verified | Adapter source and SDK-gated tests exist; development SDKs unavailable |
| Apple Clang/macOS, MSVC/Windows, native 32-bit | Not verified | Required platform/toolchain environments unavailable |
| Release benchmarks (previous checkpoint) | 2/2 smoke tests passed | Both benchmark targets built through GNU Make/CMake; result invariants, no timing thresholds |

All four exact CTest inventories contain the same 319 distinct entries, none disabled; all 314 previous test names remain after normalizing the rename, plus five new PMR contracts. Fresh Ninja configurations enabled Duktape and ncurses using the existing Debian ABI options. GCC Debug used `-g0`; Clang Debug used `-gline-tables-only -fsanitize=address,undefined -fno-omit-frame-pointer`, with leak detection and UBSan halt-on-error enabled. Release used `-O3 -DNDEBUG`, not LTO or sanitizers; that historical implementation emitted assertion-only warnings in the now-removed resource manager. Four standalone documentation examples compiled and ran on both compilers. The earlier allocator-provider and controlled LTO verification are in the [verification history](verification-history.md). No measured line/branch coverage or exhaustive behavior is claimed.

## What to use and what not to assume

- **Current API:** new resource code should use `StaticResourceList`, `DynamicResourceList`, and `CResourceIndex`. The legacy eager API has been removed; [migration notes](catalogs.md#migration-from-the-eager-lease-api) describe intentionally lost capabilities. Successful prerequisites remain resident after failures; recursive dereference is rejected without affecting support for circular retaining references.
- **Experimental but exercised:** Duktape and Node-hosted V8 bridges and terminal inspectors. The bridge is for trusted scripts only, not a sandbox. **Experimental and unverified:** Qt/ImGui source and SDK-specific tests.
- **Not yet established:** historical file compatibility, byte-exact document preservation, arbitrary cross-format opaque conversion, stable API/ABI, general native side-effect rollback, general thread safety, real-time safety and network synchronization.
- **Open or deferred:** see [roadmap.md](roadmap.md). Persistent resource index manifests, staged initialization and coordinated load rollback are not outstanding requirements. Deleted canonical names reinstate their original indices (R02 resolved); transitional alias removal remains open.

## Property presentation, verification tooling and callbacks checkpoint

The common editor enforces three property presentation policies, independently
of persistence and native/script access. Composite controls declare an ordered
set of native properties, can access declared hidden components, respect
non-editable/read-only restrictions, and reuse grouped transactional edits.
ALife uses a composite position editor, displays creature ID/age read-only,
exercises dynamic prototype retirement and extracts separate executable and
level localization keys, and persists custom native cell positions in separate
bookmark documents. One-argument `CName` supplies deterministic labels;
explicit labels and existing file schemas are unchanged.

The engine-neutral bridge now supports synchronous typed callable invocation.
The optional Duktape adapter can invoke named global functions with bridge
values; host-provided native virtual overrides can call through this interface.
Authoritative runtime classes now have native dynamic storage and persistence,
and explicit class-specific method dispatch can call host-installed JavaScript
functions. Script-side class declarations are demonstrated through an optional Duktape generic host-call adapter; Duktape retained global-function snapshots are implemented; broader function-value marshaling remains outstanding. See [scripting](scripting.md).

Bounded serialization mutation tests, an opt-in Clang libFuzzer target and GCC
coverage instrumentation/reporting are available; see [testing](testing.md).
The verification history records the actual completed configurations, not just
the existence of build targets.

### ALife runtime behavior integration

ALife now has an opt-in engine-neutral `--runtime` provider and optional
`--js` callable adapter. Mixed populations use two authoritative creature
layouts with ordinary reflected slots and application metadata. Native
virtual movement dispatch, class-preserving reproduction with fresh defaults,
editor undo/redo and deterministic continuation through Text/Binary/Wire are
exercised in `examples/alife/runtime_acceptance.cmake`. Explicit Text-only
`recover` withholds definitions, reports inferred classes and promoted
properties, and retains original graph identities for re-export; it never
simulates unresolved creatures. The native mode and golden fixtures remain
unchanged. See the [ALife guide](../examples/alife/README.md#runtime-defined-creature-behavior-optional).

## Associative properties checkpoint

Ordered and unordered maps now participate in ordinary reflection, native/PMR
serialization, editor keyed mutation/undo, scripting, mapped-value discovery,
recovery and resource retention. See [semantic types](semantic-types.md) and
[verification history](verification-history.md). Specialized map navigation/UI
and historical exact-format acceptance remain open.

## Image and bulk-value checkpoint

`image.hpp` supplies owned byte buffers and packed image values with bounded
bulk codecs, indexed palette and RGB/RGBA layout validation, strided import,
ordinary reflected replacement and undo. ALife exercises a separately reflected
terrain preview, not a changed level/save schema. SDK preview editors, historical
palette/format mapping and exact compatibility remain open.

Geometry and safe C-string slice: reusable point, polygon and RGBA descriptors,
nullable owned C strings, component validation, script conversion and undo are
implemented. Selected Linux Debug regressions 8/8; no historical byte claim.

Intentional dynamic properties: once-per-title registered type vocabulary,
lazy per-instance owned values, explicit CRUD, ordinary reflection/editor/script
access, undo, default enabled-mode persistence, graph/tree discovery and
retention implemented. Disabled title encoding is unchanged. External syntax
and specialized UI remain open.

Consumer-supplied inferred descriptor metadata: read-scoped capture, raw
invalid/unknown/duplicate evidence, typed validation and missing-key checks,
read-only metadata projection, budget enforcement and transactional callback
failure implemented. Physical placement and re-export belong to the consumer.

## Current native bridge conformance checkpoint (2026-11-28)

The ordinary native class-definition terminator generates unknown and authoritative
runtime bridge implementations. A scoped method X-macro remains the ordinary
local contract, with bare `required`/`fallback_allowed` tokens. For inherited
contracts across TUs, a single header-visible
`LO6RS_DECLARE_INHERITABLE_METHODS(Class, List)` declaration supplies the reusable
method layers. Derived definitions do not repeat inherited signatures.
Generated contracts reject incompatible ordinary native constructors/abstract
methods at compilation; exceptional custom native factories require an
out-of-line symbol when named in an explicit permissive base pack; non-final no-bridge
classes cannot be named in that pack. Strict-only reflection is independent. Runtime-selected descriptors remain checked at use.
See [runtime classes](runtime-classes.md#generated-native-bridges), the
[Gate A–D audit](gate-abcd-audit-2026-11-28.md) and verification history.
No authenticated historical compatibility or final platform/SDK matrix is
claimed by this checkpoint.


## Pre-merge full integration baseline (2026-11-28)

`baa6943` passed a fresh Linux GCC 14.2 engine-free C++20 Debug build and
172/172 CTest entries (100.37 s). The standalone optional Duktape/ncurses
selection passed 3/3; ALife with Duktape enabled passed all four suites.
Clang 17 and optimized/LTO GCC cross-TU bridge checks passed, with the
missing custom factory rejected by the optimized linker. The owned-value
failure sweep passed 179 injections over five codecs. Generic A–D acceptance
is traced in the gate audit; exact historical formats and specialized GUI
verification remain open. Gate E qualification had not yet begun at that checkpoint.

## Reconciled integration checkpoint (2026-11-28)

Both divergent histories were merged in `7ff3b8c`. R01–R04 are resolved;
canonical name revival and strict/permissive loading coexist with generated
native bridges. `3f8c500` rejects direct recovery-only destinations before
strict I/O. The integrated selected regression passed 20/20 (21.90 s),
including all four ALife suites and fuzz smoke; see verification history for
build boundaries. The later documentation-audit checkpoint below records the full integrated regression. Gate E
qualification began before the merge and remains incomplete. Legacy alias
migration, complete strict/permissive binary isolation and historical format
acceptance remain open.

## Documentation and full integrated regression checkpoint (2026-11-28)

Reconciled implementation `e5eaf4b`: full Linux GCC 14.2 engine-free Debug
regression **173/173 passed**, 98.40 s (`-j2`). All 11 new executable
published-documentation tests also passed in a separate matching configuration;
the normal inventory is now 184. See the [file-by-file documentation and design
audit](documentation-audit-2026-11-28.md) and [verification history](verification-history.md).
No production encoding, class or resource implementation changed in this audit.
Full optimized/sanitized and optional-adapter qualification after reconciliation,
canonical asset API migration, strict/permissive isolation, borrowed-payload lifetime and script callable contracts, and original
Velocity format acceptance remain outstanding. Gate E is not complete.

## Lossless candidate inference checkpoint

Population inference now requires a complete decoder and a format-defined
equivalence proof. Text/LegacyText compare exact numeric witnesses (not rounded
shortest floating representations), decoded quoted strings and structural lexical
tokens. Independent formats must explicitly establish equivalence, including any
noncanonical spellings they accept. No proof or failed proof leaves the property
opaque. Typed suggestions still use consumer ranking; cross-read reconciliation
and additional external-format proof contracts remain open. See
[unknown recovery](unknown-recovery.md) and verification history.

## Application-driven cooperative colony checkpoint

The opt-in ALife cooperative native subtype exercises reflected ordered maps
of weak object references, actual energy sharing, editing/undo, reproduction
and death. A fully connected 48-member world round-trips in all three default
formats; a 140-member world with 19,460 edges round-trips in Binary/Wire.
Dense inline Text hits bounded depth/byte limits; the acceptance asserts clean
rejection. ALife uses an explicit depth allowance while preserving the 8 MiB
save limit and library defaults. All five ALife suites passed in engine-free
and optional Duktape configurations; see [verification history](verification-history.md).
The experiment exposes Text indentation scalability and the need for inheritable
method lists even for a native descendant in the same translation unit. No
core implementation or previous native layout changed. Historical format
qualification and the remaining stabilization obligations are unchanged.

## Application-driven genome and branching experiment checkpoint

Native GeneticCreature adds an embedded reflected genome with bounded allele
pairs and nested maps of retaining prototype references. A separate experiment
root persists three independently reconstructed worlds, an embedded genome
archive and a weak selected-world reference. The scenarios exercise ordinary
editor navigation/undo, invalid values, mutation, value copying, deterministic
cross-format continuation and balanced retention. This exposed a core bug:
table-based graph writers previously accepted a pointer to an embedded value
and serialized it as a distinct graph node. All graph writers now reject that
unsupported identity relationship encountered by ordinary reflected traversal
in either encounter order. Valid encodings and earlier ALife layouts remain
unchanged. See verification history for tested configurations and remaining
qualification. No new historical format evidence or release-policy decision.

## Application-driven ecology property checkpoint

Opt-in FertilityZone and EcologicalCreature exercise actual polygon, point,
RGBA, optional, raw entity pointer and named bitfield properties during ALife
simulation, persistence and editing. Area terrain can overlap ordinary cells;
its validated polygon supplies food, and colored prey influence target choice.
Waypoint and companion steering are independently enabled by packed flags.
The world checks raw aliases before dropping ObjectGraph ownership and clears
them before removing the referenced population member; raw references are not
safe outside the owning world's lifetime. Existing coordinate fields and old
serialized layouts remain unchanged. See the ALife guide and verification
history for acceptance and limitations.

## Application-driven mutable environmental fields checkpoint

TrailGame adds an opt-in mutable indexed pheromone raster, a bounded peak
history, nested fixed diffusion kernel, numeric sensitivity, named trail
policy and nullable label. The field diffuses, decays, receives deposits and
influences movement. The separate learned-trail acceptance title mode uses
intentional dynamic instance preferences, not unknown fields or inherited
class layout. The new scenario exposed a native-only assumption in editor
reset; dynamic properties now reset to the registered semantic default via
the ordinary transactional property-view path. Inferred fields remain
non-resettable. See the ALife guide and verification history.

## Application-driven JavaScript species checkpoint

ALife's optional `--species SCRIPT` mode accepts independently authored trusted
JavaScript class definitions. The sample declares two levels of runtime
inheritance above native GeneticCreature, bounded integer/Boolean/array
properties, metadata and generated native movement dispatch. Native genomes
are inherited by offspring; runtime slots initialize from their descriptor
defaults. Fresh processes must explicitly load a compatible script before
strict reconstruction. A second script with different names and a changed
default works without recompilation. Direct script access to an embedded
Genome object fails the current value conversion contract, even though
ordinary native scalar/array properties and native genome persistence work.
Safe embedded-object script access, a general script property-type vocabulary,
and lifetime/scaling work remain open. No core headers or default formats
changed. See the ALife guide and verification history.

## Second-engine acceptance checkpoint

The optional Node-API V8 adapter and Duktape share the JavaScript wrapper
protocol and conformance fixture, while native engine operations remain
separate. ALife uses the same species definitions and simulation for both
engines. Fresh-process Text/Binary/Wire replay alternates engines in both
orders and matches a continuous 24-generation control. GCC 14.2 Debug
with Node 22.16.0 and Duktape: selected 16/16 passed (16.75 s). The core
remains engine-free; no existing persistence layout changed. The Node
adapter is a source-tree addon target, not a standalone embedded V8 SDK
or an installed core dependency. Full release qualification, lazy external
script loading and safe embedded-object access remain open. QuickJS was
not available. See [scripting](scripting.md) and verification history.

## Cross-language acceptance checkpoint

Experimental Lua 5.4 adapter and separate ALife Lua executable now support
independently authored equivalent species definitions. Three-runtime replay
across Lua, Duktape and Node-hosted V8 matches a continuous canonical state
through all three formats; final selected tests 20/20, focused Lua adapter
ASan/UBSan pass. Lua runtime verification used temporary local ABI declarations
because the official development SDK was unavailable; SDK qualification,
Lua nonlocal allocation-failure safety and full language conformance are
outstanding. Core stays engine-independent. See [scripting](scripting.md#lua-54-experimental)
and verification history.

## Reproductive ecology acceptance checkpoint

The opt-in ALife reproductive ecology adds native clonal, facultative and
obligate sexual grazer strategies, two mating-type pheromone images, bounded
diploid emission/response alleles, energy transfer and cooldown, and historical
parent IDs plus weak living-parent references. Rare one-way strategy mutation
is independently configurable (nominal default 10 per million eligible births).
Arrays of mutable images and weak aliases, editor transactions, expired/dead
parent cleanup, foreign-parent rejection and deterministic three-format replay
exercise the existing core without new library mechanisms or changed prior save
layouts. Predators retain asexual reproduction. See the [ALife guide](../examples/alife/README.md#reproductive-ecology-opt-in)
and verification history. This is an acceptance experiment, not an ecological
model or an additional release gate.

The separate `FounderBroodGame` experiment starts clonal populations with
configurable direct founder-brood transitions (default 1000 per million eligible
attempts). Two to six sexual offspring receive independently randomized mating
alleles and scalar behavioral traits, complementary mating types, and a share of
one parent's ordinary reproductive energy contribution. The full brood must fit
within two reachable steps and the population budget; otherwise reproduction
falls back to the ordinary clonal path if possible. This is opt-in application
behavior, not a core library feature or new release criterion. Prior save
schemas and the stepwise transition scenario are unchanged.

The latest engine-free Linux Clang Debug qualification completed all 210
registered CTest entries: 199 passed, 11 optional scripting skipped, zero
failures (141.24 seconds). See [verification history](verification-history.md)
for the two corrected baseline failures and focused sanitizer evidence. This
is not an optional-engine, optimized-build or cross-platform qualification.

The portability repair following owner formatting commit `1f983d9` has a fresh
full Linux Clang/libstdc++ Debug regression: 199 passed, 11 optional scripting
skipped, zero failures (210 entries, 101.47 s). The owner-reported Apple libc++
container-assignment failure is addressed in source and covered by new portable
resource-collection tests; the subsequent owner macOS run at `1f392e5`
confirmed the repair (199 passed, 11 skipped).
