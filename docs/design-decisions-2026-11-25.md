# Agreed design direction — 2026-11-25 (revised 2026-11-27)

> Historical record: native identifiers in older examples and quoted findings refer to the source revision being discussed. For current C++ spellings, see the [shared coding standard](development/coding-style.md) and current API guides. Persistent file and script names are unchanged by the C++ naming migration.

**Status:** accepted requirements and deferred decisions from the design discussion following the 34-commit delivery (`830aa18`), with subsequent decisions incorporated. See [current status](status.md) and [development roadmap](roadmap.md) for implementation progress. This is a forward-looking specification, not a claim that the baseline implements it. Where this document conflicts with a description of current behavior in another guide, this document governs future development; the other guide describes the existing implementation. Names, pseudocode, data structures and algorithms labeled *candidate* are proposals to be validated through TDD, not frozen APIs.

**Owner review R01–R03 (2026-11-27):** Tree writes reject non-tree relationships rather than clone shared objects or preserve cycles. Resource identity uses one canonical asset name and same-name tombstone reinstatement. Strict and permissive reconstruction have distinct entry points and dependency contracts; generate native runtime and unknown derivatives from the class declaration with reusable method metadata. These are accepted directions, not claims of completed implementation. See release plan for current state.

**Owner direction (2026-11-28), stream format composition:** Text, Binary
and Wire are configurations of a common extensible stream-format mechanism;
Text forbids unadapted binary representations, while Binary can contain
text-oriented components. Default durable Binary should use an upfront
interned string pool (offset directory and byte blob), parent-first class
schema dictionary with recursive type settings, then object data; the header
identifies section offsets. Construct the sections during one traversal.
Historical positional/version-validated Velocity Binary is a separate
compatibility profile, not the default. Generalize boundary strategies beyond
integers: intrinsic fixed/variable lengths, length prefixes, terminators,
enclosures with escaping, and enclosing grammar/context. Keep byte extent and
element cardinality distinct. Consumers must be able to compose and extend the
same pieces used by supplied formats. Exact APIs and migration details remain
provisional; see [stream formats](stream-formats.md) for current behavior.

**Project naming (2026-11-27):** The full project name is **The List Oriented Rich Resource Reflection Retention Revision and Reconstruction System for C++**. The formal acronym is LORRRRRRS; `lo6rs` is the namespace, include/package name and programmatic identifier; `LO6RS_` prefixes macros and build options. The former provisional `lorrs`/`LORRS_` spellings are retired.

The objective remains an independent, list-oriented C++ reflection, serialization, resource retention and object graph editing library, informed by Velocity's design but not a reproduction of its source or a claim of file-format compatibility. Velocity format details have deliberately been withheld during initial development: eventual integration is an acceptance test of general-purpose format extensibility, not the format specification for the core (§7). Preserve ordinary C++ access, use disciplined macros for declaration and symbol capture, templates and concepts for correctness, and modern namespaces. Do not generalize resource-specific rules to every collection.

**API readability (owner preference, 2026-11-28):** Prefer descriptive, domain-specific scoped enumerations to generic Boolean arguments wherever they express an operation or policy equally well and make call sites clearer. Do not mechanically replace genuine Boolean values or break established APIs without reason. The generated-method X-macro policy (§9) uses `RuntimeOverride` accordingly.

## 1. List taxonomy and ownership

| Kind | Membership and iteration | Identity | Ownership / storage |
|---|---|---|---|
| Compile-time static list (e.g. enum labels) | Fixed; declared ordering | As defined by its declaration | Compile-time values / labels |
| Startup-static resource list (models, images, sounds) | Discovered at startup, then fixed; policy-defined order | Permanent name-to-index mapping during list lifetime | Exclusive ownership of resident resource objects via `std::unique_ptr` |
| Dynamic resource list | Discovered at startup; permits later additions/deletions; policy-defined order | Permanent canonical-name-to-index mapping; same-name reinstatement | Exclusive ownership via `std::unique_ptr` |
| Ordinary object collection (enemies, composite behaviors) | Mutable, semantically ordered by application | Positions need not be stable identities | Ordinarily `std::shared_ptr<T>` for owned CObjects |
| Ordinary value collection (polygon vertices) | Mutable sequence of values | Positions, not resource identities | Ordinary inline/native values |

Static and dynamic resource lists share a common resource-list parent/interface. An ordinary collection need not be named, globally registered, hash-indexed, sorted by name, or use permanent slots. A composite behavior may have its own per-instance sequence of behaviors; a polygon is primarily a sequence of points. Insertion or removal in an ordinary sequence may shift subsequent positions. Serialization of ordinary collection properties is serialization of their contents and meaningful order, not construction of a global resource catalog. Avoid assuming that all lists are resource lists or all lists have one lifetime model.

Ordinary CObject-owning lists release their ownership of their members when entries are removed or the list is destroyed. An object survives while other owning shared pointers exist. Reflected `std::shared_ptr<T>` and `std::weak_ptr<T>` are both required, with ownership chosen case by case by the application author. Weak references must not accidentally become permanent strong references through reflection or editor access. Native resource references, in contrast, normally designate entries by typed integer index; clients must not share ownership of resource payloads with the exclusive resource-list owner. Resource access and purge lifetime rules must prevent a borrowed payload from being used after its lifetime ends. The scoped `CResourceBorrow` implementation retains an index across purge and source-index mutation without owning the payload. Raw pointers/references extracted from the guard must not outlive that retain or another sufficient retain; catalog shutdown must outlive all borrows.

## 2. Resource catalog identity, membership, search and enumeration

Each resource entry has a name, a reference count, and an exclusively owned object pointer (initially null for demand-loaded entries). A resource's index identifies its slot; no stored redundant index is required. Discovery (often from the filesystem, but not restricted to it) does not load the objects. Static lists seal their membership following startup discovery. Dynamic lists also start with discovered entries, assign indices monotonically for previously unseen canonical names, and retain tombstones. Removing an entry must not shift surviving indices. Registering a deleted canonical name reinstates its original slot with zero references, a new loader and no resident payload. An index is never reassigned to a different canonical name.

Separate three operations:

- Direct index access by assigned identity.
- Name lookup using a hash table mapping names to resource indices (not an ordered index or a payload pointer). Lookup does not load resources. Expected average constant-time lookup, not a worst-case complexity promise.
- Normal iteration over live entries in the order specified by a **compile-time per-list ordering policy**. ASCIIbetical (bytewise, non-locale lexical ordering) is the default; a different ordering need not also maintain an ASCIIbetical index solely for lookup. Dynamic membership changes update the enumeration index and the name hash while preserving assigned indices. Iteration skips deleted entries and does not load objects. A static list may use physical index order when that order already satisfies its policy.

Names and indices are stable catalog mappings; do not silently implement rename as a change of identity. Duplicate live names should be rejected to keep lookup unambiguous. Names are immutable; renaming means a new named resource with a new index and explicit reference migration. Indices and tombstones need only remain stable within an execution. Persisted references resolve to the stable named entry; the format may use a file-local string table or a consumer-defined mapping (§7). For ordinary assets the single canonical name is the human-readable/resource-path name, not a C++ identifier. All normal formats persist this logical name; a display label or physical location may be separate presentation or loader metadata, not a second identity. Preserve explicit historical aliases/migration where necessary, without guessing between name domains. Class/property/enum naming contracts remain distinct. Unicode/normalization beyond the ASCII default remains open. The distinction between live entry count and assigned index extent should remain available.

A class list should offer the common resource-list interface, with an inheritance-aware enumeration policy (parents before descendants) and permanent residency: class descriptors never unload. Permanent residency is a separate concern from membership and enumeration, not a fabricated positive reference count. Native classes register during static initialization, using the existing parent-first singleton-accessor strategy; authoritatively runtime-defined classes may extend the list dynamically. Inferred definitions are distinct from authoritative registrations; see §7. Unrelated class ordering is not prescribed; a deterministic policy such as sibling name order is a candidate, not a requirement. Do not use a non-transitive comparison that merely special-cases ancestry and otherwise compares names. The master list of resource lists is itself list-oriented and uses dependency-aware ordering (below).

