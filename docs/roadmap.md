# Development direction and requirements traceability

This is a planning document, not an API guide. The [agreed design specification](design-decisions-2026-11-25.md) governs requirements; [current status](status.md) records available capabilities and verification. Do not interpret an item below as a commitment to an implementation algorithm or timeline. Evidence references identify representative source and test files, not proof of exhaustive coverage.

## 1. Agreed scope and evidence

| Requirement (design section) | Current evidence | Remaining obligation or limitation |
|---|---|---|
| §1: ordinary collections distinct from named catalogs; shared/weak ownership | `lists.hpp`, `reflection.hpp`, `catalogs.hpp`; `tests/smart_objects.cpp`, `resource_collections.cpp`, `static_enum.cpp` | Copyable reflected members are the intended baseline (§14); arbitrary noncopyable snapshots are out of current scope. General shared-pointer cycles are not collected by LO6RS. |
| §2: static/dynamic catalogs, immutable names, stable in-run indices, ordered iteration, class catalog | `catalogs.hpp`, `lists.hpp`, `filesystem_catalog.hpp`; `tests/catalogs.cpp`, `class_catalog.cpp`, `resource_identity.cpp`, `filesystem_catalog.cpp` | Both name domains revalidated at publication (`tests/name_validation.cpp`); deleted-name reuse policy undecided; application-supplied archive/virtual discovery is supported through explicit registration, not a built-in archive reader. |
| §3: counts separate from residency; explicit purge, checked deletion/null | `catalogs.hpp`; `tests/catalog_loading.cpp`, `catalog_candidates.cpp`, `catalog_retention.cpp`, `contracts/catalog.cpp` | Preserve independent loading and cleanup of failed payloads; do not reintroduce coordinated rollback. |
| §4: typed integer references, callback and common setter | `catalogs.hpp`; `tests/resource_properties.cpp`, `resource_collections.cpp`, `contracts/catalog.cpp` | Native edits outside managed/reflected paths are not automatically observed; owner-aware declarations and explicit audits are available. |
| §5: dependency DAG and explicit intra-list cycle collection | `catalogs.hpp`; `tests/catalog_graph.cpp`, `reflected_catalog.cpp`, `sparse_cycles.cpp`, `catalog_mutations.cpp`, `build_contracts/` | Preserve exact edge visitor contract; benchmark changes if optimizing. No requirement for a particular collector or acyclic-only mode. |
| §6: startup backend injection and five-tier override resolution | `editor.hpp`, `src/{ncurses,qt,imgui}.cpp`; `tests/editor_overrides.cpp`, `editor_transactions.cpp`, `editor_navigation.cpp`, `editor_collections.cpp`, `build_contracts/editor_formats.cpp` | Verify actual Qt/ImGui SDKs and extend controls where representative application needs justify it. Full graph deletion/native side-effect transactions are not established. |
| §7: paired format codecs, per-class profiles, graph identity, unknown data and typed placeholders | `formats.hpp`, `serialization.hpp`, `graph.hpp`; `tests/compatibility.cpp`, `unknown.cpp`, `unknown_classes.cpp`, `unknown_inference.cpp`, `address_identity.cpp`, `graph_mutations.cpp`, `build_contracts/` | Best-effort graph rollback continues after a throwing restoration (`tests/graph_rollback.cpp`); current unknown-base inference is per identity, not per class. Outstanding: shared class-qualified unknown property definitions, class-wide fixed-point narrowing, population inference/promotion, original-byte preservation within capable formats, structured soft errors and later authoritative reconstruction. Historical format fixtures, custom-codec inference and cross-format fidelity remain limited. |
| §8: extensible wire codecs | `formats.hpp`; `tests/formats.cpp`, `build_contracts/` | Codec mechanism present; actual network protocol and synchronization deferred. |
| §9: authoritative runtime classes and optional scripting | `scripting.hpp`, `duktape.hpp`, `src/duktape.cpp`; `tests/scripting.cpp`, `duktape.cpp`, `contracts/presentation.cpp` | Native bridge remains experimental; generic-field CRUD, read-only binding, session-local conversion pairs, synchronous typed callables and optional Duktape named-global calls are implemented. Append-only runtime class registration and on-demand graph reconstruction work with compiled bridge members ([guide](runtime-classes.md)). Separate authoritative runtime-class/object family, runtime-owned typed slots, consumer metadata validation, script-class registration, dispatch and persistence remain outstanding. Do not select an engine for the core. |
| §10: localization key, startup pack, separate origins and invariant saves | `localization.hpp`, `filesystem_catalog.hpp`; `tests/localization.cpp`, `filesystem_catalog.cpp`, `contracts/presentation.cpp` | Application selects language and resources for extraction; no automatic archive traversal or concurrent pack updates. |
| §11–12: C++20, toolkit-neutral core, MIT, TDD and acceptance tests | `Makefile`, `CMakeLists.txt`, `LICENSE`, `tests/source_consumer/`, `tests/make_launcher/`, [testing guide](testing.md) | Additional platform and actual SDK verification; link-selected provider, stateless string and PMR adapters implemented (`memory.hpp`, `tests/memory/`), with allocator-aware string and PMR-vector codecs, localization storage, provider-backed reflection/catalog names and preserved opaque text; remaining ordinary storage and temporary strings, arbitrary non-PMR stateful-allocator policies, native type-erased allocations and unsupported SDK hooks must not be mistaken for provider coverage; no real-time/thread-safe guarantee. |

