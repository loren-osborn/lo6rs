# Advanced programming workflows

This is the next step after [choosing a persistence strategy](persistence-guide.md).
Use it when ordinary reflection is not sufficient to describe an application
format, or when the same application must work with multiple class definitions.
It is a guide to existing building blocks, not a specification of a new wire
format. Follow only the paths relevant to your application. The linked complete
programs are extracted from the guides and compiled by the project's test build;
short fragments elsewhere assume the setup described beside them.

## 1. Start with a physical specification

Before implementing an externally specified format, identify the following:

- The enclosing record or document extent, field order, integer widths and
  byte order, string encoding, terminators, and collection boundaries.
- Which fields are semantic properties, physical-only metadata (lengths,
  checksums, counts), selectors, or independently stored data.
- Whether a nested value is embedded storage, a privately reconstructed
  owned object, or an edge to an independently identified graph node.
- Which class description and resource vocabulary the application selects,
  and what the reader must already know.

Make a small, independently calculated byte fixture before writing a layout.
A round trip alone can pass when both writer and reader make the same mistake.
Check a second adjacent record or sentinel, every truncated prefix of a small
fixture, an out-of-range value, and the state of an existing destination after
failure. Do not infer an unframed unknown class from a failed parse.

## 2. Build from values to records to reflected fields