## 3. Resource reference counts are independent of residency

**Required behavior:** assigning, constructing, copying or otherwise establishing a resource-index reference increments the reference count but does NOT load the resource. The count measures the number of existing retaining resource-index values referring to the entry, irrespective of whether the payload is resident. Index/name lookup and catalog enumeration are non-loading as well. Dereferencing or explicit preload is what causes loading. Ordinary dereference of an already resident resource reuses it. Preload by itself does not manufacture a retaining reference. LO6RS-created CObjects have their ordinary default property values on construction; default resource references are counted but not actualized (loaded) merely because the object exists.

| Reference count | Payload pointer | Meaning |
|---|---|---|
| 0 | null | Unloaded, unreferenced |
| Positive | null | Unloaded, referenced |
| Positive | non-null | Loaded, referenced |
| 0 | non-null | Loaded, currently eligible for manual purge |
| Reserved maximum (`-1` in the unsigned representation) | null | Deleted entry, reinstatable only by its canonical name |

Use the reference-count slot itself for the deletion sentinel; no separate deletion flag or redundant stored index is needed. A deleted entry cannot have outstanding retaining references. Acquiring a deleted index, releasing an unreferenced or deleted index, and incrementing into the reserved sentinel are errors; no counter mutation on those failures. The deleted sentinel is distinct from the null **index** sentinel even if numerically equal. Prefer named constants and checked arithmetic. Resource deletion requires a zero count and removes the entry from live lookup and iteration, leaving its canonical name-to-index mapping as a tombstone. Purge unloads the payload but preserves its entry/name/index, and is not deletion.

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

### Default formats and granular customization (clarified 2026-11-27)

**Requirement.** Supply useful, ready-to-use default serialization formats (currently Text, Binary and Wire). Their existence is desirable, not a restriction on consumers. Provide granular, composable extension mechanisms from small encoding overrides through entirely consumer-defined physical formats, without requiring changes to the LO6RS core. Reuse as much of a default or other format as is appropriate: a consumer should implement only the differences and any necessary application-specific interpretation, not duplicate unrelated codecs, reflection traversal, ownership or reconstruction logic. Independently developed customizations should compose when compatible. The goal is support for mostly arbitrary object- and resource-oriented formats, not a promise that every possible byte stream can be understood automatically.

Retain the existing distinction between physical format, per-class compatibility profile and logical class/property/type definitions. The available formats remain an application-wide compile-time configuration; serialization and deserialization form a mandatory pair for each registered serializable type in each configured format. Prefer compile-time diagnostics, with link-time enforcement acceptable for out-of-line definitions. Runtime callers select configured formats and applicable profiles; no runtime plugin ABI or format enable/disable switches are required. Keep standard stream support (including nonseekable streams for formats that support them); indexed or offset-based formats may require seeking or bounded staging and must document this. The current Text format is not required to be JSON-compatible. Do not change default encodings merely to demonstrate extensibility; preserve their established regression fixtures unless an explicit format revision is agreed.

| Customization level | Illustrative consumer choices (not new built-in options or frozen APIs) |
|---|---|
| Use a default | Text, Binary or Wire without changes. |
| Configure or override a value encoding | Byte order, integer widths, floating-point representation, fixed/terminated/length-prefixed strings, escaping, enum encoding, custom native values. |
| Change a structural convention | Class/property identification, field order, object/collection boundaries, counts versus terminators, version and metadata placement, reference encoding. |
| Compose compatible components | For example, reuse default binary traversal and most scalar codecs with big-endian integers and terminated strings; do not require duplicating unchanged behavior. |
| Supply a different physical organization | Indexed/chunked or sectioned records, offset-based references, contextual or implicit class IDs, external resource tables, mixed text/binary and application transformations. |

**Logical identity is independent of physical spelling.** The core retains stable logical class, property and resource identities and checks native reference compatibility. The default readable formats use canonical human-readable class/property names; programmatic interfaces use programmatic names. Consumers may map these to numbers, tags, aliases, schema positions or contextual identities; not every record needs to contain an explicit name. Do not translate canonical names or localized source values in serialization. Compatibility profiles remain available for historical names/layouts and migration adapters, but do not require every consumer format to encode a version number or to use profiles for every physical difference.

For graph objects, sequential and address32 tokens remain useful default mechanisms. The latter may fold a 64-bit address by XOR of halves with collision resolution; tokens are opaque, never native pointers to dereference. These are examples, not the only possible reference encodings. Consumers may use record indices, offsets, tables, names or other format-defined identities, subject to unambiguous mapping and reference validation. Persistent resource references still resolve to the stable named catalog entry (see §§2 and 8); a custom physical format can encode an external ID, offset or index via a consumer-supplied mapping to that identity. Do not confuse a raw process-local resource index with stable persistent identity. This is not a requirement for every format to literally write name strings.

**Separation of responsibilities.** Format-side components determine physical framing, traversal/discovery, decoding/encoding, identity mapping, schema selection and which consumer metadata (§15) participates. The core supplies reusable semantic validation, class resolution, typed factory selection, instance construction, reference binding, retention, editing, diagnostics and reconstruction. Full custom formats must be able to reuse those operations without adopting the built-in `Classes`/`Objects` envelope or its order of physical records. A format may use external schemas or indexes and may supply application-specific transformations when necessary. The precise extension interfaces, component composition mechanism and reusable structural/reconstruction entry points are implementation-driven; the existing `CCodec<T,F>` and configured format tags are a starting point, not proof that arbitrary structural layouts are already supported. Avoid baking a new physical grammar into the generic core when adding a format-specific feature.

### Merge-friendly default Text and polymorphic persistence (2026-11-27)

**Requirement.** LO6RS shall perform ordinary reflected serialization and reconstruction, including polymorphic tree and graph traversal, not require application code to flatten derived objects into integer discriminators and generic parameter records. The consumer supplies reflection declarations, semantic types, format configuration, resources and explicit migration/application validation where needed. Use ALife as the acceptance consumer. The default readable format is designed for hand inspection and editing, not merely machine parsing. Ordinary line-based three-way text merging is a requirement of tree documents only, not graph/DAG checkpoints.