### §13: Semantic defaults and packed descriptors

Implemented in `reflection.hpp`, `bitfield.hpp`, `editor.hpp`, `scripting.hpp`
and the optional Duktape adapter. Named parameter defaults are independent of
validated semantic defaults; legacy method registration generates required
argument names. `CEnumeratedType` also supports integral storage, and
`CBitfieldType` supports Boolean/signed/unsigned/enum fields with readable
structured and compact integral persistence. See [semantic types](semantic-types.md),
`tests/semantic_defaults.cpp`, `tests/duktape.cpp`, and ALife's status property.
Remaining: context-dependent defaults where needed, broader native default
construction, dynamic classes, and specialized GUI controls. Arbitrary
noncopyable member defaults are a documented limitation, not a completion gate.

### §14: POD-like native objects and property presentation

| Requirement | Current evidence / next obligation |
|---|---|
| Purpose-built, normally default/copy-constructible and copy-assignable CObjects | `reflection.hpp` preserves lifetime identity during native assignment; ALife checks its concrete classes and exercises assignment of resource-bearing objects, prototypes and graph roots. No equality comparison or deep cloning requirement. |
| Registered private members | Existing typed macro access permits intentional access; add explicit regression coverage as needed. |
| Normal / non-editable / hidden properties | Implemented in `CProperty`, shared editor enforcement and presentation tests. SDK-specific controls still require verification. |
| Composite property editor | Implemented explicit class-level registry, ordered participating fields, optional custom control and transaction-based editing. ALife position demonstrates hidden fields. |
| Optional derived enumeration label | Implemented deterministic ASCII-derived label in `Name`; explicit labels and collision checks preserved. |

### §15: Consumer-defined metadata (new requirement)