| Task | First complete example or worked guide | Next step |
|---|---|---|
| Reorder fields and choose widths/byte order | [Native ordered record](record-layouts.md#a-complete-record-example) | `CStreamRecordValue<T>` and `CStreamRecordLayout<T>` |
| Derive a length or count without storing it as a property | [Typed local metadata](record-layouts.md#physical-only-metadata-derived-lengths-and-counts) | `local()`, `valueFrom()`, validation and checked arithmetic |
| Connect physical values to real properties | [Reflected record](record-layouts.md#bind-an-ordered-layout-to-reflected-properties) | `forClass<T>()`, `value()` and semantic validation |
| Bind parts of a value or a dependent compound | [Fixed-array elements](record-layouts.md#fixed-array-elements-and-transforming-frames) and [compound values](record-layouts.md#compound-values-derived-metadata-and-record-invariants) | Explicit split bindings, invariant checks |
| Use mixed bit/byte encodings | [Complete reflected packed record](packed-records.md#a-complete-reflected-example) | Explicit alignment, bounded integers, dependent fields, frozen numeric variants and EOF records |
| Rearrange, compress, or verify a payload | [Byte transformations](byte-transforms.md#a-complete-composition) | Core-only complete program, then optional compression and selected-region evidence |
| Parse a line-oriented format | [Ordered line grammar](ordered-line-grammar.md) | Preserve occurrence order; bind typed fields explicitly |

The semantic property descriptor still validates the value. A physical-only
local belongs to the operation, not the object's reflected state. When the
count is already supplied by a preceding field, choose an extent/count-free
collection representation rather than writing a second count. A byte length
and an element count are different quantities; do not use one as the other.
String length prefixes may count bytes rather than characters, and a mandatory
NUL can be excluded from the prefix. Select those conventions explicitly.

The same codec can be reused in several layouts without changing a class's
semantic type. A prepared layout snapshots its field plan; it cannot freeze
mutable state captured by an application callback. See the [execution
contract](record-layouts.md#validation-and-execution-contract).

## 3. Choose nested storage, ownership and identity independently

| Storage/reconstruction need | Use | What it does not introduce |
|---|---|---|
| Exact embedded reflected value | `asValue<T>()`, `inlineObject()`, `inlineObjects()` | Independent factory or graph ID |
| Exact privately constructed object in native staging | `asUniqueValue()` | A reflected unique-pointer property binding |
| Direct native shared-owning property | `asSharedValue<T>()`, `sharedObject()` / `sharedObjects()` | Alias or cycle preservation |
| Nullability by a separate physical flag | `record_nullable_shared()` | Implicit class name or object ID |
| Approved polymorphic child selected by name | `record_binary_object()` (unique staging) or `record_binary_shared_object<T>()` | Global name lookup, unknown unframed body skipping |
| Self/mutually recursive grammar | `CRecursiveRecordValues` | Permission to inline the same live object twice |
| Ordered named nullable positions | `record_named_slot()`, `record_named_slots()`, `namedSharedObjects()` | A map, catalog lookup or graph ID |
| True aliases, cycles or non-owning references | Ordinary graph document operations | An automatic reference codec inside arbitrary structural bodies |

`asValue<T>()` requires an exact native, default-initializable and copyable
class and does not accept a layout with owning fields. `asSharedValue<T>()`
requires a constructible compatible concrete class and a byte-oriented body.
Both are prepared snapshots, not arbitrary global class lookup.

Read the [inline example](record-layouts.md#embed-a-reflected-class-body-inside-another-layout),
then the [recursive grammar example](record-layouts.md#declare-a-recursive-record-grammar-once)
if recursion is required. For actual owning reflected properties use the
[complete owning-record program](record-layouts.md#bind-recursively-owned-reflected-objects).
It constructs a private child and rejects a back-reference. Recursive references
in the grammar consume depth as well as the target's own depth charges. Do not
interpret the configured depth as a guaranteed number of object levels.

For polymorphic children, the application supplies a finite table of approved
names and exact prepared class bodies. A class discriminator can encode null
as an empty name if enabled; a separately encoded presence flag is another
choice. They are not mandatory simultaneous headers. The class-name codec
adds neither a body length nor a graph ID. Each body must have an unambiguous
consecutive boundary. Read the [binary object value contract](record-layouts.md#class-name-discriminated-binary-object-values-experimental)
and the [complete named-slot program](named-record-slots.md#use-ordinary-reflected-properties)
for independent slot names, presence and body encodings. The slot count includes
absent positions; a present empty name is not the same as an absent position.

An owning structural body is a tree even if the native storage is a shared
pointer. Repeated live identity (alias or cycle) rejects across composed bodies
in the operation. A successful replacement constructs new children; existing
external owners of old children keep those old objects, not aliases to the new
ones. Before replacing an old subtree the qualified binding refuses unsupported
metadata and relationship shapes. It is not a general merge algorithm. Managed
owning setters, runtime owning fields, reflected unique-pointer fields, other
owning collection wrappers and structural graph references remain open. If
identity is essential, use [ordinary graph reconstruction](serialization.md#object-lifetime-after-reconstruction)
and retain the returned graph owner.

## 4. Select the physical plan and effective class separately

| Mechanism | Input | Result |
|---|---|---|
| `CSerializationRegistry` | Application request ID, exact class, selection policy | Prepared document or structural body |
| `CPhysicalComponentRegistry` | Approved component identities and parameters | Compiled physical document plan |
| `CAssetContext` and `CContext` class selections | Application-selected effective class definitions | Historical semantic fields and contextual catalogs |
| `CRecursiveRecordValues` | Typed named executable grammar declarations | Prepared root value retaining the definition set |
| External record schema provider | Scoped selector, actual description, trusted binding and optional evidence | Prepared exact-class structural layout |

These are different registries and selection domains. No one of them detects
arbitrary formats or authorizes a change to another. The mode number is not a
persisted class discriminator. Use `registerClassLayout` for a custom body,
`registerClassDocument` for a separate compiled document configuration, and
`registerOrdinaryClassMode` to bypass virtual selection with a snapshot of the
ordinary mode. Use [named modes](named-serialization.md) for
application-controlled representation selection, and the [portable physical
profile example](physical-profile-guide.md#a-complete-example-a-three-byte-signed-integer)
when a document component configuration needs to be stored. Portable component
profiles do not serialize arbitrary structural callbacks or recursive grammars.

Nested selection requires an explicit choice: compose inline bodies directly,
or opt in to the supported [Text document](named-serialization.md#opt-in-nested-text-document-bodies)
and [bounded Binary/Wire embedded](named-serialization.md#opt-in-bounded-binary-and-wire-embedded-bodies)
policies. The enclosing document still owns identity and class framing. A
separate compiled document is not an inline record body. Select each body using information already available to the reader,
not unread body values; the reader must know the same policy. Application exact-class overrides take priority over virtual defaults.

When a historical schema differs, select the [asset context](asset-contexts.md)
explicitly. A shim is the exclusive effective description, not a candidate to
try after native parsing fails. The physical plan remains fixed during the
operation; the application can use version evidence to select authorized class
profiles before resolving affected fields. See [contextual structural binding](record-layouts.md#direct-structural-layouts-for-selected-class-shims-experimental).
Native bindings use programmatic property names; contextual bindings use the
effective serialized field names. Native-only omitted fields stay untouched
in the qualified contextual direct binding. Synthetic/managed mappings are
not generally supported by that binding.

## 5. Establish knowledge and preservation before reading or writing

| Required information | Available mechanism | Boundary |
|---|---|---|
| Class/string dictionaries and external index mappings | [Binary reader knowledge](configured-binary.md#what-does-the-reader-need-to-know) | Structural prerequisites, not proof of actual contents |
| External ordered schema | [Scoped schema selector](record-layouts.md#external-ordered-schema-selection-experimental) | Actual description and trusted executable binding required |
| Dynamic properties | [Metadata coverage](record-layouts.md#object-metadata-preservation) | Per-body capability; matching tag/type vocabulary |
| Compact Text with extra properties | [Optional Text extension](record-layouts.md#optional-text-dynamic-property-extension) | Explicitly composed suffix, not fallback |
| Compact Binary/Wire with additional properties | [Supplementary record carrier](named-serialization.md#separate-supplementary-metadata-for-structural-records-experimental) | Qualified exact native value-only paths; caller pairs the buffers |
| Unrecognized fields or classes | [Unknown recovery](unknown-recovery.md#decide-what-kind-of-historical-information-you-have) | Explicit permission and compatible framing/provenance |

A digest verifies supplied bytes; it does not create the missing schema, prove
a callback's behavior, authenticate the asset or grant compatibility permission.
An external schema provider must bound its own I/O and produce the layout that
actually implements its description. `readerKnowledge()` and `metadataCoverage()`
answer different questions: the former describes prerequisites for supported
composed Binary plans, the latter describes the selected body mechanisms. Neither
is a proof of complete graph fidelity.

When the format cannot preserve required information, serialization fails. Do
not retry with ordinary reflection automatically. Explicitly change the plan
only if the application is authorized to change the format. The separate
supplementary carrier keeps qualified primary bytes unchanged, but it is not an
implicit extension to every format. It excludes retained generic data,
contextual profiles and graph/identity services. The application's envelope
must associate the correct primary and supplementary extents.

## 6. Understand what failure rolls back

| Operation | Protected state | Not promised |
|---|---|---|
| `decode()` or `readPrefix()` on a native layout | No partial staging result is returned | Rewind of a failed prefix read |
| Bounded reflected `readObject()` | Qualified reflected destination and staged owned values | Undoing arbitrary external setter/factory effects |
| `read_asset_document()` | Staged asset-context changes, on propagated failure | Undoing publication or other external effects inside the callback |
| Structural `encode()` / `encodeObject()` | No partial encoded result returned | Atomic writing to an application file/device afterward |
| Streaming output API | Its documented preflight and staged preparation | Rollback of an external stream after an I/O error |

With a native staging record containing contextual object codecs, put the
entire header and body read in `read_asset_document()` when using an asset
context. Return the owning result only after all sibling reads and validation
succeed; propagate failure. The wrapper bounds the stream and commits context
changes on success, but does not itself require an exact externally declared
extent or undo callback side effects. Use the chosen layout's exact-extent
operation or perform an independent framing check. Never publish children or
catch and suppress a failed decode inside the transaction.

Byte, string, blob, collection and depth limits apply within each operation's
contract. They are not total heap, global object-count or CPU quotas. A
nonseekable stream works for qualified consecutive structural codecs, but an
error can consume input; zero-byte bodies require an independent progress rule.
Use checked arithmetic before allocating or returning physical extents.

## 7. Connect persistence to editing, resources and invocation

- For named assets, use [catalogs](catalogs.md) and retaining indices. A slot
  name predicate or class-name alias is not resource name-to-index translation.
  Establish the correct contextual catalog before decoding references.
- For a class defined at runtime, use the [runtime layout program](runtime-classes.md#authoritative-runtime-layouts)
  and [portable schema program](schema-definitions.md#basic-workflow). A stored
  declaration needs host-authorized native factories; recovery evidence is not
  a native implementation. Runtime virtual invocation is independent of the
  physical layout.
- For historical editing, construct a [contextual editor session](editor-scripting.md#editing-through-a-game-specific-compatibility-context)
  with the same effective class selection. Inspect applicable fields and navigate
  to nested mapped fields instead of replacing a compound that contains omitted
  native state. Synthetic adapter projections are currently read-only.
- For trusted scripting, start with the [engine-neutral session](scripting.md#architecture-and-build)
  and [native properties and methods](scripting.md#native-properties-methods-and-custom-values).
  Keep session and object lifetimes valid. Script edits are not automatically
  editor undo actions; rich-script dispatch is not generally contextual.

## 8. Qualify the composition

Use the existing complete programs as small independent starting points. The
following targets compile the exact marked guide examples, including error
checks; the larger suites exercise more cases than a tutorial can show.

| Workflow | Example target | Related regression source |
|---|---|---|
| Mixed fields and dependent metadata | `lo6rs_doc_ordered_record_layout`, `lo6rs_doc_record_local_metadata` | [stream record layouts](../tests/stream_record_layout.cpp), [mixed strings](../tests/mixed_record_strings.cpp) |
| Transform and frame payload bytes | `lo6rs_doc_framed_byte_record` | [byte transformations](../tests/byte_transforms.cpp), [framing](../tests/transform_framing.cpp) |
| Recursive and shared-owning bodies | `lo6rs_doc_recursive_record_layout`, `lo6rs_doc_owned_record_layout` | [recursive values](../tests/recursive_record_values.cpp), [owned values](../tests/owned_record_values.cpp) |
| Named slots | `lo6rs_doc_named_record_slots` | [named slots](../tests/named_record_slots.cpp), [polymorphic values](../tests/binary_object_values.cpp) |
| Contextual definitions and external evidence | `lo6rs_doc_portable_profile`, `lo6rs_doc_portable_runtime_schema` | [contextual layouts](../tests/contextual_record_layout.cpp), [external schemas](../tests/external_record_schema.cpp) |
| Metadata preservation | `lo6rs_doc_reflected_record_layout`, `lo6rs_doc_structural_text_objects` | [supplementary metadata](../tests/supplementary_metadata.cpp) |
| Runtime extension and recovery | `lo6rs_doc_runtime_layout`, `lo6rs_doc_runtime_methods`, `lo6rs_doc_unknown_recovery` | [runtime layouts](../tests/runtime_layouts.cpp), [runtime dispatch](../tests/runtime_dispatch.cpp) |

For example, after configuring a strict development build with tests enabled:

```sh
cmake --build build --target lo6rs_doc_owned_record_layout lo6rs_doc_named_record_slots
ctest --test-dir build -R '^lo6rs_doc_(owned_record_layout|named_record_slots)$' --output-on-failure
```

For the public header inventory use the [API reference map](reference.md).
Consult [current status](status.md) and the [roadmap](roadmap.md) for gaps.
Synthetic known-answer tests establish the documented contracts, not complete
compatibility with any external historical file format.