- **Tree mode:** every serialized reflected object carries its actual class name at its definition, including roots and nested objects. No pseudo-address is needed. LO6RS resolves the class, selects a compatible native/runtime factory and reconstructs nested polymorphic collections. Keep tree ownership/value semantics explicit; reject unsupported cycles or aliases rather than silently changing identity. Keep known-schema/custom positional encodings available to consumers.
- **Graph/DAG mode:** the first encounter with each serialized object emits its class name, document-local pseudo-address and body inline at that exact property/collection position. Every later encounter emits its class name and the same pseudo-address, without another body (optional reference punctuation). The default readable address32 spelling is `0x` followed by eight hexadecimal digits; it is never dereferenced as a native pointer. Distinguish actual definitions from references and validate type labels, uniqueness and resolution; do not rely on a mandatory class/identity/body table. Accept well-formed forward references when supported by the grammar; no partially reconstructed graph is published. Reference strength and lifetime must not depend on encounter order. Null/expired references have explicit semantics.
- **Layout:** use balanced multiline delimiters with matching indentation, each contained object/property/element visually nested inside the owning property. No serialized element counts for default Text lists (including graph lists); closing delimiters determine length and input limits still apply. Avoid list-position-derived persistent identities and unnecessary positional dependencies; tree edits must not require count updates or unrelated output churn. Preserve meaningful ordering; never reorder ordered data for aesthetics. Exact punctuation, whitespace width, scalar terminators and null spelling are implementation-driven. Compact binary encodings may still use lengths and counts.
- **Tree merging and graph identity:** distinguish named resources and enum choices from graph reference tokens and native storage values. Never persist a process-local resource/list index as its identity. Tree documents are the merge target: deterministic layout, no pseudo-addresses, no list counts, and localized output changes for localized edits. Graph/DAG documents are reconstruction snapshots, not merge targets. In an ordinary address32 write, derive tokens from the current live object addresses, resolving collisions within that write; do not retain input tokens in the reconstructed application model or reserve deleted IDs across saves. On a 32-bit platform the native address is the candidate; on a wider platform the default eight-digit spelling uses the documented XOR fold and collision resolution. On reading, tokens identify objects in the input document only and are never dereferenced as addresses. Equality across files is neither necessary nor sufficient for object identity; even a zero-change save can change every token. Sequential IDs remain an independent format/policy option for canonical semantic comparisons or avoiding address disclosure. The explicit original-graph recovery export is a different operation: retain original token bindings where opaque values may still refer to them, and reject unsupported relocation. This is lossless recovery, not graph merge support.
- **Named enumeration values:** treat an enum as a compile-time constant named list, regardless of whether its native storage is a C++ enum or integer. Default persistent encodings must store semantic choice identity by name, not the ordinal, native numeric code or list index, including enum-valued semantic fields within packed records. Text uses canonical human names; non-text formats may use canonical programmatic names or explicit stable mappings to the named vocabulary (e.g. a file-local name table), not process-local codes. Consumer-defined compact/protocol encodings may explicitly map stable external codes to names; no implicit assumption that native codes are persistent identities. Numeric quantities that are not list references remain numeric. Validate names and map to the current native value; localization must not alter persisted labels.
- **Unknown data:** new Text must support class/property discovery, full nested opaque spans, typed references, class-wide parent narrowing and population-based inference/promotion for trees and graphs where applicable. Retain untouched bytes and required identity context; preserve strict rejection and trusted on-demand class loading. Reuse the existing logical discovery/construction/rollback mechanisms, not a Text-specific object engine. Format customization remains an independent requirement.
- **Intentional format revision and migration:** supersede the current experimental Text grammar and named-enum encoding behavior; no blanket obligation to retain the old defaults, automatic format detection or old-format writing. Keep a small representative legacy ALife level and save in an isolated migration test fixture set, with explicit legacy codec/profile/schema mapping and verified conversion. All normal ALife sample levels and saves must be regenerated/migrated to the new representation, including genuine terrain subclasses instead of `TerrainSpec`/`Kind`/`CParameter`. Maintain semantic replay, retention, ownership, editing and recovery tests; replace obsolete golden bytes only as part of the documented revision. Legacy schema interpretation is an explicit consumer migration, not application-owned ordinary serialization. No Velocity-specific assumptions or JS dependency are introduced.

The [migration and TDD plan](text-format-revision.md) gives illustrative syntax, merge limitations, staged acceptance tests and open implementation choices. Its examples are not a frozen grammar. The revised grammar is now the normal `CText` tag; `MergeText` is a source alias. `CLegacyText` is the explicitly configured counted migration codec. Full migration regression qualification remains outstanding. The normative requirements above remain in force.

### Format-dependent unknown-data capabilities

Known-schema serialization must not be conditional on unknown-data recovery support. A positional format can be a fully useful format even when unknown fields cannot be identified or safely skipped. Each format and applicable schema determines whether it can discover logical class/property identities, delimit/skip unknown values, capture and re-emit original bytes, expose samples to candidate decoders, and discover typed reference constraints or preserve opaque identity context. These capabilities are independent where practical; do not infer support from a human-readable flag, an inherited default codec, or the fact that a file is binary. A numeric field tag can serve as a stable unresolved key if the logical name is unavailable; do not invent a name or merge unrelated fields or schema domains. A format may need authoritative external layout information before any recovery is possible.

Apply the caller's unknown-data policies only when the required operations are safe. If a format cannot locate an unknown value's boundary, it cannot safely ignore, delegate or preserve that value; fail explicitly rather than guessing or consuming the next field. If an unresolved class cannot be identified, delimited or assigned a compatible native base with the available information, fail or request appropriate consumer-supplied schema information. If original bytes can be preserved but not interpreted, keep them opaque; lack of inference does not invalidate successful preservation. In preservation mode, unresolved definitions are soft errors only when reconstruction can actually proceed safely. Inability to preserve requested data, corrupt framing and incompatible references are not successful recovery. Report unsupported operations and limitations distinctly. Same-format/same-compatible-schema re-export is the target for untouched opaque values; cross-format conversion, relocation of opaque references, checksum/offset repair and byte-exact whole-document fidelity require specific format support and must not be assumed.

**Velocity independence.** Do not request or bake historical Velocity grammar into the core as a prerequisite for this work. Establish extensibility using deliberately diverse synthetic consumer formats first. Eventually a representative Velocity format should be implemented on the consumer side by configuring, overriding and supplementing reusable components; needed core changes are evidence of an abstraction gap to address generically, not justification for Velocity-specific branches. Actual historical compatibility still requires verified format knowledge, representative lawfully available fixtures and relevant permissions. No claim of compatibility is made today.

### Unknown properties

Support configurable deserialization behavior for unknown keys:

| Policy | Required behavior |
|---|---|
| Reject | Report an error (particularly useful in development). |
| Ignore | Discard the unknown value. |
| Preserve | Retain unknown data so the object can be serialized again without losing it. |
| Delegate | Invoke an optional class-defined handler for an unrecognized key/value pair, analogous to a PHP magic method. |

A handler may consume, interpret or otherwise handle the pair if the format can identify and delimit it safely. The logical policy must not assume the default Text token representation; format-specific opaque bytes and context may be needed. A handler that declines can fall back to the configured rejection, ignore or preservation policy; exact signatures and fallback configuration remain implementation details. The following requirements govern values that are retained, rather than forcing preservation or inference on a caller that selected rejection or discard.

**Separate definitions from values.** An undefined property has a shared `CUnknownProperty` definition, qualified by the identity of its containing class and logical property name, not a separate inferred definition for every object. Each instance independently stores its value (and its original serialized representation), or records its absence. This applies to unknown fields on known native or runtime-defined classes as well as to fields on an unknown class. Do not conflate the same property spelling on unrelated classes or across incompatible schema/name domains. An inherited declared property is not an unknown property. Generic properties must not shadow a declared property. Avoid allocating per-instance storage where it is unnecessary; do not mutate an authoritative, published native class descriptor merely because a particular file has extra fields.

**Lossless capture within format boundaries.** In a line-oriented human-readable format, retain all original bytes from the end of the property name to the end of the property line (including relevant delimiters, spacing and line endings). The format, not LO6RS's generic object machinery, defines the actual boundary: if values can be nested or multiline, retain the complete framed value instead. Retain name spelling/escaping and field order/layout where needed to re-emit the original field. In binary formats that delimit or length-frame fields, retain the complete corresponding raw byte span, including framing information needed to reproduce it. Positional/unframed binary cannot safely locate an arbitrary unknown field's end without schema information; reject rather than guessing. Existing Text is structured, and existing Binary/Wire are positional; the explicit default-format revision above supersedes the prior encoding baseline where applicable. Lossless preservation is a capability of a particular codec and schema, not a universal byte-exact document or cross-format guarantee. Retain opaque reference tokens and their graph context; do not interpret arbitrary bytes as object addresses. Preserve existing input limits, validate retained framing before output and bound additional inference storage/work.

**Population-based inference.** During a read, associate every retained sample of a property with its class-qualified definition. Once all relevant instances have been read/scanned, attempt to match the entire set against supported candidate types. A candidate must account for every present value without loss, not merely the first value or a majority; absence is not a sample and does not establish nullability or a default. Prefer conservative, deterministic best matches; if no defensible match exists, retain the opaque definition and values. An extensible candidate registry using the originating format's actual codecs (or format-provided lossless sample interpretation) and semantic validation is a candidate implementation technique. Candidate decoding must consume the complete bounded sample under that format's grammar; do not assume Text parsing or a self-describing binary type tag. The current implementation additionally requires a bounded value-equivalence proof for all present samples; built-in Text and LegacyText use exact binary-float decimal witnesses and lexical equivalence. Independent formats explicitly provide their proof through `candidateValueEquivalent`; complete decoding alone is not enough. If no decoding contract is available, keep the samples opaque. Observed minima/maxima, string choices and numerical spellings do not establish semantic bounds, enum vocabulary, integer width, default values or behavior. Inferred types are provisional representations, not authoritative schemas. Do not invoke arbitrary code or dereference unknown reference-like tokens just to guess a type.

