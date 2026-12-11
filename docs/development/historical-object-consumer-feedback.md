# LO6RS consumer requirements addendum — historical object bodies and property composition

**Date:** 2026-12-10  
**Status:** Feasibility review requested; proposed requirements, not a release mandate  
**Baseline inspected:** LO6RS `5b630ff1` (consumer composition checkpoint)  
**Companion:** *LO6RS consumer requirements: composable codecs, derived metadata and retained representations* (R01–R11)

## Maintainer disposition — December 10, 2026

Accepted onto the development roadmap by the owner, not as new mandatory
release gates. The assessment below is preliminary source inspection against
`5fa857f9`, not compile-tested qualification. Reuse public APIs first and
record compile-tested examples and precise gaps before claiming support.

| Request | Preliminary disposition | Placement and remaining effort |
|---|---|---|
| R12 | Focused binary name/null dispatch for uniquely owned staging records, inline dispatch and graph foundations | Core; recursive owning reflected bindings, independent class references and graph-reference wire qualification remain open. |
| R13 | Partial composition: typed sequences, optional values, exact extents | Core; small–medium extension for named slots, explicit presence policy and reflected ownership. Catalog policies application-owned. |
| R14 | Focused implementation: `length_prefixed_terminated_string`, mixed scalar/string record fixture and direct exclusive contextual profile | Core string codec; existing public constant/Boolean/value APIs compose fixed signatures and wider physical enum ordinals. Recursive integration, authentic use and portable evidence remain open. |
| R15 | Default tagged dynamic triples and contextual registry foundations | Core extension; medium effort for explicit placement, name-only resolver and transactional grammar. No guessed unknown types. |
| R16 | Prepared typed recursive references in native staging layouts; direct contextual structural layouts and inline bodies exist in limited scopes | Core; reflected recursive owning fields and independent schema stamps remain. Schema stamps verify independently selected classes. |
| R17 | Contextual property views and metadata foundations | Core presentation/access contract or consumer adapter where sufficient; medium effort. No extra stored field. |
| R18 | Resource catalogs and retained handles exist | Core codec/resolution seam; small–medium extension. Catalog and unknown-name policies application-owned. |
| R19 | Record dependencies, bounded arrays and validators are foundations | Prefer existing composition and small–medium generic extensions; application supplies graph/geometry validation and regeneration rules. |

The subsequent [mixed representation checkpoint](mixed-representation-handoff.md)
adds the R14 codec and records compile-tested compositions. The
[binary object checkpoint](binary-object-handoff.md) adds R12's explicit
class-name/null discriminator, independently configured string encoding and
private exact factory bodies selected from approved contextual plans.
`CReflectedRecordLayout::asValue<T>()` still admits native plans only;
`asUniqueValue()` constructs an exact privately owned child and permits the
existing direct contextual field subset. It does not make ownership-bearing
reflected parent properties eligible. The remaining R12 work includes
recursive contextual owning fields, independent class references and graph
reference acceptance, whole-operation object/allocation limits and authentic
consumer integration.

The [recursive record checkpoint](recursive-record-handoff.md) qualifies
self-recursive and mutually recursive structural declarations, using a shared
bounded stream, retained prepared definitions and context propagation. It
eliminates the need to manually expand native staging layouts by nesting depth.
Reflected owning parent binding is still open; do not confuse grammar recursion
with object graph identity or incomplete application-specific wire knowledge.
The owner's December 10 clarification makes ZaxReadTest active independent
acceptance during library development. Drive generic fixes with actual
whole-asset failures in the separate consumer, not depth-specific game parsers.

Delivery order: after any CI repair, qualify R12/R14, then R13/R16 with R06
schema evidence and ownership transactions. Advance R15/R18 next and R19
with R05/R07; R17 can proceed in parallel once contextual access is sound.
Continue R01–R11 and the existing release work without duplication or silent
deferral. If ownership design blocks progress, qualify independent R14 or
R05–R07 increments while retaining the blocker.

Proposed integration milestone: a neutral synthetic historical-format acceptance
application or executable fixture alongside ALife and scene acceptance. Combine
multiple exclusive profiles, exact and nullable polymorphic bodies, named slots,
custom sections, dynamic fields, resource names, schema evidence and contextual
editor projections. Require independent golden bytes, unchanged round trips,
semantic edits with independent output validation, and transactional rejection.
This complements, not replaces, existing acceptance and authentic downstream
qualification. Do not add a release gate without separate owner approval.

The original consumer requirements and detailed acceptance criteria follow.

## 1. Purpose and boundaries