Current `CClassInfo`/`CProperty` descriptors and `metadata::Snapshot` provide a foundation, but do not implement an application-defined required/optional metadata contract. Implement one mandatory linked contract provider (explicit empty contract supported) available before native registration, not deferred validation at library initialization. Reuse `CType`; enforce complete authoritative definitions before publication, including late registrations. Keep inferred metadata provisional and diagnose absent requirements as soft errors. No prescribed application metadata vocabulary or automatic file persistence. Tests should cover separate translation units, pre-main lifetime, provider linkage, required/optional and invalid values, rollback of rejected publication and inferred versus authoritative definitions. See [design §15](design-decisions-2026-11-25.md#15-consumer-defined-class-and-property-metadata-2026-11-27).

## 2. Priorities for continued development

Work within the agreed contract before extending it. These are suggested priorities rather than a newly accepted feature list:

1. **Metadata, undefined data recovery and runtime-defined classes (current focus).** The first native slice registers a missing reflected class on demand during graph loading, tested across independent processes and all codecs. The next milestones are:
   - Establish the early linked consumer metadata contract and validation at native/runtime registration (§15). Start with independent multi-TU positive/negative tests and an explicit empty provider for existing applications; preserve the allocator pattern and avoid static-initialization-order dependencies.
   - Introduce shared class-qualified unknown definitions and class-wide native parent narrowing (§7). Use hand-authored graphs in which different instances impose progressively stronger native base requirements; preserve existing typed placeholder build contracts and identity.
   - Establish shared runtime property storage as needed, lossless opaque field capture and population-based inference/promotion. Drive the boundary with multiple instances, contradictory late samples, missing fields, same-format byte preservation and edited/undoable promoted values. A test-only framed binary codec is sufficient for the first opaque binary contract; no changes to positional Binary/Wire solely to force unsupported inference.
   - Implement the separate authoritative `CRuntimeDefinedClass`/`CRuntimeDefinedObject` family (§9), explicit layouts, defaults, construction, copy/assignment, validation, editing and independent-process persistence. Reuse lower-level machinery, not an inferred/defined mode switch.
   - Connect optional script definitions and explicitly extensible native virtual dispatch. Demonstrate native and script behavior implementations in ALife; also demonstrate missing definitions as recoverable soft errors and reread with the authoritative definition available.

   These slices may be interleaved where a test establishes a shared storage dependency. No JavaScript engine is required for the metadata, recovery or native runtime-layout tests. See [runtime classes](runtime-classes.md) for the existing experimental API and [design §15 acceptance obligations](design-decisions-2026-11-25.md#acceptance-obligations-for-the-revised-design) for the detailed red-test inventory.
2. **Property presentation and composite editing.** Initial §14 policies, explicit class-level controls, ALife X/Y composite and derived enum labels implemented. Extend specialized widgets based on application needs and actual SDK tests.
3. **Representative real application.** Exercise resource discovery, nested custom value types, ordinary shared objects, unknown fields/classes, specialized editing and persistence together. Existing `examples/catalog.cpp` and `examples/graph.cpp` are small executable acceptance examples. The new [file-backed scene tool](scene-tool.md) (`examples/scene.cpp`, `tests/scene/acceptance.cmake`) exercises these facilities together across independent process invocations, including unknown-class editing and asset index changes. The [ALife example](../example/alife/README.md) (`example/alife/`) adds an evolving population, seeded heterogeneous level assets, inline level trees, self-contained address32 DAG checkpoints and deterministic cross-process replay through all three codecs. It demonstrates ordinary native gameplay, named retaining wall/living prototypes with typed dependencies, independent instance state, paused coordinate-selected reflected editing, independent gameplay seeds, metadata snapshots, a synthetic compatibility profile, context-aware language packs and separate extraction, dynamic prototype retirement, composite position editing, custom native cell bookmarks, and optional allocation-provider profiling. A substantial graphical application with actual asset decoding remains outstanding. Extend through concrete failing behavioral tests. In particular, exercise embedded-object identity only for a real stable-address use case; expand engine-neutral callable support toward runtime classes and native dispatch only with explicit storage and lifetime contracts. Bounded mutation smoke, Clang fuzz target and GCC coverage instrumentation/reporting are available; expand campaigns and full regression runs alongside feature work.
4. **Historical file compatibility.** Obtain representative, lawfully accessible files and relevant format documentation or independently inspect permitted parser implementations. Establish fixtures for names, version profiles, identity tokens, unknown properties and round trips before declaring any format compatible. The current Text/Binary/Wire codecs are only illustrative. Do not replace them with guessed historical grammar.
5. **Verification on actual target toolchains.** Maintain matching full configurations in Release and Debug; exercise Qt and ImGui with real SDKs, extend the verified native Apple Clang Debug baseline to other configurations, and exercise MSVC/Windows and native 32-bit builds. Investigate failures, not just test counts. Document the platform-specific adapters and commands after verification.
6. **Correctness-driven extension.** Test native value composition, ownership and editor lifetime edge cases as use cases arise. Preserve exact unknown-field spans in capable formats and explicitly reject unframed unknown data; distinguish this from whole-document or cross-format fidelity. Keep custom format selection, native member access, and the independent resource-retention model intact.

## 3. External blockers and completion criteria

| Blocker | What is needed to remove it | Evidence of completion |
|---|---|---|
| Historical Velocity compatibility | Representative historical files, verified format knowledge and permission where necessary | Golden reads and meaningful re-exports against real fixtures; clearly state which versions/types are supported. |
| Qt / ImGui | Installed development SDKs and a usable host/event-loop environment | Compile/link adapter with actual SDK; pass integration tests and test relevant editing interactions. |
| Windows and 32-bit (native macOS Debug now verified) | Access to corresponding toolchains and execution environments | Build and run actual platform inventories; report missing tests and ABI issues rather than extrapolating from Linux. |

See [current status](status.md) for the revision and scope of the latest full optimized Linux runs. Measured code coverage remains **verification work**, not a blocked architectural feature; GCC instrumentation and report tooling are available. Sanitizer and mutation tests do not establish security of arbitrary untrusted files or scripts.

## 4. Unresolved semantics — ask only when they matter

| Question | Current behavior / boundary |
|---|---|
| May a deleted resource name be reused? | Currently yes, with a new index; an old saved name can resolve to the new resource. Never recycle the old slot within an execution. This policy remains undecided. |
| Unicode normalization / case folding | Default resource order is bytewise lexical by human name; lookup uses exact keys in the chosen naming domain. No locale/normalization policy has been established. |
| Composite editor registration | Initial class-level control declares participating properties, allows hidden fields and rejects non-editable ones. More elaborate presentation and override ordering can be driven by real backends. |
| General object deletion in editors | Ordinary list removal releases that list's ownership. Broader deletion across reference graphs or rewriting other owners is not specified. |
| Opaque data across codecs and schema versions | Currently requires the originating compatible format/schema. Structural generic values do not by themselves identify native type semantics or hidden references. Cross-format conversion is undecided. |
| Inferred schema scope and recovery | Prefer per-read provisional definitions; how to reconcile later files, rank equally plausible candidates, or replace already published objects is not finalized. Rereading preserved data with a valid authoritative definition is required. |
| Consumer metadata options | Required/optional typed keys and early enforcement are agreed. Optional defaults, inheritance/overrides, extension-key policy, metadata persistence, exact provider API and internal descriptor exemption policy need implementation-driven decisions. |
| Runtime class lifecycle | Generic slot layout and custom-type lifecycle, script function lifetime, class redefinition/unloading and reentrancy remain open; no runtime synthesis of arbitrary native vtables. |
| Final copyright notice and dependency licenses | MIT is present with provisional attribution `LO6RS contributors`; final attribution and third-party compatibility audit remain publication tasks. |

## 5. Deferred, optional and rejected directions

- **Deferred by agreement:** long-term script-engine selection, arbitrary native-class/vtable generation (not a requirement), class unloading/hot replacement policy, networking synchronization, replication and mapping negotiation; live metadata self-reflection; concurrent resource access and real-time audio handoff. Authoritative runtime-defined classes and explicitly extensible native-to-script dispatch are active roadmap items, not deferred indefinitely. Synchronous callables and explicit host trampolines already exist; full runtime classes do not.
- **Out of current scope:** arbitrary noncopyable reflected member values, generic exclusive-ownership undo, and universal C++ reflection. Preserve support for noncopyable resource payloads. Revisit only when justified by an application.
- **Optional implementation techniques:** file-local string tables for resource names, optimized cycle candidate tracking or adaptive sparse/dense collectors, further filesystem/archive helpers, richer specialized UI controls. They are not independent acceptance requirements unless a use case establishes one.
- **Rejected as current requirements:** persistent resource index manifests, in-place resource renaming, automatic loading on retaining an index, automatic eviction on release, partially initialized resource shells, coordinated rollback of successful prerequisite loads, and a canonical production network protocol at this stage. Actual recursive dereference during initialization is rejected; circular retaining references remain supported.

## 6. Keeping this document current

For each behavior change, update the relevant usage guide, status and this map as necessary, and add regression tests that protect the agreed contract rather than internal structures. Record new architectural decisions in the design specification with their scope and preserve prior commits. An experimental implementation belongs in current status only with its limitations and verification level. See [testing.md](testing.md) for the test policy and [verification-history.md](verification-history.md) for earlier evidence.
