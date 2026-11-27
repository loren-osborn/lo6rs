# Agreed design direction — 2026-11-25

**Status:** accepted requirements and deferred decisions from the design discussion following the 34-commit delivery (`830aa18`), with subsequent decisions incorporated. See [current status](status.md) and [development roadmap](roadmap.md) for implementation progress. This is a forward-looking specification, not a claim that the baseline implements it. Where this document conflicts with a description of current behavior in another guide, this document governs future development; the other guide describes the existing implementation. Names, pseudocode, data structures and algorithms labeled *candidate* are proposals to be validated through TDD, not frozen APIs.

**Project naming (2026-11-26):** LO6RS is the List-Oriented Rich Resource Reflection, Retention, Revision, and Reconstruction System for C++. The formal acronym is LORRRRRRS; `lo6rs` is the namespace, include/package name and programmatic identifier; `LO6RS_` prefixes macros and build options. The former provisional `lorrs`/`LORRS_` spellings are retired.

The objective remains an independent, list-oriented C++ reflection, serialization, resource retention and object graph editing library, informed by Velocity's design but not a reproduction of its source or a claim of file-format compatibility. Preserve ordinary C++ access, use disciplined macros for declaration and symbol capture, templates and concepts for correctness, and modern namespaces. Do not generalize resource-specific rules to every collection.

## 1. List taxonomy and ownership

| Kind | Membership and iteration | Identity | Ownership / storage |
|---|---|---|---|
| Compile-time static list (e.g. enum labels) | Fixed; declared ordering | As defined by its declaration | Compile-time values / labels |
| Startup-static resource list (models, images, sounds) | Discovered at startup, then fixed; policy-defined order | Permanent name-to-index mapping during list lifetime | Exclusive ownership of resident resource objects via `std::unique_ptr` |
| Dynamic resource list | Discovered at startup; permits later additions/deletions; policy-defined order | Stable, never-recycled indices | Exclusive ownership via `std::unique_ptr` |
| Ordinary object collection (enemies, composite behaviors) | Mutable, semantically ordered by application | Positions need not be stable identities | Ordinarily `std::shared_ptr<T>` for owned CObjects |
| Ordinary value collection (polygon vertices) | Mutable sequence of values | Positions, not resource identities | Ordinary inline/native values |

Static and dynamic resource lists share a common resource-list parent/interface. An ordinary collection need not be named, globally registered, hash-indexed, sorted by name, or use permanent slots. A composite behavior may have its own per-instance sequence of behaviors; a polygon is primarily a sequence of points. Insertion or removal in an ordinary sequence may shift subsequent positions. Serialization of ordinary collection properties is serialization of their contents and meaningful order, not construction of a global resource catalog. Avoid assuming that all lists are resource lists or all lists have one lifetime model.

Ordinary CObject-owning lists release their ownership of their members when entries are removed or the list is destroyed. An object survives while other owning shared pointers exist. Reflected `std::shared_ptr<T>` and `std::weak_ptr<T>` are both required, with ownership chosen case by case by the application author. Weak references must not accidentally become permanent strong references through reflection or editor access. Native resource references, in contrast, normally designate entries by typed integer index; clients must not share ownership of resource payloads with the exclusive resource-list owner. Resource access and purge lifetime rules must prevent a borrowed payload from being used after its lifetime ends.

## 2. Resource catalog identity, membership, search and enumeration

Each resource entry has a name, a reference count, and an exclusively owned object pointer (initially null for demand-loaded entries). A resource's index identifies its slot; no stored redundant index is required. Discovery (often from the filesystem, but not restricted to it) does not load the objects. Static lists seal their membership following startup discovery. Dynamic lists also start with discovered entries, append newly assigned indices monotonically, and never reuse a deleted index. Removing an entry must not shift the indices of survivors. A newly added resource of a previously deleted name receives a new index if re-addition is permitted.

Separate three operations:

- Direct index access by assigned identity.
- Name lookup using a hash table mapping names to resource indices (not an ordered index or a payload pointer). Lookup does not load resources. Expected average constant-time lookup, not a worst-case complexity promise.
- Normal iteration over live entries in the order specified by a **compile-time per-list ordering policy**. ASCIIbetical (bytewise, non-locale lexical ordering) is the default; a different ordering need not also maintain an ASCIIbetical index solely for lookup. Dynamic membership changes update the enumeration index and the name hash while preserving assigned indices. Iteration skips deleted entries and does not load objects. A static list may use physical index order when that order already satisfies its policy.

Names and indices are stable catalog mappings; do not silently implement rename as a change of identity. Duplicate live names should be rejected to keep lookup unambiguous. Names are immutable; renaming means a new named resource with a new index and explicit reference migration. Indices and tombstones need only remain stable within an execution. Persisted references resolve by name; a file-local string table may be used. Reuse of a deleted name and Unicode/normalization beyond the ASCII default remain open. The distinction between live entry count and assigned index extent should remain available.

