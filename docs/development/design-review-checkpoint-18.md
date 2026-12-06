# LO6RS — Design review for readability and clarity

> Historical record: native identifiers in older examples and quoted findings refer to the source revision being discussed. For current C++ spellings, see the [shared coding standard](coding-style.md) and current API guides. Persistent file and script names are unchanged by the C++ naming migration.

Reviewed revision: `c1c6a50ffddf103c3400bddde82fc64135cdc9bf` (cognitive optimization checkpoint 18).

This is an architectural/source review, not a new implementation checkpoint, a performance benchmark, a security audit, or a release qualification. It focuses on what an experienced C++ developer must know to understand, use, and safely extend LO6RS. Recommendations below preserve the intended C++20 header-only core, optional engines, existing formats, extensibility, recovery evidence, and ownership contracts. No production source or Git history was modified. Source paths refer to this exact revision; proposed interfaces are conceptual, not existing APIs.

## Contents

1. [Overall assessment](#overall-assessment)
2. [What should be preserved](#what-should-be-preserved)
3. [Findings by subsystem](#findings-by-subsystem)
4. [Proposed implementation sequence](#proposed-implementation-sequence)
5. [Decisions for the owner](#decisions-for-the-owner)
6. [Evidence and limitations](#evidence-and-limitations)

## Overall assessment

LO6RS has a coherent central model: native objects and values retain ordinary C++ storage, immutable semantic type descriptors describe their operations, class/property/method descriptors describe the application schema, and serialization, inspection, editing, scripting and resources consume that information. The distinction between class identity, object identity, resource identity and value representation is important and correct. The library's breadth is not itself the problem.

The restructuring has substantially improved physical navigation. The reviewed C/C++ inventory (include, src, tests, examples and benchmarks) contains 465 files, median 89 physical lines, 62 files above 200 lines, and none above 500. The largest is ALife's integrated replay test at 454 lines. These are descriptive measurements, not a measure of semantic complexity. Two telling counterexamples: `Format` has 50 function-pointer members in 106 lines, and `CType` has 60 virtual declarations including its destructor in 249 lines. Small interfaces can still impose a high cognitive load.

The largest remaining design problem is the number of independent concepts represented through the same interfaces. A contributor can locate the relevant file much more easily than before, but still needs to know too much about surrounding policy and state to change that file confidently. Persistence is the clearest example. The next pass should reduce this conceptual coupling rather than optimize a line-count statistic.

The library is best taught and organized around four layers: (1) native storage and semantic descriptions; (2) object relationships, resource identity and lifetime; (3) document interpretation and reconstruction; (4) tools and integration that operate through those descriptions. This is a conceptual layering, not a claim that all current header dependencies already follow it.

## What should be preserved

- Native `CObject` subclasses with actual C++ members and native methods. No mandatory property wrappers, generated source compiler, engine, GUI toolkit or external database.
- A semantic `CType` independent of the member descriptor. Two native integers can legitimately have different bounds, defaults and purposes.
- Immutable published definitions with parent-before-child construction, plus authoritative runtime classes that use compiled native bridges. Preserve native ABI constraints and the single-source virtual-method declaration machinery.
- Distinct catalog retention and loaded-payload lifetime. Retaining a named index without loading is a useful and intentional contract. Preserve owner-mediated setters and explicit purging.
- The shared object encounter and pointer-edge services already extracted from graph/tree operations. Preserve the distinction between a native object's address, its document token, and the returned ownership of a reconstructed population.
- Exact opaque evidence and class-qualified inference in permissive reconstruction. Never make unproved guesses look like authoritative properties or silently normalize unknown bytes.
- Transactional mutation separate from optional editor history. The new discard-history option is a good model of removing coupling without removing functionality.
- Engine-independent script values and sessions, shared JavaScript protocol semantics, and separate engine-specific stack/handle/lifetime mechanics. Lua need not mimic JavaScript.
- Explicit extension contracts, especially paired hooks, bounded data, and exactly-once continuation checks. `detail/checked_continuation.hpp` is a particularly useful example of small, intelligible validation logic.
- Independent tests of actual consumer configurations, byte fixtures, allocation failures, and integrated deterministic ALife replay. Do not weaken these to make a new abstraction easier to implement.

## Findings by subsystem

### 1. High priority — separate operation options, document state and cursor location

**Evidence:** `include/lo6rs/formats/context.hpp`, `Context` (line 52 onward); `serialization/field_selection.hpp`, `field_context`; `detail/reconstruction_context.hpp`; `graph/read.hpp`; `tree/read_session.hpp`.

`Context` simultaneously contains limits, schema/profile selections, recovery policy, identity encoding, three identity maps, class authorization and loading callbacks, unknown-property candidate and metadata callbacks, internal traversal callbacks, current field location, and borrowed pointers to format sessions. `nested()` copies the entire value and decrements depth. Other code explicitly avoids context copies when hooks do not need them. Independent document entry points reject preexisting internal identity/traversal state. These are real clues that the public options and the in-progress operation are conceptually different things.

Recommended direction: keep the public `Context` compatibility surface initially; normalize it at document entry into immutable options, a scoped document session (identity maps, reconstruction/format services and recovery state), and small per-value location/depth data. A hook must know which parts it may read or customize and which are borrowed. Do not turn existing value copies into implicit shared mutable state without examining consumers, especially `format_state`, explicit external bindings and nested context customizations. No new singleton or thread-local session is needed. The aim is a clear lifetime model, not replacing a bag of fields with a bag of nested fields.

Acceptance: existing custom codecs and parameter/collection/field hooks still work, direct external binding retains constness and owner checks, nested copies preserve documented behavior, invalid reentry is rejected, exceptions cannot leave dangling services, and existing graph/tree/forest bytes and recovery proofs match. Measure allocation effects rather than assume improved performance.

### 2. High priority — make format composition a single coherent mental model

**Evidence:** `formats/descriptor.hpp` (`Format`); `formats/factory.hpp`; `formats/sessions.hpp`; `binary/configuration.hpp`; `configured_stream.hpp`; `serialization/object_read.hpp`.

There are legitimate extension layers but too many ways to express overlapping concerns. `Format` exposes approximately 50 callback slots; there are template codec specializations, virtual stream component services, `StreamConfiguration`, `BinaryConfiguration`, compiled plans, and special-case dispatch for Text and Binary. The factory already checks paired hooks, and the compiled configurations already validate several incompatible combinations. These checks are valuable but dispersed. A reader needs to know when a configured component supersedes an existing grammar hook, and what happens if both are supplied.

Also, `format<Binary>()` means the existing packed codec while `default_stream_binary()` means the dictionary-based compiled document profile. Both are valid and must remain distinct; the naming is confusing for a new user.

Recommended direction: converge on one *normalized, validated representation plan* for ordinary document execution, even if legacy entry points and custom compile-time codecs keep their present API. Organize its capabilities by semantic value encoding, field framing, collection framing, object header/constructor/body, graph envelope/identity, and opaque evidence. Keep the existing type-erased facade until consumers can migrate safely. For each capability, specify precedence, paired requirements, lifetime, and incompatible combinations; reject invalid configurations before touching I/O or invoking constructors. Prefer explicit compatibility-profile names in guides and examples. Do not invent another extensibility framework above the existing `stream/` components.

Acceptance: existing built-ins, packed/versioned Binary, dictionary Binary, synthetic custom envelopes, custom values, field payload continuations, nonseekable streams, section dependencies and external names all preserve their exact contracts. Add a table-driven capability/precedence matrix and negative compilation/configuration tests. Do not claim arbitrary combinations are supported simply because the component types exist.

### 3. High priority — complete separation of topology, identities, reconstruction order and ownership

**Evidence:** `detail/object_traversal.hpp`, `ObjectWriteTraversal`; `reflection/reference_codecs.hpp`; `graph/read.hpp`; `tree/read_session.hpp`; `graph/object_graph.hpp`; `docs/development/reconstruction-policy-study.md`.

The pointer codecs now correctly hand native relationship kinds to a common reconstruction service. `ObjectWriteTraversal` already tracks addresses and definition claims. However its identity allocator still prohibits tree identities, and graph/tree reconstruction scheduling is still representation-specific. The existing tree API returns an owning root and rejects non-null weak/raw edges; the graph API retains all separately allocated nodes through `ObjectGraph`. The existing inline graph reader also accepts forward references and performs whole-directory class authorization before native construction. These are not inherent differences between mathematical trees and graphs.

Recommended direction: define independently (a) repeat policy, (b) whether a definition has a wire identity and how it is encoded, (c) when definitions appear and are constructed, and (d) who retains the reconstructed population after success. The common first-encounter algorithm is construct → register owning handle → populate → return; repeated encounters then either emit/resolve a reference or reject. Preserve the staged algorithm where a physical table, forward references, preflight or opaque inference requires it. Do not force the current Text reader into one-pass mode and do not introduce forward-reference promises in historical formats that never require them. Support general ID-bearing trees through the same identity service only when a concrete format requires it; existing contextual header hooks already demonstrate ordinal-bearing trees.

Ownership must not be silently changed. A weak-first graph encounter is valid while the population is retained. A tree whose only relationship to a child is weak or borrowed is not root-owned; it would need a retained population return contract. Strong reachability from returned roots matters if the population is discarded; a positive reference count alone is insufficient, especially for cycles. The existing root-owned tree behavior remains safe and useful.

Acceptance: shared, weak and borrowed first encounters; self and backward references; forward-reference rejection or acceptance according to the selected format; tree repeated identity errors; identity-bearing trees; unknown-class discovery; stable lossless re-export of opaque references; cleanup after late failed construction/population. Preserve whole-directory authorization for existing staged reads.

### 4. High priority — publication must actually be immutable

**Evidence:** `reflection/class_info.hpp` around `set_factory` (line 134), `set_generated_bridges`, `require_unpublished`, `create`; `reflection/registry.hpp`, `register_runtime_class`.

Most mutators enforce the publication boundary. `set_factory<C>()` does not. A compiled probe retained a mutable alias before moving a descriptor into `register_runtime_class`, verified its original factory, then invoked `set_factory<Other>()`. The descriptor still reported `is_published() == true`, while `create()` returned an object with the wrong descriptor. Output: `published=1, returned expected descriptor=0`. Ordinary consumers receiving the const descriptor cannot accidentally call this method; this is nevertheless a genuine invariant hole, not just a naming criticism.

Recommended direction: first add a red regression for post-publication mutation, then enforce the same guard used by other mutators. Audit the remaining public mutators for the invariant. Evaluate whether the lower-level factory setter should be builder-only and whether direct creation should validate the result consistently with independent reconstruction factories. The latter may affect custom factories and should be separately characterized. Do not silently impose new constraints on valid native or parameterized construction.

Longer term, make the distinction between building and using a class explicit. `metadata_sealed_` currently serves as the publication state, despite the broader meaning. A clearer name and grouped builder operations would help, without necessarily requiring two descriptor classes or new allocation/indirection. A const published descriptor and a validated builder path are enough for most consumers.

Acceptance: native, runtime and internal registrations; parent-before-child; duplicate/required metadata rejection; failed publication and retry; stable descriptor/property/method identities; no successful post-publication factory replacement. Preserve trusted custom bridges.

### 5. High priority — make `CType` capability families legible

**Evidence:** `reflection/type.hpp`, `CType`; `reflection/native_type.hpp`, `NativeType<T>`; `property_view.hpp`; `scripting/detail/value_conversion.hpp`.

`CType` is the correct unifying concept, but the current virtual surface covers core native layout, equality, validation, boxing, defaults, allocation lifetimes, stream I/O, resource visitation, numeric bounds, enum choices, bitfields, collections, associative maps, object references and list references. Some optional methods return null/empty, others throw `logic_error`. `TypeKind` and optional operations are used together. A custom type author cannot easily tell which operations are mandatory, which are meaningful for a particular type family, and what constitutes a valid combination.

Do not remove `CType`, use native RTTI as the semantic type, or replace every operation with a subclass/dynamic cast. Start with named capability groups and explicit capability contracts, documentation and centralized helpers; e.g. native storage/lifetime, boxed values, persistence, structural inspection and family-specific operations. The groups need not be new objects. Introduce narrow capability views only where a real consumer benefits. Prefer a clear extension contract and compatibility wrappers over a wholesale virtual hierarchy rewrite. `NativeType<T>` should continue providing normal storage operations and codec dispatch; specialized types supply their semantic differences.

Acceptance: primitive/custom type, enum, bitfield, optional, sequence, map, image, geometry, raw/shared/weak pointer, embedded native object, retaining resource index, and runtime-owned storage examples with positive and unsupported-capability cases. Preserve all configured-format compile-time validation, PMR copies and default/restore distinctions.

### 6. Medium/high priority — explicitly distinguish native, dynamic, recovered and runtime-defined state

**Evidence:** `reflection/object.hpp`; `reflection/dynamic_properties.hpp`; `formats/opaque.hpp`; `unknown_definitions.hpp`; `serialization/population.hpp`; `serialization/recovery_candidates.hpp`; `serialization/generic_values.hpp`; `property_view.hpp`.

Four property origins are materially different: native compiled members, authoritative runtime-class slots, title-mode dynamic properties, and opaque/recovered instance evidence. The common reflected property view is good; it should unify inspection and validated editing without pretending that all four have native writable addresses. Terms such as generic property, unknown property, promoted property, runtime property, dynamic property and `CUnknownClass` are easily conflated. `CUnknownClass` is not an authoritative `CClassInfo`, and a native recovery placeholder is not the inferred class definition itself.

Recommended direction: provide a single authoritative glossary and a property-origin matrix, then trace the common recovery pipeline in code: capture → collect across population → infer compatible native base → probe candidates without owning graph/resource side effects → prove complete equivalence → expose typed view while retaining original evidence. Keep strict/permissive APIs separate as the owner already decided. In the normalized operation state, strict loading should not need to carry or accidentally enable inference-specific callbacks; implement this incrementally while preserving generic compatibility entry points. Use explicit policies for candidate ranking and original-byte retention. Do not silently implement automatic cross-document reconciliation or lossy promotion.

Acceptance: exact opaque bytes and layout, unknown class narrowing, missing metadata accounting, whole-population candidate rejection, embedded values, typed edit re-encoding, resource/graph provenance, authoritative reread, strict refusal, allocation and mutation rollback. Preserve fail-closed behavior for unqualified formats.

### 7. Medium priority — consolidate mutation contracts, not all transactions

**Evidence:** `serialization/object_read.hpp`, `read_object_checked`; `graph/read.hpp`, initial property snapshots and rollback; `editor/detail/change.hpp`; `editor/detail/history.hpp`; `reflection/native_type.hpp`.

The editor now correctly separates retained history from immediate rollback. Other mutation paths still contain different snapshot/validation/commit/restore machinery. Some duplication is essential: graph reconstruction must break new owning cycles, a direct-object read must restore prior data after a late validation failure, and editor replay must capture the current target value before applying old/new snapshots. A native callback can perform external side effects no generic rollback can undo.

Recommended direction: name the common protocol (stage, validate, capture current state, apply, restore on failure) and factor only identical pieces, such as a native-property snapshot/restore primitive and a consistent failure diagnostic. Keep population rollback and editor batch replay distinct. Reuse `ReflectedPropertyView` for validated access where it truly describes the same state, not to bypass specialized resource setter semantics. Consider replacing `Change`'s untyped before/after pairing with clearer internal constructors or target-specific snapshot types if it reduces invalid combinations without an abstraction explosion.

Acceptance: preserve reverse/appropriate restore order, external prior edits, resource counts, history lifetime, grouped edits, malformed late input, callback failure, allocation failure and graph cycles. Document rollback failure as distinct from ordinary validation rejection. No generic global revision system.

### 8. Medium priority — finish the already-decided resource naming transition

**Evidence:** `resources/detail/name_directory.hpp`; `resources/basic_list.hpp`; `resources/index_codec.hpp`; `lists/base.hpp`; `resources/index.hpp`; `docs/release-plan.md`, R02.

The conceptual resource model is simple: a canonical asset name identifies a stable slot; the retaining index is execution-local; the payload is optionally resident and exclusively owned by the catalog. The implementation still supports a programmatic alias domain and `find_id(name, bool human)` in the common list abstraction. `find_canonical_id` and `legacy_resource_name_domain` coexist. Ordinary resource names differ from class, method, property and enum dual names. This is a documented transitional compatibility burden, not an unresolved question about the basic identity model.

Recommended direction: promote one-name resource registration and canonical lookup as the primary API. Name the legacy domain explicitly in new code, keep the old bool overload for compatibility, and isolate old aliases in migration support rather than ordinary catalog operations when historical compatibility permits. Do not remove dual names from ordinary reflection or enum lists. Keep same-name reinstatement and never reuse a slot for a different name. Distinguish null index from tombstone/refcount sentinel in explanations. A simple state/lifetime diagram is more useful here than splitting `BasicResourceList` merely because it is 389 lines.

The nonassignable `ResourceIndex` is an intentional owner-mediated mutation boundary; do not make it ordinary assignable simply for vector convenience. Preserve existing allocator-aware collection restoration and portability fixes. Consider helper APIs with explicit nullable/required policy names rather than changing template arguments globally.

Acceptance: canonical and legacy name round trips, tombstone reinstatement, no index reuse, deterministic ordering, retain/copy/move/release without loading, callback rejection, load/purge failure, same-list cycles and dependency ordering.

### 9. Medium priority — make lifetime and ownership a uniform teaching contract

**Evidence:** `reflection/object_view.hpp`; `reflection/reference_codecs.hpp`; `graph/object_graph.hpp`; `resources/borrow.hpp`; `resources/index.hpp`; `scripting/detail/object_bindings.hpp`; `memory.hpp`.

The existing handle distinctions are sound. `ObjectView` borrows and detects expiry (not a concurrent lifetime lock); `ObjectGraph` owns a reference to each reconstructed node; shared and weak pointers carry different ownership; `ResourceBorrow` retains a catalog entry for the scoped payload access; resource indices retain names without loading. `memory::share` preserves native deletion when adopting a unique object and uses the linked provider for the shared control block. These mechanisms should not be collapsed into one smart-pointer abstraction.

Recommended direction: provide a concise ownership contract for each boundary: what is owned, what is borrowed, what keeps the target alive, what invalidates it, and whether dereferencing loads or mutates state. Separate object identity from membership of an application's graph (ALife already tests this). Make raw-returning and scoped-borrowing resource APIs obvious in examples. Keep the header-level `memory` provider lifetime contract and make non-provider allocations explicit where required by standard types. Avoid claiming general thread safety or GC.

### 10. Medium priority — simplify script declaration and callable teaching boundaries

**Evidence:** `script_class_declarations.hpp`; `scripting/session.hpp`; `detail/runtime_class_impl.hpp`; `reflection/method.hpp`; `src/script/javascript_bridge.hpp`.

Engine independence is a strength. The remaining cognitive issue is positional declaration arrays (`fields[2]`, `property[3]`, etc.) mixed with authorization, type construction and publication. Similar signature/default checks exist for native methods, runtime methods and arbitrary script callables, but their supported argument passing differs.

Recommended direction: retain the language-neutral array protocol for compatibility; internally parse it into named declaration records before authorization/building, or introduce small named parsing helpers where sufficient. Keep declaration semantics and engine-specific syntax separate. Audit signature/default validation for truly common rules, with explicit policies for reference arguments and receiver constness. Do not reduce reference functionality to the intersection of scripting engines. The previously extracted JavaScript bridge is already the right level of reuse. Do not build a common engine ABI over Duktape stacks, Node handles and Lua userdata.

Acceptance: existing wire declarations, invalid record lengths, unknown type/base, default values, method override policy, inherited runtime definitions, trusted authorization, retained callable state, expiry, engine-free dispatch and cross-language ALife replay.

### 11. Medium priority — keep generated virtual bridges powerful but teach them in two layers

**Evidence:** `reflection/macros.hpp`; `reflection/bridge_contract.hpp`; `detail/runtime_class_impl.hpp`; `docs/runtime-classes.md`.

The scoped X-macro avoids duplicating declarations for registration, unknown fallback and runtime dispatch, and the `required`/`fallback_allowed` policy is more readable than a generic Boolean. A row necessarily contains several parts of a C++ virtual signature. The complexity is justified by the native ABI contract; hiding it in a code generator would change the library's usage and introduce build tooling. Header-visible inherited contracts are necessary for cross-TU composition.

Recommended direction: keep the simple reflected class path the default teaching path. Give each field of the method-list row a clear purpose and a minimal inherited-override example. Clearly separate unknown fallback from optional runtime fallback and exceptional custom/no-bridge contracts. Internals such as `GeneratedMethodContract`, native bridge factory types and internal descriptors should not be needed for ordinary class declarations. Make `runtime_class.hpp` a useful public navigation boundary for the authoritative class implementation; currently it simply includes `reflection.hpp`, and the main definitions are in `detail/runtime_class_impl.hpp` via the macros. Improve discoverability and include boundaries without creating ODR or registration-order problems.

Acceptance: ordinary no-method class, pure and concrete virtual fallback, inherited contract across TUs, required override rejection, unsupported signatures, custom symbols, no-bridge opt-outs, installed/source consumer tests and existing macros unchanged.

### 12. Medium priority — do not confuse metadata inspection with metadata self-modification

**Evidence:** `metadata_contract.hpp`; `metadata.hpp`, `Snapshot`, `Node`; `reflection/registry.hpp`.

The library already exposes a read-only reflected snapshot of metadata and lists, including types, choices, references and recovered evidence. This is a good pragmatic alternative to making `CClassInfo` and `CProperty` themselves ordinary mutable `CObject` instances. Full self-reflection could introduce bootstrap dependencies, mutable registry exposure and descriptor publication cycles. `metadata.hpp` currently brings in the editor for its inspection integration, and includes an eagerly registered internal node; merely moving includes has already been observed to alter enumeration order during earlier restructuring.

Recommended direction: if metadata inspection needs improvement, separate projection/snapshot construction from editor-specific presentation and add typed inspection queries as needed. Keep descriptor publication immutable. Explicitly distinguish registration dependency order from presentation sorting and persistent identities. A deterministic presentation-only view could be useful, but do not silently change existing enumeration or serialization ordering. Revisit full self-reflection only if a concrete requirement cannot be met by read-only projection.

Acceptance: snapshots of native/runtime/inferred definitions and lists, metadata schema validation and missing required evidence, read-only inspection, provider startup/teardown, registry lookup and old metadata output behavior. Do not infer general thread-safe registration or class unloading.

### 13. Medium priority — clarify dependency directions and public entry points

**Evidence:** umbrella headers `lo6rs.hpp`, `reflection.hpp`, `runtime_class.hpp`, `serialization.hpp`, `configured_stream.hpp`; `formats/registry.hpp`, `FullySerializable`; `reflection/native_type.hpp`; `metadata_contract.hpp`.

A developer should be able to locate and include a public concept without learning its entire transitive dependency graph. Most large headers now have focused implementations, but some names are misleading: `Name` lives in `metadata_contract.hpp`; `runtime_class.hpp` is a facade over reflection; `configured_stream.hpp` contains stream and document-level compiled interfaces. Not every broad include is a flaw: the consumer-wide format inventory must be visible where native codec instantiations are formed. The static format completeness check is an intentional contract.

Recommended direction: maintain familiar public facade paths; document which headers are public API, extension contracts or private implementation, and provide a dependency-direction map. Move broadly shared vocabulary to focused leaf headers only when it actually removes a dependency. Give document configuration/execution its own discoverable implementation boundary if useful. Keep the existing umbrella includes as compatibility shims. Avoid a global rename or a project-wide PIMPL conversion. Preserve C++20 header-only operation and target-wide format inventory consistency.

Acceptance: header-alone and repeated inclusion, narrow native consumers, installed/source consumers, custom format inventory and negative codec tests. A local change should not accidentally require a scripting or UI SDK.

### 14. Medium priority — improve diagnostic and failure contracts

**Evidence:** `formats/contracts.hpp`, `serialization::Error`; `reflection/class_info.hpp`; `resources/index.hpp`; `detail/checked_continuation.hpp`; `editor/detail/change.hpp`.

Exception categories are often sensible (invalid argument, out of range, serialization error, logic error), but errors from deep codecs can lack document/class/field/element context. A user writing an extension should know whether a failure means malformed external data, invalid application policy, unsupported capability, stale object/lifetime or rollback failure. The library already has a field context for certain contextual hooks; this is a natural source of useful diagnostics, not a reason to allocate a complete path during every successful primitive operation.

Recommended direction: document the failure taxonomy and add contextual error information at important semantic boundaries, preserving exception types and nested causes where possible. Avoid catching all exceptions as malformed input or swallowing `bad_alloc`. Preserve the no-throw resource setter result and explicit throwing wrapper. No wholesale exception-framework rewrite. Make the paired-hook and exact-once continuation contracts prominent in custom-format documentation.

Acceptance: malformed data reports useful class/field/identity context, unqualified format configurations fail before I/O, provider failures remain distinguishable, expired/read-only object errors remain clear, failed rollback is not reported as successful restoration. Existing tests that rely on stable diagnostic substrings should keep passing unless changed deliberately.

### 15. Medium priority — organize the remaining guides around contracts and practical journeys

**Evidence:** `docs/architecture.md`, `docs/index.md`, `docs/status.md`, `docs/serialization.md`, `docs/configured-binary.md`, `docs/stream-formats.md`, `docs/unknown-recovery.md`, `docs/catalogs.md`, `docs/editor-scripting.md`, `docs/scripting.md`, `docs/reference.md`.

Checkpoint 18 has improved onboarding substantially, but a sophisticated user still needs to cross several documents to learn the extension contract for a format or the limits of recovery. The generated reference pipeline is useful but the first actual Doxygen-generated Markdown output has not been verified in the recorded environment.

Recommended direction: document a small set of worked end-to-end changes and trace each into its focused implementation and tests: introduce a semantic value type; add a catalog/prototype dependency; add a physical format component; implement a historical class/profile adapter; recover and edit an unknown property; expose a native method to a trusted runtime class. Each guide should start with the smallest relevant example, say what the caller owns, list invalid configurations, and link to exact tests. Keep executable docs as the source of truth. Generated Markdown should document public declarations and source links, not expose all internal helpers as equally supported public API. Inspect actual generator output and avoid declaring complete reference coverage before it exists.

## Proposed implementation sequence

| Order | Work | Completion evidence |
|---|---|---|
| 1 | Repair publication guard; introduce concise invariant and lifetime glossary | Reproduced regression becomes green; published descriptor tests pass |
| 2 | Separate persistence options, internal session and field/depth location incrementally | Existing external binding/custom-hook tests and byte fixtures unchanged; no dangling state |
| 3 | Normalize format capabilities and precedence; align names in docs | Capability matrix and early validation tests; legacy and configured format outputs unchanged |
| 4 | Revisit topology/identity/ownership scheduling with owner choices and concrete format | Distinct policy tests, no loss of forward-reference/preflight/recovery behavior |
| 5 | Clarify `CType` capability families and type-extension examples | Focused custom type tests and existing semantic/PMR tests pass |
| 6 | Complete strict/permissive boundaries and recovery vocabulary, then shared mutation primitives where justified | Opaque byte proofs, typed edit and rollback regression suites pass |
| 7 | Finish resource-name transition and script declaration readability, metadata presentation boundaries | Canonical and migration tests; all real-engine suites and integration replay |
| 8 | Documentation, header-cohesion review, generated reference and qualification | Executable guides, inspected generated Markdown, full Debug/Release and SDK/platform evidence |

Documentation is part of each phase, not a final rewrite. Keep independently reviewable commits with TDD for correctness changes, exact byte witnesses and consumer builds. Preserve the existing project scope; do not spend time reducing every remaining file to 200 lines. Review each oversized file for cohesion as part of substantive work. A 389-line resource state machine or 454-line integrated test may be the clearest representation of its responsibility.

## Decisions for the owner

These are decisions where a design change could alter a contract; do not re-open decisions R01–R04 already resolved in the release plan.

1. **First-encounter construction:** preserve the existing staged reader's forward-reference and whole-directory authorization guarantees for current formats. For a historical first-encounter grammar, explicitly permit per-definition authorization and reject forward references. Recommendation: opt-in capability, not a replacement for current Text reading. Select when there is a concrete format contract to implement.
2. **Returned ownership:** keep the existing root-owned tree and population-owned graph APIs. If a use case needs a tree with a borrowed-only target, provide an explicitly population-retaining alternative rather than changing ordinary tree semantics. Decide independently whether a future caller can release the population after validated strong reachability.
3. **Recovery proof and ranking:** keep existing conservative evidence guarantees and do not infer a reference/resource semantic type from opaque bytes alone. When choosing between multiple losslessly proved candidate interpretations, and when considering cross-read provisional schema reconciliation, agree on precedence and identity policy rather than treating an implementation order as a spec.
4. **Resource compatibility:** canonical single-name identity and same-name slot reinstatement were already agreed. Decide only the duration and placement of transitional alias support and migration API compatibility, not the identity rule itself.
5. **API transition policy:** choose how long compatibility facades for low-level `Format` and `Context` extensions remain once a normalized interface is available. Recommendation: preserve old APIs initially and migrate documented examples first; do not unnecessarily destabilize the pre-release user base.

## Evidence and limitations

Source review used the actual checkpoint 18 working tree and its current architecture/status/source-layout and release documents. The C/C++ source size inventory was measured from the working tree. The public class factory invariant was reproduced by a standalone Clang C++20 program linked with the project's default allocator and empty metadata provider. It used an isolated runtime class descriptor, retained a mutable pointer before ownership transfer, verified the initial factory, invoked the public setter after publication, and inspected the class descriptor of the result. No other new test or full regression run is claimed here. This was a source/design review, not line-by-line proof of correctness or all combinations of formats, adapters and platforms. Existing checkpoint evidence remains valid for its recorded configurations only. No public contract, persisted format, or repository history was altered.