Recent consumer reverse-engineering work has exposed additional requirements for historical binary object serialization. The application has recovered ordered class descriptions and is attempting to deserialize complete nested object trees through public reflection and serialization facilities, rather than locate opaque sections by scanning for recognizable byte patterns. Preliminary consumer traversal evidence is not a LO6RS qualification result or a claim that complete resources have been read. The examples below are entirely synthetic and application-neutral. Do not copy private research, original registration blocks, historical class names or game data into the public library.

This addendum continues the numbering R01–R11. Existing APIs should be preferred wherever they already meet the contracts. The requested result is an idiomatic way to combine class definitions, historical compatibility descriptions, field codecs and custom physical layouts. The library should not implement a particular historical engine's algorithms or class hierarchy. Application-supplied policies determine wire names, versions, validation and presentation. Preserve the ordinary native reflection macros and default serialization behavior.

**Priorities:** P0 = immediate structural consumer need; P1 = important supporting capability; P2 = follow-on. Effort estimates are intentionally not commitments. Ask maintainers to classify each as already supported, composition of existing primitives, small extension, substantial extension, or better handled by an application adapter.

## 2. Reuse existing mechanisms first

The inspected baseline already has exact inline object descriptors (`object_type<T>()`, `CObjectType`, `CCodec<T,F>`), object edge and graph identity machinery, class registry and compatibility profiles, optional and collection record codecs, binary-inline body dispatch, dynamic property schema support, contextual bound fields and property views. Consult newer work before changing anything.

| Existing facility / file | Relevant foundation | Question to qualify |
|---|---|---|
| `serialization/inline_objects.hpp`, `binary_inline_dispatch.hpp` | Exact-type embedded objects, context-selected binary inline bodies | Can a nested body use the selected historical structural plan, with no class-name prefix, recursively? |
| `reflection/object_references.hpp`, `reference_codecs.hpp`, graph APIs | Object edges and identity/reference handling | Can an owning nullable polymorphic inline edge use a direct class-name discriminator without imposing graph identities? |
| `stream/record_values.hpp`, `collections.hpp`, `strings.hpp`, `record_layout.hpp` | Optional, fixed/dynamic sequence and string/framing facilities | Can each array element use its own configured field codec and optional item key, including nested bodies? |
| `serialization/dynamic_fields.hpp`, `reflection/dynamic_properties.hpp` | Dynamic bag, registered type schema, current ordered triples | Can an application choose placement, entry grammar and name-based type resolution without changing defaults? |
| `serialization/field_selection.hpp`, `record_layout.hpp`, `reflection/compatibility.hpp` | Effective contextual field selection and structural records | Can selected profiles exclusively govern recursive custom-body composition, checksums and editor views? |
| `property_view.hpp`, `reflection/property.hpp`, `metadata.hpp` | Reflected property views, read-only semantics, metadata | Can a writable nested leaf be projected without duplicating a persistent field? |
| List/catalog types and existing resource-reference facilities | Native list references and resolution | Can physical encodings resolve names and preserve unresolved evidence using explicit policies? |

The baseline's dynamic writer, for example, sorts keys and writes a sequence of three-element entries (key, type tag, value); the proposed alternative in R15 is not the same wire grammar. The existing exact inline object codec also has explicit constraints; do not treat a header/API name as proof that the desired composition already works. This review is source inspection only, not a new build or exhaustive API qualification.

## 3. Requested capabilities

### R12 — Distinct object-edge representations and constrained polymorphic inline dispatch (P0)

Support independent choices of physical object representation, rather than coupling ownership, type discrimination and identity into one encoding:

- Known exact embedded type: no wire class discriminator, body selected by property definition.
- Nullable owning polymorphic inline object: configured class-name string (empty sentinel means null), then the selected concrete class's own body. No mandatory graph identity or extra tag. The property defines required base class and optional default concrete type for creation/editor use, not an implicit replacement for a null in input.
- Class reference without object payload and graph/object-identity reference as separate descriptors, with explicit wire policies. Preserve the existing graph support; the consumer's particular nonnull legacy reference format remains unknown.

Resolve class names in the effective context, including allowed historical aliases. Check compatibility with the required base using reflection facilities rather than relying on RTTI. Bind body codecs recursively; do not use a checksum as a class discriminator. Distinguish unknown class, disallowed class, missing definition, malformed discriminator, invalid null and incompatible payload. For unframed unknown object bodies, do not guess a boundary or skip to recognizable bytes. Enforce configurable class-name size, total allocation, object count and nesting depth. The application must explicitly opt into any permissive opaque retention, with independently trustworthy framing.