A class list should offer the common resource-list interface, with an inheritance-aware enumeration policy (parents before descendants) and permanent residency: class descriptors never unload. Permanent residency is a separate concern from membership and enumeration, not a fabricated positive reference count. Native classes register during static initialization, using the existing parent-first singleton-accessor strategy; eventual script classes may extend the list dynamically. Unrelated class ordering is not prescribed; a deterministic policy such as sibling name order is a candidate, not a requirement. Do not use a non-transitive comparison that merely special-cases ancestry and otherwise compares names. The master list of resource lists is itself list-oriented and uses dependency-aware ordering (below).

## 3. Resource reference counts are independent of residency

**Required behavior:** assigning, constructing, copying or otherwise establishing a resource-index reference increments the reference count but does NOT load the resource. The count measures the number of existing retaining resource-index values referring to the entry, irrespective of whether the payload is resident. Index/name lookup and catalog enumeration are non-loading as well. Dereferencing or explicit preload is what causes loading. Ordinary dereference of an already resident resource reuses it. Preload by itself does not manufacture a retaining reference. LO6RS-created CObjects have their ordinary default property values on construction; default resource references are counted but not actualized (loaded) merely because the object exists.

| Reference count | Payload pointer | Meaning |
|---|---|---|
| 0 | null | Unloaded, unreferenced |
| Positive | null | Unloaded, referenced |
| Positive | non-null | Loaded, referenced |
| 0 | non-null | Loaded, currently eligible for manual purge |
| Reserved maximum (`-1` in the unsigned representation) | null | Deleted entry, never recycled |

Use the reference-count slot itself for the deletion sentinel; no separate deletion flag or redundant stored index is needed. A deleted entry cannot have outstanding retaining references. Acquiring a deleted index, releasing an unreferenced or deleted index, and incrementing into the reserved sentinel are errors; no counter mutation on those failures. The deleted sentinel is distinct from the null **index** sentinel even if numerically equal. Prefer named constants and checked arithmetic. Resource deletion requires a zero count and removes the entry from name lookup and iteration, leaving its tombstone. Purge unloads the payload but preserves its entry/name/index, and is not deletion.

Releasing a reference never unloads a resource. All reclamation of cached resources is initiated by explicit purge (not a timer, background collector, or automatic memory-pressure policy). List destruction releases owned payloads under a documented shutdown/lifetime contract. A failed construction/load must not publish an invalid object; do not confuse rollback of incomplete construction with automatic purging of a valid cached object. Do not artificially decrement counts just because an object is not resident. A successful preload of an unreferenced resource may leave a resident, zero-count entry until purge.

Resource zero is ordinarily a valid default/empty resource (Velocity often used names beginning with `!`); it has no special exemption from counting or ordinary residency rules. Nullability is optional and selected per property/type, with non-nullable as the intended default. A nullable index may represent no resource using `-1`; it contributes no count. The default resource convention does not force every catalog to contain a specially named entry; a non-nullable default must designate an existing valid entry. Construction, copying, moving and destruction must maintain counts consistently, including moved-from values and construction failure. Exact move/initialization mechanics are implementation decisions.

## 4. Thin resource-index properties and callbacks

Prefer a thin, typed integer convenience wrapper rather than a payload smart pointer. A list identified by compile-time type/tag permits no per-instance owner pointer or callback storage; size equal to the underlying index is a desirable tested goal where feasible. Whether this convenience wrapper must be mandatory everywhere remains open; an unmanaged integer by itself cannot provide automatic counting. Do not claim such an unmanaged value is counted unless the surrounding mechanism actually maintains that count.

A resource assignment may require domain-specific cleanup. Example: a `CCharacter` changes its `CModel` reference from `clown` to `robot`; its current animation state might be invalid for the new model. A containing class must be able to specify an optional callback to handle the change. The intended syntax is a disciplined setter macro that captures `this`, the property name and proposed value, delegates to typed template/generated member machinery, and detects a conventionally named optional callback. No owner pointer needs to be stored inside each index wrapper. The callback can access the containing CObject, property, old index and new index. The member need not be public; private callbacks and additional native abstractions are acceptable. Prefer one mutation path for native macro calls, reflection, editing, deserialization and eventual JavaScript so that none inadvertently bypasses counting and callbacks.