**Promotion.** If a satisfactory candidate exists, promote the shared definition and all its present instance values together, exposing typed inspection/editing while preserving per-instance identity and absence. Stage and validate conversion before publishing it; on failure preserve the original evidence rather than leaving mixed incompatible definitions. Retain the ability to parrot original bytes in the originating compatible format for unmodified values; edited values must use the appropriate encoding, not stale bytes. Keeping original bytes alongside a typed slot and an explicit modification state is a candidate technique; undo/redo and native/script mutation paths must not accidentally emit stale bytes. Unresolved values remain available for generic inspection, explicit format-validated editing, preservation and eventual reconstruction; both opaque and promoted properties should be accessible through the optional scripting bindings where safe. The precise ranking/tie policy, memory layout and cross-file scope of provisional definitions remain to be established by TDD. A read-scoped inference overlay is the preferred initial approach; do not globally publish speculative schema as authoritative or alter an earlier graph merely because a later file has different evidence.

Krisztián's existing editor is relevant prior work for preservation and should be consulted when lawfully available. No third-party source is to be copied without checking its license/permissions. Historical fixtures are not assumed available.

### Unknown classes

Strict and permissive reconstruction shall use separate public entry points, rather than merely a runtime policy switch. Strict rejects an unresolved class; permissive reconstructs a compatible placeholder and reports a **soft error** (successful recovery is not equivalent to full understanding). Before falling back, allow an optional application callback to obtain and register an authoritative definition on demand, then re-resolve the class. JavaScript is an anticipated provider, but the callback is engine-neutral and may decline. File names/class names are not executable code or authority to load a module; the application controls trusted definition discovery and existing authorization applies. The current graph callback is implemented; other entry points should adopt the same contract when they gain polymorphic construction.

**Distinct inferred class family.** `CUnknownClass` (conceptual descriptor name) represents one unresolved serialized class, disambiguated by name (or a format-provided stable unresolved class key when no name is available) in the relevant schema/domain, shared by its instances. It holds discovered property definitions, inferred native parent and diagnostic provenance. A `CUnknownObject` or more specific native placeholder implements the instance and its independent values. Multiple logical unknown classes may use the same compiled placeholder specialization but must remain distinct through reflection. Unknown placeholders are substitutes, not normal runtime-defined classes (§9). Do not merge the two into a dual-mode public abstraction; share useful storage and descriptor infrastructure by composition instead. A compatible native implementation or an authoritative runtime definition may later resolve the unknown class. At minimum, rereading preserved data with that definition available must reconstruct the real class. Replacing already published native objects in place is not promised; it would require an explicit lifetime/reference and migration contract.

**Automatic internal native specializations (owner clarification, 2026-11-28).** The ordinary native class definition terminator (`LO6RS_END_CLASS()` in the current API) is responsible for supplying both unknown and authoritative runtime-defined native bridge types for eligible non-final native classes. Application code must not need separate placeholder or runtime bridge declarations, names, registrations, casts, or allowlist entries merely to use ordinary reflection and reconstruction. The owner suggested implementation-only names such as `CUnknown_Internal_CWall` and `CRuntimeDefined_Internal_CWall` for the two native subclasses of `CWall`, generated as part of its completed class definition. Equivalent collision-free internal template specializations are acceptable as an implementation proposal, not public schema names; the terminator already has access to `Lo6rsSelf`. The two bridge families remain distinct. Their implementation identity must not be mistaken for the persistent logical class identity or exposed as an ordinary authorable class.

For each non-final polymorphic declared base used as a permissive deserialization target, require a compatible native unknown specialization/factory, normally supplied by the terminator. Final classes cannot acquire derived bridges. A generic internal unknown implementation serves `CObject`. For abstract or specially constructed native bases, or bases needing particular native virtual behavior, application code must provide the missing typed construction/behavior information through an exceptional customization point; LO6RS cannot invent implementations of pure virtual methods or arbitrary native overrides. Placeholder methods requiring such customization must have explicitly selected safe fallback/error behavior. Preserve compile/link-time enforcement for explicitly named permissive targets, not for ordinary pointer reflection or strict reconstruction; validate inheritance, concrete constructibility, and symbol retention under optimization. Never cast an incompatible generic placeholder to a more specific base. Authorization must check the unresolved logical identity and inferred native base, not a generated C++ implementation class. The automatic bridge requirement supersedes the earlier requirement for a separate ordinary-consumer factory macro; automatic generation and ordinary example migration are implemented. The normal terminator checks automatic bridge constructibility, explicit exceptional declarations require a factory symbol when named in a permissive base pack, and non-final opt-out classes are rejected as explicit permissive targets. Strict-only applications can reflect such pointers and load authoritative native or runtime classes. Root descriptors chosen dynamically cannot be compile-time validated; factory checks remain at use. See the runtime-class guide and verification history.

**Class-wide native parent inference.** Combine incoming declared native type constraints across *all* instances of each unresolved logical class. If one instance is referenced as `CObject` and another as `CCreature`, both require a placeholder compatible with `CCreature`. Narrow monotonically to the most specific compatible base; incompatible sibling requirements under the supported single-inheritance model are errors. Revisit structural constraints exposed by newly recognized inherited fields, including nested/collection references, until no further narrowing is possible. Incorporate explicit application base hints and the declared root constraint; opaque values are not evidence of typed references without a trustworthy codec/schema. Final instances must use the appropriate native specialization and preserve original class identity and all shared/weak/raw reference relationships. The preferred implementation is to defer final placeholder construction and reference binding until inference stabilizes, rather than replacing already exposed C++ objects. If provisional instances are used internally, replacement must not leak stale identities, references or partially reconstructed objects. No unchecked casts or automatic hot swapping of published objects.

Preserve original names, known inherited fields, unknown field bytes, recorded presence and graph identities on re-export. Missing inherited fields may have native defaults in memory but must not be invented in a preservation export. Provide inspectable, structured soft-error diagnostics for unresolved class identity, inferred native parent, affected properties and unresolved metadata (§15); counts/provenance are useful diagnostic details. No soft error merely because an authoritative class is defined at runtime. Malformed input, incompatible typed references, forbidden classes and failed authoritative definitions must not be silently accepted as successful inference. Preserve existing rejection and rollback obligations; known native callbacks may have external effects outside graph rollback.

### Reconstruction stages (candidate implementation)

1. Parse bounded structural information and discover original class names/identities.
2. Resolve known classes and invoke the optional trusted loader for unresolved names; resolve again and apply authorization.
3. Capture retained unknown data, collect class-qualified property samples and derive class-wide native base constraints to a fixed point. Cooperate with schema discovery when newly known fields expose constraints.
4. Finalize provisional unknown-class/property descriptors and evaluate/promote suitable types against the full population. Preserve unresolved values and diagnostics.
5. Select compatible factories; construct and bind final object identities, populate native and runtime values, validate and publish the graph.

This is a logical workflow, not a mandatory parser architecture, physical class-table-first envelope or requirement to buffer the whole input without limits. Format-provided discovery may traverse records in a different order, consult external schemas or use indexes; the core must still infer across all relevant instances before publishing final placeholders. The existing reader performs class-wide structural native-parent inference in capable named formats and on-demand registration. Graph-scoped shared inferred definitions, missing-required-key diagnostics and opt-in ranked whole-population candidate suggestions are implemented, with a consumer framed binary acceptance test. Opt-in coordinated typed promotion and typed editing with original-byte undo are implemented using independently owned native values. Instance-level promoted-property reflection and direct/inline population aggregation are implemented; named Text layout and staged opaque graph-context preservation have focused tests. Broader format-dependent preservation remains subject to the codec and schema capabilities. See [unknown recovery](unknown-recovery.md) for the implemented subset. See [serialization](serialization.md) for current behavior.

## 8. Network serialization scope

