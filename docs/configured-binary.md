# Composed Binary documents (candidate default)

This experimental public API implements the proposed dictionary-based Binary
format through the ordinary reflected codecs and tree/graph traversal. It is
not a new native type serialization system. `format<Binary>()` still selects
its existing packed representation, preserving existing files, low-level
`Codec<T, Binary>` byte contracts and compile-time format tuples. Use
`default_binary_format()` to select the candidate document format explicitly.

## Usage

```cpp
#include <lo6rs/configured_binary.hpp>
using namespace lo6rs::serialization;

// root is a registered reflected CObject; use the application's ordinary Context.
const auto& binary = default_binary_format();
binary.write_graph(output, root, context);
auto graph = binary.read_graph_strict(input, context);
// For owning trees use write_tree and read_tree_strict instead.
// Inspect a fresh stream without constructing application objects:
auto layout = binary.inspect(metadata_input);
```

The same implementation accepts a different configuration. For instance:

```cpp
auto configuration = BinaryConfiguration::dictionary();
configuration.sections = {BinarySection::classes, BinarySection::objects,
                          BinarySection::strings};
configuration.strings = StringRepresentation::length_varuint;
configuration.schema_strings = StringRepresentation::terminated;
configuration.class_names = StringRepresentation::dictionary;
configuration.integers = BinaryIntegerEncoding::zigzag_varuint;
configuration.collection_counts = BinaryIndexEncoding::fixed32;
configuration.string_offsets = BinaryOffsetEncoding::fixed64;
CompiledBinaryFormat custom(configuration);
custom.write_graph(output, root, context);
```

This is not a separate handwritten serializer. The configuration chooses
representations and physical order; the same session and `CType` traversal
implement them. Validation rejects omitted or duplicated required sections,
unused sections, invalid policy enums, dictionary references without a pool,
headers without a four-byte magic, and incompatible external-schema policies.
The compiled configuration is reusable. Each document gets an independent
session with mutable buffers, dictionaries and read plans. The existing Binary
must be present in `ConfiguredFormats`. No global or thread-local document
state is introduced; a session is synchronously borrowed by Context copies.

## Composition vocabulary

| Component | Choices |
| --- | --- |
| File envelope | Four-byte magic/revision and section offsets, or bare positional body |
| Sections | String dictionary, class dictionary, objects; any configured physical permutation |
| Strings | Fixed 32-bit length, varuint length, NUL termination, dictionary reference |
| String roles | Value default, class name, schema metadata, enum name, resource name |
| Dictionary IDs and frame lengths | Fixed 32-bit little endian or canonical unsigned varuint |
| String directory offsets | Fixed 32-bit or 64-bit little endian |
| Integer values | Fixed little endian or zigzag signed / unsigned varuint |
| Collection and graph table counts | Fixed 32-bit or varuint; custom index codec |
| Property collection structure | Counted or independently marked; public custom component |
| Graph envelope | Shared streamed tables or individually framed records; public custom component |
| Graph reference values | Legacy string/address representation or numeric file-local identity |
| Class schema source | Embedded, external positional, version-validated external positional |
| Property payload framing | Positional, length-prefixed, fixed-byte, terminated, escaped or quoted; public custom component |
| Schema reconciliation | Exact or compatible |

Role overrides default to the ordinary string representation. All dictionary
roles share one pool, deduplicated by exact bytes. There is no normalization.
The default Binary has fixed-width scalar values, varuint references/counts,
32-bit string offsets, and length-prefixed property payloads. Framing is
configurable: unframed schemas are smaller, but unknown fields cannot safely
be skipped. Boolean and IEEE floats retain their existing Binary encoding.
Fixed-size arrays use the selected property collection contract, including
its count or end-marker checks, not a new implicit-length codec.

The common `StreamDictionary` implementation assigns stable IDs independently
of how entries are stored. String entries use an offset directory plus blob;
class entries use parent-first recursive descriptors. Section assembly is
separate from their discovery order. These are the currently supported
component kinds, not an unrestricted format-description language. Custom
value, index, framing, property collection and auxiliary section components are now supported
through the shared [stream component API](stream-formats.md). Built-in class
schema and envelope mechanisms remain specialized pending migration.
The `describe_type` hook allows a consumer to supply a stable recursive wire
shape for a custom `CType` codec; existing custom codecs remain trusted code.
A custom codec that changes the standard representation must supply its own
shape even if it uses the same native storage type as a built-in.

For the newer consumer-defined stream components and revision-2 auxiliary
sections, see [stream format composition](stream-formats.md). The examples in
this document retain the original revision-1 byte contract.

## Single-pass writing

The writer uses the existing graph/tree traversal (including graph discovery,
identity checks, and transactional staging). When a class first appears,
its ancestors are registered before it, and its local selected property
layout is appended to the class buffer. Strings encountered in either schemas
or values are appended to the same string pool. Graph references use numeric
identities by default, not artificial decimal entries in that pool.