Provide normal (throwing) and non-throwing setter entry points. The proposed common implementation preflights index/list compatibility, nullability, deleted state, counter bounds, and other checks possible before committing. Reserve/retain the new index without loading it, with rollback of that increment if preflight or callback preparation fails. A containing-object callback should do its own preflight before making changes. It may explicitly dereference resources if necessary, but assignment itself must not load them. A callback cannot be expected to have its arbitrary native side effects rolled back by LO6RS. Once the callback begins actual mutation it must not fail; a separate preparation/commit interface is a candidate if tests demonstrate a need. Commit the index and release the old reference only after the required preparation succeeds; arrange the remaining steps so they cannot fail under valid invariants. Setting the existing index is a no-op. Do not promise strong exception safety for arbitrary callback side effects.

The non-throwing version leaves the original index and counts intact on preflight failure and reports the resulting index. A small result carrying the original exception (`std::exception_ptr`) and success flag is a candidate improvement over returning only the index. The throwing version can delegate and rethrow the original failure; avoid losing the error reason. C++20 suffices. Exact macro names, callback signature and result type are not fixed.

Prevent accidental bypass via raw integer assignment and compiler-generated copy/move assignment of resource wrappers (private or deleted operators as appropriate). A same-list wrapper should be usable as the source of a sanctioned setter, without copying an owner pointer or bypassing callbacks. Incompatible list types must be rejected at compile time where possible. Ordinary non-resource members remain directly accessible native C++ members. Treat copy construction, moves, default values, destruction and reflection assignment as separate test cases, not as accidental consequences of implicit special members.

## 5. Resource dependency ordering and manual cycle collection

Each resource list declares a **compile-time list of prerequisite resource lists**. The inter-list dependency graph must be acyclic; invalid/missing prerequisites and cycles should fail at build time where the complete configuration is visible. The master list must have a valid dependency-first topological traversal. Forward traversal permits prerequisite-first bulk loading/preloading; reverse traversal purges dependents before prerequisites. Different lists may have multiple prerequisites. An edge describes the permitted direction of a retaining resource dependency, not an instruction to load every entry of the prerequisite list. Actual resource dependencies are established by live resource references. Do not accidentally treat unrelated non-retaining metadata/name lookups as retaining edges.

Same-list resource dependencies are an independent **compile-time per-list option**. Some lists should forbid them, some must be able to support them, and cycles must be supportable in lists that allow them. A policy with `Prohibited`, `Acyclic`, and `Cyclic` modes is the proposed implementation refinement (the exact names and an optional acyclic-only mode are not essential to the agreed requirement). Prohibited lists incur no cycle-collection overhead. The default is proposed to be prohibited. Same-list permission is not a self-edge in the inter-list DAG. Enforce dependency restrictions in typed APIs where possible and validate runtime paths; otherwise the topological guarantee is meaningless.

Resources owned by resident payloads may themselves contain counted index values to other resources, even if those targets are unloaded. The reference count includes those values, not merely references between resident payloads. When a resident object is destroyed its owned index references are released. A zero-count candidate queue is a possible optimization for explicit purge. In cycle-capable lists, unreachable same-list cycles can retain nonzero counts; the purge must distinguish internal edges from external retains and reclaim only unreachable components. Use a localized collector (trial deletion is a candidate) or a simpler tracing implementation driven by tests; the inter-list DAG ensures cycles cannot span lists if the policy is enforced. A separate simple reachability oracle should test the production implementation. Incoming references from other lists, externally held index values and other real retaining roots must remain protected. To reclaim a cycle safely, stage teardown so references between its members cannot access destroyed payloads or corrupt counts; preserve catalog identities and decrement outgoing references exactly once. Cycle collection is only explicit purge, never automatic.

Circular retaining references do not imply recursive loading: loaders resolve and retain indices without dereferencing payloads. A true recursive dereference during loading is rejected. Each loader publishes only its own fully initialized payload upon success; a failed loader releases its local state via RAII and leaves completed prerequisite resources resident, whether in the same or another catalog. No staged shells or coordinated resource-loading rollback are required. A single reverse traversal of the master list should suffice when each list completes its own eligible reclamation (including intra-list cascades/cycles) before traversal proceeds, and callbacks do not create new retains or violate the declared dependency graph. Permanently resident lists are not purged. No full global GC for arbitrary CObjects is implied.

## 6. Object graph editor and override precedence

Startup injection of a toolkit-independent editing backend remains the requirement. No runtime hot swap or GUI-specific core compilation. Qt, Dear ImGui, ncurses and headless testing remain complementary targets. Custom value types (Point, Rect, Polygon, Color, etc.) may define specialized editors outside the native value type and core. An editor can use application context (e.g. a world viewport to pick a Point) when available, without the library itself modeling that world.

Resolve editors from most specific to least specific; every tier except the final applicable fallback is optional:

1. Property-specific, UI-specific editor.
2. Property-specific, UI-independent editor.
3. Type-specific, UI-specific editor.
4. Type-specific, UI-independent editor using common editing facilities (lowest common denominator).
5. Generic editor based on the human-readable serialized value, with deserialization/validation before committing an edit (e.g. coordinates represented by a textual comma-separated value where its codec supports that).

