# Research: NuVelocity reflection and persistence compatibility survey

> Historical record: native identifiers in older examples and quoted findings refer to the source revision being discussed. For current C++ spellings, see the [shared coding standard](../development/coding-style.md) and current API guides. Persistent file and script names are unchanged by the C++ naming migration.

**Date:** 2026-11-27 (Pacific). **LO6RS comparison base:** `0aee08b` (release gates and incremental design review), including `b00fb53` (write-time graph identity) and `c93f7e1` (polymorphic persistence). **Status:** static research, not accepted development direction. No external source code imported or modified.

## Purpose and provenance

The owner believes NuVelocity's reimplementation is informed more directly by reverse engineering game executables and assets than our initial abstract design. Consequently, its implemented capabilities are important evidence of requirements that a future Velocity consumer may need. The expectation is capability coverage for its property vocabulary (including image data), not cloning its classes, SDL dependencies, unsafe memory behavior or historical syntax into LO6RS's core. This survey is not proof that every NuVelocity feature came from original executables, or that it faithfully implements every original feature. Historical behavior needs title-specific fixtures, independent evidence and owner review. For example, the bitmap font header explicitly labels one property an extension, and other headers have disabled title-specific registrations and unresolved TODOs.

Source: [NuVelocity/NuVelocity](https://github.com/NuVelocity/NuVelocity), public `master` files read via web on the date above. The source checkout and commit API were inaccessible from this environment, so no exact upstream SHA was verified; cited paths and line ranges are approximate **zero-based** locations in the retrieved raw source, not immutable permalinks. Re-pin when a clone is available. This is a targeted static inspection of the property model, serializer, sample asset classes, build inventory and asset export; it is not a full runtime audit, executable reverse engineering, or verification against original title data. The separate FRS42/FreeRS42 project and any separate editor are not audited here. NuVelocity was not built. Some source files (including Image.h and ParticleType.h) could not be retrieved, so their details are not inferred from filenames.

## Executive assessment

The strongest gaps are **intentional instance-specific dynamic properties**, **associative map semantics**, **image/bulk binary data and parameterized construction**, and **a proven way to customize object-level framing**. Points, colors and polygons are expressible using the existing extensibility model, but need reusable semantic descriptors, codecs and editing acceptance if compatibility coverage is the goal. Historical enum conversion, aliases, optional/omitted fields and unusual list framing look substantially closer to existing LO6RS primitives; they need an independent representative integration test rather than a wholesale replacement. There is no evidence that LO6RS needs to adopt the other project's object ownership or native offset implementation.

### Status terminology

- **Present:** corresponding general facility exists at the comparison base (not proof of exact Velocity compatibility).
- **Partial:** custom composition or a related facility exists; a reusable descriptor, integration or behavior is missing/unverified.
- **Gap:** no first-class corresponding public facility found in the inspected LO6RS headers.
- **Unverified:** source or runtime evidence insufficient; do not infer lack of capability from an incomplete search.

## 1. Property vocabulary and metadata

The external `PropertyType` inventory is 17 categories: Object, Int, UInt, Float, Double, Bool, String, CString, Enum, Array, Map, UnorderedMap, Color, Polygon, Point, Int64, UInt64 ([N1], lines 40–59). Image data is represented separately by a reflected frame class and a special class-level encoding, not by an `Image` enum entry ([N3], [N5]). The table intentionally includes **all** enumerated categories, and distinguishes capability from a built-in spelling.

| NuVelocity kind | LO6RS counterpart at `0aee08b` | Research disposition |
|---|---|---|
| Object | `CObjectType`, raw/shared/weak object descriptors, class catalog, `write_tree`/`read_tree`, graph APIs | Present, with stronger ownership/type checks; verify custom historical forms, nulls, and default-child omission. |
| Int, UInt, Int64, UInt64 | `CIntegerType<T>` and bounded scalar codecs | Present. Exercise exact widths, signedness, old numeric syntax and range errors. Do not copy offset/size casts that could write more bytes than a narrow member. |
| Float, Double | `CFloatType<T>` | Present. Legacy decimal precision and finite-value policy need fixture-based acceptance. |
| Bool | `boolean_type` | Present. Custom historical numeric/text spellings must remain format policy. |
| String | `string_type`, normal string codecs and PMR support | Present. Test original whitespace, quoting/escaping and empty-value semantics; do not assume the existing quoted Text string grammar is historical. |
| CString | string values, native pointer/reference facilities | Partial. No dedicated lifetime-safe C-string property descriptor identified. Prefer owned string storage or a bounded adapter; define null versus empty, capacity, encoding and copy/assignment before supporting raw `char*`. |
| Enum | `CEnumeratedType`, static labels, named choices, bitfield descriptors | Present semantically. Legacy numeric revisions and multiple accepted spellings are compatibility mapping, not native ordinal persistence. |
| Array | `CArrayType`, `CSequenceType`, optional and recursive element descriptors | Present. Count fields, field-specific item labels and omitted class tags are structural format acceptance gaps. |
| Map, UnorderedMap | Resource catalogs use name lookup internally; ordinary sequences and custom value codecs exist | Gap: no generic reflected associative descriptor found in `TypeKind`, no built-in map codecs/editor keyed mutations identified. Resource catalogs are not substitutes for ordinary maps. |
| Color | Custom `CType`/`NativeType`, bounded components, editor overrides | Partial. No reusable core color descriptor identified. Candidate RGB/RGBA semantic types and independent legacy codec, without SDL. |
| Point | Custom `Point` descriptor and codec example in `tests/editor_overrides.cpp` | Partial: extension proved, not a shipped standard geometry vocabulary. Candidate integer and floating point coordinate types and context-aware point picker. |
| Polygon | `sequence_type` of point values, custom editor integration; design §1 already recognizes point collections | Partial: provide a semantic polygon or reusable composition; preserve ordered vertices, editable add/remove/reorder, validation and historical coordinate encoding. |
| Image (additional class-level case) | Custom codecs and reflected objects, named resources, ordinary byte sequences | Partial/gap: no image descriptor, bulk image codec with metadata, or general class-header argument factory contract found. See [focused note](nuvelocity-dynamic-properties-and-images.md). |

NuVelocity's property objects expose names, descriptive text, memory offset/size, deprecation and access operations. Classes associate names with factories and ordered descriptors; their registry is a name lookup. The build generates registration from a type list ([N1], [N3], [N4], [N8]). LO6RS separates the property's member access/name/presentation from reusable semantic types, supports internal and human names, required/optional consumer metadata, and registers a native hierarchy. It should preserve ordinary native access, actual member offsets, validation and safe typed factories. Generated registration could be useful for a consumer but is not a new requirement by itself.

The comparison is about semantic coverage, not necessarily one built-in `CType` subclass for each external kind. A reusable tested component outside the header-only core can satisfy a requirement if the result is usable in normal reflection, persistence, retention and editing. The owner specifically expects equivalent image-property support, rather than dismissing images as merely an application concern.

## 2. Structural encoding and reconstruction

| Observed behavior | Current LO6RS / gap | Candidate compatibility test |
|---|---|---|
| Named class headers; nested object values; recursive output; line-oriented assignments and braces | `MergeText` and polymorphic tree/graph APIs already establish class-aware structure. Default global `Text` migration remains unfinished. External grammar differs. | Independent consumer format reads and writes a named heterogeneous tree without using ALife conversion switches. |
| Collection framing may include counts and property-specific item labels (N2 254–286; N7) | Counted and count-free sequence support exists; framing currently needs broader property/context-aware tests. | Same collection type with two different serialized item labels; alternate count labels and mismatch rejection. These are legacy/custom features, **not** requirements to restore counts in merge-friendly default trees. |
| Object element can omit its explicit class and use the descriptor's expected child class (N2 299–335); blank singular object value handled differently | General core typed class resolution exists, but context-derived identity and historical empty/null/default-construction semantics are not verified. | Test omitted class, explicit derived class, wrong base, empty pointer versus default element, unknown child and cleanup. |
| Ordered and hash maps serialize keyed entries using array-like framing | First-class associative descriptor absent; format must distinguish map keys from sequence labels and preserve logical key identity. | Read string/int/uint keys, scalar and polymorphic values; duplicate/malformed keys, deterministic unordered output, undoable insert/delete/key replacement, graph discovery and rollback. |
| Frame class header has initialization parameters and an alternate bulk body | Current tree/graph factory interface is ordinarily no-argument (runtime factory takes descriptor); compatibility field adapters and scalar codecs alone do not prove alternate whole-object encoding. | Independently implement parameterized header + bounded raw body using reusable core class resolution, authorization, allocation and staging. |
| Deprecated properties can remain readable and be skipped when writing; more than one historical label can bind to a member | `CSerializedField` profiles/aliases already support historical layouts; check read-many/write-one for aliases selected per title. | Old and new input labels, canonical output, conflicting duplicate assignments, no incorrect native fields overwritten. |
| Explicit dynamic data section outside the ordinary class descriptor fields | Unknown-property recovery and authoritative runtime layouts are separate and do not implement ordinary instance-specific additions. | Title-wide feature policy, per-object independent data and ordinary reflective edits; read/write the section using custom framing, including nested objects. |
| Special image pixel stream and external asset exports | General custom codecs, resource loader callbacks, filesystem catalogs exist. No standard image payload semantics or mixed metadata/payload workflow proved. | Import image metadata and pixels, reconstruct resources by names, verify byte ordering and row pitch, roundtrip without SDL. |

The external serializer is substantially tree-oriented in the inspected writer ([N2], 632–912). It recursively uses descriptor information for child objects; actual dynamic class discovery on write, aliases/cycles and complete graph reconstruction are not established. No pseudo-address DAG implementation was found in these paths. **Absence from inspected NuVelocity is not absence from original Velocity.** The owner's direct account of write-time native addresses remains authoritative for the intended LO6RS graph mode. The newly corrected LO6RS policy uses fresh addresses/folded tokens for ordinary graph writes, only tree mode requires mergeability, and explicit opaque recovery retains original bindings where needed. Do not undo these decisions based on this survey.

Historical syntax should be implementable as a consumer format, with independently composable class headers, structural discovery, metadata/context selection, field names, keyed entries and bodies. Application code supplies semantic policy and explicit historical migration, not ordinary per-class parsers. A future experiment may implement a minimal independent Velocity-like format from documented evidence, but no claim of compatibility until verified on legal representative fixtures.

## 3. Concrete historical compatibility clues

- `SequenceFrameInfoList` binds two spellings of a blit property to the same underlying value and uses a special element label for frame metadata ([N7]). `StandAloneFrame` marks an older dither spelling deprecated ([N9]). These are good tests of old-name acceptance and canonical writing, not justification for duplicating live properties.
- `BlitTypeConverter` documents title-dependent code mappings across several revisions ([N10]); some mappings remain TODO. LO6RS named enum persistence is still correct: decode external legacy codes via an explicit revision-specific vocabulary to the same semantic choice. The same external code can denote different choices in different titles. Test separate producer/consumer schemas and unknown/unmapped values; never infer the revision from current native ordinal.
- `Sequence` carries multiple property-list format revisions and commented-out registrations identifying title-specific differences ([N11]). These comments are evidence for investigation, not working implementations. A compatibility profile must be selected by verified title/version context; not every class necessarily has the same fields in every game. `ModuleInfo` provides a reflected module identifier and build/version information ([N12]); these could inform profile selection, but no selection algorithm is assumed here.
- `FrameInfo` reflects a rectangle as four edges plus offsets ([N13]). A reusable Rect semantic type could simplify application declarations, but this source does not prove a distinct historical rectangle property. Preserve actual fields if legacy syntax requires them; a composite editor may edit them together.
- `Font` currently stores its generated color as text and comments on incomplete color serialization; this is a reminder that descriptors and actual roundtrip support must be tested independently ([N14]). `FontBitmap` labels its colorability setting as a NuVelocity extension ([N15]). Do not elevate every observed field to a historical requirement.
- `EngineObjectTypes.def` includes frames, fonts, sequences, palette holder, UI theme/skin and particle classes ([N8]). These are a useful future fixture inventory. It is not a complete original Velocity schema. Asset exporter and decoder build lists distinguish property text, external TGA images and multiple decoder modes ([N16], [N17]); those are application-level asset pipelines unless testing reveals a reusable library gap. No renderer, particle simulation, archive filesystem, audio codec or full game engine is implied by LO6RS's scope.

## 4. Editing and object lifetime implications

The reviewed external descriptor API supports direct value get/set, insertion into vectors/maps, introspection of child classes and typed map entries. It exposes the primitives an editor could use; the inspected NuVelocity model/build sources do **not** establish a full generic editor, transactions, undo/redo, property visibility or localization workflow. The separate editor's behavior remains unverified. LO6RS has `editor::Session`, per-type/property/class custom editors, composite property editors, hidden/read-only/normal presentation, navigation, selection, collection mutation, undo, localization and toolkit-independent backend configuration. Do not discard these because an external property model is simpler.

Research acceptance cases:

| Feature | Editing / lifetime case |
|---|---|
| Dynamic property | Add/delete/rename a key, change a typed value, copy an object without unintentionally sharing a mutable property bag, inspect with no JS, undo and redo, maintain resource counts and references. Decide whether keys/types can change per instance or need optional schema constraints. |
| Maps | Insert, replace, erase or rename keys transactionally. Preserve key identity across row ordering; validate duplicate keys, typed key/value defaults, resource retention and object graph navigation. |
| Geometry | Coordinate editing with application-provided context, polygon vertex order, color channel ranges and alpha, multi-field rectangle editor. Roundtrip semantic data independent of display locale. |
| Image | Preview/replace/crop or inspect dimensions and pixel data via an optional editor; invalid import leaves original image unchanged; undo/redo retains pixel ownership and resource references. No SDL/Qt dependency in the generic core. |
| Constructor-dependent objects | Validate size and required initialization before publish; rollback on bad input, missing factory, allocation failure or incompatible class. Avoid partial editor mutation. |

The external implementation uses raw pointers and manual deletion in some paths; do not equate its implementation choices with original ABI or LO6RS requirements. Its dynamic map replacement and raw pixel addressing merit independent scrutiny before anyone relies on them. In the retrieved `ParseByteLine`/writer loops, the computed address appears to omit the within-pixel byte offset for multi-byte pixels ([N2] 101–139, 682–699). This is a static suspicion, **not a verified upstream defect**; verify with a multi-byte fixture before reporting anything. Other apparent risks include unbounded/prevalidated byte counts, ordinary numeric conversion falling back on warnings, duplicate keys, or pointers held without clear ownership. Rather than importing those behaviors, validate exact byte counts, component ranges, pitch, overflow, truncation, duplicates, exception safety and proper lifetime in our own independent tests. No upstream bug report has been filed.

## 5. Proposed work classification (not a roadmap change)

| Candidate | Why useful | Suggested gate to review it against |
|---|---|---|
| Global/title-mode instance dynamic properties | Distinct functional gap; explicit owner concern | B/C: unknown recovery/reflection and extension boundaries |
| Associative properties | Generic reusable gap, not a game-specific class | B/C: reflection, formats, editor |
| Image semantic type plus bounded bulk data | Explicit owner concern and concrete historical class example | C: structural extension, semantic type and optional editor |
| Constructor arguments / class-specific bodies | Necessary to prove independent format reuse | C: structural extension |
| Reusable geometry and C-string adapters | Complete property coverage without toolkit dependence | C/D: independently test semantic types |
| Per-title aliases, numeric enums, named collection labels, optional fields | Most existing primitives need integrated acceptance | A/C: persistence and custom formats |
| Original Velocity compatibility and NuVelocity consumer experiment | Strong real-world acceptance, requires independent evidence and permissions as applicable | D or post-release, owner to decide; do not block unrelated release work automatically |

ALife remains the controlled ongoing acceptance consumer. Suitable small demonstrations could include optional dynamic terrain annotations or creature attributes, an associative named ability map, and a tiny image value used as a level decoration or map preview. Do not turn ALife into a game editor or require it to render an image to prove the image codec. Keep no-JS build first-class. Introduce failing tests before implementation; capture actual independent fixtures, expected state, negative cases and provenance. Research results are to be reviewed two or three at a time, not silently inserted into the governing design or release gates.

## 6. Evidence index

These links are source references, not copied code or an upstream dependency. Most are mutable branch URLs. Reconfirm relevant lines and pin a commit before implementing an exact external format.

| ID | Source / scope |
|---|---|
| N1 | [Property.h](https://github.com/NuVelocity/NuVelocity/blob/master/src/model/Property.h) — 40–241 types and base; 661–813 enums; 814–967 geometry; 968–1173 vectors; 1174–1506 maps. |
| N2 | [PropertySerializer.h](https://github.com/NuVelocity/NuVelocity/blob/master/src/model/PropertySerializer.h) — 22–99 grammar/factory; 101–173 pixel input; 226–465 container/dynamic/ordinary dispatch; 490–536 header; 549–626 scalar encoding; 632–904 recursive writer; 920–1018 parser loop. |
| N3 | [ClassInfo.h](https://github.com/NuVelocity/NuVelocity/blob/master/src/model/ClassInfo.h) — descriptor and alternate byte-body metadata/hooks. |
| N4 | [Object.h](https://github.com/NuVelocity/NuVelocity/blob/master/src/model/Object.h) — 15–83 base instance extension; 85 onward factory, native member/type registration. [ObjectRegistry.h](https://github.com/NuVelocity/NuVelocity/blob/master/src/model/ObjectRegistry.h) — class name lookup. |
| N5 | [Frame.h](https://github.com/NuVelocity/NuVelocity/blob/master/src/Frame.h) — 11–43 reflected byte-body class; 45–81 image storage/access. [Frame.cpp](https://github.com/NuVelocity/NuVelocity/blob/master/src/Frame.cpp) — 13–120 pixel formats and initialization; 121–231 pixel access and surface/texture ownership. |
| N6 | [PaletteHolder.h](https://github.com/NuVelocity/NuVelocity/blob/master/src/PaletteHolder.h) — class registered without known static properties; not evidence of full palette schema. |
| N7 | [SequenceFrameInfoList.h](https://github.com/NuVelocity/NuVelocity/blob/master/src/SequenceFrameInfoList.h) — 16–33 array item naming, aliases and version conversion boundary. |
| N8 | [EngineObjectTypes.def](https://github.com/NuVelocity/NuVelocity/blob/master/src/EngineObjectTypes.def), [src/CMakeLists.txt](https://github.com/NuVelocity/NuVelocity/blob/master/src/CMakeLists.txt), [model/CMakeLists.txt](https://github.com/NuVelocity/NuVelocity/blob/master/src/model/CMakeLists.txt) — registered class and build inventory. |
| N9 | [StandAloneFrame.h](https://github.com/NuVelocity/NuVelocity/blob/master/src/StandAloneFrame.h) — 78–89 historical alias. |
| N10 | [BlitTypeConverter.h](https://github.com/NuVelocity/NuVelocity/blob/master/src/BlitTypeConverter.h) — 6–29 revision observations, remainder conversion functions. |
| N11 | [Sequence.h](https://github.com/NuVelocity/NuVelocity/blob/master/src/Sequence.h) — 19–24 format enum, 62–107 active and disabled title-dependent properties. |
| N12 | [ModuleInfo.h](https://github.com/NuVelocity/NuVelocity/blob/master/src/ModuleInfo.h) — 12–19 module metadata. |
| N13 | [FrameInfo.h](https://github.com/NuVelocity/NuVelocity/blob/master/src/FrameInfo.h) — 18–27 edges/offsets. |
| N14 | [Font.h](https://github.com/NuVelocity/NuVelocity/blob/master/src/Font.h) — 53–71 reflected font and text-backed color. |
| N15 | [FontBitmap.h](https://github.com/NuVelocity/NuVelocity/blob/master/src/FontBitmap.h) — 55–71 explicitly labeled extension. |
| N16 | [AssetExporter.cpp](https://github.com/NuVelocity/NuVelocity/blob/master/src/system/AssetExporter.cpp) — 0–21 file conventions, 103 onward export path. |
| N17 | [decoder build inventory](https://github.com/NuVelocity/NuVelocity/blob/master/src/system/decoders/CMakeLists.txt), [system build inventory](https://github.com/NuVelocity/NuVelocity/blob/master/src/system/CMakeLists.txt). |
| N18 | [Repository and license](https://github.com/NuVelocity/NuVelocity), [AGENTS.md](https://github.com/NuVelocity/NuVelocity/blob/master/AGENTS.md) — scope, MPL 2.0, upstream policy against AI-generated code contributions. |

LO6RS evidence: [architecture](../architecture.md), [semantic types](../semantic-types.md), [serialization](../serialization.md), [format revision](../text-format-revision.md), [runtime values](../runtime-values.md), [runtime classes](../runtime-classes.md), [unknown recovery](../unknown-recovery.md), [editor](../editor-scripting.md), [catalogs](../catalogs.md), `include/lo6rs/{reflection,formats,tree,graph,serialization,editor,bitfield,runtime_value,runtime_class,catalogs}.hpp`, `tests/{merge_text,merge_graph,editor_overrides,static_enum,unknown_definitions,unknown_framed,runtime_layouts}.cpp`. Use code and verification history if a usage guide is stale. No tests executed in this research-only checkpoint.

## 7. Independence, licensing, and unanswered questions

NuVelocity is an unofficial reimplementation under MPL 2.0. Its contribution policy prohibits LLM-generated contribution code and asks humans to independently verify issue findings. Respect that policy; no contributions or issue submissions were requested or made. Keep LO6RS independently authored, do not copy upstream implementation or include proprietary executable/source/assets, and verify permissions/licenses before introducing any external fixture. The purpose is behavior research and a future independently implemented compatibility experiment. The owner believes historical fidelity matters; provenance by title, original format/version details, whether every title supports dynamic properties, whether every instance can carry them, palette representations and exact editing behavior are not verified. The next step is to review these questions with the owner and acquire authorized fixtures, not to assume NuVelocity is the historical specification.

## Subsequent implementation checkpoint: contextual collection labels

Starting at `ab4655c`, independent synthetic formats exercise field-specific
item prefixes through ordinary reflection, including the selected historical
field name, native descriptor, nested collection depth and ordinal. The
[consumer extension guide](../serialization.md#context-dependent-collection-item-prefixes)
documents the optional read/write hooks. Default encodings and graph tables
remain unchanged. The text fixture tests a count-free tree with labelled
items; the binary fixture tests counted collections and known-class graphs.
They establish one generic capability, not the actual NuVelocity grammar,
and do not close contextual count labels, omitted class names, unknown-data
scanning of custom labels, or title-specific syntax. No upstream source was
incorporated. Authentic fixture/oracle work remains outstanding.

## Subsequent implementation checkpoint: parameterized tree reconstruction

The independent `ParameterizedTree` fixture and ALife asset-header profile
exercise format-defined parameters after class resolution and before ordinary
reflected property reconstruction, including embedded values and bounded
sections. This is a partial implementation of C.3, not verified NuVelocity
bytes. The hooks preserve the existing default factory contract and validate
the returned class and runtime bridge. A specialized raw pixel body, an image
descriptor, exact external grammar, and equivalent graph header capabilities
remain open. See [serialization](../serialization.md#parameterized-tree-construction)
and the verification history.


## Subsequent implementation checkpoint: specialized tree bodies

A paired body framing hook now surrounds the ordinary reflected tree body
with format-specific bytes, including raw payloads derived from constructor
parameters. It uses the same bounded stream and staged reconstruction and
requires the ordinary reflected continuation exactly once. The synthetic
pixel fixture and ALife occupancy-preview fixture exercise this independently.
This is not a first-class image descriptor or verified external grammar;
full body replacement/interleaving and graph-specific framing remain open.
See [serialization](../serialization.md#specialized-tree-body-framing).

### Implementation follow-up (2026-11-28)

The original map gap in this survey is now partially closed: LO6RS has ordinary
ordered/hash map descriptors, paired collection framing, deterministic output,
keyed transactional edits and mapped-value graph/recovery/retention traversal.
See [semantic types](../semantic-types.md#associative-collections) and
[verification history](../verification-history.md). This is synthetic semantic
coverage, not verified reproduction of NuVelocity's actual map byte syntax;
context-specific key/value syntax and key-based object navigation still require
acceptance evidence. The historical survey above is retained as a dated finding.

The image/bulk semantic gap has likewise advanced: owned packed image data,
strided import, named layout, inline palette, bounded bulk codecs and ordinary
replacement/undo are implemented. See [focused research](nuvelocity-dynamic-properties-and-images.md#implementation-follow-up-owned-images-2026-11-28).
Historical image layout and decoder interoperability remain unverified.

Geometry and safe C-string semantic coverage has also advanced: reusable
point/polygon/color descriptors and nullable owned C strings are implemented.
These do not establish the original point, polygon or string wire layouts.