The writer finalizes the class count and optional title-wide dynamic type
vocabulary, then the string directory, calculates section offsets, and emits
header and sections in the configured physical order. No application object
or property getter is revisited to collect strings or classes. The existing
graph implementation stages per-node bodies; the document writer stages the
whole object section as well. This is not a low-memory streaming writer yet.
All validation/encoding occurs before output; a destination I/O failure can
still leave a partial file. Non-seekable output is supported.

## Candidate revision 1 wire layout

All fixed-width values are little endian. Header size is 44 bytes:

| Offset | Width | Meaning |
| ---: | ---: | --- |
| 0 | 4 | Magic (`LO6B` by default) |
| 4 | 4 | Format revision (`1`) |
| 8 | 4 | Representation/context flags |
| 12 | 8 | String section offset, or zero |
| 20 | 8 | Class section offset, or zero |
| 28 | 8 | Object section offset |
| 36 | 8 | Total document byte length |

Offsets are relative to document start, in the declared physical section
order; each section ends at the next section or total length. The header
checks the selected configuration, not a self-instantiating format DSL.
Flags (bit positions, least significant first): string representation 0–1;
index encoding 3; schema source 4–5; field framing 6; graph mode 7;
dynamic-property mode 8; collection-count encoding 9; integer encoding 10;
reference encoding 11; address32 graph identity 12; legacy resource-name
domain 13; string-offset width 14; class-name string representation 15–16;
schema string representation 17–18; enum-name representation 19–20;
resource-name representation 21–22; custom component flag 23; auxiliary
section flag 24; direct-object mode 25 (mutually exclusive with graph mode).
Other reserved bits must be zero. Enum codes
follow the declarations in `configured_binary.hpp` and `formats.hpp` for this
experimental revision. A custom magic/revision selects the same grammar with
application-chosen identification, not arbitrary new header grammar.

String section: configured count, N start offsets plus a terminal offset,
then concatenated bytes. Offsets are relative to the beginning of the blob.
IDs are zero-based. Repeated offsets represent the empty string; embedded
NUL is legal unless a terminated-string strategy was chosen. Each distinct
byte string must appear exactly once. Null optional values are distinct
from empty strings through their ordinary optional/pointer encodings.

Class section: configured class count; each record contains the class name,
parent ID plus one (zero means none), local property count, then each selected
wire property name and recursive type shape. A type shape is a tag string,
settings count and setting strings, child count and child shapes. Built-in
shapes represent scalar widths/signs, named enum choices, bitfield members,
fixed extents, sequence/map/optional children, object/ref semantics, resource
list names, strings, image and blob representations. Values are semantic
encodings, never native byte offsets, alignment or RTTI spellings. Constraints
such as numeric allowed ranges remain authoritative application validation;
this is a wire-layout schema, not a serialized executable class definition.
Selected compatibility-profile names and order are honored. A trailing dynamic
vocabulary count and tag/shape pairs describes the registered title vocabulary.
Class IDs are zero-based in the dictionary; a reference is ID plus one so zero
can represent a null tree object. Class-name references inside recursive type
shapes use names (and thus the configured string representation), allowing
forward and mutually recursive references without inheritance cycles.

Object section uses existing reflected table graph or owning tree semantics.
Graph: class-reference table, optional address32 identity table, object body
table; each table's count uses the configured count encoding. Sequential IDs
start at one, zero represents a null numeric reference. Tree: class reference
then body; null uses the null class representation. A bounded forest contains
zero or more consecutive roots with shared dictionaries; an empty forest has
a zero-length object section. Direct-object mode (flag 25) stores a class
reference followed by the ordinary direct body, without tree or graph discovery.
Its reader requires the exact class of the existing destination and validates
the full bounded extent before committing fields. Bare packed direct-object
I/O retains the legacy class-less body representation. Embedded graph values use
their declared schema, not separate graph identities. With framing, each
reflected field (including the dynamic bag, if enabled) begins with a byte
length encoded by the index strategy. Field names are not repeated in bodies.

## Schema compatibility and rejection

The reader validates the sections and dictionaries before application object
construction. On first use of a native class it validates inheritance and
compares stored wire names and recursive shapes against the selected native
schema, then caches the stored read order. Subsequent instances reuse that
order. In compatible mode, reordered properties decode correctly and newly
added native properties retain the object's construction defaults. A removed
stored property is rejected by default; an explicit `UnknownFieldPolicy::ignore`
may skip it only with bounded field framing. Strict loading rejects extra
fields. Incompatible types reject rather than guess conversions. Use existing
compatibility profiles/adapters for explicit migrations. Exact mode additionally
requires matching property order and count.

`inspect` validates metadata and skips the bounded object section without
constructing objects; it does not validate instance contents. It can inspect
metadata without the original dynamic title or graph identity context.
Full reads check context flags, dynamic type compatibility, field lengths,
section offsets, class IDs, bounds and complete object-section consumption.
Consecutive framed documents work on a non-seekable input stream.

