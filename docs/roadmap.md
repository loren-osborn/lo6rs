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
| §7: paired format codecs, per-class profiles, graph identity, unknown data and typed placeholders | `formats.hpp`, `serialization.hpp`, `graph.hpp`; `tests/compatibility.cpp`, `unknown.cpp`, `unknown_classes.cpp`, `unknown_inference.cpp`, `address_identity.cpp`, `graph_mutations.cpp`, `build_contracts/` | Best-effort graph rollback continues after a throwing restoration (`tests/graph_rollback.cpp`); historical format fixtures; document and test limits of opaque data conversion, layout fidelity, custom-codec type inference and native snapshot capabilities. |
| §8: extensible wire codecs | `formats.hpp`; `tests/formats.cpp`, `build_contracts/` | Codec mechanism present; actual network protocol and synchronization deferred. |
| §9: optional scripting; future script classes | `scripting.hpp`, `duktape.hpp`, `src/duktape.cpp`; `tests/scripting.cpp`, `duktape.cpp`, `contracts/presentation.cpp` | Native bridge remains experimental; generic-field CRUD, read-only binding and session-local conversion pairs are implemented. Synchronous typed callable boundary and optional Duktape named-global calls implemented. Native append-only runtime class registration and on-demand graph reconstruction now exercised with compiled bridge members ([guide](runtime-classes.md)); runtime-owned typed slots, script-class registration, dispatch, persistence and more general marshaling remain outstanding. Do not select an engine for the core. |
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

## 2. Priorities for continued development

Work within the agreed contract before extending it. These are suggested priorities rather than a newly accepted feature list:

1. **Runtime-defined classes (current focus).** The first native slice registers a missing reflected class on demand during graph loading, tested across independent processes and all codecs. Next establish typed runtime-owned property storage, semantic initialization, assignment and rollback; then connect the optional scripting adapter and explicitly registered virtual dispatch. See [runtime classes](runtime-classes.md).
2. **Property presentation and composite editing.** Initial §14 policies, explicit class-level controls, ALife X/Y composite and derived enum labels implemented. Extend specialized widgets based on application needs and actual SDK tests.
3. **Representative real application.** Exercise resource discovery, nested custom value types, ordinary shared objects, unknown fields/classes, specialized editing and persistence together. Existing `examples/catalog.cpp` and `examples/graph.cpp` are small executable acceptance examples. The new [file-backed scene tool](scene-tool.md) (`examples/scene.cpp`, `tests/scene/acceptance.cmake`) exercises these facilities together across independent process invocations, including unknown-class editing and asset index changes. The [ALife example](../example/alife/README.md) (`example/alife/`) adds an evolving population, seeded heterogeneous level assets, inline level trees, self-contained address32 DAG checkpoints and deterministic cross-process replay through all three codecs. It demonstrates ordinary native gameplay, named retaining wall/living prototypes with typed dependencies, independent instance state, paused coordinate-selected reflected editing, independent gameplay seeds, metadata snapshots, a synthetic compatibility profile, context-aware language packs and separate extraction, dynamic prototype retirement, composite position editing, custom native cell bookmarks, and optional allocation-provider profiling. A substantial graphical application with actual asset decoding remains outstanding. Extend through concrete failing behavioral tests. In particular, exercise embedded-object identity only for a real stable-address use case; expand engine-neutral callable support toward runtime classes and native dispatch only with explicit storage and lifetime contracts. Bounded mutation smoke, Clang fuzz target and GCC coverage instrumentation/reporting are available; expand campaigns and full regression runs alongside feature work.
4. **Historical file compatibility.** Obtain representative, lawfully accessible files and relevant format documentation or independently inspect permitted parser implementations. Establish fixtures for names, version profiles, identity tokens, unknown properties and round trips before declaring any format compatible. The current Text/Binary/Wire codecs are only illustrative. Do not replace them with guessed historical grammar.
5. **Verification on actual target toolchains.** Maintain matching full configurations in Release and Debug; exercise Qt and ImGui with real SDKs, extend the verified native Apple Clang Debug baseline to other configurations, and exercise MSVC/Windows and native 32-bit builds. Investigate failures, not just test counts. Document the platform-specific adapters and commands after verification.
6. **Correctness-driven extension.** Test native value composition, ownership and editor lifetime edge cases as use cases arise. Improve opaque preservation only to the fidelity a format and its schema can support. Keep custom format selection, native member access, and the independent resource-retention model intact.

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
| Final copyright notice and dependency licenses | MIT is present with provisional attribution `LO6RS contributors`; final attribution and third-party compatibility audit remain publication tasks. |

## 5. Deferred, optional and rejected directions

- **Deferred by agreement:** automatic runtime script-defined classes, automatic native-to-script virtual dispatch and script-engine selection (synchronous callables and explicit host trampolines now supported); networking synchronization, replication and mapping negotiation; live metadata self-reflection; concurrent resource access and real-time audio handoff. Keep the existing architecture extensible but do not claim these are available.
- **Out of current scope:** arbitrary noncopyable reflected member values, generic exclusive-ownership undo, and universal C++ reflection. Preserve support for noncopyable resource payloads. Revisit only when justified by an application.
- **Optional implementation techniques:** file-local string tables for resource names, optimized cycle candidate tracking or adaptive sparse/dense collectors, further filesystem/archive helpers, richer specialized UI controls. They are not independent acceptance requirements unless a use case establishes one.
- **Rejected as current requirements:** persistent resource index manifests, in-place resource renaming, automatic loading on retaining an index, automatic eviction on release, partially initialized resource shells, coordinated rollback of successful prerequisite loads, and a canonical production network protocol at this stage. Actual recursive dereference during initialization is rejected; circular retaining references remain supported.

## 6. Keeping this document current

For each behavior change, update the relevant usage guide, status and this map as necessary, and add regression tests that protect the agreed contract rather than internal structures. Record new architectural decisions in the design specification with their scope and preserve prior commits. An experimental implementation belongs in current status only with its limitations and verification level. See [testing.md](testing.md) for the test policy and [verification-history.md](verification-history.md) for earlier evidence.
