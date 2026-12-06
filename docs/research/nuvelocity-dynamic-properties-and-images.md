# Research: dynamic properties, image properties and class-level framing

> Historical record: native identifiers in older examples and quoted findings refer to the source revision being discussed. For current C++ spellings, see the [shared coding standard](../development/coding-style.md) and current API guides. Persistent file and script names are unchanged by the C++ naming migration.

**Non-normative research, 2026-11-27.** See the [compatibility survey](nuvelocity-compatibility-2026-11-27.md) for source citations and scope. This file records the project owner's latest interpretation separately from our established design and from candidate implementation choices. No code or approved roadmap changes accompany it.

## 1. Three different notions of runtime property

| Case | Meaning | Existing LO6RS |
|---|---|---|
| Native/static property | Declared by compiled class, fixed native storage | `CProperty`, `CType`, native member access |
| Authoritative runtime class property | Declared by a trusted runtime schema shared by all instances of a logical class | `CRuntimeDefinedClass`, runtime slots and engine-neutral class declarations |
| Unknown property | An ordinary serialized field cannot be interpreted by available definitions; lossless preservation is a soft-error recovery operation | `GenericData`, shared inferred definitions, candidate promotion and typed recovery edits; instance-level typed reflected view now implemented; not an authoritative dynamic-property schema |
| Intentional dynamic instance property | An object deliberately acquires additional named data without changing its class definition; legitimate data, not a soft error | Not yet a complete first-class feature; potential reuse of runtime-owned value storage, but distinct lifetime/schema contract |

NuVelocity's `ObjectBase` has a lazily allocated per-instance named bag; values are strings or objects with class information. `PropertySerializer` recognizes a dedicated `Dynamic Properties` section and recursively handles object-valued entries. The ordinary field lookup follows a different path and rejects unrecognized fields. `PaletteHolder` is a registered class with no known static fields; the base object's comment mentions a palette as an example dynamic object. This is meaningful evidence that intentionally dynamic data differs from missing-schema fallback. It is not proof of all titles' original semantics, or a claim that only strings and objects ever occur in the original games. See N2 (347–413, 868–900), N4 (15–83), N6 in the survey.

### Owner's stated interpretation

The owner expects NuVelocity's dynamic-property support to derive from reverse engineering and thus be a real compatibility requirement. Dynamic properties may be optional from title to title, but **within a title that enables them, all CObject instances should be capable of having them**. It should be a global/modal title setting, not an opt-in annotation on individual classes and not restricted to JavaScript-defined or unknown objects. Record this as an owner-stated direction to review in the next thread. The actual enablement matrix by historical title remains unverified. Do not assume support for an arbitrary game title from NuVelocity's shared base alone.

### Candidate design, pending review

- Define an explicit consumer/title-wide enabled/disabled mode, analogous in intent to other early consumer configuration contracts. All ordinary, runtime-defined and unknown CObject-derived instances in an enabled title have the same capability. Per-instance bags remain optional/lazily allocated: empty instances need no per-property allocation. Do not require a particular JS engine or even a scripting session. Decide if mode is linked/early initialized per process or belongs to a title/registry context when one editor opens multiple titles; do not permit inconsistent modes inside the same object universe. Exact default and configuration ABI are open. A disabled mode must have a clear failure/preservation policy for inputs that contain the section, not silently drop it.
- A typed bag may reuse `RuntimeValue` and `CType` semantic validation/defaults/retention. A dynamic entry is an instance member, not a permanent change to `CClassInfo` layout. The external wire may only discriminate string/object; represent that faithfully while allowing independently declared semantic typing for other formats if agreed. Consider whether the same name may have different types in two objects, whether types may change, whether keys have canonical human/programmatic forms and whether collisions with native or runtime-class properties are errors or distinct namespaces. No automatic promotion of intentional dynamic data into shared inferred class definitions unless explicitly requested.
- Reflection should expose static, authoritative-runtime and dynamic instance fields through a coherent object-view API, with provenance so consumers can distinguish them from unknown recovered fields. Define lookup, iteration, addition, removal, type change, copy and assignment; normal dynamic values should not trigger missing-definition diagnostics. Reflection cannot invent a native member offset for a runtime slot. JS adapter is just another client of that API. Use existing editor override machinery and transaction semantics; do not give borrowed handles indefinite lifetime across replacement.
- Keep physical section syntax consumer-defined. In a title-specific format, explicit `Dynamic Properties` is legitimate data. Ordinary unknown fields outside it retain current reject/preserve policy and class-wide sample inference. Default tree output can use a deterministic name order for an unordered bag and should support localized merging. Graph mode first-encounter definitions and write-time IDs still apply; strong/weak/raw/resource references must retain their existing logical semantics. An opaque unknown field is never casually reinterpreted as an ordinary dynamic entry. No stable cross-save graph ID requirement.
- Resource indices must retain without loading, release without purging, never serialize as raw local indices. Include object-valued and resource-valued dynamic entries in copy/assign, deletion, graph discovery and rollback. Avoid ownership cycles and manual void-pointer storage; verify actual lifetime of native data, typed object references and any custom descriptor.