**Neutral acceptance fixture:** `Owner` has an embedded `Settings`, a nullable pointer to `Strategy` (allowed subclasses `LinearStrategy` and `StepStrategy`), a class-reference field, and an ordinary sentinel scalar after them. A synthetic wire profile encodes exact bodies without class names, polymorphic pointers with uint32-length names and empty null, and class references with names but no bodies. Verify both variants, null, two nested levels, independent expected bytes, semantic edit, class/base mismatch, oversized name, truncation, depth exhaustion, unknown unframed object, and unchanged destination on error. Verify graph-reference behavior and default native format remain unchanged. Show how to express this with existing public facilities first.

### R13 — Per-element collection descriptions, optional serialized names and nullable slots (P0)

Permit a variable-length collection to compose an independently selected element codec, with a count codec or a dependent externally provided count. Each element may be scalar, resource name, exact embedded object, nullable polymorphic body, or a further collection. The array mechanism itself must not inject a class tag, identity or optional indicator into every element. Support a configured per-item name preceding the body when the physical representation requires it; name may come from a parallel list, associative key, contextual catalog or trusted application accessor. Preserve ordering, duplicates and absent positions according to the selected description rather than automatically normalizing into a sorted map or compact vector.

Support a one-byte presence flag preceding the body of a nullable position, with conditional name/body following only when present. This is distinct from an empty name standing for a null polymorphic pointer (R12). Allow a field-derived count to be the number of slots, not merely nonnull entries. Validate counts against actual extent, shape and resource limits before allocation. For named arrays define duplicate/unknown-key and name-to-index policies explicitly. Reuse R05 (derived metadata) and R07 (dependent streams) rather than inventing an independent record system.

**Acceptance:** A uint32 count and three positional slots (present named exact record, absent slot, present named exact record) followed by a sentinel. A separate collection has names drawn from a configured external catalog, with exact embedded bodies; another has nullable polymorphic elements. Test zero count, duplicate names under both allowed/rejected policies, invalid presence byte, missing name/body, count overflow, unknown key, nested failure, and exact unchanged order. Test length-prefixed names with required NUL as in R14. Provide an API example using ordinary reflected members, not a bespoke parser for every collection type.

### R14 — Independently configurable scalar and string wire conventions (P0; extends R05/R10)

A single object body may mix multiple encodings for the same semantic type. Support ordinary length-prefixed byte strings without a trailing NUL; a separately configured string with length excluding a mandatory trailing NUL; terminator-only strings where explicitly required; fixed signature bytes containing NUL; configured byte Boolean values and physical enum/flag widths independent of C++ storage. A known constant or terminator is physical metadata and not a redundant reflected member. Do not automatically treat arbitrary byte strings as UTF-8 or count code points instead of bytes. Let applications select validation of embedded NUL, encoding, character repertoire, maximum length, and bool/enum unknown value policies. Keep named special values and presentation labels independent of serialized enum ordinals. Use existing string, terminator and length codec facilities where possible.

**Acceptance:** A record has two equal semantic strings encoded differently (`u32(3) + abc` vs `u32(3) + abc + NUL`), a fixed signature with embedded NUL, one-byte Boolean and a separately configured integer enum. Independent golden bytes; reject missing/nonzero terminator, truncated length, excessive size, unsupported Boolean and enum value according to policy. A field immediately following each string must remain correctly aligned. Include an empty string, multibyte encoding counted as bytes, and a boundary-limit case. Do not alter the default string format.

### R15 — Context-selected dynamic property entry grammar and name-to-type resolution (P0/P1)

The default dynamic bag is not a universal wire format. Support an explicit plan for placement (including before inherited/own fields or in a custom body), count, ordering, name encoding, optional type discriminator and entry payload. In a name-only grammar, the effective contextual registry or a trusted application-supplied resolver maps a name to the authoritative property definition and codec; the reader must not invent type information or silently assume a default. Permit name+type-tag where the wire actually carries it. The application may supply an ordered registry, object-specific lookup, or other independently known metadata. Clarify how dynamically available fields interact with inherited definitions, historical aliases, contextual visibility and collision policy. Preserve duplicates/order only where the selected format's data model supports them; otherwise reject explicitly. Nonempty historical name-only entries have not yet been qualified in the consumer, so design the extension around synthetic cases and defer any historical type-lookup claims.