Persistent resource references resolve to stable named catalog entries, directly or through a file-local dictionary or other consumer-defined mapping (§7); network packets may use process-local numeric indices only when peers have compatible mappings. Negotiation of those mappings is deferred. Both compact wire serialization and eventual object-state synchronization are desired. Near-term work is the **mechanism for defining wire formats**, not fixing a network protocol. The existing wire codec demonstrates the mechanism and can change. Initially it is acceptable to assume client and server start with synchronized state and compatible schema/resource mappings before connection. Eventually support initial synchronization, incremental updates, object creation/deletion, and relevant negotiation. Delta encoding, protocol details, peer state, bandwidth decisions and transport/reliability are not presently specified. Do not spend the next development pass designing a canonical wire format or a replication engine.

## 9. Authoritative runtime-defined classes and optional scripting

Runtime-defined classes are now an active development requirement, independently testable in C++ before an optional scripting adapter is expanded. JavaScript remains an important eventual definition/behavior provider; no engine is selected for the long term. Retain the experimental Duktape adapter if useful. Do not let Duktape, QuickJS(-NG) or any other engine dictate core reflection, metadata, property storage or serialization architecture.

**Separate responsibilities (2026-11-27).** `CRuntimeDefinedClass` and `CRuntimeDefinedObject` (and typed bridges such as `CRuntimeDefinedBehavior`) denote authoritative definitions and normal objects. They are distinct from `CUnknownClass` and `CUnknownObject` (§7), not a second mode of them. Both families participate in ordinary class reflection; they may share typed runtime slot storage, allocation, serialization and metadata infrastructure by composition. The names describe conceptual responsibilities, not frozen C++ interfaces. In particular a typed bridge derives from its required native base; it need not derive from a generic placeholder or generic runtime object in addition. A runtime class has explicitly declared names, parent, property types/defaults, required consumer metadata (§15), construction semantics and method bindings. No inference from observed instance values is necessary, and no unresolved-class diagnostic is emitted. Authoritatively declared runtime properties are normal typed properties backed by runtime-owned storage, not `CUnknownProperty`.

Support multiple logical runtime classes with different property layouts using one compiled native bridge, without adding native members for each schema. Runtime storage must honor type size/alignment, construction/destruction, allocator policy, semantic defaults, validation, reference retention and ordinary editing/persistence contracts. Copy creates a distinct instance identity; compatible assignment preserves the destination identity, must not silently change its logical class and follows the native conventions in §14. Failed construction/conversion/assignment must not publish invalid objects or leak retention; arbitrary native side-effect rollback remains outside the current promise. The storage representation and supported lifecycle operations of custom types are to be established through tests.

The ordinary native class definition terminator supplies a reusable internal runtime-defined bridge and its factory for eligible native bases, independently of the unknown specialization (§7). Supplying this capability does not automatically authorize runtime subclass definitions: application policy still selects allowed native bases and trusted definitions. Application-specific native virtual dispatch or construction may require typed customization, but a separate named bridge must not be ordinary consumer boilerplate. Runtime classes participate in the permanent class catalog with parent-first ordering and stable identity. Definition resolution uses the trusted callback in §7; graph files need not contain executable class definitions.

Scripting integration requirements:

- An engine-free build is a first-class supported configuration: no JS headers, libraries, initialization, placeholder adapter or class-loading callback required. Native reflection, runtime classes, runtime dispatch, recovery and persistence must remain available. Test with and without an engine; ALife must remain playable without one.

- Native reflected objects and generic/dynamic properties are accessible from JavaScript; native methods can be invoked from scripts through generic bindings.
- JavaScript may define classes within the CObject hierarchy, including subclasses of native abstract base classes. Script-defined properties explicitly declare their semantic type, human-readable name and default, rather than relying on inference from initial JS values. Classes can be registered as they are encountered during execution, not solely at startup. Preserve native pre-main registration and parent-first class ordering; runtime class identity must not invalidate existing classes or objects.
- A native caller holding a compatible pointer (e.g. `std::shared_ptr<CBehavior>`) can call an ordinary C++ virtual method and transparently dispatch to the script implementation. Both native and script-defined objects can participate in the same typed collections, reflection, serialization and editing mechanisms.
- C++ virtual methods available for script overriding must be explicitly described, primarily because C++ cannot discover and generate arbitrary named virtual overrides from reflected member pointers. A script-defined concrete class must implement all necessary abstract methods. **Owner clarification (2026-11-28, R04):** supply the per-class method declarations as an X-macro list (`DEFINE_EACH_METHOD_FOR_LO6RS(X)`) immediately before `LO6RS_END_CLASS()`, and undefine the list afterward. The terminator consumes the list to generate all required overrides in both internal native bridge families. The consumer describes the extensible native method contract once, not separate implementations of the same method for each bridge. Classes without additional extensible methods should not require a boilerplate list. A template-only placeholder/factory is insufficient for arbitrary named virtual overrides; templates can still implement storage and dispatch helpers. The entry begins with a descriptive bare policy token (`required` or `fallback_allowed`), not a Boolean or a qualified enum expression. The macro supplies the `lo6rs::RuntimeOverride` qualification during registration and may select policy-specific generated code by token pasting. Unknown behavior remains an explicit separate fallback body. For a signature contract that must be inherited across translation units, C++20 requires a header-visible declaration: `LO6RS_DECLARE_INHERITABLE_METHODS(Class, List)` expands the same single method list into reusable layers and the terminator composes those layers automatically. The original scoped list remains suitable for non-inherited contracts; a list hidden in another translation unit must be made visible or explicitly composed. This is an implementation technique, not a new persistent class schema. Fallback behavior is explicitly supplied per method. Preserve signatures, overload identities, qualifiers, argument/return semantics and the distinction between a native implementation and a required abstract implementation. Inherited extensible methods must not lose their dispatch or acquire inconsistent behavior when a more-derived native base gets its bridges. Unknown bridge fallback/error behavior must be explicit and safe; an unresolved class must not silently claim authoritative behavior. Authoritative runtime dispatch and qualified native fallback must remain engine-neutral. Final methods cannot be overridden. Unsupported signatures must be diagnosed rather than silently omitted.

Do not implement arbitrary native-class generation at runtime. Class redefinition, unloading, general scripting error propagation, broader persistent engine-owned callable lifetime policies, safe reentrancy and sandboxing remain future design work. The optional Duktape adapter now provides a scoped engine-owned named-function snapshot (including closure state) with checked expiry and generated native dispatch acceptance; arbitrary engine handles are not a core type. Native runtime-owned value lifetime and retention are active requirements above, not deferred. Develop engine-neutral runtime class/storage contracts first, then script-class registration and explicitly extensible native virtual dispatch. Engine lifetime, redefinition and unloading policies remain unresolved; do not equate a tested host trampoline with complete script-class support.

### Initial native runtime-class slice (2026-11-27)

For the current experiment, register fully built class descriptors through an
append-only owned registry, with a host-defined native bridge factory. Graph
loading may request missing serialized class names from a trusted application
callback before creating instances; ordinary class authorization and unknown
fallback still apply. A successful class registration survives a failed graph
read. This deliberately does not choose a script engine or infer definitions
from instance data. This has since been extended by the initial authoritative
runtime-layout implementation: `CRuntimeDefinedClass` declares ordinary
`CProperty` descriptors backed by individually allocated `CRuntimeValue` slots,
and `CRuntimeDefined<Base>` supplies independent instances. Native-member
offsets remain meaningful only for native members. This is an implementation
choice for the first tested slice, not a mandatory physical slot layout.
The initial engine-neutral method dispatch contract now opts native signatures
into required or optional runtime implementations; authoritative publication
rejects missing required bindings, and native bridges select inherited or local
callbacks through the logical class. The optional Duktape test exercises actual
JavaScript implementations for host-registered runtime classes. A separate engine-neutral `CClassDeclarations` interface now permits trusted script-side declarations through host-exposed bridge/type factories, typed metadata conversion and callable resolution. Duktape exercises the same interface through generic host calls; no engine-specific class schema or function handle is required by the core. Persistent function handles, general reentrancy and arbitrary native vtable generation are not provided. Instance-level inferred-property integration is implemented separately from authoritative runtime classes. Definition provenance and class unloading/redefinition remain outside the established implementation. See
[runtime classes](runtime-classes.md) for the implementation contract.

## 10. Localization

