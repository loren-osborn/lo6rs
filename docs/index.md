# LO6RS documentation

LO6RS is an independent C++20 library for native-object reflection, composable semantic types, serialization, list-oriented resource management, editing and optional scripting. The repository is a development baseline, not a completed game engine or verified implementation of historical external file formats.

## Choose a reading path

You do not need to read the entire documentation set before using LO6RS.
Start with the smallest relevant path, then follow its cross-references.

| Goal | Read in this order |
|---|---|
| Evaluate the library | [Quick start](quickstart.md#start-with-a-native-object) → [architecture](architecture.md#mental-model) → [current status](status.md) |
| Integrate it into a C++ application | [Build and consumption](build.md) → [allocation](memory.md) → [metadata provider](metadata-contract.md) |
| Cast between native reflected objects | [Native object casts](native-object-casts.md) → [runtime classes](runtime-classes.md) |
| Define reflected properties | [Architecture](architecture.md#native-code-and-metadata) → [semantic types](semantic-types.md) |
| Choose or reflect a collection | [Lists and associative collections](collections.md) → [semantic types](semantic-types.md) |
| Manage named assets | [Resource quick start](quickstart.md#2-discover-retain-load-and-purge-a-resource) → [catalogs](catalogs.md) |
| Save or load objects or a world | [Choose a persistence strategy](persistence-guide.md) → [serialization](serialization.md) → [unknown recovery](unknown-recovery.md) if needed |
| Configure limits, policy or an asset environment | [Serialization options and operation context](serialization-options.md) |
| Choose a format by application mode or object class | [Named serialization modes](named-serialization.md) → [stream composition](stream-formats.md) |
| Define packed heterogeneous streams | [Packed records](packed-records.md) → [stream composition](stream-formats.md) |
| Define named nullable collection slots | [Named record slots](named-record-slots.md) → [owning reflected objects](record-layouts.md#bind-recursively-owned-reflected-objects) |
| Define a historical or custom encoding | [Advanced programming workflows](advanced-workflows.md) → [ordered record layouts](record-layouts.md) or [stream composition](stream-formats.md), depending on the physical contract |
| Build an editor or script host | [Editing](editor-scripting.md) → [scripting](scripting.md) → [runtime classes](runtime-classes.md) if defining classes at runtime |
| Resume development and assess release progress | [Current goals and roadmap](development/current-goals-and-roadmap.md) → [continuation prompt](development/continuation-prompt.md) → [release plan](release-plan.md) |
| Modify LO6RS itself | [Architecture](architecture.md) → [source layout](development/source-layout.md) → [testing](testing.md) and the relevant feature guide |

## Using the library today

| Guide | What you will learn |
|---|---|
| [Quick start](quickstart.md) | Three complete programs: first reflected object, virtual extension, lazy resource retention |
| [File-backed scene tool](scene-tool.md) | Integrated application example: lazy assets, graph identity, custom value editing and opaque preservation |
| [ALife user guide](../examples/alife/README.md) | Deterministic integration application, interactive editing and persistence |
| [Memory management](memory.md) | Required link-time provider, standard allocator adapters, startup/teardown, diagnostics and allocation boundaries |
| [Build and consumption](build.md) | GNU Make launcher, CMake options, direct-source consumption, allocation boundaries, installed headers, compiler configurations |
| [Architecture and reflection](architecture.md) | Native metadata, declaration macros, types, lists, registration, ownership |
| [Consumer metadata contract](metadata-contract.md) | Early linked schema, required/optional typed class/property attributes, validation and inspection |
| [Live descriptor self-reflection](self-reflection.md) | Authoritative class/property/type/method/parameter objects, exact numeric bounds, metaclasses and checked casts |
| [Portable runtime-class declarations](schema-definitions.md) | Export, authorize and install semantic class records; compiled independent-context example |
| [Semantic types and defaults](semantic-types.md) | Preset values, named method parameters, enumeration and bitfield descriptors |
| [Legacy geometry compatibility](legacy-geometry.md) | Historical complete documents and structural value bodies reconstructed into reflected geometry |
| [Lists and associative collections](collections.md) | Common polymorphic lists/maps, fixed/variable storage, native containers and compiled property examples |
| [Resource catalogs](catalogs.md) | Static/dynamic lists, immutable names, retention, loading, dependencies, purge, discovery |
| [Native invocation and ILCPL integration](ilcpl-integration.md) | Separate native signatures, overloads, ownership and semantic types |
| [Choose a persistence strategy](persistence-guide.md) | Decision guide: topology, physical encoding, mode, historical class description and reader knowledge |
| [Serialization](serialization.md) | Stream formats, object graphs, compatibility profiles, unknown data, custom codecs |
| [Named serialization modes](named-serialization.md) | Application-owned registries, root/direct-object virtual selection, bounded reads and lifetime |
| [Advanced programming workflows](advanced-workflows.md) | Physical specification, recursive/owning values, effective schemas, preservation, transactions and qualification paths |
| [Ordered positional record layouts](record-layouts.md) | Trusted native layouts, dependent lengths/counts, optional and nested value composition; direct reflected scalar, compound and explicit inline/owning bindings |
| [Packed heterogeneous records](packed-records.md) | Bounded bit ranges, explicit alignment, contextual/dependent fields, numeric variants and EOF streams |
| [Named and nullable record slots](named-record-slots.md) | Independently configured name, presence and body codecs; ordered reflected owning pairs, duplicate policy and rollback |
| [Bounded byte transformations](byte-transforms.md) | Reversible pipelines, optional DEFLATE, planar arrays, inclusive lengths, checksums and indexed regions |
| [Stream format composition](stream-formats.md) | Default and portable document profiles, boundary contracts, Text syntax, graph envelopes, reusable encodings, dictionaries and sections |
| [Preparing and storing physical profiles](physical-profile-guide.md) | Bootstrap declarations, typed component parameters, validated plans and an exact-byte example |
| [Composed Binary](configured-binary.md) | Dictionary-based default document profile and positional compatibility profiles |
| [Unknown recovery](unknown-recovery.md) | Read-scoped graph/tree/direct-object shared definitions, missing metadata, population inference, typed promotion and byte-preserving edits |
| [Runtime-owned values](runtime-values.md) | Independent native value lifetime, alignment, validation, copy/assignment and allocation contract |
| [Canonical fallback values](fallback-values.md) | Four storage alternatives, exact semantic descriptors, localization-safe literals and recovered-value editing |
| [Graph editing](editor-scripting.md) | Backend-independent session, overrides, navigation, grouped edits, generic data |
| [Localization](localization.md) | Source/context keys, language selection, extraction and provenance |
| [Optional scripting](scripting.md) | Engine-neutral Session, Duktape, Node/V8 and Lua, limitations and safe use |
| [Late-bound reflected classes](runtime-classes.md) | On-demand registration, authoritative runtime property layouts and native bridge; current boundaries |

## Developing LO6RS

| Document | Authority and purpose |
|---|---|
| [Current status](status.md) | What exists, how it was verified, limitations and experimental surfaces |
| [Pre-alpha evolution policy](development/pre-alpha-policy.md) and [migration note](pre-alpha-migration.md) | Source changes, qualification of historical formats, and current mechanical replacements |
| [Documentation and comprehensibility review](development/documentation-review.md) | Active feature-development pause; review criteria and initial findings |
| [Current continuation handoff](development/continuation-handoff.md) | Historical checkpoint context; follow the active review and continuation prompt for the next task |
| [Serialization design (2026-12-07)](serialization-design-2026-12-07.md) | Encoding, framing, reader knowledge, schemas, negotiated Wire and replay; agreed direction, not current implementation |
| [Agreed design decisions](design-decisions-2026-11-25.md) | Normative requirements, including the 2026-11-27 customizable-format, unknown-data, runtime-class and consumer metadata revisions; not a usage guide |
| [Merge-friendly format and ALife migration](text-format-revision.md) | Implemented default-format revision, illustrative syntax, staged TDD and isolated legacy migration |
| [Roadmap](roadmap.md) | Requirements-to-code/test traceability, remaining obligations, blockers, open questions and deferred work |
| [Stable-release plan and design review](release-plan.md) | Proposed release gates, verification criteria and short owner-review batches |
| [Testing and contributing](testing.md) | TDD process, durable behavioral tests, build contracts and inventory parity |
| [Continuous integration](ci.md) | GitHub Actions compiler matrix, strict SDK profiles, formatting and reference verification |
| [Performance notes](performance.md) | Collector implementation notes, benchmark commands and workload limitations |
| [Historical status snapshots](status-history.md) | Archived implementation milestones; statements of current capability are historical |
| [Verification history](verification-history.md) | Historical checkpoint evidence; older behavior and test counts are not current guarantees |
| [Shared C++ coding standard](development/coding-style.md) | Identifier conventions, portability and staged migration |
| [C++ naming conventions](development/naming-conventions.md) | Shared conventions, historical identifier mappings and qualification status |
| [Source layout](development/source-layout.md) | Where subsystem contracts, adapters, tests and examples live |
| [ALife developer guide](../examples/alife/DEVELOPMENT.md) | Persistent model, source map, build and verification boundaries |
| [Reconstruction policy study](development/reconstruction-policy-study.md) | First-encounter construction, explicit tree IDs, ownership and compatibility decisions |
| [Checkpoint 18 design review](development/design-review-checkpoint-18.md) | Historical baseline findings and architecture improvement priorities |
| [Cognitive clarity closeout](development/understandability-completion.md) | Final scope, review dispositions, source metrics and outstanding qualification |
| [API reference](reference.md) | Source-linked contracts, Doxygen XML-to-Markdown generation and optional local HTML |
| [Understandability pass](development/understandability-pass-2026-11-29.md) | Historical baseline and first tooling checkpoint |
| [Understandability continuation](development/understandability-progress.md) | Verified increments, remaining tasks and source-size measurements |

When a requirement conflicts with an existing implementation, the design document governs future changes; the current usage guides must still describe actual behavior. Update the status and roadmap with implementation changes. Do not turn a proposed feature into a usage example until it exists and has appropriate verification.

See the [documentation audit](documentation-audit-2026-11-28.md) for the file-by-file review and outstanding design obligations.

## Research (non-normative)

[Research and experiments](research/README.md) contain non-normative investigations of general library capabilities. They do not change the agreed design or roadmap.

## Public header map

Use `<lo6rs/lo6rs.hpp>` for the common core or the narrow header for the capability you need.

| Header in `include/lo6rs/` | Entry points / responsibility |
|---|---|
| `memory.hpp` | Link-time allocation provider declarations, default macro, standard allocator, managed string, PMR resource and ownership adapters |
| `event.hpp` | Reflected `CEvent` base for serializable application events |
| `event_listener.hpp` | Lightweight native `CEventListener` contract inherited by `CObject` |
| `bitfield.hpp` | Named packed fields over integral native storage |
| `reflection/`, `reflection.hpp` | [Native reflection contracts and implementation map](architecture.md#reflection-implementation-map): `CObject`, `CClassInfo`, `CType`, `CProperty`, `CMethod`, descriptors and declaration macros; umbrella include |
| `formats/`, `formats.hpp` | [Native format infrastructure](stream-formats.md#native-format-infrastructure): `CCodec`, `CSerializationOptions`, `CContext`, format policies, I/O and registry |
| `serialization/`, `serialization.hpp` | [Reflected value and object serialization, recovery and transactions](serialization.md#reflected-serialization-implementation-map); umbrella include |
| `physical_profiles.hpp` | [Portable component identities and reflected physical profile declarations](stream-formats.md#portable-physical-profile-declarations) |
| `stream/`, `stream_components.hpp` | [Reusable codec families, framing and session services](stream-formats.md#component-source-locations); umbrella include |
| `stream/record_values.hpp`, `stream/record_blob.hpp`, `stream/record_layout.hpp`, `stream/record_locals.hpp`, `serialization/record_layout.hpp` | [Ordered structural layout layer](record-layouts.md): value composition, ordered native and reflected value, inline and owning bindings, derived metadata, dependent extents and bounded record execution |
| `color.hpp` | [Reflected RGBA color](semantic-types.md#reflected-color-and-application-defined-representations) with application-overridable class policy and a transitional array descriptor |
| `configured_stream.hpp` | Common compiled document profiles |
| `serialization/modes.hpp` | [Named mode registry and virtual dispatch](named-serialization.md) |
| `binary/`, `configured_binary.hpp` | [Dictionary Binary implementation](configured-binary.md#implementation-map); composed profile and header codec |
| `graph/`, `tree/`, `graph.hpp`, `tree.hpp` | [Graph and tree reconstruction](serialization.md#graph-and-tree-implementation-map), explicit strict/permissive loading and bounded forests |
| `runtime_class.hpp` | `CRuntimeDefinedClass`, `CRuntimeDefined<Base>`, `CRuntimeDefinedObject`, ordinary runtime property layouts |
| `runtime_value.hpp` | `CRuntimeValue`, descriptor-directed native storage and lifetime |
| `fallback_value.hpp` | `CFallbackValue`, canonical recovered-value storage and native views |
| `unknown_definitions.hpp` | `CUnknownClass`, `CUnknownPropertySet`, `CUnknownProperty` recovery evidence |
| `lists/`, `lists.hpp`, `static_enum.hpp` | [Ordinary list and registry implementations](catalogs.md#ordinary-lists-and-registry-views), compile-time enum labels |
| `resources/`, `catalogs.hpp` | [Resource catalog implementation map](catalogs.md#resource-catalogs): stable identities, loading, retention, cycle collection, and managed setters |
| `filesystem_catalog.hpp` | Opt-in directory discovery helper |
| `virtual_filesystem.hpp` | SDK-independent virtual discovery and lazy stream loaders |
| `physfs.hpp` | Optional PhysicsFS archive overlay adapter |
| `localization.hpp` | `CLocalizedString`, `CLanguagePack`, extraction catalog, `CResourceOrigin` |
| `editor/`, `editor.hpp` | [Native editing implementation map](editor-scripting.md#editor-implementation-map): sessions, history, overrides, backend contracts and stream commands |
| `metadata_contract.hpp` | Consumer schema, metadata values, mandatory provider declaration and explicit empty macro |
| `metadata.hpp` | Opt-in read-only reflected metadata snapshot |
| `self_reflection.hpp` | Opt-in live descriptor metaclasses and checked descriptor casts |
| `text_schema_configuration.hpp` | Reflected data-only Text schema envelope revision and reader policy selection |
| `schema_definitions.hpp` | Portable reflected declarations, typed schema-codec registry and transactional context installation |
| `scripting/`, `scripting.hpp` | [Engine-neutral values, bindings, conversions and Session](scripting.md#engine-neutral-implementation-map) |
| `duktape.hpp`, `node.hpp`, `lua.hpp` | Optional scripting engines |
| `backends/` | Optional UI adapter declarations |

The public headers and compiled examples are the signature-level reference while the API is evolving. The guides explain the lifecycle, required preconditions, error behavior and intended uses. No stable binary ABI or exhaustive generated reference is claimed.