**Acceptance:** A synthetic base object begins with a count followed by `(name, value)` entries, with `scale` resolved as binary32 and `caption` as a configured string. The following fixed property must be read at the right offset. Exercise empty/nonempty bag, distinct contexts mapping the same name differently, unknown name without a frame, malformed value, duplicate collision, order preservation where permitted, and failed load rollback. Also exercise the existing default tagged triple grammar unchanged. Unknown bounded content may be retained only under an explicit policy and with sufficient framing.

### R16 — Composition of ordered reflected fields and class-specific custom bodies (P0; extends R08)

Provide an explicit, reusable class-body composition mechanism: prefix metadata, base-to-derived effective property traversal, application-defined custom sections, and any required interleaving or placement. A class-specific section can recursively contain known-type or polymorphic objects and arrays from R12–R13 on the same bounded stream, without a second top-level document wrapper, redundant class name, or mandatory external file lookup. Support fields that are physically present but not ordinary semantic properties (e.g. historical paths, derived metadata, framing or reserved bytes) and make their dependencies visible. Provide suitable public extension points for custom codecs where a description is not yet expressible; avoid requiring internal macros or a parallel parser. Let the application choose the exact placement of inherited/custom sections. No unconditional assumption that custom bodies are always last or inherited bodies always execute in a fixed order independent of format.

A selected historical class shim is an **exclusive replacement** for the ordinary class serialization and contextual editor description. Bind nested bodies to the effective description for that context, including historical aliases, field order, mapped/synthetic fields, validators and custom sections. No native-first trial, fallback to native on failure, or global mutation of the native class registry. If a structural record facility cannot currently bind a selected profile, identify the smallest extension. Reuse R06 for computed schema evidence; the inputs may be registered version, own field count and parent description. Validate against the expected class chosen independently by type/registry, not against a class selected by matching the stamp. Keep version of an object's wire envelope distinct from its registered class version and payload-format version.

**Acceptance:** One native reflected class has two historical descriptions: A with two registered fields and a custom named-slot array, B with an extra field and different prefix; one field uses a historical alias. Use synthetic recursively computed stamps from each description. Load/write both in their selected contexts; reject B in context A even if B equals native layout, and reject stamp collisions as a basis for dispatch. Nested objects must use the same context; native reflection and default serialization stay unchanged. Exercise unknown or unframed custom data, malformed nested slots, exact consumption and transactional publication. Prove that changing a registered field or custom payload can be independently re-read. Test context-aware editing and no implicit fallback. A sample custom grammar with an independently present extra string before slots must not lose it merely because it is not used by the application.

### R17 — Nested property projection and rich contextual editor metadata (P1)

Allow an editor description to expose a nested leaf under a convenient parent-level label, while maintaining the full nested object and its unchanged serialization. The projection must be a typed access path, not a duplicate member or separately persisted field. Preserve optional navigation to the complete object. Define behavior when the target path is missing/null, inaccessible or read-only; edits should run normal validation, notification and undo/redo on the canonical target. Respect context-effective historical field selection, aliases, constraints and labels. The projection should be discoverable through editor/reflection presentation services without pretending it is an extra stored field or altering schema stamps. It may be a consumer-supplied editor adapter if existing property views offer the necessary public access and write mechanisms.

Review metadata needed by ordinary consumer editors: grouped display paths independent of canonical member identifiers; help/description; units; suggested increments and ranges; default values; named special values that may be outside the ordinary numeric range; resource catalog selection; required base/default concrete class; distinctions among ordinary editable, hidden/noneditable, and read-only. A property can be populated by trusted deserialization while not user-editable. Distinguish hard validation from editor hints; a named sentinel outside an editor range must not be silently clamped. Do not prescribe a particular historical UI or require Qt/ncurses/ImGui dependencies in core.

**Acceptance:** `Emitter` embeds `Ramp` with start, end and speed. Editor presents a writable `Initial level` alias of `Ramp.start`, optionally expands the full ramp, and includes a grouped duration field with units, step and named sentinel outside normal range. Edit projected leaf, observe canonical value, undo/redo, validate range/sentinel, reject read-only/null target and ensure no new serialized field or class stamp change. Repeat using a selected historical profile whose exposed name/path differs from the native one. Test that trusted loading can populate a field omitted from user editing.

### R18 — Resource-name wire mapping and constrained references (P1; extends R09)

Allow a semantic resource handle/index/list entry to serialize through an application-selected name encoding, with a context-scoped resolver and catalog identity. Distinguish an absent handle, a literal empty name, a named default, missing catalog and unknown name; these are not interchangeable. When allowed, preserve unknown bounded names as retained evidence rather than silently substituting index zero. Keep name-based list references, class-name references, inline object pointers and graph identity references separate. Collections may compose the same resource-name codec element by element. A specific historical comma-separated name-list may be represented as a string or a separate opt-in transform with explicit splitting/escaping policy; do not introduce a special core type merely because one consumer uses commas.