Localization is for **end-user-facing strings** in applications built on LO6RS, not a requirement for translating the editor UI. Provide an explicitly localizable string containing original/source text and an optional context string. The lookup key is the combination of original text and optional context, not a separately assigned numeric/string ID. Identical text/context may share a translation; differing context distinguishes identical text with different meanings. A language pack loaded at startup provides translations, with source-text fallback when a translation is unavailable (fallback is the proposed sensible default).

Editor builds must collect localizable strings into a global set of translation-source files: one file for strings built into the executable, and separate files for strings originating in resource files (maintaining provenance). File names, exact format, collection lifecycle, deduplication and handling of strings in unloaded resource files are not yet specified. Lazy resources should not be accidentally loaded solely by ordinary lookup; an explicit extraction pass is a possible way to discover resource-local strings. Keep translation extraction separate from runtime language selection and normal serialization.

Do not localize programmatic class/property identifiers, canonical human-readable class/property names, or serialized output. Serializing a localized-string value preserves its original/source text and optional context; a selected language pack must never change the serialized representation into translated text. The editor may show and edit source values without needing a localized interface. No requirement for a gettext dependency or particular language-pack format has been established.

## 11. Implementation priorities, concurrency, portability and license

- Minimum language standard remains **C++20**. Adopt C++23 only when a compelling requirement appears; do not upgrade merely for convenience. Use disciplined modern C++ namespaces and macro/template separation. No need to decide multiple inheritance support beyond existing single-inheritance requirements now.
- Initially assume single-threaded use of the library. Keep the design as thread-aware as reasonably possible: avoid unnecessary global mutable state, make lazy initialization and ownership boundaries amenable to synchronization, and avoid claims of thread safety before tests establish it. Audio buffers are a particularly likely early concurrent use case. Plan for explicit preload/retention and safe handoff to audio playback; do not require a real-time callback to load, allocate, block or purge resources. Actual threading contracts, atomics, locking, async loading, fences and real-time interfaces are to be added when needed, not promised by the initial implementation.
- Licensing direction: use a permissive MIT-style license, provisionally the standard MIT license (SPDX `MIT`), compatible with ScummVM's GPL distribution requirements. Check third-party dependencies and their licenses for compatibility before incorporation. Do not assume license compatibility guarantees technical acceptance into ScummVM. The repository now includes the standard MIT [LICENSE](../LICENSE) with provisional neutral attribution `LO6RS contributors`. Final copyright attribution and dependency license review remain separate publication tasks.
- Preserve the implemented resource catalogs/reference semantics, ordinary ownership/collection distinctions, extensible serialization and editor overrides. Localization remains an agreed application-facing feature. The immediate focus is the merge-friendly default Text revision, polymorphic tree/graph reconstruction, named enum persistence and ALife migration (§7). Continue metadata (§15), runtime storage, unknown recovery and authoritative runtime classes (§9) alongside this work; resume further runtime resource and scripting integration after the format checkpoint. Defer direct metadata self-reflection, protocol design and full concurrency until concrete tests/use cases warrant them. Keep all optional integrations out of the dependency-free core.
- Build and allocation direction (2026-11-26): provide a GNU Make launcher that delegates configuration, compilation and tests to CMake within `build/`. Prefer direct source embedding rather than separate static/shared LO6RS binaries, so application-level C++ settings and memory management can apply to LO6RS code. Direct embedding is preferred, not a requirement that the core remain header-only. The core may move ordinary implementation into `.cpp` files. Compile optional adapter sources in the consuming target.
- Allocation direction (2026-11-26): provide one program-wide LO6RS allocation protocol declared in a header and implemented exactly once by the final application. The application may expand `LO6RS_DEFINE_DEFAULT_ALLOCATOR()` in one translation unit or provide its own definitions. No weak symbols, special provider-selection build flags, runtime registration, or runtime switching. The provider must be usable during static initialization (including first-use initialization) and static teardown. Standard allocator adapters and shared ownership should use the protocol; keep native application property types unrestricted. Use invariant `std::source_location` attribution even inside library code; link a nontracking provider for production, with LTO permitted but not guaranteed to eliminate unused location metadata. Route library-controlled allocations through the common protocol where feasible, use SDK callbacks when supported, and explicitly document unavoidable standard-library/user/third-party boundaries. Do not impose a memory tracker or global operator replacements on the application. See [memory.md](memory.md) for actual implemented coverage; the full coverage goal is not yet a claim of implementation.
- PMR direction (2026-11-26): provide a standard `std::pmr::memory_resource` forwarding to the same linked provider, usable before `main()` and during static destruction, without setting the process-wide default. Support allocator-aware string and standard PMR vector values and migrate library-owned strings where practical; preserve ordinary native `std::string` properties and file representations. Prefer the existing stateless allocator for storage requiring no runtime resource selection. See [memory.md](memory.md#pmr-interoperability-and-strings) for implemented coverage and remaining boundaries.
- Strict TDD remains the development premise: establish failing tests for missing behavior, implement the smallest green change, refactor, commit green/refactor states only. Include abundant documentation, positive and error-condition tests, compile/link-failure tests, and runnable examples. Preserve the repository history and avoid unrelated changes. These are requirements to guide development, not a claim that the prior implementation already follows every new decision.

## 12. Acceptance-test obligations (derived from the agreed requirements)

These are durable acceptance obligations, not a list of still-unimplemented features. See [roadmap.md](roadmap.md) for evidence and remaining gaps. Existing tests that assert superseded semantics (especially acquire-implies-load) should be deliberately revised as part of a red–green cycle, not silently deleted. Tests must distinguish real verification from unavailable optional SDKs/platforms.

| Area | Initial test obligations |
|---|---|
| Catalogs | Discover static/dynamic resources without loading; static membership rejection; permanent name/slot identity and deleted tombstones; sorted default/custom iteration; hash name lookup independent of enumeration; no loading during lookup; no duplicate live names; same-name reinstatement only. |
| Refcounts/residency | Positive count with null pointer; defaults/copy/move/destruction count correctly without loading; dereference loads once; preload does not count; release to zero retains residency; explicit purge only; reload same index; sentinel/underflow/overflow rejection and unchanged state. |
| Setter callbacks | Optional named callback invoked through one checked path; no callback for same index; old/new values and owner available; invalid index leaves state/counts unchanged; preflight rejection with error detail; native macro and reflected writes agree; assignment bypass and incompatible list tags fail to compile; nullable/non-nullable cases. |
| Resource-list dependency graph | Missing prerequisite and cyclic inter-list configuration fail at build time; diamond DAG and topological traversal; reverse purge releases prerequisites in order; same-list permission enforcement; permanent class list is never unloaded. |
| Same-list cycles | Acyclic chain cascade; cycle without external roots collected only on purge; external retain protects entire reachable component; cross-list incoming retain protects target; outgoing retains released exactly once; unloaded targets counted; recursive dereference rejected; circular retention does not eagerly load; failed dependent retains completed prerequisites without publishing incomplete objects; independent reference model. |
| Ordinary collections | Sequence order and positional mutation independent of resource catalogs; shared ownership survives removal when an external owner remains; weak references expire when last owner disappears; reflected shared/weak compatibility, identity and serialization. |
| Editor | Precedence for all five tiers; per-property overrides of both native and custom value types; fallback when specialized context absent; validation prevents invalid commit; same underlying semantics in headless, terminal and graphical backends. |
| Unknown fields/classes | Reject/ignore/preserve/delegate; handler decline/fallback; generic structured properties accessible; preservation round trips original class/key/value; typed placeholder for abstract base; missing statically required permissive factory fails compilation/link; strict-only consumer without factories compiles and links; strict unknown-class rejection; shared graph identity and incompatible target checks. |
| Serialization | Useful defaults; paired format completeness; isolated encoding overrides, composable structural customization and independent consumer-defined layouts; runtime profiles and logical identity mapping; no translated output or networking dependencies; format-dependent recovery. See §7 and the format acceptance obligations below. |
| Allocation | Exactly one linked provider; no registration or weak symbols; pre-main and teardown use; matching byte counts and alignment; standard allocator and PMR forwarding without changing the global default; allocator-aware strings and unchanged file representation; no interference with native application types. |
| Localization | Key by text plus optional context; same key shares translation; differing context disambiguates; missing translation returns source; startup language pack; executable vs resource extraction; serialized source/context invariant across languages. |
| Runtime classes and scripting | Separate inferred/authoritative families; different schemas sharing a compiled bridge; typed slots, construction/copy/assignment/rollback, independent-process persistence, abstract-method requirements, explicitly extensible virtual dispatch and engine independence (§9). |
| Consumer-defined metadata | Exactly one early linked provider; required/optional class/property keys; typed values and semantic validation; pre-main and late registration, failure before publication, unknown-class soft errors (§15). |

## Explicitly unresolved or implementation-driven details

Do not invent final policies for Unicode ordering, precise integer widths, how resource wrappers associate with catalog instances, wrapper mandatory versus optional status, move/reset semantics, borrowed access scope, collector algorithm, handler signatures, format component and structural discovery APIs, runtime-slot and opaque storage representation, inference candidate ranking and cross-read reconciliation, cross-format opaque data, localization file syntax, class hot-reload, metadata inheritance/default/persistence policy, networking protocol, or concurrency mechanics. These are open unless specified elsewhere. Use TDD to establish economical interfaces and ask narrowly scoped questions when a decision materially affects semantics. Preserve the distinction between agreed requirements and suggested techniques throughout implementation.

## 13. Semantic defaults, parameter descriptors and packed fields (2026-11-26)

A `CType` describes native size/alignment and semantic initialization. Its default is the value preset when no other value is specified, not necessarily zero, zero-filled storage, or C++ value initialization. Different descriptors of the same native type may have different defaults; configured defaults must satisfy their descriptor's validation. A semantic default is separate from a C++ object's member initializer and from an optional function-parameter default. Omission of a required argument is an error even when the type has a default. Construction/assignment must respect native lifetime and ownership.

A property has a type, internal and human-readable names, and a storage location (conceptually an offset). Native C++ member access remains typed to avoid nonportable offsets for polymorphic/inherited classes. A function parameter has a type and internal name, no human-readable name or storage offset, and an optional independent default. Native calling conventions and reference passing remain explicit.

Enumerated types describe named discrete integral values. Bitfield types divide integral storage into named one-or-more-bit fields, each Boolean, signed integer, unsigned integer or enumeration. Field widths/offsets are independent of the semantic type's native storage size. Access must not assume individual bitfields have addressable storage or depend on the compiler's C++ bitfield layout. Editing one field must preserve adjacent fields. The library remains independent of any JavaScript implementation; adapters translate engine-neutral values.

The initial implementation policy (subject to further requirements) is unsigned packed storage up to 64 bits, explicit least-significant-bit offsets, two's-complement signed fields, zero-only reserved bits, field-wise semantic defaults, named fields in readable codecs. The initial packed-integral binary policy is superseded for default Binary/Wire **when an enum field is present** by the named semantic enum/packed-field revision in §7. Purely numeric packed descriptors still use packed integral encoding; custom formats may use an explicit numeric mapping. Existing native constructors and historical reads are not silently changed to reset omitted properties to type defaults. Types without a valid context-independent default must report its absence rather than return an invalid value. Arbitrary noncopyable reflected member values are outside the current required scope (see §14).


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


## 15. Consumer-defined class and property metadata (2026-11-27)

**Requirement.** The consuming application defines the vocabulary of additional metadata on class and property definitions, including which keys are required and which are optional. This is not a new fixed list of LO6RS attributes. Layout versions, previous class/property names, editor categories, units or replication flags are examples only; existing compatibility profiles already provide historical name mapping and need not be replaced. LO6RS validates the contract, while the consumer assigns meaning to its metadata. Values belong to descriptors, not every object instance. Keep this distinct from instance properties, format profiles and the existing read-only metadata snapshot; direct metadata self-reflection remains deferred.

### Early, application-provided contract

Use the second initialization approach agreed in discussion: follow the allocator-provider pattern (§11), not collect arbitrary metadata and validate it in a later initialization pass. The final application provides exactly one linked, immutable metadata contract, including an explicit empty contract for consumers with no additional keys. It is available from the earliest class registration, before `main()`, and for all later registrations. Do not depend on relative dynamic initialization order across translation units, special linker ordering or a separate initialization call; do not silently supply a default provider or require runtime provider switching. A linked accessor returning a function-local, first-use-constructed schema is a preferred candidate mechanism. It must avoid recursively triggering class registration and remain usable for the lifetime of published descriptors, including static teardown where required. Missing and duplicate providers should be link errors, analogous to the allocation provider. Exact symbols/macros and teardown technique are not frozen.

### Definition and enforcement

The consumer declares metadata names (canonical programmatic/human names consistent with existing naming conventions), the applicable descriptor target (class/property), required or optional status, and a semantic `CType` for validation. Reuse the existing type infrastructure rather than inventing a separate string-only value model. Independent custom copyable metadata types must be possible; whether every object-dependent descriptor can participate during early schema construction needs explicit lifecycle/cycle tests.

Class builders may collect their metadata and the metadata of their declared properties in any convenient order. Validate the completed definition against the already available contract *before* publishing it into the authoritative class catalog, regardless of whether registration is native/static or runtime-defined. Reject missing required keys, wrong target, invalid types or semantic values, duplicate assignments; preserve catalog integrity on rejection. Rejecting undeclared keys is the preferred initial policy, with any extension-key policy to be established explicitly. Native failures before `main()` need clear diagnostics naming the offending class, property where applicable, and metadata key; runtime failures should be reportable through ordinary errors. The library-internal descriptors (root CObject, internal placeholder/inspection machinery) need a deliberate exemption or separate policy so an application-specific requirement does not recursively prevent LO6RS itself from initializing. This is a design boundary to verify, not permission to bypass validation for arbitrary application classes.

Inferred `CUnknownClass`/`CUnknownProperty` definitions are recovery evidence, not authoritative definitions. Missing consumer-required metadata is a soft error in preservation mode, not a fabricated default or grounds by itself for losing the original data. Preserve available invalid/unknown serialized metadata where the format supports it, without publishing it as valid authoritative metadata. Authoritative definitions supplied later must meet the full applicable contract. Known class/property definitions remain subject to their validated contract; a file cannot weaken it.

Optional metadata may be absent. Distinguish absent from explicitly supplied values, even when equal to a semantic default. An optional metadata-specific default, inheritance/override rules, extension key namespaces and persistence policy are possible schema options, not finalized requirements; do not silently use a `CType` default as evidence for an inferred definition. The consumer/format determines which metadata, if any, appears in a serialized file and how it is used. No automatic serialization of every descriptor attribute into every object record and no mandatory version/alias vocabulary. Typed metadata should be queryable through reflection and its inspection projection without requiring full live metadata self-reflection.

### Acceptance obligations for the revised design

| Area | Required test behavior / proposed initial red test |
|---|---|
| Provider linkage | Missing provider and two providers fail linking when reflection is used; an explicitly empty provider preserves existing behavior; test optimized builds and split translation units. |
| Early availability | A native class registers before main in a different TU from the provider; schema is available and initialized once regardless of discovery order; no registration cycle; descriptors remain valid through shutdown. |
| Class and property policy | Required supplied/omitted, optional absent/present, invalid types/ranges, duplicate definitions/values, wrong target and the chosen undeclared-key policy; failed authoritative registration leaves the catalog unchanged; useful startup diagnostics. |
| Runtime parity | Late registration validates the same consumer contract as native registration, including application-defined CType metadata; no metadata policy changes during a read. |
| Recovery | Unknown classes/properties lacking required metadata report soft errors while retaining original evidence; a later authoritative definition is validated normally; no diagnostic solely for a valid runtime-defined class. |
| Opaque boundaries (§7) | Hand-authored line-oriented and structured text fixtures (spacing, escapes, CRLF, nesting, multiple lines); a framed binary test codec with unknown fields; truncated framing/limits rejected; existing positional codecs fail safely. Same-format original bytes reproduced when untouched. |
| Shared inferred schema (§7) | Many instances share a class-qualified definition, unrelated classes with the same property name do not; known-class extra fields supported without changing the authoritative descriptor; missing samples remain absent. |
| Population and promotion (§7) | Later sample changes/disqualifies an earlier candidate, all present samples convert or none do; ambiguous/unsupported values stay opaque; unmodified lexical values survive promotion, edits and undo do not emit stale bytes. |
| Class-wide narrowing (§7) | Stronger base constraint on a different instance narrows every instance of that class; inherited/nested constraints propagate iteratively; sibling conflicts fail; shared/weak/raw aliases remain valid; order-independent results; missing statically required permissive placeholder factory fails compilation/linking; runtime targets validated before recovery. |
| Definition discovery and recovery (§7/§9) | Hand-authored unknown-class file plus fresh-process producer/consumer tests; loader succeeds, declines or throws; authorization enforced; strict rejection and soft-error fallback distinguished; subsequent read with real definition reconstructs correctly. |
| Authoritative runtime classes (§9) | Two different explicit layouts share one native bridge without compiled members for their additional properties; default construction, alignment/lifetime, copy/assignment, validation, reference retention, edit/undo, all capable codecs and fresh-process reconstruction; missing/invalid required metadata rejected. |
| Optional scripting (§9) | Script defines authoritative class and explicitly extensible native method; normal typed persistence/editor behavior and no unknown-class warning; absent definitions follow ordinary recovery policy; native-only tests do not link a script engine. |

### Format extensibility acceptance obligations (§7)

Use hand-authored expected bytes/records, independent writer and reader tests where appropriate, and consumer-side fixtures using only documented extension surfaces. Start with characterization of already-supported customization, then red tests for missing extension capabilities. The synthetic formats below are suggested test vehicles, not a required suite of new production formats. Every new capability must preserve existing default fixtures unless explicitly revised under §7, and preserve applicable rejection, limits, ownership and identity contracts. For the agreed Text/named-enum revision, retain a small legacy migration fixture set and replace normal golden outputs only after semantic verification. Successful round trips alone are insufficient because writer and reader may share an incorrect assumption.

| Acceptance area | Observable contract / representative test |
|---|---|
| Defaults and isolated override | Default formats remain usable without consumer customization; change only one scalar or string encoding of a default-derived format and verify independent expected bytes plus unchanged other behavior. |
| Composition | Combine compatible consumer-defined integer endianness and string framing with existing codecs; verify composed output, nested custom values and error handling, without duplicating the unaffected implementation. |
| Structural and identity independence | Fixed-width text, implicit/positional big-endian records and tagged binary fields; alternate class/property IDs or schema-supplied identity, collection framing, and metadata/version placement. Demonstrate that names and a default graph envelope are not mandatory physical fields. |
| Alternate file organization | A sectioned/indexed or offset-based graph with forward and shared references, cycles and separate resource tables; verify class resolution, stable named resource mapping, retention, reference compatibility and reconstruction via reusable core operations. Exercise bounded seek/staging and a documented nonseekable-stream rejection if appropriate. |
| Capable recovery | Hand-authored line-oriented and structured text plus length-framed tagged binary; unknown class/property keys scoped by logical class and schema, original spans and absent fields, population inference using the actual format, class-wide narrowing, diagnostics and edited/untouched re-export. |
| Limited recovery | A valid positional format reconstructs known objects without opaque support; missing boundaries, absent necessary schema, truncated records and unsupported preservation fail explicitly. A format with capture but no interpretation retains bytes without guessing; safe ignore only when skipping is possible. |
| Identity/fidelity limits | Preserve opaque identity context and required framing on same-format export; reject unsupported renumbering, relocation or cross-format conversion rather than silently losing or reinterpreting bytes. |
| Consumer boundary | Final synthetic formats compile and link as consumer code without core patches or private-header tricks. Changes needed to expose a reusable capability are made generically and protected by regression tests, not per-format special cases. |

Velocity is a later independent integration exercise, not an input required to establish these tests. Do not conflate implementation of a particular synthetic encoding with verification of the extension mechanism.

Start with independent behavioral red tests and preserve existing regression coverage. Candidate algorithms and interface names above are not preconditions for a particular implementation.


### Composable document profiles (2026-11-28)

The default profile factories compose semantic value, framing, collection and
section components into an immutable plan with document-local state. Text
requires text-compatible exposed representations; a binary-to-text adapter
may satisfy that boundary. Binary uses an upfront encounter-ordered string
pool, parent-first class schemas, then object data, populated in one reflected
write traversal. Wire and the historical packed Binary profile use externally
established positional schemas. Neither historical Velocity grammar nor an
arbitrary external configuration language is presumed. The common public
facade selects Text, dictionary Binary and Wire without changing existing
legacy format entry points. Shared table/framed graph envelopes operate on
records, never application objects; inline Text discovery uses the same
bounded syntax vocabulary as reconstruction. A profile may explicitly lack
opaque recovery: changed lexical grammars and dictionary-dependent opaque
bytes must not silently inherit the provenance of the native format.


### Bounded document I/O and the initial release target

The common profile API also provides direct-object and multi-root owning-tree
section operations. Each bounded read consumes exactly its caller-supplied byte
extent; direct-object reconstruction validates the extent before publishing
staged property assignments. Forests share the existing tree identity and
collection budgets across roots and the configured dictionaries across the
whole section. An empty forest is valid; a one-root forest is byte-identical
to ordinary tree output. Bare profiles retain their legacy body encodings.
Sectioned Binary identifies direct-object mode and its root class separately
from graph/tree mode. Native Text permissive loading retains its existing
recovery contracts; configured Binary and Wire permissive loading remain
unsupported rather than silently discarding data.

The owner chose 0.1.0, not 1.0.0, as the initial public release target. This
changes neither the agreed requirements nor the engineering qualification
standards. Product version and serialized format revision are independent.
Public release is not an implicit promise of stable ABI/API, production
maturity, or permanent support for experimental file-format revisions.

### Implementation clarification: default dictionary Binary opaque recovery

For the default revision-1 framed dictionary profile, opaque known-class
fields retain their exact framed payloads and owned, immutable document
provenance (original strings, class layouts and resource-name domain). New
strings append on export. Tree provenance belongs to the recovered root;
graph export must use the original `CObjectGraph` with its original identities
and node table, including otherwise unreachable opaque-only nodes. Reject
unsupported profiles, mixed provenance and missing retained fields rather than
reinterpreting opaque bytes. Typed interpretation and missing-class recovery
remain requirements, not implemented capabilities of this slice. See
[configured Binary](configured-binary.md#recovery-contract-and-remaining-work).

### Bounded dictionary Binary recovery (implementation clarification)

Known-class opaque values in a bounded forest share the same original
owning-tree dictionaries; attach the shared provenance to each returned root,
including roots with no opaque fields when another root captured one. Direct
objects use a distinct provenance kind and attach root provenance inside the
native reconstruction rollback transaction. Their opaque fields must have
standard reference-independent wire shapes; externally bound identities and
opaque object/reference shapes reject until a safe remapping contract exists.
Strict direct I/O continues to support explicitly bound object references.
These limitations are not approval to drop missing-class, typed recovery or
custom-component provenance requirements from the release scope.


## 2026-12-06 clarification: physical plans and asset versions

The consuming application chooses the physical serialization plan before
reading or writing a document. It remains fixed for that operation. A version
signifier is application data, ordinarily identifying alternate class/property
layouts and their translation modules. An application-registered callback
interprets the signifier and explicitly updates the active conversion context
before dependent classes are resolved. The library provides the notification
seams and transactional selection/reconstruction services, not automatic
version routing or game-specific translation policy. Portable declarations
are optional and do not imply embedded schemas in historical files. See
[the clarified physical-plan contract](stream-formats.md#physical-plan-versus-version-dependent-class-interpretation).

## 2026-12-07 clarification: composable serialization and negotiated Wire

The [serialization design](serialization-design-2026-12-07.md) records the
owner-approved distinctions between encoding, framing, informational
prerequisites, schema validation and protocol decision trees. It governs future
serialization work; existing static Wire codecs are not yet that protocol.