### Candidate TDD acceptance cases

1. Two ordinary instances of the same native class, plus a different class and a runtime-defined class, in an enabled title. Add different intentional properties; only the selected instance changes. All eligible classes use the same policy. No JS linked.
2. Disabled title: explicit add fails without mutation; define reject or lossless recovery for a file that contains legitimate dynamic data (must not silently discard it). If multiple title contexts are supported, switching title must not change existing objects' policy.
3. String and nested object values roundtrip through a custom section with count/label conventions when necessary. Unknown *ordinary* field and unknown dynamic child are distinct. Test conflicting names, malformed section, invalid type, duplicate keys and copy of nontrivial values. Preserve required raw bytes in recovery.
4. Native object copy/assignment, editor add/remove/change/reset and undo/redo, typed traversal, optional script access, allocation failure after partial staging. Verify resource counts, explicit purge behavior, graph aliases and weak expiration; tree rejects unrepresentable identity by agreed policy.
5. Independent tree edits of distinct keys merge without unrelated output churn. Graph saves may regenerate tokens; compare logical state, not raw identity bytes. Recovery re-export retains required opaque identity context.

## 2. Image is a semantic property, not just a raw pointer

Owner's direction: support the property capabilities NuVelocity exposes, including image data. In the inspected code the image use case is a `CFrame` with a pixel-data member and a special class serialization mode, not a literal `Image` PropertyType enumerator. The class header describes dimensions and bits per pixel; initialization allocates image storage before the body is decoded. The writer emits hexadecimal pixel data, using a pitch-aware storage model; the frame implementation supports 8-bit indexed, 16-bit RGB565, 24-bit RGB and 32-bit RGBA surfaces. Image storage may include row padding; native textures/surfaces are not the serialized identity. See N2 (71–173, 490–535, 632–704), N3 and N5. Asset exports also provide external image files (N16). Historical pixel format, channel order, palette associations and which titles use which format remain to be verified. Bit depth alone is not a sufficiently general pixel format specification.

### Candidate reusable image contract