**Acceptance:** Two catalogs contain the same name at different indices. Select one by context; serialize the name, load after indices are reordered, recover the intended resource. Test unknown/missing catalog, default versus null, duplicate names/aliases under explicit policy, retained name round trip and a semantic change. Test an array of names and prevent cross-catalog resolution. Use existing list/refcount mechanisms and public extension interfaces wherever sufficient.

### R19 — Checked aggregate records, repeated terminal values and index-graph validation (P1; extends R05/R07)

Support a constant/version/count header followed by a checked array of fixed-shape records, with physical metadata computed or verified without extra semantic members. A representation may carry a repeated terminal element (e.g. closed vertex list); allow the application to preserve it, or explicitly model it as derived with a defined validation and regeneration policy. Do not globally normalize closed polygons or silently remove duplicates. A second count/array may reference earlier objects by index, including self references and repeated edges; validate ranges and reciprocal adjacency after both arrays are available. Preserve index ordering, duplicate entries and self loops if the format permits them. Provide application-supplied cross-field and cross-record validation, including floating-point tolerances; no hardcoded navigation or geometry rules needed. This builds on R05/R07 and existing geometry/reflection and graph infrastructure, not a new graph engine.

**Acceptance:** A neutral `Polyline` record has fixed signature, byte version, uint32 count and pairs of little-endian floats. Verify exact bytes, repeated endpoint policy, empty array, overflow and truncation. A second fixture has indexed vertices with adjacency arrays and edge records containing endpoints and derived distances. Include self loops, invalid endpoint, inconsistent adjacency, optional tolerance validation and a semantic edit that updates dependent distances. No requirement for all graphs to have unique edges or for all stored distances to be recomputed in every format.

## 4. Suggested delivery order

| Increment | Requirements | First deliverable |
|---|---|---|
| A | R12, R14 | Public, recursively composable exact and nullable polymorphic body examples using configurable strings and bools |
| B | R13, R16 | Ordered reflected properties plus custom body/slot arrays under exclusive context descriptions; computed schema verification (R06) |
| C | R15, R18 | Contextual dynamic fields and resource-name codecs, with explicit unknown handling |
| D | R19 | Checked aggregate/indexed records with dependent validation |
| Parallel | R17 | Contextual nested-property editor projection and metadata feasibility, after effective field selection is sound |

Coordinate with the earlier R01–R11 plan rather than replacing it. The high-value milestone is a complete synthetic historical object fixture with nested exact and polymorphic objects, arrays of both, custom body composition and independent schema validation using only ordinary public APIs. Compression and transform work can continue independently. Do not wait on exact historical encoder heuristics or advanced UI for the binary-object reader milestone.

## 5. Shared engineering and qualification requirements

- Follow C++20, existing naming and reflection conventions, default no-required-third-party-dependencies objective, and project exception/RTTI configuration constraints. Inspect actual support rather than assuming current APIs meet every configuration. Use public extension points; no consumer `_NAMED_` internals.
- TDD, complete positive/error unit tests, neutral independent golden fixtures, semantic edit and independently parsed output. Exact round trip is necessary but not sufficient. Test bounds and integer overflow, nesting/aggregate budgets, malformed data, exact stream consumption and object-state rollback; document cursor behavior separately. No red commits; keep strict compiler/format/documentation checks and CI test budget.
- Preserve the default native formats and ordinary reflection semantics. All historical selection is application-controlled. Context-specific descriptions apply equally to read, write, validation and editor; do not auto-fallback. Do not conflate editor projection, serialization fields and native object ownership.
- Keep class names, original registration declarations, actual checksums/constants and raw assets in private research. Public tests should use invented neutral types and sample bytes. None of the generic requests relies on proprietary material.

## 6. Requested maintainer response

For each R12–R19: identify existing public APIs and show a small compile-tested composition where already supported; identify constraints, minimal additions, dependencies and test cases where not supported; recommend whether the feature belongs in core, an optional adapter or a consumer extension. Note overlapping R01–R11 work and avoid duplicated abstractions. Especially investigate R12, R13, R14 and R16 first: a small existing composition may eliminate much of the consumer's current hand-written binary traversal. If a design is inappropriate for LO6RS, explain which supported public extension point would permit the application to implement it safely instead.
