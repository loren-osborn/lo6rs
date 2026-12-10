# Composed Binary documents

This provisional public API implements the dictionary-based Binary document
format through the ordinary reflected codecs and tree/graph traversal. It is
not a new native type serialization system. `format<CBinary>()` still selects
its existing packed representation, preserving existing files, low-level
`CCodec<T, CBinary>` byte contracts and compile-time format tuples. Use
`default_binary_format()` for the Binary-specific interface or
`default_stream_binary()` for the common document facade. Both choose the
framed dictionary profile; neither redirects `format<CBinary>()`.

Read this guide when changing the Binary physical representation, schema
compatibility policy or recovery behavior. For the shared component interfaces,
see [Stream format composition](stream-formats.md).

## Contents

- [Usage](#usage)
- [What does the reader need to know?](#what-does-the-reader-need-to-know)
- [Composition vocabulary](#composition-vocabulary)
- [Implementation map](#implementation-map)
- [Single-pass writing](#single-pass-writing)
- [Candidate revision 1 wire layout](#candidate-revision-1-wire-layout)
- [Schema compatibility and rejection](#schema-compatibility-and-rejection)
- [Positional and provisional versioned formats](#positional-and-provisional-versioned-formats)
- [Verification and next gates](#verification-and-next-gates)
- [Recovery contract and remaining work](#recovery-contract-and-remaining-work)

## Usage

```cpp
#include <lo6rs/configured_binary.hpp>
using namespace lo6rs::serialization;

// root is a registered reflected CObject; use the application's ordinary Context.
const auto& binary = default_binary_format();
binary.writeGraph(output, root, context);
auto graph = binary.readGraphStrict(input, context);
// For owning trees use writeTree and readTreeStrict instead.
// Inspect a fresh stream without constructing application objects:
auto layout = binary.inspect(metadata_input);
```

The same implementation accepts a different configuration. For instance:

```cpp
auto configuration = CBinaryConfiguration::dictionary();
configuration.m_sections = {BinarySection::CLASSES, BinarySection::OBJECTS,
                          BinarySection::STRINGS};
configuration.m_strings = StringRepresentation::LENGTH_VARUINT;
configuration.m_schemaStrings = StringRepresentation::TERMINATED;
configuration.m_classNames = StringRepresentation::DICTIONARY;
configuration.m_integers = BinaryIntegerEncoding::ZIGZAG_VARUINT;
configuration.m_collectionCounts = BinaryIndexEncoding::FIXED32;
configuration.m_stringOffsets = BinaryOffsetEncoding::FIXED64;
CCompiledBinaryFormat custom(configuration);
custom.writeGraph(output, root, context);
```

This is not a separate handwritten serializer. The configuration chooses
representations and physical order; the same session and `CType` traversal
implement them. Validation rejects omitted or duplicated required sections,
unused sections, invalid policy enums, dictionary references without a pool,
headers without a four-byte magic, and incompatible external-schema policies.
The compiled configuration is reusable. Each document gets an independent
session with mutable buffers, dictionaries and read plans. The existing Binary
must be present in `ConfiguredFormats`. No global or thread-local document
state is introduced; a private non-movable operation scope owns the session and
its bound Context copy, which is destroyed before the session. Graph reads
resolve the existing representation/identity plan before consuming the outer
transport and reuse it for native reconstruction. Invalid independent-document
bindings or unsupported graph identity/envelope policies are rejected before
transport reads; this is not a promise that malformed data or every consumer
callback error can be detected without I/O.

## What does the reader need to know?

Choose the physical profile first. `readerKnowledge()` describes the
information that its reader needs, the information that reading can supply,
and subjects for which the representation offers identification or verification
evidence. It does not open a stream, fetch external dictionaries, construct
objects or verify any digest. It is a static analysis of a prepared profile,
not a complete inventory of actual document contents.

Use `analyze()` with facts that the application already possesses. A packed
positional object requires its external class schema. An embedded dictionary
profile instead describes how the schema and ordered keys can be obtained
from the document. A profile using an external string dictionary requires the
exact ordered dictionary; a digest can check the candidate but cannot recover
missing entries.

<!-- lo6rs-example: binary_reader_knowledge -->

```cpp
#include <lo6rs/configured_binary.hpp>
#include <cassert>
#include <lo6rs/memory.hpp>
#include <lo6rs/metadata_contract.hpp>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

using namespace lo6rs;
using namespace lo6rs::serialization;

int main() {
    const CKnowledgeFact schema{{KnowledgeKind::CLASS_SCHEMA, "document classes"},
                                KnowledgeFidelity::EXACT};
    const CCompiledBinaryFormat packed(CBinaryConfiguration::packed());
    const auto positional = packed.readerKnowledge();
    assert(!positional.analyze({}).complete());
    assert(positional.analyze({schema}).complete());
    assert(!positional.analyze({{schema.m_key, KnowledgeFidelity::APPROXIMATE}})
                .complete());

    auto configuration = CBinaryConfiguration::selfDescribing();
    assert(CCompiledBinaryFormat(configuration).readerKnowledge().analyze({}).complete());

    int provider_calls = 0;
    configuration.m_externalStrings =
        [&](const CContext&) -> std::optional<memory::Vector<std::string>> {
            ++provider_calls;
            return std::nullopt; // An actual read would need the agreed dictionary.
        };
    configuration.m_pStringDictionaryDigest = crc32_digest();
    const CCompiledBinaryFormat external(configuration);
    const auto plan = external.readerKnowledge();
    const CKnowledgeFact dictionary{{KnowledgeKind::STRING_DICTIONARY, "document strings"},
                                    KnowledgeFidelity::EXACT};
    const auto missing = plan.analyze({});
    assert(!missing.complete() && !missing.has(dictionary));
    const auto ready = plan.analyze({dictionary});
    assert(ready.complete());
    assert(std::find(ready.m_verifiable.begin(), ready.m_verifiable.end(), dictionary.m_key) !=
           ready.m_verifiable.end());
    assert(provider_calls == 0); // No session or provider invocation during analysis.
}
```

Here, supplying a fact to `analyze()` models the availability of information;
it does not install the dictionary or call its provider. A complete report
means the declared static prerequisites can be satisfied, not that a particular
file is valid or reconstructible. Actual reads still check bytes, limits,
digest evidence, schema compatibility and native reconstruction permissions.
Use `inspect()` on a separate input stream when you need section metadata and
verified dictionary evidence from an actual sectioned document. It consumes
one document, and may call external providers. Use `readGraph`, `readTree`, or
bounded direct-object operations for reconstruction.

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

The common `CStreamDictionary` implementation assigns stable IDs independently
of how entries are stored. String entries use an offset directory plus blob;
class entries use parent-first recursive descriptors. Section assembly is
separate from their discovery order. These are the currently supported
component kinds, not an unrestricted format-description language. Custom
value, index, framing, property collection and auxiliary section components are now supported
through the shared [stream component API](stream-formats.md). Built-in class
schema and envelope mechanisms remain specialized pending migration.
The `m_describeType` hook allows a consumer to supply a stable recursive wire
shape for a custom `CType` codec; existing custom codecs remain trusted code.
A custom codec that changes the standard representation must supply its own
shape even if it uses the same native storage type as a built-in.

A native descriptor deriving from `CCapabilityType` may implement
`capBinaryTypeLayout() const` returning `std::optional<CBinaryTypeLayout>`.
The erased `CType::binaryTypeLayout()` exposes this declaration; an absent
capability or `nullopt` leaves the ordinary resolver in charge. The explicit
configuration hook `m_describeType` takes precedence when it returns a layout.
This is trusted evidence for the descriptor's actual codec, not a migration
callback, an assertion supplied by the input, or authorization to accept a
schema mismatch. Descriptions must include all physically significant
parameters and nested shapes. For example, the application-owned ALife image
codec explicitly declares the historical `image-v1` tag (no settings or
children), so its existing dictionary documents remain valid. The tag is no
longer inferred from native image storage or `TypeKind::IMAGE`.
The existing opaque-recovery allowlist still recognizes historical `image-v1`
evidence; custom tags do not automatically become eligible for opaque replay.
See [application authority](asset-contexts.md#application-authority-over-binary-mismatches).

For the newer consumer-defined stream components and revision-2 auxiliary
sections, see [stream format composition](stream-formats.md). The examples in
this document retain the original revision-1 byte contract.

## Implementation map

`configured_binary.hpp` is the convenience entry point. For changes to one
mechanism, start with its owning header in `include/lo6rs/binary/`:

| Header | Responsibility |
|---|---|
| `policies.hpp`, `layouts.hpp` | Representation choices and semantic schema/inspection records |
| `header.hpp` | Public header-codec contract and default fixed-extent encoding |
| `configuration.hpp`, `plan.hpp` | Profile settings, validation, component binding and section dependency order |
| `type_description.hpp` | Map native reflected types to semantic wire descriptions |
| `string_dictionary.hpp` | Encounter-ordered string pool and offset directory |
| `class_metadata_codec.hpp` | Physical class metadata strings, counts and recursive type shapes; borrows the configured value session without class registration |
| `class_dictionary.hpp` | Class IDs, schema evidence, native field reconciliation and class section orchestration |
| `recovery.hpp` | Retained dictionary evidence and replay eligibility |
| `session.hpp` | One document's dictionary and codec services, opaque evidence capture/replay |
| `document_transport.hpp` | Reflection-independent header validation and bounded section assembly/reading |
| `reader_knowledge.hpp` | Static knowledge planning from validated configuration and section order; no document state or native object definition |
| `document.hpp` | Compiled profile, scoped physical session/Context ownership and graph, tree, forest and direct-object entry points |
| `io.hpp` | Checked section input and dictionary count helpers |

A compiled format owns immutable components. A document session owns its
string pool, class dictionary and custom section states; these borrow the
compiled components for the duration of one synchronous operation. The class
dictionary normally uses the same value session as the object body, so schema
strings and application strings share a pool when the selected string codec
uses one. Dedicated class metadata string/index components, when configured,
encode those records independently of the object string pool. The type description is semantic
wire evidence, not a reconstructed native type or a native factory.

Profile-aware class-name lookup is shared with graph and tree reconstruction
through `detail/class_names.hpp`. This avoids a dependence on graph traversal
in the type-description implementation. Physical string dictionaries and
header codecs do not depend on reflection or the configured format registry.
The document transport does not import native object definitions. It accepts
encoded sections and returns validated section bytes. The session, rather
than the transport, encodes and decodes dictionaries and auxiliary states
in dependency order.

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
order; each section ends at the next section or total length. The reader
validates the whole offset directory (including disabled slots) before
consuming any section payload. The header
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
follow the declarations in `binary/policies.hpp` and `formats/sessions.hpp` for this
experimental revision. A custom magic/revision selects the same grammar with
application-chosen identification. Revision 2 and later can instead select a
public `CStreamBinaryHeaderCodec` through `CBinaryConfiguration::m_pHeaderComponent`.
The codec supplies a fixed encoded extent for the agreed section inventory and
paired read/write operations over `CStreamBinaryHeader`. Header fields are
validated by the common document reader; the codec does not own object traversal.
The default codec retains revision-1 bytes. See `tests/configured_binary/headers.cpp`
for an independent network-order header with concatenated-stream tests.

String section: configured count, N start offsets plus a terminal offset,
then concatenated bytes. Offsets are relative to the beginning of the blob.
IDs are zero-based. Repeated offsets represent the empty string; embedded
NUL is legal unless a terminated-string strategy was chosen. Each distinct
byte string must appear exactly once. Null optional values are distinct
from empty strings through their ordinary optional/pointer encodings. The
section byte budget includes the encoded count, all offsets and the blob;
readers reject oversized sections before copying them into the string pool.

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
stored property is rejected by default; an explicit `UnknownFieldPolicy::IGNORE`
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

**Implemented recovery:** default revision-1 framed dictionary documents can
retain unknown fields of known native classes in trees and graphs. Use
`readTreePermissive<Bases...>` or `readGraphPermissive<Bases...>` on
`default_stream_binary()` (include `<lo6rs/configured_stream.hpp>`). The
lower-level configured Binary API accepts `UnknownFieldPolicy::PRESERVE`.
Use the original `CObjectGraph` overload for graph export. See the recovery
contract below. Unknown native class recovery, automatic numeric conversions,
semantic migrations, arbitrary class-schema providers and complete public
format-DSL coverage remain unimplemented. Class schemas are never executable
definitions.

## Positional and provisional versioned formats

```cpp
CCompiledBinaryFormat packed(CBinaryConfiguration::packed());
// Same packed graph/tree bytes as format<Binary>(), including legacy string IDs.
auto historic = CBinaryConfiguration::packed();
historic.m_schemas = BinarySchemaSource::VERSIONED_EXTERNAL;
historic.m_strings = StringRepresentation::TERMINATED;
historic.m_classVersions.emplace("Creature", 7);
CCompiledBinaryFormat versioned(historic);
```

For the versioned strategy, each emitted non-null class header/name is followed
by a configured unsigned class version, checked against an explicit map or
trusted callback. Versions for layouts with inherited and embedded properties
must reflect their full required external layout. This is a provisional
representative positional format, **not verified external compatibility**.
The precise historical identifiers, widths, framing, resource mappings and
cache-rebuild policy require the actual files/specifications. Rebuilding an
asset from authoritative Text is the consuming editor's policy, not the
binary parser's. Legacy raw documents do not gain a header, and retain the
original caller-selected identity context and external framing rules.

## Verification and next gates

`tests/configured_binary/` covers the new public API, single-pass getter
counts, dictionaries, inheritance, schema evolution, alternative physical
order, role-specific strings, packed byte equivalence, version mismatches,
nonseekable concatenated documents, malformed input, budget rejection, tree
ownership, graph cycles and dynamic vocabulary. ALife's existing reproductive
acceptance scenario also reconstructs the checkpoint and level through the
candidate codec and compares deterministic continuation with the packed
control. No evolutionary feature was added for this work.

Before replacing `format<CBinary>()` as the default throughout LO6RS, complete
opaque recovery and stable dictionary provenance, actual historical format
qualification, opaque provenance for consumer-defined dictionary/section components, allocation
and performance audits, and complete regression/fuzz/sanitizer qualification.
The current revision is intentionally experimental and not an archival format
freeze. Keep positional compatibility as a separate explicit profile.

## Recovery contract and remaining work

Default framed dictionary Binary now retains immutable, shared provenance
for opaque fields. It includes the original ordered strings, recursive class
schemas, resource-name domain and tree/graph/direct-object mode. The reader
captures the bounded payload, not a borrowed stream. On export the original dictionaries
are seeded before traversal; new entries append. The stored layout controls
positional field order. All original graph nodes and identity bindings are
retained by the originating `CObjectGraph`, including opaque-only targets.

```cpp
// With registered native Base and a stream of default dictionary Binary:
const auto& binary = default_stream_binary();
auto graph = binary.readGraphPermissive<Base>(input);
// Edit understood native properties normally.
binary.writeGraph(output, graph); // NOT graph.root()
```

Unknown opaque Binary payloads cannot be edited through the generic editor,
promoted or remapped yet. Known native properties of the same document can
be edited and re-exported under the supported retained-provenance contract. Missing native classes, altered profiles, consumer sections and
dynamic-property vocabulary are not supported by this recovery slice.
Independent recovered documents cannot be mixed, and new instances missing
required retained fields reject. Even an opaque-free root of a recovered
forest retains the shared provenance if another root captured an opaque field.
A forest and a single-root tree share the owning-tree representation and
provenance kind; direct-object mode is distinct and cannot be replayed as a
tree or graph.

For bounded direct-object recovery, use
`read_object_permissive<Bases...>(input, size, destination, context)` and
`encodeObject(destination, context)`. Provenance is attached inside the
native assignment transaction after population finalization, including when
only a known embedded value captured an unknown field. Truncation, trailing
bytes and failing recovery metadata callbacks leave the previous destination
and its provenance unchanged under the ordinary rollback contract. Direct
recovery requires an independent context (no external object IDs, resolvers
or graph/tree callbacks), and unknown fields whose stored type shape is not
a recognized reference-independent scalar/collection shape reject.
In particular, an opaque object-reference or embedded-object field rejects
in direct mode even if its payload might be null/reference-free. Known
embedded fields can still be decoded normally. Strict direct I/O retains its
existing externally bound reference support. Opaque graph references require
the original owning graph.

For bounded forests, use
`read_tree_section_permissive<Bases...>(input, size, context)` followed by
`encode_tree_section(roots, context)`. All roots share one immutable dictionary
snapshot and the ordinary population finalizer. A failed read returns no
partial forest, and a nonseekable read consumes only its supplied extent.
Strict reads still reject unrecognized fields; explicit skip/ignore is not
lossless preservation. The document byte limits and ordinary callback rollback
contracts continue to apply. Byte identity is tested for unchanged fixtures,
not guaranteed for every possible document or application callback.

| Slice | State / acceptance contract |
| --- | --- |
| Known-class framed tree fields | Implemented; embedded and owning children, original bytes, known edits, truncation and incompatible provenance tested. |
| Dictionary replay | Implemented for default revision 1; original strings and class layouts retained. |
| Graph provenance | Implemented for known classes; original graph export, opaque-only targets and both identity encodings tested. |
| Missing classes | Open: trusted definition resolution or generated placeholder under compatible authorized base; class-wide constraints before construction. |
| Explicit type descriptions | Open: complete lossless decoding into ordinary `CType` values, with unsupported shapes kept opaque. |
| Consumer components | Open: explicit provenance contracts or proof of independence; unsupported profiles fail closed. |
| Direct/forest recovery | Implemented for known classes/default profile; transactional direct reads, reference-independent opaque shapes, shared forest provenance, bounded extent and mixed-provenance rejection. |
| Qualification | Open: full final-source regression, allocation failures, fuzz/sanitizer and supported platform matrix. |