- Expose a semantic image property/descriptor (working name `CImageType`, not fixed API), or an equivalent reusable component with typed access and an owned image value. Distinguish dimensions, pixel format/channel layout and pixel bytes, including indexed-palette association if needed. Distinguish internal row stride from serialized packed row bytes. Specify byte order, alpha representation, color space where applicable, and dimensions/size limits. Don't assume every image is RGBA8; don't bake SDL or an image renderer into the generic core. Support standard library/provider-compatible storage; explicitly document allocator and copy/assignment/ownership behavior. A texture/renderer handle is a transient resource, not persistent image data. Named image resource references are distinct from inline pixel payloads.
- Bulk bytes should have an efficient bounded codec (candidate reusable byte-buffer/blob descriptor), not a per-byte reflected list requirement. Default Text could have a clearly framed readable hex or other explicitly chosen payload encoding; custom formats should support legacy raw hex, binary streams, externally stored payloads or compressed data according to their contracts. No default grammar choice approved here. No mandatory PNG/TGA/SDL dependency or arbitrary image-processing suite. A format can supply a class header with arguments and a body with alternate structure, via reusable semantic construction and validation. This is more general than a single image specialization.
- Factory selection should validate class, allowed native base and arguments before allocation/publication. Current `CClassInfo::create()` uses a no-argument factory; a runtime bridge factory accepts the descriptor. Consider a generic argument-bearing construction/staging interface or class-specific body codec exposed to format components. Do not hard-code `CFrame` in generic serialization. Allow consumer codecs to use metadata/context to select class/body mappings. Unknown data must be delimited and preserved even if the body is not ordinary named properties; unsupported formats must fail clearly. Preserve class/graph semantics independently from image storage.
- Editing should expose metadata and image preview/import/replace through optional type-specific editors. The whole image can be one undoable value or a more efficient immutable shared snapshot if semantics are explicit; don't require copying a huge payload for every UI change without measuring. Pixel edits, palette changes, resize/crop are candidate operations, not an instruction to implement an image editor. Validate changes before publication. Avoid holding SDK resources inside ordinary copyable CObject fields by default.

### Candidate TDD acceptance cases

| Case | Expected behavior |
|---|---|
| Small multi-byte pixel fixture | Distinct bytes within each pixel survive roundtrip, including padded rows; no stride/padding leakage. |
| Indexed and non-indexed formats | Preserve declared layout and palette association where relevant; reject incompatible metadata. |
| Parameterized class header | Initialize a registered permitted object before reading data; support nested objects and collection values; no application per-class switch for normal I/O. |
| Byte limits and failure | Check overflow of width × height × bytes-per-pixel, pitch and capacity; reject odd hex, invalid chars, short/long payload, unsupported format and excessive allocations; roll back and destroy staged objects. |
| Editing and retention | Copy/assign, replace via typed editor, undo/redo, resource count invariants, failure leaves previous valid value. |
| Unknown/alternate body | Preserve framed bytes and diagnose unavailable schema if capable; recover when authoritative definition is supplied; independent custom format acceptance. |

The image proposal is a compatibility research result, not an approved change to serialization grammar, class registration or core dependencies. Discuss whether a reusable library module or core descriptor is the best fit, and verify historical variants before promising direct file compatibility.

### Implementation follow-up: owned images (2026-11-28)

The reusable image/bulk-value portion of the candidate contract is implemented
in `include/lo6rs/image.hpp`. It covers indexed8 with inline RGBA palette,
RGB565 little endian, RGB8 and RGBA8; strided imports normalize rows to packed
storage. The new default blob encoding uses bounded hex for Text and raw
length-prefixed bytes for Binary/Wire. This is an independent LO6RS encoding,
not a claim about historical pitch, palette associations or CFrame structure
layouts. Explicit consumer codecs can provide alternate physical encodings.
Image replacement and undo use ordinary reflected values; SDK preview/import
widgets, external named palette integration and historical binary fixtures
remain separate work. The dynamic-property proposals were subsequently implemented in the generic title-mode contract described below; historical grammar and specialized UI remain open.

### Implementation follow-up: intentional title-mode properties (2026-11-28)

LO6RS now supplies a disabled-by-default, once-per-title vocabulary of stable
type tags and lazily allocated owned typed instance entries on all CObjects.
Normal reflected get/set, explicit editor CRUD/undo, tree/graph discovery,
resource retention and population recovery participate. The built-in enabled
mode uses a sorted triple collection in a dedicated `Dynamic Properties` field
(or appended positional section). This is a candidate independent LO6RS
representation, **not** NuVelocity's exact physical syntax. No inferred unknown
field is automatically promoted into the intentional bag. The disabled-mode
named reader rejects dedicated sections unless explicitly preserved as opaque.
The original owner observations above remain distinct from this implementation.