A property override applies to **any** reflected property, not just non-CObject value types. Two properties of the same Point type may need entirely different editors (world position versus texture offset). Specialized UI editors may decline when required context is unavailable, so a fallback remains usable. Generic editing should not prevent richer backend-specific controls. Define a predictable resolution and validation/commit contract through backend-independent tests and backend integration tests. Do not require every value type to expose components through a mandatory editing concept if an appropriate override or fallback is sufficient.

Direct self-reflection of `CClassInfo`, `CType`, `CProperty` and other descriptor instances as actual CObjects is an **eventual feature**, not an immediate requirement (Velocity did not do this). Keep the present read-only metadata projection for now. A class registry implementing the resource-list interface does not by itself require that every metadata descriptor derive from CObject.

## 7. Serialization, compatibility and unknown data

Retain the existing separation of serialization format from per-class compatibility profile. The available formats are an application-wide compile-time configuration; serialization and deserialization form a mandatory pair for every registered serializable type. Prefer compile-time diagnostics, with link-time enforcement acceptable for out-of-line definitions. Runtime callers select an available format and per-class profile for an operation; runtime format enable/disable switches are unnecessary. Continue using standard input/output streams. The existing text, binary and wire formats are illustrative/test implementations, not mandated encodings or historical Velocity formats. Text is intentionally not required to be JSON-compatible. Canonical human-readable property/class names are used in readable serialization, programmatic names in programmatic interfaces. A change to a human-readable name may break old files and belongs in compatibility profiles. Do not translate canonical names in serialized output. Some modes may encode shared object identity as a 32-bit address token; on 64-bit platforms prefer folding the upper/lower halves with XOR and collision resolution. Treat tokens as opaque identities and map them to newly constructed objects on read. Sequential identities remain a valid alternative. This is distinct from resource identity, which is always resolved by name for persistent files (possibly indirectly via file-local name tables). Network packets may eventually use a negotiated index mapping, but no negotiation protocol is required now.

### Unknown properties

Support configurable deserialization behavior for unknown keys:

| Policy | Required behavior |
|---|---|
| Reject | Report an error (particularly useful in development). |
| Ignore | Discard the unknown value. |
| Preserve | Retain unknown data so the object can be serialized again without losing it. |
| Delegate | Invoke an optional class-defined handler for an unrecognized key/value pair, analogous to a PHP magic method. |

A handler may consume, interpret or otherwise handle the pair. A handler that declines can fall back to the configured rejection, ignore or preservation policy; exact signatures and fallback configuration are candidate API details. Avoid losing structured values, original keys, type information, order and original formatting when preservation is needed and supported by the format. Do not silently claim byte-exact preservation for a codec that cannot provide it. Consult Krisztián's existing editor implementation before settling the representation: his preservation of unknown values is relevant prior work. Historical fixtures and implementation access are not assumed to be available in this baseline, and no third-party code is to be copied without checking its license/permissions.

`CObject` should support generic dynamically stored properties in addition to native statically declared ones. This common facility should support both unrecognized fields on recognized classes and contents of unknown-object placeholders. Preserve nested/structured serialized values rather than converting everything into strings; allocate storage only when needed where practical. Distinguish declared and dynamic properties in reflection, allow generic inspection/editing, and expose dynamic properties to optional future JavaScript bindings. Collision/shadowing rules, ordering, representation of lossless lexical information and cross-format preservation semantics must be designed/tested; generic properties must not silently override declared property identity. A strict format with insufficient framing to skip unknown data may have to reject it; design codecs with appropriate preservation capabilities rather than guessing unknown bytes.

### Unknown classes

Unknown class handling is selectable: strict mode reports an error so developers can implement the missing class; preservation mode can instantiate a placeholder and retain the unknown class's original serialized name and contents for round trips. Provide a generic `CUnknownObject` for a deserialization target whose declared base is `CObject`. Do not substitute that class where the required native type is a more specific base (e.g. `std::shared_ptr<CBehavior>`): it would violate C++ type safety.

For **each polymorphic declared base used as a deserialization target** (pointer, collection of pointers, or equivalent), require an appropriate unknown specialization/factory. This does not require placeholders for every class, or for types used only in method arguments or non-serialized properties. A `CUnknownBehavior : CBehavior`, for example, can use shared LO6RS preservation machinery and generic CObject properties. The developer must implement any inherited pure virtual functions and required construction semantics; LO6RS cannot manufacture a concrete C++ subclass or invent meaningful behavior for it at runtime. Placeholder methods should use explicitly chosen safe behavior; a placeholder is not an implementation of the original unknown class.