**Not implemented:** lossless opaque property preservation/re-export, unknown
native class recovery, automatic numeric conversions, semantic version
migrations, arbitrary class-schema providers and header components, and
complete public format-DSL coverage. Consumer auxiliary section/dictionary
components exist, but their opaque-state provenance is not yet supported.
Preserving opaque bytes requires retaining the original string/class/object
identity mappings; do not silently discard them. The existing Text recovery
path remains unchanged. Class schemas are never executable definitions.

## Positional and provisional versioned formats

```cpp
CompiledBinaryFormat packed(BinaryConfiguration::packed());
// Same packed graph/tree bytes as format<Binary>(), including legacy string IDs.
auto historic = BinaryConfiguration::packed();
historic.schemas = BinarySchemaSource::versioned_external;
historic.strings = StringRepresentation::terminated;
historic.class_versions.emplace("Creature", 7);
CompiledBinaryFormat versioned(historic);
```

For the versioned strategy, each emitted non-null class header/name is followed
by a configured unsigned class version, checked against an explicit map or
trusted callback. Versions for layouts with inherited and embedded properties
must reflect their full required external layout. This is a provisional
representative positional format, **not verified Velocity compatibility**.
The precise historical identifiers, widths, framing, resource mappings and
cache-rebuild policy require the actual files/specifications. Rebuilding an
asset from authoritative Text is the consuming editor's policy, not the
binary parser's. Legacy raw documents do not gain a header, and retain the
original caller-selected identity context and external framing rules.

## Verification and next gates

`tests/configured_binary.cpp` covers the new public API, single-pass getter
counts, dictionaries, inheritance, schema evolution, alternative physical
order, role-specific strings, packed byte equivalence, version mismatches,
nonseekable concatenated documents, malformed input, budget rejection, tree
ownership, graph cycles and dynamic vocabulary. ALife's existing reproductive
acceptance scenario also reconstructs the checkpoint and level through the
candidate codec and compares deterministic continuation with the packed
control. No evolutionary feature was added for this work.

Before replacing `format<Binary>()` as the default throughout LO6RS, complete
opaque recovery and stable dictionary provenance, actual historical format
qualification, opaque provenance for consumer-defined dictionary/section components, allocation
and performance audits, and complete regression/fuzz/sanitizer qualification.
The current revision is intentionally experimental and not an archival format
freeze. Keep positional compatibility as a separate explicit profile.

## Recovery implementation plan (not yet implemented)

A Binary recovery implementation must not treat a captured byte span as an
independent `GenericValue`: the span may contain indices into every document-local
mapping. The existing `GenericData` is per-instance, while the string pool and
class layouts are per-document and `ObjectGraph` already retains original node
identities. The next slice should introduce an immutable, owned provenance
record shared by recovered values, rather than keeping a borrowed `Session` or
serializing a pointer to it. Read preparation must preserve original dictionary
entry order, type descriptors and the externally agreed configuration identity.
Class descriptors in the file are evidence, not authoritative C++ or script
class definitions.

Proposed incremental red tests:

| Slice | Acceptance contract |
| --- | --- |
| Known-class extra field, tree | A framed unknown value retains its exact bytes and declared recursive wire type. Edit a known string, causing new pool entries, then re-export and reconstruct using the authoritative class. Reject if the frame is not independently bounded. |
| Dictionary replay | Seed original string IDs in order (including unreferenced strings) before appending; preserve class IDs and original per-class wire layouts, not just names. Reordering native properties cannot silently reorder opaque payloads. |
| Graph provenance | A graph value may reference a node reachable only through opaque data. Export via the original `ObjectGraph` preserves its node IDs; root-only export, renumbering or merging unrelated provenance rejects until references are decoded and safely remapped. |
| Missing classes | Resolve a trusted authoritative definition on demand first; otherwise use a generated placeholder under a compatible registered base. Check inheritance, authorization and typed references across all instances before constructing; retain unknown wire layouts. |
| Explicit type descriptions | For supported wire shapes, reconcile into ordinary `CType` values with complete decoding and lossless semantic conversion; retain unknown or ambiguous shapes as opaque. Do not fabricate native constraints or defaults from a wire shape. |
| Consumer components | Custom dictionaries/sections must explicitly support provenance capture and replay, or prove opaque bytes independent of them. A custom format revision or a matching pointer address alone is not sufficient proof. Reject unsupported export rather than drop values. |
| Failure paths | Truncated frames, invalid IDs, incompatible profiles, duplicate class/field names, byte/depth budgets and failed authoritative loads leave existing direct objects and published ownership unchanged. |

Start with the default dictionary profile and a known-class extra field in an
owning tree. Extend the same semantic recovery machinery to graphs and missing
classes only after provenance replay is demonstrated. These are implementation
acceptance criteria, not claims of current capability. The existing native Text
and independent named/framed format recovery tests remain required. Until these
contracts are implemented, configured Binary deliberately rejects permissive
recovery; explicit skip/ignore is not lossless preservation.