Provide a macro-assisted placeholder declaration/registration mechanism and build-time enforcement. The proposed approach is a typed factory associated with the required base rather than relying on literal preprocessor concatenation of names. Check inheritance, constructibility and non-abstractness at compile time when possible; missing required out-of-line factory definitions may cause a link error, even if strict mode is the runtime default. Ensure references to required symbols survive optimized builds; verify positive and negative build contracts. A placeholder serializes using the original unknown class name and data, not its native placeholder class name. Graph identity and reference compatibility must remain intact, including when the same unknown object appears through multiple references; incompatible target requirements must be diagnosed, not cast unsafely. No bypass of application class-allowlist/security policy is implied.

## 8. Network serialization scope

Persistent resource references always resolve by name, directly or through a file-local dictionary; network packets may use numeric indices only when peers have compatible mappings. Negotiation of those mappings is deferred. Both compact wire serialization and eventual object-state synchronization are desired. Near-term work is the **mechanism for defining wire formats**, not fixing a network protocol. The existing wire codec demonstrates the mechanism and can change. Initially it is acceptable to assume client and server start with synchronized state and compatible schema/resource mappings before connection. Eventually support initial synchronization, incremental updates, object creation/deletion, and relevant negotiation. Delta encoding, protocol details, peer state, bandwidth decisions and transport/reliability are not presently specified. Do not spend the next development pass designing a canonical wire format or a replication engine.

## 9. Optional future scripting

JavaScript is desired eventually, but **outside the initial implementation focus**. Retain the existing experimental Duktape adapter if useful without expanding it at the expense of core development. No JavaScript engine is selected for the long term. Do not let Duktape, QuickJS(-NG) or any other engine dictate core reflection, metadata, property storage or serialization architecture.

Eventual requirements agreed in the discussion:

- Native reflected objects and generic/dynamic properties are accessible from JavaScript; native methods can be invoked from scripts through generic bindings.
- JavaScript may define classes within the CObject hierarchy, including subclasses of native abstract base classes. Script-defined properties explicitly declare their semantic type, human-readable name and default, rather than relying on inference from initial JS values. Classes can be registered as they are encountered during execution, not solely at startup. Preserve native pre-main registration and parent-first class ordering; runtime class identity must not invalidate existing classes or objects.
- A native caller holding a compatible pointer (e.g. `std::shared_ptr<CBehavior>`) can call an ordinary C++ virtual method and transparently dispatch to the script implementation. Both native and script-defined objects can participate in the same typed collections, reflection, serialization and editing mechanisms.
- C++ virtual methods available for script overriding must be explicitly registered, primarily because C++ cannot discover and override them dynamically by itself. A script-defined concrete class must implement all necessary abstract methods. Macro/template-generated native bridge subclasses are a plausible implementation, not a commitment to a particular engine or ABI.

Do not implement arbitrary native-class generation at runtime. Class redefinition, unloading, scripting error propagation, runtime ownership/lifetime, safe reentrancy and sandboxing remain future design work. Dynamic class registration and generic method/property infrastructure should not foreclose these requirements, but scripting work itself is deferred.

### Initial native runtime-class slice (2026-11-27)

For the current experiment, register fully built class descriptors through an
append-only owned registry, with a host-defined native bridge factory. Graph
loading may request missing serialized class names from a trusted application
callback before creating instances; ordinary class authorization and unknown
fallback still apply. A successful class registration survives a failed graph
read. This deliberately does not choose a script engine or infer definitions
from instance data. Runtime-owned property storage, definition provenance,
class unloading/redefinition and automatic script virtual dispatch remain to
be designed. See [runtime classes](runtime-classes.md) for the implementation
contract.

## 10. Localization

Localization is for **end-user-facing strings** in applications built on LO6RS, not a requirement for translating the editor UI. Provide an explicitly localizable string containing original/source text and an optional context string. The lookup key is the combination of original text and optional context, not a separately assigned numeric/string ID. Identical text/context may share a translation; differing context distinguishes identical text with different meanings. A language pack loaded at startup provides translations, with source-text fallback when a translation is unavailable (fallback is the proposed sensible default).

Editor builds must collect localizable strings into a global set of translation-source files: one file for strings built into the executable, and separate files for strings originating in resource files (maintaining provenance). File names, exact format, collection lifecycle, deduplication and handling of strings in unloaded resource files are not yet specified. Lazy resources should not be accidentally loaded solely by ordinary lookup; an explicit extraction pass is a possible way to discover resource-local strings. Keep translation extraction separate from runtime language selection and normal serialization.

Do not localize programmatic class/property identifiers, canonical human-readable class/property names, or serialized output. Serializing a localized-string value preserves its original/source text and optional context; a selected language pack must never change the serialized representation into translated text. The editor may show and edit source values without needing a localized interface. No requirement for a gettext dependency or particular language-pack format has been established.

## 11. Implementation priorities, concurrency, portability and license

- Minimum language standard remains **C++20**. Adopt C++23 only when a compelling requirement appears; do not upgrade merely for convenience. Use disciplined modern C++ namespaces and macro/template separation. No need to decide multiple inheritance support beyond existing single-inheritance requirements now.
- Initially assume single-threaded use of the library. Keep the design as thread-aware as reasonably possible: avoid unnecessary global mutable state, make lazy initialization and ownership boundaries amenable to synchronization, and avoid claims of thread safety before tests establish it. Audio buffers are a particularly likely early concurrent use case. Plan for explicit preload/retention and safe handoff to audio playback; do not require a real-time callback to load, allocate, block or purge resources. Actual threading contracts, atomics, locking, async loading, fences and real-time interfaces are to be added when needed, not promised by the initial implementation.
- Licensing direction: use a permissive MIT-style license, provisionally the standard MIT license (SPDX `MIT`), compatible with ScummVM's GPL distribution requirements. Check third-party dependencies and their licenses for compatibility before incorporation. Do not assume license compatibility guarantees technical acceptance into ScummVM. The repository now includes the standard MIT [LICENSE](../LICENSE) with provisional neutral attribution `LO6RS contributors`. Final copyright attribution and dependency license review remain separate publication tasks.
- Prioritize the revised resource catalogs/reference semantics, ordinary ownership/collection distinctions, extensible serialization including unknown data, and editor overrides. Localization is an agreed application-facing feature. Defer direct metadata self-reflection and expanded JavaScript implementation; defer protocol design and full concurrency until concrete tests/use cases warrant them. Keep all optional integrations out of the dependency-free core.
- Build and allocation direction (2026-11-26): provide a GNU Make launcher that delegates configuration, compilation and tests to CMake within `build/`. Prefer direct source embedding rather than separate static/shared LO6RS binaries, so application-level C++ settings and memory management can apply to LO6RS code. Direct embedding is preferred, not a requirement that the core remain header-only. The core may move ordinary implementation into `.cpp` files. Compile optional adapter sources in the consuming target.
- Allocation direction (2026-11-26): provide one program-wide LO6RS allocation protocol declared in a header and implemented exactly once by the final application. The application may expand `LO6RS_DEFINE_DEFAULT_ALLOCATOR()` in one translation unit or provide its own definitions. No weak symbols, special provider-selection build flags, runtime registration, or runtime switching. The provider must be usable during static initialization (including first-use initialization) and static teardown. Standard allocator adapters and shared ownership should use the protocol; keep native application property types unrestricted. Use invariant `std::source_location` attribution even inside library code; link a nontracking provider for production, with LTO permitted but not guaranteed to eliminate unused location metadata. Route library-controlled allocations through the common protocol where feasible, use SDK callbacks when supported, and explicitly document unavoidable standard-library/user/third-party boundaries. Do not impose a memory tracker or global operator replacements on the application. See [memory.md](memory.md) for actual implemented coverage; the full coverage goal is not yet a claim of implementation.
- PMR direction (2026-11-26): provide a standard `std::pmr::memory_resource` forwarding to the same linked provider, usable before `main()` and during static destruction, without setting the process-wide default. Support allocator-aware string and standard PMR vector values and migrate library-owned strings where practical; preserve ordinary native `std::string` properties and file representations. Prefer the existing stateless allocator for storage requiring no runtime resource selection. See [memory.md](memory.md#pmr-interoperability-and-strings) for implemented coverage and remaining boundaries.
- Strict TDD remains the development premise: establish failing tests for missing behavior, implement the smallest green change, refactor, commit green/refactor states only. Include abundant documentation, positive and error-condition tests, compile/link-failure tests, and runnable examples. Preserve the repository history and avoid unrelated changes. These are requirements to guide development, not a claim that the prior implementation already follows every new decision.

## 12. Acceptance-test obligations (derived from the agreed requirements)

These are durable acceptance obligations, not a list of still-unimplemented features. See [roadmap.md](roadmap.md) for evidence and remaining gaps. Existing tests that assert superseded semantics (especially acquire-implies-load) should be deliberately revised as part of a red–green cycle, not silently deleted. Tests must distinguish real verification from unavailable optional SDKs/platforms.

| Area | Initial test obligations |
|---|---|
| Catalogs | Discover static/dynamic resources without loading; static membership rejection; stable append-only identity and deleted tombstones; sorted default/custom iteration; hash name lookup independent of enumeration; no loading during lookup; no duplicate names; no index reuse. |
| Refcounts/residency | Positive count with null pointer; defaults/copy/move/destruction count correctly without loading; dereference loads once; preload does not count; release to zero retains residency; explicit purge only; reload same index; sentinel/underflow/overflow rejection and unchanged state. |
| Setter callbacks | Optional named callback invoked through one checked path; no callback for same index; old/new values and owner available; invalid index leaves state/counts unchanged; preflight rejection with error detail; native macro and reflected writes agree; assignment bypass and incompatible list tags fail to compile; nullable/non-nullable cases. |
| Resource-list dependency graph | Missing prerequisite and cyclic inter-list configuration fail at build time; diamond DAG and topological traversal; reverse purge releases prerequisites in order; same-list permission enforcement; permanent class list is never unloaded. |
| Same-list cycles | Acyclic chain cascade; cycle without external roots collected only on purge; external retain protects entire reachable component; cross-list incoming retain protects target; outgoing retains released exactly once; unloaded targets counted; recursive dereference rejected; circular retention does not eagerly load; failed dependent retains completed prerequisites without publishing incomplete objects; independent reference model. |
| Ordinary collections | Sequence order and positional mutation independent of resource catalogs; shared ownership survives removal when an external owner remains; weak references expire when last owner disappears; reflected shared/weak compatibility, identity and serialization. |
| Editor | Precedence for all five tiers; per-property overrides of both native and custom value types; fallback when specialized context absent; validation prevents invalid commit; same underlying semantics in headless, terminal and graphical backends. |
| Unknown fields/classes | Reject/ignore/preserve/delegate; handler decline/fallback; generic structured properties accessible; preservation round trips original class/key/value; typed placeholder for abstract base; missing factory fails compilation/link; strict unknown-class rejection; shared graph identity and incompatible target checks. |
| Serialization | Paired format completeness for new types and formats; runtime profiles and historical human names; no translated output; illustrative formats replaceable without networking dependencies. |
| Allocation | Exactly one linked provider; no registration or weak symbols; pre-main and teardown use; matching byte counts and alignment; standard allocator and PMR forwarding without changing the global default; allocator-aware strings and unchanged file representation; no interference with native application types. |
| Localization | Key by text plus optional context; same key shares translation; differing context disambiguates; missing translation returns source; startup language pack; executable vs resource extraction; serialized source/context invariant across languages. |
| Deferred scripting | Future native-to-script virtual dispatch, abstract method requirements, dynamic class registration, explicit typed script properties, engine independence; no new scripting requirement is a gate for the immediate pass. |

## Explicitly unresolved or implementation-driven details

Do not invent final policies for reuse of deleted names, Unicode ordering, precise integer widths, how resource wrappers associate with catalog instances, wrapper mandatory versus optional status, move/reset semantics, borrowed access scope, collector algorithm, handler signatures, generic-property representation, cross-format opaque data, localization file syntax, class hot-reload, networking protocol, or concurrency mechanics. These are open unless specified elsewhere. Use TDD to establish economical interfaces and ask narrowly scoped questions when a decision materially affects semantics. Preserve the distinction between agreed requirements and suggested techniques throughout implementation.

## 13. Semantic defaults, parameter descriptors and packed fields (2026-11-26)

A `CType` describes native size/alignment and semantic initialization. Its default is the value preset when no other value is specified, not necessarily zero, zero-filled storage, or C++ value initialization. Different descriptors of the same native type may have different defaults; configured defaults must satisfy their descriptor's validation. A semantic default is separate from a C++ object's member initializer and from an optional function-parameter default. Omission of a required argument is an error even when the type has a default. Construction/assignment must respect native lifetime and ownership.

A property has a type, internal and human-readable names, and a storage location (conceptually an offset). Native C++ member access remains typed to avoid nonportable offsets for polymorphic/inherited classes. A function parameter has a type and internal name, no human-readable name or storage offset, and an optional independent default. Native calling conventions and reference passing remain explicit.

Enumerated types describe named discrete integral values. Bitfield types divide integral storage into named one-or-more-bit fields, each Boolean, signed integer, unsigned integer or enumeration. Field widths/offsets are independent of the semantic type's native storage size. Access must not assume individual bitfields have addressable storage or depend on the compiler's C++ bitfield layout. Editing one field must preserve adjacent fields. The library remains independent of any JavaScript implementation; adapters translate engine-neutral values.

The initial implementation policy (subject to further requirements) is unsigned packed storage up to 64 bits, explicit least-significant-bit offsets, two's-complement signed fields, zero-only reserved bits, field-wise semantic defaults, named fields in readable codecs and packed integral encoding in binary codecs. Existing native constructors and historical reads are not silently changed to reset omitted properties to type defaults. Types without a valid context-independent default must report its absence rather than return an invalid value. Arbitrary noncopyable reflected member values are outside the current required scope (see §14).


## 14. Native object conventions and property presentation (2026-11-26)

### Purpose-built native objects

CObject-derived application classes intentionally form a restricted, primarily
POD-like subset of C++ classes. In this context POD-like describes the programming
model, not the C++ standard's formal POD, triviality, or standard-layout traits:
CObject is polymorphic. Ordinarily expect default construction, copy construction,
and copy assignment (`operator=`), with exceptions where a concrete class
justifies them. Move operations are optional; equality comparison (`operator==`)
is not required. Do not impose a blanket compile-time constraint on every subclass
or on unrelated native resource payloads. Copy construction creates a distinct
object with its own lifetime identity. Copy assignment replaces native state
while preserving the destination's identity, lifetime token and shared ownership
control block. Shared and weak references retain their normal copy semantics.
Resource indices remain deliberately nonassignable: an owning class implements
assignment through the checked resource setter, and collections of indices can
be copied into replacement storage and swapped. Deep graph cloning is a separate
operation. Native assignment is not a universal transaction or a guarantee of
application-level uniqueness of copied identifiers.

Serialization, deserialization and editing may intentionally access registered
private members. Registration grants access to the described state; ordinary
native access remains available. Preserve semantic validation, managed resource
setters and reference-counting contracts rather than treating private-member
access as permission to bypass them. Do not try to reflect arbitrary C++ classes,
file handles, mutexes or exclusive-ownership members simply because C++ supports
them. Arbitrary noncopyable reflected member values and undo for such values are
not agreed requirements; document the current copyable snapshot boundary and
revisit it only for a concrete use case. Noncopyable resource payloads remain
supported through the existing catalog ownership mechanism.

### Property editing policy (required)

Each registered property has one of three editor presentation states:

| State | Ordinary inspector behavior |
|---|---|
| Normal (default) | Display and permit editing, subject to validation and the selected object's access restrictions. |
| Non-editable | Display but do not permit editing through the ordinary property editor. |
| Hidden | Omit from the ordinary property inspector; do not offer direct ordinary editing. |

These are editing/presentation policies, not serialization flags. Hidden and
non-editable members remain reflected and retain their normal persistence,
compatibility-profile, validation and reference semantics. They are not a privacy
or security boundary, nor do they automatically change native or script access.
A read-only object view must still take precedence. Existing declarations without
an explicit policy remain normal. The distinction between ordinary editor
commands and explicitly authorized custom-editor access should be enforced in
shared session code, not only by disabling widgets in a particular backend.

### Composite property editor (implemented first contract)

A single logical control may display and update multiple registered native
properties of one object, including otherwise hidden component properties. A
2D position editor for separate X and Y coordinates is a representative example.
Two candidate mechanisms are a class-level custom editor registered separately
from the individual properties, or an explicitly multi-property editor descriptor
with declared participating properties. Prefer the smallest mechanism that
composes with the existing five-tier property/type override resolution and grouped
transactions. The first API registers a class-level control with an explicit ordered list of component properties. Base-class controls apply to derived classes; registration order determines display order. The control may provide a backend-specific interaction callback returning proposed boxed values, or use the common prompts.

A successful composite edit should be one undoable operation; cancellation,
validation failure and rollback should follow existing transaction contracts.
Use validated reflected assignment, not untracked native writes. The implemented policy allows explicitly registered composite editors to modify their hidden components, but not non-editable members or read-only objects.
The normal persistence schema remains the underlying native properties; a
composite control does not invent a second serialized property.

### Enumeration labels (required dual names; convenience)

Each enumerated value has independent internal and human-readable names, as
already supported by CEnumeratedType. Explicit labels remain authoritative.
When a display name is omitted, support a deterministic title-cased label derived
from the internal name by inserting spaces before noninitial capitals (e.g.
`seekingFood` becomes `Seeking Food`). The implemented default uppercases an initial ASCII lowercase letter and inserts one space before each subsequent ASCII uppercase letter. Other bytes (including digits and non-ASCII UTF-8) are preserved. Thus `maxHP` becomes `Max H P`; use an explicit label for acronyms or other desired spellings. Generated names must use the normal duplicate-name checks and remain
stable for persistence; do not localize canonical serialized labels.

### Acceptance obligations

Test default/explicit presentation states, inherited/private registered fields,
read-only views, normal versus specialized/command editing, reset and collection
mutation paths, unchanged persistence and retention, and preservation of existing
registration syntax. Test composite success/cancel/failure/undo/redo as a unit,
including hidden fields and refusal to bypass read-only access. Verify in ALife
and backend-independent tests before adapting optional GUI backends. Test dual
enumeration names, omitted labels, explicit overrides, collisions and stable
readable/binary round trips. Verify native default construction, copy construction,
and copy assignment on representative ALife classes, including identity preservation,
resource retention, self-assignment and ordinary shared/weak reference semantics.
The class conventions are design expectations, not a requirement to enforce
arbitrary C++ equality or invent a universal deep-copy algorithm.
