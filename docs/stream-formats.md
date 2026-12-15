# Stream format composition

For trusted, application-specified byte-oriented records without a native document
envelope, see [ordered positional record layouts](record-layouts.md). They bind
composed value representations in an explicit field order and can use earlier
values to determine later extents. For independent line-oriented lexical
records, see [bounded ordered line grammar](ordered-line-grammar.md).

LO6RS separates reflected traversal, semantic values, representation
components, per-document state and physical layout. The common component
families cover value and index encodings, payload framing, property
collections, dictionaries, section dependencies, graph envelopes and document
profiles. The native `CFormat`/`ConfiguredFormats` contracts and the existing
Text grammar are also supported. No `format<CText>()`, `format<CBinary>()` or
`format<CWire>()` call is redirected by compiling a document profile.

Start with [the default document profiles](#default-document-profiles) for
ordinary usage; consult the [component vocabulary](#component-vocabulary)
and bit cursor details when implementing a specific representation. The
[persistence decision guide](persistence-guide.md) helps choose the API; the
[advanced workflow guide](advanced-workflows.md) connects complete programs
with their contracts and failure tests.

Read this guide when selecting a document profile, defining a new encoding,
or combining existing codecs. For Binary's physical layout and schema rules,
see [Composed Binary](configured-binary.md). For recovered design intent and the remaining
multi-destination, external-dictionary and nested-encoding gaps, see the
[composable serialization research note](research/composable-serialization-2026-12-06.md).

For the agreed future architecture, including reader knowledge and negotiated Wire,
see [serialization design (2026-12-07)](serialization-design-2026-12-07.md).
The current Wire codecs remain static. For application-selected modes and
virtual root/direct-object policy, see [named serialization modes](named-serialization.md).

## Contents

- [Default document profiles](#default-document-profiles) and [bounded object and forest operations](#bounded-object-and-forest-operations)
- [Bounded bit cursors](#bounded-bit-cursors)
- [Bit-framed reflected direct objects](#bit-framed-reflected-direct-objects)
- [Named application modes and class selection](named-serialization.md)
- [Portable physical profile declarations](#portable-physical-profile-declarations)
- [Component vocabulary](#component-vocabulary) and [source locations](#component-source-locations)
- [Native format infrastructure](#native-format-infrastructure)
- [Boundary contracts and payload composition](#boundary-contracts-and-payload-composition)
- [Existing Text and Wire grammars](#existing-text-and-wire-grammars)
- [Composed Binary](#composed-binary)
- [Counted versus count-free property collections](#counted-versus-count-free-property-collections)
- [Consumer-defined dictionary sections](#consumer-defined-dictionary-sections)
- [Migration status and non-goals](#migration-status-and-non-goals)
- [Dictionary, schema and section services](#dictionary-schema-and-section-services)
- [Wire negotiation and session prototypes](#wire-negotiation-and-session-prototypes)
- [Reflected representation and Text grammar controls](#reflected-representation-and-text-grammar-controls)
- [Historical verification](#verification-of-the-preceding-stream-component-checkpoint-d33389a)

## Default document profiles

`<lo6rs/configured_stream.hpp>` provides a shared document interface. Use
`default_stream_text()`, `default_stream_binary()` and `default_stream_wire()`
for new tree and graph I/O. Their factories are ordinary public
`CDocumentConfiguration` values compiled into immutable `CPreparedSerializationPlan`
plans. `CDocumentConfiguration::packed()` selects the historical positional
Binary bytes. The legacy `CFormat` APIs remain unchanged; in particular
`format<CBinary>()` does not silently start writing the dictionary format.
The facade also provides bounded direct-object and multi-root tree-section
I/O. Use the Binary-specific `inspect` API for dictionary inspection.

### Named serialization modes

Include `<lo6rs/serialization/modes.hpp>` for an application-owned
`CSerializationRegistry`. Each registry initially maps `DefaultSerializationTypes::TEXT`
(0), `BINARY` (1) and `WIRE` (2) to the existing compiled default profiles.
Use an ordinary application enum with distinct unsigned values, or explicitly
convert a scoped enum to `unsigned int`. These are local request IDs, not
stored format tags or negotiated protocol identifiers.

`registerMode(id, configuration)` rejects an existing ID, including the
three reserved IDs. `replaceMode(id, configuration)` explicitly replaces an
existing plan, including a standard mode; failed preparation preserves the
previous mapping. `lookup(id)` rejects unknown IDs and returns an owning
snapshot of the immutable prepared plan. Registry instances are independent;
configure them before sharing or synchronize concurrent mutation externally.
The read-only `default_serialization_registry()` provides standard modes
without application-specific registration. Explicit configured operations
remain available and unchanged.

### Class-specific selection

`CObject::serialize(mode, registry, context)` stages a direct-object payload
and returns its bytes. `deserialize(input, size, mode, registry, context)`
restores an existing object from a bounded payload. Both use
`CSerializationRegistry::select(object, mode)` before any document I/O.
The context and registry arguments can be omitted for standard operations
(the registry may also be passed without a context).

Override `selectSerialization(unsigned int, const CSerializationRegistry&,
CSerializationRegistry::Plan) const` to reject a request by returning an
empty plan, return the supplied plan, look up another registered plan, or
return an independently prepared plan. For example, inside a reflected
asset class:

```cpp
CSerializationRegistry::Plan selectSerialization(
    unsigned int mode, const CSerializationRegistry& registry,
    CSerializationRegistry::Plan plan_ptr) const override {
    if (mode == DefaultSerializationTypes::TEXT)
        return {};
    if (mode == SAVE_GAME)
        return registry.lookup(COMPACT_SAVE);
    return CObject::selectSerialization(mode, registry, std::move(plan_ptr));
}
```

Here `SAVE_GAME` and `COMPACT_SAVE` are application enum values registered
by the host. The original mode must exist even if an override redirects it.
Selection is synchronous and should depend on information available before
both reading and writing; it must not depend on values yet to be decoded.
Native subclasses and generated bridges inherit ordinary C++ overrides.
An explicit configured operation bypasses this named policy by design;
this is not an access-control mechanism.

For tree or graph roots, select the plan once using `registry.select(root,
mode)` and invoke the appropriate compiled operation. Before a new root
exists, the reader must know the selected plan from host policy or an outer
format contract, rather than calling a virtual function on an unconstructed
object. Default document traversal does not automatically switch plans for every
embedded or referenced object. Explicit inline selection and opt-in nested
selection for supported native Text and bounded Binary/Wire profiles are
implemented; see [named modes](named-serialization.md#opt-in-nested-text-document-bodies)
and [bounded embedded bodies](named-serialization.md#opt-in-bounded-binary-and-wire-embedded-bodies).
An independently framed nested direct payload requires a matching reader
plan; it does not create an automatic cross-payload graph or transaction.
General nested selection for arbitrary profiles remains future work.

The following complete example is compiled and run by CTest.

<!-- lo6rs-example: stream_profiles -->

```cpp
#include <lo6rs/configured_stream.hpp>
#include <cassert>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

struct CActor : CObject {
    std::string m_name = "Scout";
    std::string m_future = "retained note";
    std::vector<int> m_steps{12, 34};
    LO6RS_DECLARE_CLASS(CActor, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CActor, "Actor", "Actor")
LO6RS_PROPERTY_NAMED(m_name, "name", "Name", string_type());
LO6RS_PROPERTY_NAMED(m_steps, "steps", "Steps", sequence_type<int>(integer_type<int>()));
LO6RS_PROFILE("future", "Future",
              {{"name", "Name"}, {"steps", "Steps"},
               CSerializedField::adapt<CActor, std::string>(
                   "Future Note", string_type(), [](const CActor& a) { return a.m_future; },
                   [](CActor& a, std::string v) { a.m_future = std::move(v); })});
LO6RS_END_CLASS()

int main() {
    CActor actor;
    for (const auto* profile_ptr : {&default_stream_text(),
                                &default_stream_binary(),
                                &default_stream_wire()}) {
        std::stringstream data;
        profile_ptr->writeGraph(data, actor);
        auto graph = profile_ptr->readGraphStrict(data);
        assert(dynamic_cast<CActor&>(graph.root()).m_steps == actor.m_steps);
    }
    auto config = CDocumentConfiguration::text();
    auto& text = std::get<CStreamConfiguration>(config.m_profile);
    text.m_textSyntax = CTextSyntax{'[', ']', '{', '}', ':', ',', "  "};
    text.m_pCollections = text_collection(TextCollectionLayout::COMPACT);
    CPreparedSerializationPlan custom(config);
    std::stringstream data;
    custom.writeTree(data, actor);
    auto restored_ptr = custom.readTreeStrict(data);
    assert(dynamic_cast<CActor&>(*restored_ptr).m_name == actor.m_name);
    // A direct object updates an existing instance, with no graph traversal.
    auto body = custom.encodeObject(actor);
    std::istringstream body_input(body);
    CActor destination;
    destination.m_name = "Before";
    custom.readObjectStrict(body_input, body.size(), destination);
    assert(destination.m_name == actor.m_name);
    // A forest shares a single session and identity set across its roots.
    CActor other;
    other.m_name = "Second";
    const CObject* roots[] = {&actor, &other};
    auto forest = default_stream_binary().encodeTreeSection(roots);
    std::istringstream forest_input(forest + "tail");
    auto loaded = default_stream_binary().readTreeSectionStrict(
        forest_input, forest.size());
    assert(loaded.size() == 2 && forest_input.peek() == 't');
    // For known-class opaque Binary recovery, retain the original graph.
    std::stringstream archive;
    default_stream_binary().writeGraph(archive, actor);
    const auto original = archive.str();
    auto recovered = default_stream_binary().readGraphPermissive<CActor>(archive);
    std::ostringstream replay;
    default_stream_binary().writeGraph(replay, recovered);
    assert(replay.str() == original);
    // A later profile adds a field not present in the ordinary profile.
    CContext future;
    future.select(CActor::GetStaticClassInfo(), "future");
    const auto& binary = default_stream_binary();
    auto future_body = binary.encodeObject(actor, future);
    std::istringstream future_input(future_body);
    binary.readObjectPermissive<CActor>(future_input, future_body.size(), destination);
    assert(destination.genericProperties().size() == 1);
    assert(binary.encodeObject(destination) == future_body);
    destination.m_name = "Edited Scout";
    auto changed_body = binary.encodeObject(destination);
    std::istringstream changed_input(changed_body);
    CActor authoritative;
    binary.readObjectStrict(changed_input, changed_body.size(), authoritative, future);
    assert(authoritative.m_name == destination.m_name && authoritative.m_future == actor.m_future);
    auto future_forest = binary.encodeTreeSection(roots, future);
    std::istringstream recovery_input(future_forest);
    auto recovered_roots = binary.readTreeSectionPermissive<CActor>(
        recovery_input, future_forest.size());
    const CObject* recovered_forest[] = {recovered_roots[0].get(), recovered_roots[1].get()};
    assert(binary.encodeTreeSection(recovered_forest) == future_forest);
}
```

### Bounded object and forest operations

`encodeObject` encodes one existing object's reflected body; it does not
traverse borrowed or shared graph references. As with legacy direct-object
I/O, externally identified references require the caller's reference context.
`readObjectStrict(in, size, target, context)` reconstructs into an existing
authoritative object. The complete caller-supplied extent must be consumed
before staged fields are committed, including for nonseekable streams. A
truncated or overlong extent rejects without publishing native assignments.
The normal rollback limits for trusted custom callbacks still apply.

`encodeTreeSection(span, context)` encodes an ordered forest in one session.
An empty forest is legal. Shared identity across roots, null roots and non-null
borrowed references are rejected by the existing tree contract. The corresponding
`readTreeSectionStrict(in, size, context, expected)` reads exactly the supplied
extent and does not read into the next enclosing record. A single-root forest
has the same bytes as `write_tree`. Text, Wire and packed Binary preserve the
legacy body/forest encodings; dictionary Binary shares the dictionaries across
all roots. Sectioned Binary direct-object documents use header flag 25 and a
root class reference, so tree/graph readers reject them. Native lexical Text
also supports `readObjectPermissive<Bases...>` and
`readTreeSectionPermissive<Bases...>`; changed lexical/value profiles and
Wire recovery fail closed. Default framed dictionary Binary supports
known-class opaque recovery for all four document operations via the facade.
Direct-object recovery disallows external reference contexts and opaque
reference-dependent shapes; forest recovery shares provenance across roots.
See [the recovery contract](configured-binary.md#recovery-contract-and-remaining-work).
No arbitrary external stream format is
assumed recoverable merely because its fields can be skipped.

The default profiles share value, collection, dictionary and (for the
positional formats) graph-envelope components. The Text scanner and object
reader use the same `CTextSyntax`: object and collection brace/bracket pairs
may be exchanged, assignment may be `=` or `:`, separators `;` or `,`, and
indentation is spaces/tabs (up to 32 bytes). This is deliberately a bounded
lexical vocabulary, not an arbitrary tokenizer or grammar plug-in. Native
punctuation with either supported collection layout permits the existing
strict/permissive unknown-data workflow. Changed punctuation or changed
value codecs reject opaque recovery rather than reinterpreting opaque data.

Graph envelopes are selectable independently in Binary and Wire. The default
`table_graph_envelope()` reads headers and leaves bodies to the shared
reconstructor, preserving existing bytes. `framed_graph_envelope(count, frame)`
interleaves class, identity and bounded body records; for example:

```cpp
auto config = CDocumentConfiguration::wire();
std::get<CStreamConfiguration>(config.m_profile).m_pGraphEnvelope =
    framed_graph_envelope(network_index32(), length_framed_field(varuint_index()));
CPreparedSerializationPlan alternative(config);
```

A consumer may implement `CStreamGraphEnvelopeCodec` for a different physical
layout. A streamed reader returns headers only and provides body and end
boundaries; a staged reader returns headers plus body bytes. The core owns
root-first discovery, identity validation, construction and rollback. Inline
Text graphs still use the lexical discovery grammar. Changing dictionary
Binary's envelope requires a distinct revision; Wire requires an externally
agreed profile. Neither implies historical external compatibility.

## Bounded bit cursors

`<lo6rs/stream/bit_cursor.hpp>` provides independent `CBitWriter` and
`CBitReader` over caller-owned byte spans. These are initial transport
primitives used by the bit components below. Separate stream-backed cursors
are now integrated in an opt-in [known-layout direct-object fixture](#bit-framed-reflected-direct-objects);
portable reflected profile declarations and graph integration remain open. The current
Text/Binary/Wire bytes are unchanged.

- Packing order in each physical octet (`StreamBitOrder`) and the order of
  significant bits in an unsigned value (`StreamValueBitOrder`) are independent.
  Widths 0–64 are supported; zero-width writes require a zero value. Narrowing
  rejects overflow; no truncation is implicit. Byte ordering for multi-byte
  scalars is a separate codec responsibility.
- Writer limit is a maximum meaningful bit extent; reader extent is exact.
  `position()` counts meaningful bits, including internal alignment padding.
  `remaining()` is the remaining budget/extent, not a validity check.
- Raw aligned byte transfers use block copying and preserve octets regardless
  of packing order. An unaligned byte transfer is rejected, not silently
  aligned. `alignToByte()` writes or checks a specified zero/one padding
  pattern within the bit extent; `skipBits()` explicitly discards a known
  number of reader bits without validating them.
- Writer `finish()` sets unused bits of its last physical octet to the chosen
  pattern and closes the writer. It does not add to the meaningful extent.
  Reader `verifyFinalPadding()` checks those unused bits only after consuming
  the exact extent. Retain the bit count when publishing the rounded-up byte
  span if the format cannot otherwise determine the count. Neither operation
  touches following octets. Destruction does not finalize or publish data.
- Operations return `StreamBitError` (`NONE` on success); invalid parameters,
  widths, overflow, bounds, alignment and padding leave output and cursor
  position unchanged. An invalid constructor extent/order is reported on use.
  The cursors do not allocate, throw, or own storage. They are noncopyable;
  backing storage must outlive them and must not be concurrently modified.
  Deliberate overlapping aligned byte transfers are supported.

For example, the packed Boolean, enum, five-bit integer and six-bit integer
below cross a byte boundary without a native C++ bitfield. Check each result
before continuing, and publish only the written bytes after success:

```cpp
using namespace lo6rs::serialization;
std::array<std::byte, 2> bytes{};
CBitWriter writer(bytes, 15, StreamBitOrder::MOST_SIGNIFICANT_FIRST);
constexpr auto high = StreamValueBitOrder::MOST_SIGNIFICANT_FIRST;
if (writer.writeBits(1, 1, high) != StreamBitError::NONE ||
    writer.writeBits(5, 3, high) != StreamBitError::NONE ||
    writer.writeBits(19, 5, high) != StreamBitError::NONE ||
    writer.writeBits(25, 6, high) != StreamBitError::NONE ||
    writer.finish(StreamPaddingBit::ZERO) != StreamBitError::NONE) {
    // Report the failure; do not publish this partial payload.
} else {
    // bytes: D9 B2; writer.position(): 15 meaningful bits.
}
```

The focused `lo6rs_bit_cursor_tests` includes golden bytes, all widths and
starting offsets under both packing and significance orders, limits, explicit
padding, unchanged state on error, byte transfers, skipping and empty extents.
No claim of whole-library exception-free or RTTI-free support follows from
this standalone primitive.

### Composing bit and byte codecs

For inclusive bounds and reflected packed groups, see [packed heterogeneous
records](packed-records.md). The standalone bounded codec handles zero-width
singletons and prefix-dependent compact integers on these same cursors.

`<lo6rs/stream/bit_components.hpp>` adds `CBitUnsignedCodec`, a fixed-width
unsigned value codec (1–64 bits). It declares `FIXED_BITS` with a nonzero
`m_fixedBits`, rather than reporting a rounded-up `FIXED_BYTES` extent.
The general boundary validator understands both units, while the existing
byte-stream validators reject bit-only contracts, even when the bit count
happens to be divisible by eight. Value significance belongs to the codec;
packing order and position belong to the shared cursor. Multiple codec
instances can read, write or independently skip their fields without
implicitly aligning or flushing between them.

Existing byte codecs can operate in an aligned window with an independently
known byte extent via `write_aligned_payload()` and `read_aligned_payload()`.
For example, the following stages a three-bit field, a five-bit field and a
network-order index into one cursor. In production, handle errors before
publishing the payload; byte continuations use the existing `CError` contract.

```cpp
using namespace lo6rs::serialization;
std::array<std::byte, 5> bytes{};
CBitWriter writer(bytes, 40, StreamBitOrder::MOST_SIGNIFICANT_FIRST);
const CBitUnsignedCodec first(3, StreamValueBitOrder::MOST_SIGNIFICANT_FIRST);
const CBitUnsignedCodec second(5, StreamValueBitOrder::MOST_SIGNIFICANT_FIRST);
if (first.write(writer, 5) != StreamBitError::NONE ||
    second.write(writer, 22) != StreamBitError::NONE)
    throw CError("packed field write failed");
write_aligned_payload(writer, 4, [](std::ostream& out) {
    network_index32()->write(out, 0x12345678);
});
if (writer.finish(StreamPaddingBit::ZERO) != StreamBitError::NONE)
    throw CError("packed payload finalization failed");
// B6 12 34 56 78
```

A reader can use the same codecs and `read_aligned_payload(reader, 4, ...)`,
or skip the known 32-bit index extent. The bridge preflights alignment and
bounds before invoking a callback. Writes are staged and must produce exactly
the requested extent; reads use a bounded private stream and must consume the
entire extent. Failed callbacks do not advance the cursor or publish bytes.
Semantic effects inside callbacks are the caller's responsibility: stage them
before publication, do not reenter the cursor, mutate its storage, retain the
stream or suppress I/O errors. Neither bridge inserts alignment, a length
prefix, or any other wire bytes. Use explicit `alignToByte()` when needed.

The bridge buffers only the requested byte window; it is not a zero-copy or
stream-backed transport. Direct aligned cursor byte operations still use
block copying. `byteWriteStatus()` and `peekBytes()` expose preflight and a
non-owning aligned read view for later adapters. The bit cursor itself remains
allocation-free and exception-free; the higher-level bridges may allocate and
throw. Signed integer encodings and stream-backed cursors are available as
described below; integration into prepared reflected document plans remains
outstanding. Variable bit-length framing is described below.
The `lo6rs_bit_component_tests` exercises mixed golden bytes, exact extent,
legacy byte-contract rejection, rollback, independent skipping, full-width
values and a quoted Base64 frame followed by a packed field.

### Bit-length-prefixed payloads

`<lo6rs/stream/bit_frames.hpp>` provides `CBitLengthFrame`. It carries a
meaningful **bit** count followed by exactly `ceil(bit_count / 8)` packed
bytes. Configure the independent byte-oriented index codec for the count,
physical packing order and required final padding. For example:

```cpp
const CBitLengthFrame frame(varuint_index(),
                            StreamBitOrder::MOST_SIGNIFICANT_FIRST,
                            StreamPaddingBit::ZERO);
CSerializationOptions context;
std::ostringstream out;
frame.write(out, context, 3, [](CBitWriter& writer) {
    if (writer.writeBits(5, 3, StreamValueBitOrder::MOST_SIGNIFICANT_FIRST) !=
        StreamBitError::NONE)
        throw CError("bit payload write failed");
});
// 03 A0: three meaningful bits, five final padding bits.
std::istringstream in(out.str());
frame.read(in, context, [](CBitReader& reader) {
    std::uint64_t value = 0;
    if (reader.readBits(value, 3, StreamValueBitOrder::MOST_SIGNIFICANT_FIRST) !=
            StreamBitError::NONE || value != 5)
        throw CError("unexpected bit payload");
});
```

The complete frame declares `BIT_LENGTH_PREFIX`, a byte-aligned envelope,
not a raw `FIXED_BITS` field. It is binary-only even when the count is
encoded as decimal. Ordinary byte transformations (including quoted Base64)
can wrap the entire envelope through their continuations, preserving its
meaningful bit extent. Internal alignment padding counts toward the extent;
final padding does not. Final padding is always verified, even when skipping.

The writer takes a known exact bit count and stages the count and payload
before publication. Invalid extent, incomplete payload or callback failure
publishes nothing. Actual output transport errors can leave partial output.
The reader checks the count against the payload byte budget, reads exactly the
rounded bytes and validates final padding before invoking its continuation;
that continuation must consume all meaningful bits. Failed reads do not rewind
the outer stream or roll back arbitrary semantic effects. Callbacks must check
cursor operation results and may not finalize or retain the cursor. The trusted
index codec's prefix overhead is excluded from `m_maxGraphBytes`, as in existing
length-prefixed byte fields. The `skip()` operation requires neither seeking
nor payload-sized allocation, but checks truncation and padding.

The original methods are staged bridges into real sequential byte streams.
The streaming alternatives below share a direct cursor. Dynamic writer extents,
direct bitwise framing between unaligned fields and reflected document-level
profile construction remain future increments. Existing default formats are
unchanged. `lo6rs_bit_frame_tests` covers mixed bit/byte frames, empty and
concatenated frames, both packing orders and padding values, Base64 nesting,
non-seekable input, budget/extent failures and independent skipping.

### Stream-backed mixed bit and byte execution

`<lo6rs/stream/bit_stream.hpp>` provides `CStreamBitWriter` and
`CStreamBitReader` over borrowed `std::ostream`/`std::istream`. Select a
maximum write or exact read bit extent and packing order at construction.
Only one pending/cached octet is retained; aligned raw octets are transferred
in bounded chunks. No seeking or independent access to the stream is permitted
while the cursor owns it. `finish()` emits any final partial octet without
increasing the meaningful extent or flushing the host stream. Destruction
never publishes a pending byte. Preflight validation errors do not advance
state. I/O failure is terminal (`StreamBitError::IO_FAILURE`); a failed bit
read preserves its result, but a failed byte transfer may have partially
filled its destination. Stream exceptions propagate with terminal cursor
state. Discard a failed operation rather than using position as a retry offset.

`CBitLengthFrame::writeStreaming()` and `readStreaming()` use these cursors
with exactly the existing frame bytes. A streaming writer may already have
published its prefix and some payload on callback/transport failure. A
streaming reader checks final padding and exact consumption **after** its
callback, so stage semantic changes until the whole frame succeeds. The
original staged read/write methods remain available. `write_aligned_payload`
and `read_aligned_payload` overloads bridge existing byte codecs with known
extents; the reader consumes the bytes before invoking its callback, and
neither bridge guarantees rollback of external effects. Each bridge stages
only its bounded byte field. There is no implicit alignment.

```cpp
const CBitLengthFrame frame(decimal_index(),
                            StreamBitOrder::MOST_SIGNIFICANT_FIRST,
                            StreamPaddingBit::ZERO);
const CBitUnsignedCodec tag(3, StreamValueBitOrder::MOST_SIGNIFICANT_FIRST);
const CBitUnsignedCodec suffix(5, StreamValueBitOrder::MOST_SIGNIFICANT_FIRST);
frame.writeStreaming(out, context, 21, [&](CStreamBitWriter& writer) {
    if (tag.write(writer, 5) != StreamBitError::NONE ||
        writer.alignToByte(StreamPaddingBit::ZERO) != StreamBitError::NONE)
        throw CError("invalid tag");
    write_aligned_payload(writer, 1, [](std::ostream& bytes) { bytes.put('Z'); });
    if (suffix.write(writer, 19) != StreamBitError::NONE)
        throw CError("invalid suffix");
});
// ASCII 21; followed by A0 5A 98.
```

`CBitSignedCodec` and `CBitBooleanCodec` work with both cursor families.
The Boolean codec accepts a width of 1–64 and distinct, fitting false/true
patterns (default 0/1); any other pattern is invalid. Invalid patterns
consume their known field but leave the output Boolean unchanged. Skip does
not validate the pattern. No implicit alignment or native property binding.

### Line-indented payload framing

`<lo6rs/stream/indented_fields.hpp>` supplies `indented_field(indent)` with a
1–16 byte space/tab prefix (default two spaces). Its explicit enclosure is
`|` plus LF, one or more lines prefixed with exactly the selected indentation,
then a dedented `.` plus LF. The enclosing grammar must supply a suitable
line boundary. The prefix is stripped and lines joined with LF, including
an extra empty indented line to preserve an original final LF. For example,
`first\n.\nlast` encodes as:

```text
|
  first
  .
  last
.
```

The marker line inside the payload is not a terminator because it is
indented. Empty lines must also carry the prefix. There is no CR/LF
normalization, UTF validation, implicit whitespace skipping or byte length
prefix. Decoded limits count reconstructed bytes and LF separators; framing
overhead is bounded by the configured prefix width and payload line count.
`read` validates the complete frame before calling the decoder; `skip`
scans without allocating a payload buffer. Nested frames and Base64
transformations compose. Raw binary remains binary-only unless transformed.
The grammar is provisional; no implicit change to other Text profiles.

## Component vocabulary

There are three entry points into format customization, not three independent
serializers. Choose the lowest level that supplies the required behavior.

| Requirement | Entry point | Contract |
|---|---|---|
| Use existing native codecs, or implement a native custom format | `CCodec<T,F>`, `format<F>()`, `ConfiguredFormats` | Both codec directions must be available for reflected native types; the structural format hooks describe traversal framing. |
| Change value encodings, field boundaries, collection framing or table/section representation | Component factories in `stream_components.hpp`, `CStreamConfiguration` or `CBinaryConfiguration` | Compile a profile; validate representation, boundaries and dependencies before document operations. |
| Use a single document interface for the configured Text, Binary and Wire profiles | `CDocumentConfiguration`, `CPreparedSerializationPlan` | The facade delegates to the selected compiled stream or Binary implementation; it does not define another grammar. |

A component defines representation, not application class identity, object
ownership or type semantics. A compiled profile owns its component handles;
its synchronous operation owns the temporary session and borrowing Context.
Graph read/write resolve the envelope and identity policy once through
`graph/options.hpp`. See [Context responsibilities](serialization.md#context-options-document-services-and-location)
for lifetime and [the source map](development/source-layout.md) for execution
boundaries. A valid composition is not by itself proof of lossless recovery;
that requires an explicit opaque-data contract.

The convenience header `<lo6rs/stream_components.hpp>` includes all public component families.
Bind immutable,
shared component instances into a configuration; a consumer can implement
these interfaces without modifying LO6RS or adding an enum case.

| Interface | Responsibility | Examples |
| --- | --- | --- |
| `CStreamStringCodec` | Paired semantic string reader/writer | `quoted_string`, `terminated_string`, `length_prefixed_string`, `length_prefixed_terminated_string`, `dictionary_string`, `hex_text_string` |
| `CStreamIntegerCodec` | Integral storage of explicit width and signedness | `decimal_integer`, `delimited_decimal_integer`, `little_endian_integer`, `zigzag_integer` |
| `CStreamIndexCodec` | Self-delimiting nonnegative index or count | `little_endian_index32`, `network_index32`, `varuint_index`, `decimal_index` (semicolon terminated) |
| `CStreamFieldCodec` | Reusable payload boundary, exactly-once continuation and optional skipping | `positional_field`, `length_framed_field`, `fixed_byte_field`, `terminator_field`, `escaped_terminator_field`, `quoted_field`, `base64_field` |
| `CStreamCollectionCodec` | Opening, cardinality or end-marker probe, item boundaries, closing | `counted_collection`, `marked_collection`, `text_collection` |
| `CStreamRecordValue<T>` | Executable structural value representation, independent of native field binding | `record_optional`, `record_sequence`, `record_integer` |
| `CStreamRecordLayout<Record>` | Ordered native fields, dependent extents and validation | [Ordered record layouts](record-layouts.md) |
| `CStreamRecordLocal<T>` | Temporary physical metadata, derived write values and checked earlier dependencies | [Physical-only metadata](record-layouts.md#physical-only-metadata-derived-lengths-and-counts) |
| `CStreamGraphEnvelopeCodec` | Physical root-first graph record layout | `table_graph_envelope`, `framed_graph_envelope` |
| `CStreamSectionComponent` | Immutable section configuration and session-state factory | Consumer-defined sections, e.g. a separate dictionary |
| `CStreamSectionState` | Per-document section data, bounded read/write | Custom dictionary entries, other auxiliary metadata |
| `CStreamDictionary<Key, Hash, Equal>` | Encounter-ordered key-to-index assignment independent of storage | Built-in string and class indices, consumer-defined indices |
| `CStreamSectionPlan` | Physical order plus checked read dependency ordering and reverse finalization | Built-in and consumer-defined Binary sections |

`StreamRepresentation::TEXT_COMPATIBLE` and `StreamRepresentation::BINARY_ONLY` describe the exposed
representation, not the semantic value. A binary document may use either.
A textual document rejects a binary-only component at its boundary. A
`hex_text_string` adapter exposes quoted text even when its child writes bytes;
it carries the child's dictionary dependencies through and requires complete
consumption of the decoded payload. Representation capability is not a proof of
arbitrary consumer code's behavior, nor a complete Unicode/lexical validator.
`length_prefixed_terminated_string(length_codec, policy)` is a distinct
binary-only string representation: an independent byte count, exactly that
many bytes, then a required NUL not counted in the length. Empty values still
have a terminator. `EmbeddedNulPolicy::REJECT` (default) disallows NUL within
the counted payload; `ALLOW` explicitly permits arbitrary payload bytes.
It does not interpret Unicode or change ordinary length-prefixed strings.
The codec checks the string limit, remaining byte budget (including count and
terminator), and stream-size range before allocating on read. The reader
rejects truncated or nonzero terminators rather than scanning to a later NUL.
Direct codec I/O may consume or write a prefix on failure; use a staged record
or independent frame when publication must be atomic.

The existing Text grammar still requires syntactically valid values; the
legacy quoted codec preserves historical byte spellings (including non-UTF-8
high bytes). The opt-in strict Unicode codecs below are separate from byte
compatibility; a final strict Unicode Text profile remains future work.

### Component source locations

Each component family can be included independently. The narrow public headers
below are relative to `include/lo6rs/stream/`. They keep the original
`lo6rs::serialization` names; the umbrella include remains supported because
profiles often use several component families together.

| Header | Responsibility |
| --- | --- |
| `boundaries.hpp` | Representation and boundary declarations and validation |
| `dictionary.hpp` | Encounter-ordered key-to-index identity allocation |
| `indices.hpp` | Index and count encodings |
| `sections.hpp` | Section dependency ordering, state factories and string services |
| `strings.hpp` | String codecs, including hex and dictionary representations |
| `integers.hpp` | Width- and signedness-aware integer codecs |
| `collections.hpp` | Counted, marked and Text collection boundaries |
| `fields.hpp` | Payload framing and skipping |
| `base64.hpp` | General bounded binary-to-text payload adaptation |
| `framed_values.hpp` | Reuse payload frames for strings and integers |
| `graph_envelopes.hpp` | Root-first graph record layout |
| `values.hpp` | Compile value bindings and dispatch through a per-document session |
| `record_values.hpp` | Composable executable byte-oriented values |
| `recursive_record_values.hpp` | Prepared typed self/mutual references between record values |
| `record_blob.hpp` | Fixed-extent and counted `CByteBuffer` representations |
| `record_layout.hpp` | Typed ordered field binding and bounded record operations |
| `record_locals.hpp` | Typed local metadata identities and per-record storage |
| `ordered_lines.hpp` | Bounded lexical line occurrences, nesting and exact replay |

The graph-envelope family uses physical record and identity helpers in
`formats/graph_table.hpp`, not native object reconstruction. Other families
use narrower format contracts and do not select the configured format registry. The internal nonseekable
byte-budget buffers used by fields, hex strings and graphs live in
`detail/bounded_stream.hpp`, rather than inside the graph implementation.
The common facade remains accessible through `configured_stream.hpp`;
`stream/document.hpp` now owns Text/Wire configuration and execution, and
`configured_binary.hpp` exposes composed Binary. Existing includes remain
supported. This separation organizes responsibilities; it does not reduce
the transitive dependency set or introduce a new serialization grammar. See the [Binary implementation map](configured-binary.md#implementation-map)
for the focused headers that own composed Binary document responsibilities.

## Native format infrastructure

The static native format policies (`CText`, `CLegacyText`, `CBinary`, `CWire`)
and `CCodec<T, F>` remain supported alongside the configurable stream
components. Include `<lo6rs/formats.hpp>` for the complete native interface,
or a focused header in `include/lo6rs/formats/` for independent use.

| Responsibility | Headers (relative to `formats/`) |
| --- | --- |
| Common policy names and errors | `contracts.hpp` |
| Retained opaque values and original layout evidence | `opaque.hpp` |
| Borrowed document services, graph and field framing contracts | `sessions.hpp` |
| Limits, identity bindings, traversal policies, Text vocabulary | `context.hpp` |
| Checked byte operations and string representation | `byte_io.hpp` |
| Numeric primitives and exact numeric evidence | `numbers.hpp` |
| Opaque Text parser and candidate equivalence | `text_evidence.hpp` |
| Native Text and legacy counted Text policies | `text.hpp`, `legacy_text.hpp` |
| Packed Binary and Wire policies | `binary.hpp` |
| Native scalar, string and enum codecs | `value_codecs.hpp` |
| Collection cursor, native sequence and map codecs | `sequence.hpp`, `collection_codecs.hpp`, `associative.hpp` |
| Type-erased format descriptor and checked construction | `descriptor.hpp`, `factory.hpp` |
| Identity spelling, tree headers and table cardinality | `identity.hpp`, `envelope.hpp` |
| Physical positional graph table | `graph_table.hpp` |
| Configured native format inventory and runtime dispatch | `registry.hpp` |

Only the registry (and the graph table that uses it) selects
`ConfiguredFormats` through `LO6RS_FORMAT_CONFIG`. For example, a consumer
may include `formats/value_codecs.hpp` to implement a native codec without
prematurely selecting the inventory. The configured format header is still
included after the native policies, codec specializations and `format<F>()`
are available. The umbrella path retains the existing configuration workflow.
The narrow headers do not change native grammar or on-disk representation.

## Boundary contracts and payload composition

All value/index/framing/collection components expose `boundaryContract()`.
`CStreamBoundary` describes how the encoded extent is determined, independently
of `StreamRepresentation` and the semantic type.

| `StreamBoundaryKind` | Contract | Implemented example |
| --- | --- | --- |
| `FIXED_BYTES` | Nonzero constant byte extent in `m_fixedBytes` | `network_index32`, `fixed_byte_field` |
| `SCHEMA_EXTENT` | Extent known from semantic shape/context | native-width little-endian integer |
| `BYTE_LENGTH_PREFIX` | Independent byte count before payload | length-prefixed strings and fields |
| `TERMINATOR` | End marker, with collision rejection or escaping | terminated strings, escaped field, delimited decimal |
| `ENCLOSURE` | Opening/closing grammar or markers | quoted field, marked collection |
| `INTRINSIC` | Encoding supplies its own completion rule | varuint, dictionary reference with validated index service |
| `GRAMMAR_SEPARATOR` | Caller must supply the separator | decimal integer token |
| `REMAINING_EXTENT` | Caller must establish a bounded remaining region | custom payload codec inside an explicit frame |
| `ELEMENT_COUNT` | Number of items, not number of bytes | counted collection |
| `DELEGATED` | Wrapper contributes no independent extent | positional field |

The compiler checks contracts against the enclosing grammar. Consecutive
value/index slots cannot depend on a grammar separator or consume an unbounded
remainder. Index codecs cannot depend on semantic schema extent or collection
cardinality. `REMAINING_EXTENT` is rejected as a global value binding even in
Text: a specific final field may be safe, but that context is not modeled yet.
`StreamTokenBoundary` remains a compatibility hook for integer extensions;
new codecs should override `boundaryContract()`. Existing custom codecs that
did not declare boundaries retain the historical self-delimiting assumption.
These declarations are trusted contracts, not proof of arbitrary code's behavior.

`CStreamFieldCodec` is a general payload-framing interface, despite its name.
`framed_string(frame)` carries arbitrary raw string bytes; its output is
binary-only unless the frame transforms those bytes into a text-compatible
representation. `framed_integer(codec, frame, limit)` wraps an
integer encoding in a bounded region, allowing a grammar-delimited decimal
number to terminate at that region's EOF. Its default encoded-payload limit is
4096 bytes (independent of the outer document byte limit). The adapter requires
an independent, skippable frame. A frame must complete its payload continuation
exactly once, without suppressing exceptions. The configured Binary field
path and framed-value adapters enforce this same contract as the reflected
object-body hooks. Failed continuations reject reconstruction before staged
fields are published.
Fixed-width frames require exactly their specified byte size. An unescaped
terminator rejects collisions; escaped terminators quote only the terminator
and escape byte. Unknown escapes and truncation fail. `quoted_field` uses the
existing Text quotation rules, not a new escape grammar. Nested brace parsing
and strict UTF-8 validation are not implemented by these frames. Context limits
decoded payload bytes; document bounds additionally limit physical bytes.

#### General binary-to-text adaptation

`base64_field(outer_frame)` wraps a synchronous payload continuation, not a
particular semantic type. It emits the standard RFC 4648 alphabet with
mandatory canonical padding where necessary, no line wrapping, and no
whitespace inside the encoded payload. The enclosing frame determines its
physical boundary. A quoted or decimal-length outer frame is text-compatible;
a binary length prefix is still binary-only even though its content is ASCII.
For example:

```cpp
const auto frame_ptr = base64_field(quoted_field());
const auto number_ptr = framed_integer(little_endian_integer(), frame_ptr);
const auto string_ptr = framed_string(frame_ptr);
// The uint32_t value 123456 becomes "QOIBAA==" (including the quotes).
```

The same field can enclose a binary collection, dictionary or entire nested
document. Supply the inner serializer/decoder as the continuation. A nested
compiled document uses an independent representation session: the adapter
neither inherits nor merges graph identities, class definitions or dictionary
services automatically. For instance, for an application object `root`:

```cpp
frame_ptr->write(out, context, [&](std::ostream& payload) {
    default_stream_binary().writeGraph(payload, root);
});
frame_ptr->read(in, context, [&](std::istream& payload) {
    auto nested_graph = default_stream_binary().readGraphStrict(payload);
    // Use or retain the reconstructed graph here.
});
```

The enclosing frame must provide an independent skippable boundary. A read
validates the complete Base64 alphabet, length, padding and unused bits before
calling the decoded payload reader; the reader must consume the entire
payload. `skip` validates the encoded data without invoking a semantic reader.
A writer stages its raw bytes before handing the encoded data to the outer
frame, so a failed raw continuation publishes no partial field. This does not
make a failing destination stream transactional.

The `CStreamFieldCodec::payloadRepresentation` contract distinguishes ordinary
framing from transformation. Its default combines the frame and child
capabilities conservatively. `payloadByteBudget` describes the staging budget
required by a decoded size bound, excluding ordinary framing overhead; the
Base64 implementation accounts for four bytes per three raw bytes, including
padding, and delegates to the outer frame for recursive composition. The
caller still enforces `m_maxGraphBytes` as the upper physical/staging bound.
`framed_string` also enforces `m_maxString` on decoded bytes independently;
expansion no longer incorrectly counts toward the semantic string limit.
These two default virtual methods preserve the ordinary framing behavior of
existing consumer-defined components. Transforming components must declare
appropriate guarantees and budgets. Buffering is bounded, not streaming in
constant memory; large sections may require a later streaming adapter.


### Framed indices and counts

`framed_index(inner, frame, maximum_encoded_bytes = 4096)` composes an
independently delimited nonnegative index codec with a skippable scalar
payload frame. The inner codec retains its range and numerical representation;
the frame supplies its exposed boundary and representation capability. Both
must have independent byte-stream scalar boundaries. The budget bounds the
frame payload (including transformation expansion as appropriate), excluding
framing metadata. This uses the existing checked continuation and frame
validation contracts; it does not add implicit rollback of the destination.

For example, a string whose byte length is encoded as a 32-bit big-endian
integer, transformed to Base64 and enclosed in double quotes:

```cpp
const auto length_ptr = framed_index(network_index32(), base64_field(quoted_field()));
const auto string_ptr = length_prefixed_string(length_ptr);
```

Encoding `Hello` yields `"AAAABQ=="Hello`. The index itself is text-compatible;
the length-prefixed string is still binary-only because its raw payload may
contain arbitrary bytes. The same index can encode a collection count or a
`CBitLengthFrame` meaningful bit count, and may itself be nested in another
frame. The bit packing direction remains independently selected by the bit
frame. No default profile changes or new reflected recursive parameters are
introduced by this adapter.


### Configurable single-byte delimiters and escape tables

`delimited_field(CFieldDelimiterOptions)` creates a reusable payload frame
with an optional opening byte, a closing byte, an optional escape prefix,
and an optional table mapping original bytes to one-byte escape codes.
For example, with a comma escape prefix and double-quote delimiters:

```cpp
const auto frame_ptr = delimited_field({'"', '"', ',', {{'\n', 'n'}, {'\0', '0'}}});
const auto string_ptr = framed_string(frame_ptr);
```

The byte sequence `a",b` followed by a newline is written as `"a,",,b,n"`.
The closing delimiter and escape prefix are automatically escaped as
themselves unless explicitly mapped to other codes. Explicit mapping
sources and resulting escape codes must be unique (including implicit
entries). An opening byte, if configured, is matched exactly at the current
stream position; there is no implicit whitespace skipping. Asymmetric
enclosures, terminator-only layouts and unescaped layouts are supported.
With no escape prefix, a payload containing the closing byte is rejected
before any frame bytes are emitted.

The writer stages a bounded decoded payload; reading and skipping enforce
the decoded byte limit, reject missing delimiters, truncated escapes and
unknown escape codes, and consume exactly one frame on success. Skip does
not allocate a payload-sized buffer. The writer emits the configured escape
mappings canonically; the reader also accepts ordinary unescaped bytes
that are not framing markers. Printable ASCII markers and escape codes
make the framing text-compatible, not arbitrary payload data. Use an
appropriate text-compatible encoding or a transformation such as Base64
when needed. The existing `quoted_field()` and `escaped_terminator_field()`
retain their previous bytes, acceptance rules and representation contracts.
This is single-byte prefix escaping, not yet multi-byte delimiters,
delimiter doubling, arbitrary escape grammars or indentation framing.


This executable documentation example uses one frame for strings, integers,
and skipping a value without knowing its semantic type.

<!-- lo6rs-example: stream_boundaries -->

```cpp
#include <lo6rs/stream_components.hpp>
#include <cassert>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

int main() {
    using namespace lo6rs::serialization;
    const auto frame_ptr = escaped_terminator_field(';', '\\');
    const auto text_ptr = framed_string(frame_ptr);
    const auto number_ptr = framed_integer(decimal_integer(), frame_ptr);
    const CStreamIntegerShape shape{4, StreamSignedness::UNSIGNED_VALUE};
    CSerializationOptions context;
    std::stringstream stream;
    const std::string value("a;\\b\0", 5);
    text_ptr->write(stream, value, context, {});
    number_ptr->write(stream, 12, shape);
    number_ptr->write(stream, 34, shape);
    assert(text_ptr->read(stream, context, {}) == value);
    frame_ptr->skip(stream, context); // skip 12 without knowing it is an integer
    assert(number_ptr->read(stream, shape) == 34);
    assert(stream.rdbuf()->sgetc() == EOF);

    std::istringstream malformed("bad\\q;");
    bool rejected_bool = false;
    try { frame_ptr->skip(malformed, context); }
    catch (const CLegacyException&) { rejected_bool = true; }
    assert(rejected_bool);
}
```

`CCompiledStreamValues` resolves semantic string roles and checks capability
and built-in dictionary availability once. `CStreamValueSession` borrows the
compiled plan and its document services synchronously; it must not outlive
them. The existing built-in `CCodec` dispatch passes native integral bits and
semantic strings through this session. An optional `floating.bits` binding
selects an unsigned representation for the exact native IEEE bit pattern.
Boolean values and remaining structural grammar codecs still use their
existing format-specific paths.
Low-level calls without a session retain their old behavior.

## Existing Text and Wire grammars

```cpp
#include <lo6rs/configured_stream.hpp>
using namespace lo6rs::serialization;

CCompiledStreamFormat text(CStreamConfiguration::native(StreamGrammar::TEXT));
text.writeGraph(output, root, context);
auto result = text.readGraphStrict(input, context);

// A binary string representation wrapped in textual hexadecimal.
auto c = CStreamConfiguration::native(StreamGrammar::TEXT);
c.m_values.m_pStrings = hex_text_string(length_prefixed_string(network_index32()));
CCompiledStreamFormat adapted(c);
adapted.writeTree(output, root, context);
```

The default value configurations reproduce the existing Text/Wire grammar
and value encodings for known objects. Configured Wire uses the shared counted
property-collection component by default. Configured Text supports its native
indented and compact count-free layouts and the bounded `CTextSyntax` vocabulary
above. The existing Text/Wire entry points remain unchanged. Native lexical
Text with the original value codecs permits explicit `read*Permissive<Bases...>`
recovery; other configurations reject opaque preservation. Structural string
role overrides remain unsupported in configured Text/Wire. Custom value codecs
must be valid within the chosen lexical grammar.

## Composed Binary

```cpp
#include <lo6rs/configured_binary.hpp>
using namespace lo6rs::serialization;

auto c = CBinaryConfiguration::dictionary();
c.m_revision = 2; // a consumer-owned format identity, agreed with the reader
c.m_valueComponents = CStreamValueConfiguration::packed();
c.m_valueComponents->m_pStrings = quoted_string();
c.m_valueComponents->m_pIntegers = delimited_decimal_integer();
c.m_valueComponents->bindString(StreamStringRole::CLASS_NAME, dictionary_string());
c.m_valueComponents->bindString(StreamStringRole::SCHEMA, dictionary_string());
c.m_pIndexComponent = network_index32();
c.m_pCountComponent = varuint_index();
c.m_pFieldComponent = length_framed_field(network_index32());
CCompiledBinaryFormat hybrid(c);
hybrid.writeGraph(output, root, context);
auto result = hybrid.readGraphStrict(input, context);
```

The three original section types and revision-1 header remain byte-compatible.
Without override components, legacy `CBinaryConfiguration` enums are translated
into the same public component instances used by consumers. The role binding
API can replace strings, class names, schema strings, enum names and resource
names independently within composed Binary. For custom component profiles,
`sections` declares which built-in sections are available; dependencies on
absent dictionaries are rejected. Custom index, count, field and property-collection codecs are
independent. Framing declares whether a complete field can be skipped; the
engine still enforces the existing schema reconciliation policy and invokes a
field's read/write continuation exactly once on successful execution.

Custom sectioned configurations require a distinct revision greater than 1.
The file header advertises the presence of custom components, but does not
serialize their executable definitions or uniquely fingerprint arbitrary
consumer code. A writer and reader must agree on a magic/revision and the
complete immutable profile. Reusing the same identity for incompatible
profiles is an application error. Bare externally identified positional
profiles can select custom components without a header; they cannot contain
additional file sections. This is useful for legacy compatibility where the
actual physical representation must not be changed.

## Counted versus count-free property collections

A count does not say how many bytes to skip. `CStreamCollectionCodec` models
collection structure separately from `CStreamFieldCodec`, and the same cursor
applies to raw codecs and descriptor-directed arrays, sequences, optionals,
map pairs, images and dynamic property triples. A `counted_collection(index)`
returns its cardinality before decoding elements. `marked_collection('[',
'+', ']')` instead writes an opening byte, an explicit item marker before
each element, then a closing byte. The item marker differs from the closing
marker; bytes inside a correctly bounded element cannot end the collection.
Nested collections use the same component with their child Context. The
reader enforces cardinality and nesting limits, including count-free collections.

```cpp
// Configured Binary: a distinct externally agreed revision is required.
auto config = CBinaryConfiguration::dictionary();
config.m_revision = 2;
config.m_pCollectionComponent = marked_collection('[', '+', ']');
config.m_pFieldComponent = escaped_terminator_field(';', '\\');
CCompiledBinaryFormat custom(config);
custom.writeGraph(output, root, context);
auto graph = custom.readGraphStrict(input, context);

// Same collection component in the retained Wire grammar.
auto wire = CStreamConfiguration::native(StreamGrammar::WIRE);
wire.m_pCollections = config.m_pCollectionComponent;
CCompiledStreamFormat custom_wire(wire);
```

Graph class/identity/body tables are not property collections: `m_pCountComponent`
still controls their cardinalities in configured Binary. Without an override,
property counts retain the previous encoding. Configured Text uses a shared
count-free collection component with indented or compact layouts. Arbitrary
collection replacements are rejected because lexical discovery and opaque
capture require a compatible grammar. Marked collections
are conservatively binary-only; textual markers do not transform child bytes
into text. A collection boundary does not guarantee independent skipping when
element encodings are unknown.

## Consumer-defined dictionary sections

The test implementation `tests/stream_components/external_sections.cpp` contains `CExtraDictionary`,
`CExtraDictionaryState` and `CExtraDictionaryCodec`, a complete independent
example with a second string dictionary and network-order entry lengths and
indices. The application defines the piece outside the library and binds it:

```cpp
auto c = CBinaryConfiguration::dictionary();
c.m_revision = 2;
c.m_valueComponents = CStreamValueConfiguration::packed();
c.m_valueComponents->m_pStrings = std::make_shared<CExtraDictionaryCodec>();
c.m_valueComponents->bindString(StreamStringRole::CLASS_NAME, dictionary_string());
c.m_valueComponents->bindString(StreamStringRole::SCHEMA, dictionary_string());
c.m_extraSections.push_back(std::make_shared<CExtraDictionary>());
c.m_sectionOrder = {"objects", "extra", "classes", "strings"};
CCompiledBinaryFormat custom(c);
```

`ExtraDictionaryCodec::sectionDependencies()` returns `{"extra"}`. The
section's immutable component declares its own dependencies and constructs a
fresh state for every operation, including `inspect`. Its state is accessible
through `CStreamStringServices::section`. The section is staged during the
same reflected traversal: the custom codec interns entries and emits IDs;
finalization writes the accumulated dictionary. On read, the dependency
planner prepares the dictionary before object reconstruction even if the
object bytes appear earlier in the file. `inspect` exposes custom section
offsets without constructing application objects.

The dependency plan rejects duplicate names, missing dependencies, cycles,
reserved built-in names and incomplete or duplicate physical ordering. Custom
sections must not depend on reconstructed objects (object reconstruction is
not a section-state service). Currently finalization is the reverse of the
read dependency order, which fits discovery-driven dictionaries. Independent
finalization dependencies and seek-based sections are not implemented yet.
A custom `CStreamBinaryHeaderCodec` can replace the default fixed header
(revision 2 or later); its extent must be known for the agreed inventory. Custom codecs are trusted native code: they must
report all section dependencies, respect supplied limits, implement symmetric
read/write contracts, and never mutate a dependency after it is finalized.

When additional sections are present, the revision-1 header's three offsets
and total size are followed by a 32-bit extra-section count and one 64-bit
offset per registered extra section, in registration order. All header
integers use the existing fixed little-endian convention. Section names are
in the externally agreed profile, not repeated in the file. Dictionary sections must be nonempty; auxiliary sections may have zero
bytes, and the object section may be empty for an empty forest. Their offsets are validated against physical order, header
bounds and the total byte budget. Each custom section is written through a
bounded stream and read from its own bounded buffer with complete-consumption
checking. No untrusted count determines the number of registered components.

## Portable physical profile declarations

For a complete bootstrap, preparation and exact-byte round trip, start with
the [physical profile guide](physical-profile-guide.md).

Include `<lo6rs/physical_profiles.hpp>` to describe a physical plan as ordinary
reflected data. For code that only transports, inspects or edits the declaration,
`<lo6rs/physical/declarations.hpp>` exposes the same reflected records without
the executable registry. `CPhysicalProfile` and `CPhysicalBinding` are actual
CObjects, not a second serialization engine. `CPhysicalComponentRegistry::compile`
resolves names to trusted immutable component instances and delegates to the
existing `CPreparedSerializationPlan` constructor. The resulting plan owns the
component references and remains usable after the registry or declaration is
destroyed. Per-document state is still allocated by the existing sessions.

The following example describes a sectioned Binary profile with variable-width
property strings, separate dictionary-backed class/schema names, and an
application-configured collection codec. The application owns the registry
and supplies the same component contracts to readers and writers:

```cpp
#include <lo6rs/physical_profiles.hpp>

using namespace lo6rs::serialization;

CPhysicalComponentRegistry registry;
registry.addComponent<CStreamCollectionCodec>(
    "example.marked.v1", marked_collection('B', 'I', 'E'));

CPhysicalProfile declaration;
declaration.m_base = "lo6rs.binary.v1";
declaration.m_binaryRevision = 2;
declaration.m_bindings = {
    {"string", "lo6rs.string.length-varuint.v1"},
    {"string.class", "lo6rs.string.dictionary.v1"},
    {"string.schema", "lo6rs.string.dictionary.v1"},
    {"integer", "lo6rs.integer.zigzag.v1"},
    {"collection", "example.marked.v1"},
};
declaration.m_sectionOrder = {"objects", "classes", "strings"};
const auto format = registry.compile(declaration);
```

The declaration can itself be serialized through an externally agreed bootstrap
profile, for example `default_stream_binary().encodeObject(declaration)`, then
loaded using `readObjectStrict` and compiled. When reading declarations as
self-describing trees, call `CPhysicalProfile::GetStaticClassInfo()` before
lookup to register its reflected definitions. Do not use a profile to decode
its own declaration before resolving it. Use strict bootstrap reads and never
infer executable bindings from an unknown field. This API is independent of
optional self-reflection initialization and of `CSchemaRegistry`.

Declaration version 1 supports these exact base IDs:

| Base ID | Executable starting point |
| --- | --- |
| `lo6rs.text.v1` | Native configured Text (the default) |
| `lo6rs.wire.v1` | Native configured Wire |
| `lo6rs.binary.v1` | Sectioned dictionary Binary, revision 1 |
| `lo6rs.packed.v1` | Bare packed Binary |
| `lo6rs.external.v1` | Sectioned positional Binary, external schema, revision 2 |

An empty binding list leaves the existing executable configuration untouched.
The Binary revision override is zero to inherit; a nonzero override is valid
only for sectioned Binary. Custom sectioned Binary encodings require a distinct
revision greater than 1, as before. The profile's declaration version and
Binary document revision are different concepts.

### Binding slots and component identities

Each slot appears at most once; binding order has no semantic effect. `string`
changes the default, and any explicit `string.*` slot overrides it for that
role. Unspecified roles inherit the selected default. `integer` applies to
integral values other than Boolean. The existing compiler rejects structural
string-role overrides in Text/Wire (except `string.value`), and graph envelopes
that conflict with inline Text discovery. Index, count, field and header slots
are currently Binary-specific. `count` is the Binary structural count codec;
`collection` selects the property collection codec independently.

For compactness, each row below gives a literal ID prefix and the permitted
suffixes; concatenate a prefix and suffix to form a full component ID.

| Binding slots | ID prefix | Built-in suffixes |
| --- | --- | --- |
| `string`, `string.value`, `string.class`, `string.schema`, `string.enum`, `string.resource` | `lo6rs.string.` | `quoted.v1`, `terminated.v1`, `dictionary.v1`, `length32.v1`, `length-varuint.v1`, `hex-quoted.v1`, `base64-quoted.v1` |
| `integer` | `lo6rs.integer.` | `decimal.v1`, `delimited-decimal.v1`, `fixed-le.v1`, `zigzag.v1`, `base64-le.v1` |
| `index`, `count` | `lo6rs.index.` | `fixed32.v1`, `varuint.v1`, `network32.v1`, `decimal.v1` |
| `field` | `lo6rs.field.` | `positional.v1`, `length32.v1`, `length-varuint.v1`, `quoted.v1`, `base64-quoted.v1` |
| `collection` | `lo6rs.collection.` | `counted32.v1`, `counted-varuint.v1`, `text.v1`, `compact-text.v1` |
| `graph` | `lo6rs.graph.` | `table.v1`, `framed-varuint.v1` |
| `header` | `lo6rs.header.` | `binary.v1` |
| `schema.digest.dictionary`, `schema.digest.class` | `lo6rs.` | `crc32-iso-hdlc.v1` |

The Base64 IDs select fixed preconfigured components: a quoted outer field,
a raw string carried in that field, or a width-aware little-endian integer
carried in that field (the existing framed-integer 4096-byte staging limit).
They do not change the defaults. A Text profile may bind `string.value` to
`lo6rs.string.base64-quoted.v1` and `integer` to `lo6rs.integer.base64-le.v1`.
Arbitrary recursive composition can be built in C++ and registered under an
application-owned stable ID. The parameterized envelope below also supports
reflected definitions with named dependencies, including nested composition.

Registration is explicit and typed by component interface. Application IDs use
ASCII letters, digits, periods, hyphens and underscores and must not use the
reserved `lo6rs.` namespace. They identify a complete immutable configuration,
including its parameters; use a new ID if a component's wire contract changes.
An ID cannot be replaced or reused across component families within a registry.
The declarations do not authenticate the registry or prove that independently
written application components share a wire contract. They are not executable
code, and compilation does not load plugins or resolve RTTI names.

To name an auxiliary Binary section, register a `CStreamSectionComponent` under
an application ID and place that ID in `m_extraSections`. `m_sectionOrder`
contains **physical section names**, not component IDs, exactly once per
section. If omitted, the compiled planner uses the base section order followed
by auxiliary registration order. The component's own dependency declarations
continue to control preparation and finalization; malformed ordering, missing
services, duplicate section names, and dependency cycles are rejected by the
existing planner. A component ID is not a replacement for its section name.

The compiler rejects unsupported versions, unknown or wrong-family component
IDs, duplicate slots, supplemental fields on profile/binding records, and
string/collection limits supplied through the optional `CContext` argument.
The underlying compiler still checks representation, framing, dependency and
recovery contracts. A customized physical plan does not automatically inherit
the default plan's opaque recovery qualification. Existing default bytes and
native compiled-format APIs are unchanged.

The version-1 declaration intentionally covers the component slots above and
auxiliary section placement, not every member of `CBinaryConfiguration` or
`CStreamConfiguration`. The original declaration uses preconfigured host IDs;
parameterized definitions use the separate envelope below. Text syntax,
magic, built-in section inventory, external class-version maps, reference and
schema policy, and arbitrary trusted callbacks remain available through the
existing executable configurations. Full declarative coverage remains future work. A physical plan is
selected by the application before document I/O begins; a version marker in
the document is not an instruction to replace that plan. In particular, Binary's internal header revision does not by itself
identify all customized component assignments.

### Profile-local typed component definitions

`CParameterizedPhysicalProfile` is a separate, versioned reflected envelope
containing an unchanged `CPhysicalProfile` and a list of shared reflected
`CPhysicalComponentDefinition` objects. One supported definition is
`CPhysicalFixedIntegerDefinition`, with a string identity, a physical byte
width from 1 through 8, and an enum for little/big-endian byte order. These
are ordinary reflected properties, not a serialized callback or code.

```cpp
CPhysicalComponentRegistry registry;
CParameterizedPhysicalProfile declaration;
declaration.m_profile.m_base = "lo6rs.wire.v1";
auto integer_ptr = std::make_shared<CPhysicalFixedIntegerDefinition>();
integer_ptr->m_id = "example.integer24.v1";
integer_ptr->m_bytes = 3;
integer_ptr->m_order = StreamByteOrder::BIG_ENDIAN_ORDER;
declaration.m_definitions = {integer_ptr};
declaration.m_profile.m_bindings = {{"integer", integer_ptr->m_id}};
const auto format = registry.compile(declaration);
```

Use the already-selected bootstrap plan to write and read the declaration as
an object graph. For example, `default_stream_text().writeGraph(out,
declaration)` and `default_stream_text().readGraphStrict(in)` transport the
shared definition objects. Call `CParameterizedPhysicalProfile::GetStaticClassInfo()`
before loading to register the native record classes. After a strict bootstrap
read and a checked root-class selection, explicitly prepare the restored
profile for a *subsequent* operation. Never switch the active plan while
reading its declaration. Text, Binary and Wire bootstrap round trips are
covered by the profile tests; the current Wire base is still the static
legacy format, not the future negotiated protocol.

Preparation validates the envelope and every definition, then resolves its
bindings against a private copy of the host registry. Local identities must
not collide with host IDs, other local definitions or the reserved `lo6rs.`
namespace. Unsupported classes, null definitions, unsupported versions,
supplemental data, malformed identifiers, out-of-range parameters, wrong
component families and incompatible physical plans are rejected. Local IDs
are scoped to one declaration; they do not modify the host registry. A prepared
format owns immutable components independently of subsequent declaration edits.
No executable code is generated. The original profile schema, default format
bytes and preconfigured binding API are unchanged.

`CPhysicalBase64FieldDefinition` names an outer field in `m_outer`, and
`CPhysicalFramedIntegerDefinition` names an integer codec in `m_integer` and
its field frame in `m_frame` (the existing default 4096-byte integer staging
budget). For example, extend the declaration above to use Text with a
profile-local fixed integer wrapped in a Base64 quoted field:

```cpp
auto base64_ptr = std::make_shared<CPhysicalBase64FieldDefinition>();
base64_ptr->m_id = "example.base64.v1";
base64_ptr->m_outer = "lo6rs.field.quoted.v1";
auto framed_ptr = std::make_shared<CPhysicalFramedIntegerDefinition>();
framed_ptr->m_id = "example.framed.v1";
framed_ptr->m_integer = integer_ptr->m_id;
framed_ptr->m_frame = base64_ptr->m_id;
declaration.m_definitions = {framed_ptr, base64_ptr, integer_ptr};
declaration.m_profile.m_base = "lo6rs.text.v1";
declaration.m_profile.m_bindings = {{"integer", framed_ptr->m_id}};
const auto text_format = registry.compile(declaration);
```

References can name local or existing host components. Definition order is
irrelevant to the result: preparation validates all IDs and dependency edges,
then processes the graph in dependency order, constructing each definition
once and reusing its immutable component. Missing dependencies, cycles and
excessive local dependency depth (`CSerializationLimits::m_maxDepth`) are rejected before
component construction. The string and collection limits also apply to
named dependency lists. Every definition is validated, even when not bound
to a document slot. Host components are already prepared leaves for this
analysis; their internal structure is not introspected.

Applications may register trusted typed factories using
`addDefinitionFactory<Definition, Interface>(dependencies, construct)`.
`Definition` is a native reflected subclass of `CPhysicalComponentDefinition`;
`Interface` is one of the supported registry component families. The first
callback returns `std::vector<std::string>` containing every required component
ID. The second takes the typed definition and a const
`CPhysicalComponentRegistry::CDefinitionDependencies&`, and returns
`std::shared_ptr<const Interface>`. It resolves only declared dependencies
with `available.get<RequiredInterface>(id)`; undeclared references and wrong
families are errors. A null returned component, null callbacks or a second
factory for the same exact class are rejected. The host must register custom
native classes before a strict bootstrap read, and allow their factories before
preparation. Callback inputs are borrowed for the call only; factories must
construct immutable components without modifying the registry or declarations.
External side effects of trusted application callbacks are not rolled back.
This is ordinary data-driven C++ construction, not a plugin loader or JIT.
Full reflected coverage of all primitives and slots remains outstanding.

### Reflected index and string composition

`CPhysicalFixedIndexDefinition` selects the checked 32-bit index/count
encoding with `m_order` (little or big endian).
`CPhysicalFramedIndexDefinition` wraps the index named by `m_index` in the
field named by `m_frame`. `CPhysicalLengthStringDefinition` uses the index
named by `m_length` to frame raw string bytes. Its payload remains binary-only,
even if the length prefix is text-compatible.

`CPhysicalDelimitedFieldDefinition` describes the existing single-byte
framing component with `m_open`, `m_close`, `m_escape`, and a vector of
`CPhysicalEscapeMapping` records (`m_decoded`, `m_code`). A value of -1
means absent for the optional opening and escape markers; all actual bytes
are integers in 0–255. Each mapping is validated as ordinary reflected data;
preparation rejects supplemental fields, more than 256 mappings, invalid
byte values and the existing codec's conflicting or ambiguous escapes.
The delimiter codec copies the options. Normal bootstrap read limits apply
when decoding declarations; direct preparation applies the fixed 256-entry
mapping bound as well as the existing profile/dependency limits.

For example, using a Wire base (still the existing static format):

```cpp
CPhysicalComponentRegistry registry;
CParameterizedPhysicalProfile declaration;
declaration.m_profile.m_base = "lo6rs.wire.v1";
auto index_ptr = std::make_shared<CPhysicalFixedIndexDefinition>();
index_ptr->m_id = "example.index";
index_ptr->m_order = StreamByteOrder::BIG_ENDIAN_ORDER;
auto quote_ptr = std::make_shared<CPhysicalDelimitedFieldDefinition>();
quote_ptr->m_id = "example.quote";
quote_ptr->m_open = '"';
quote_ptr->m_close = '"';
quote_ptr->m_escape = ',';
auto base64_ptr = std::make_shared<CPhysicalBase64FieldDefinition>();
base64_ptr->m_id = "example.base64";
base64_ptr->m_outer = quote_ptr->m_id;
auto framed_ptr = std::make_shared<CPhysicalFramedIndexDefinition>();
framed_ptr->m_id = "example.framed";
framed_ptr->m_index = index_ptr->m_id;
framed_ptr->m_frame = base64_ptr->m_id;
auto string_ptr = std::make_shared<CPhysicalLengthStringDefinition>();
string_ptr->m_id = "example.string";
string_ptr->m_length = framed_ptr->m_id;
declaration.m_definitions = {string_ptr, framed_ptr, base64_ptr, quote_ptr, index_ptr};
declaration.m_profile.m_bindings = {{"string", string_ptr->m_id}};
const auto format = registry.compile(declaration);
```

A string value `Hello` is encoded as `"AAAABQ=="Hello`. Adding the explicit
mapping `quote_ptr->m_mappings = {{'A', 'a'}}` before preparing another plan
produces `",a,a,a,aBQ=="Hello`; the earlier prepared format is unaffected.
All five components in this example are described by profile-local reflected
records, without a preconfigured host field. Strict bootstrap graph tests
exercise both variants under Text, Binary and static Wire, compare direct
configuration bytes, and read a cyclic fixture using the reconstructed
plan. Other index families and string payload encodings are still available
through preconfigured host components; their own reflected parameter records
are not yet exhaustive. No default format or previous profile schema changes.

### Reflected field lengths and collection counts

`CPhysicalLengthFieldDefinition` names an index codec with `m_length` and
constructs a byte-length-framed field. `CPhysicalCountedCollectionDefinition`
names an index codec with `m_count` and constructs an element-counted
collection. Both resolve a `CStreamIndexCodec` using the same trusted typed
factory contract as other definitions; the underlying framing components
retain their existing limits, representation and boundary contracts.

For a revision-2 Binary profile, the same local index definition may be
bound directly to `index` and `count` and referenced by both the `field` and
`collection` definitions. A byte extent and a logical element count are
not interchangeable, even when encoded by an identical numerical codec.
For example:

```cpp
CPhysicalComponentRegistry registry;
CParameterizedPhysicalProfile declaration;
declaration.m_profile.m_base = "lo6rs.binary.v1";
declaration.m_profile.m_binaryRevision = 2;
auto index_ptr = std::make_shared<CPhysicalFixedIndexDefinition>();
index_ptr->m_id = "example.index";
index_ptr->m_order = StreamByteOrder::BIG_ENDIAN_ORDER;
auto field_ptr = std::make_shared<CPhysicalLengthFieldDefinition>();
field_ptr->m_id = "example.field";
field_ptr->m_length = index_ptr->m_id;
auto collection_ptr = std::make_shared<CPhysicalCountedCollectionDefinition>();
collection_ptr->m_id = "example.collection";
collection_ptr->m_count = index_ptr->m_id;
declaration.m_definitions = {collection_ptr, field_ptr, index_ptr};
declaration.m_profile.m_bindings = {{"field", field_ptr->m_id},
                                     {"collection", collection_ptr->m_id},
                                     {"index", index_ptr->m_id},
                                     {"count", index_ptr->m_id}};
const auto format = registry.compile(declaration);
```

Preparation rejects missing or incompatible references. The revision-1
Binary restrictions remain in force. Editing the shared index declaration
only affects newly prepared plans. This is configuration of existing Binary
structure, not yet general dictionary placement or schema-dependency analysis.

### Physical operation inventory

This is the boundary audit for the configurable-serialization milestone:

| Operation | Current configurable seam / outstanding work |
| --- | --- |
| Ordinary strings and non-Boolean integers | Shared `CStreamValueConfiguration`; named profile bindings now select their components. |
| Boolean and IEEE floating-point values | Optional independent `floating.bits` slot encodes IEEE binary32/binary64 bit patterns through an unsigned codec; absent binding uses the native grammar. The optional `boolean` slot independently selects a Boolean component; additional floating representations remain outstanding. |
| Class, schema, enum and resource names | Binary supports distinct string-role bindings where the document/session calls them. Text field names and inline discovery still use the lexical grammar; Wire structural names do not have an independent role override. |
| Structural fields and collections | Binary field payload/collection components are selectable; Text field-name tokens and object grammar are still coordinated with discovery and opaque replay. Arbitrary positional class-dependent layout and byte-extent/implicit-length collection strategies are not general components yet. |
| Graph envelope and identities | Existing streamed/staged graph table components can be selected; inline Text graph discovery remains grammar-specific. Reference encoding/identity selection still belongs to the executable Binary configuration/context. |
| Built-in Binary header, section directory and string dictionary | Header and auxiliary sections have explicit components; built-in directory/offset rules, schema dictionary layout and string offset policies retain fixed internal contracts. Additional built-in section layouts selectable before I/O are outstanding. |
| Compound and specialized payloads | `CCodec` and `CType` determine semantic child traversal. The ALife image codec in `examples/alife/model/image.hpp` and generic blob codec in `byte_buffer.hpp` fix the five-field image shape and raw-vs-hex payload strategy, though they reuse selected child value/collection encodings. No historical specialized image codec or fixture qualification yet. |

New physical codecs should preserve semantic descriptors, use existing limits
and traversal services, and add compatibility witnesses before becoming default
components. The [portable runtime-class schema](schema-definitions.md) can
already be installed transactionally from an application-controlled header
callback. This updates contextual class definitions, not the physical plan.

## Migration status and non-goals

- The new shared value layer is used by composed packed/dictionary Binary and
  configured Text/Wire, not just an illustrative API.
- Arbitrary application-defined string/index/integer/framing/collection components and
  Binary auxiliary sections are possible without changes to core dispatch.
- Physical section placement is independent of dependency order. Default
  Binary still writes one object traversal and preserves its existing format.
- Arbitrary Text grammar construction, collection byte-extent/implicit-length strategies,
  arbitrary class schema providers remain outstanding. Public fixed-extent
  header components are implemented.
  The common document facade and staged/streamed table graph-envelope components
  are implemented; inline Text graph discovery still uses the shared lexical grammar.
- Known-class opaque field recovery is implemented for the default dictionary
  Binary direct-object, tree, forest and graph profiles. Subsequent asset-context
  work added source-layout-aware primitive recovery and explicit value-only
  compound alternatives, including typed edits. General unknown-class layout
  reconstruction and custom component provenance still need qualification.
  No opaque data is silently re-emitted using changed component assignments.
- No historical external bytes have been verified. External versioned schema
  and bare stream options are starting points, not a compatibility claim.
- The initial declarative component/profile vocabulary is implemented with
  host-registered immutable component identities and reflected transport.
  General parameter declarations and arbitrary configuration policy settings
  remain outstanding. Automatic negotiation or mid-document replacement of
  physical profiles is not a goal.
  Existing compile-time custom formats remain a supported escape hatch.

This deliberately advances the architecture in verified steps instead of
freezing a new generalized grammar API before Text and representative consumer use cases
have exercised it.

## Physical plan versus version-dependent class interpretation

**Normative clarification (2026-12-06):** choose and compile the physical
serialization plan before starting a document read or write. Do not replace
its codecs, framing, graph envelope, dictionary or section policies midstream.
Ordinary per-field role bindings, configured sections and class-dependent
field layouts are not plan replacement. An application may choose a different
plan for a separate operation, but LO6RS must not automatically select one
from a version signifier encountered during an active operation.

An asset version usually identifies a set of historical class definitions and
translation modules (potentially dozens of classes), not a new physical wire
format. When a version signifier is encountered, a registered application
callback or the application's envelope reader interprets it and explicitly
selects class-specific profiles, local definitions or authorized compatibility
transitions in the active asset context. LO6RS provides hooks, validation and
transactional rollback; it does not own game-specific version tables or
choose translations automatically. Selections must occur before affected
class/field resolution. The application chooses the corresponding context for
writing. Independent asset contexts can retain different versions concurrently.
Existing portable schema/profile declarations remain useful optional tools,
not required contents of historical asset files. See
[asset contexts](asset-contexts.md#version-discovery-during-a-read).

## Next configurable serialization milestone

This section records the earlier stream-component milestone and its acceptance
boundaries, not the active continuation order. The [current roadmap](development/current-goals-and-roadmap.md)
and [documentation review](development/documentation-review.md) supersede its
next-step recommendations. The component inventory above already supplied a
substantial executable composition system. At that checkpoint the next development goal is to make those building
blocks usable for historical file descriptions with minimal application glue,
not to introduce a competing serialization engine. Keep semantic CType,
class/schema translation and physical representation separate:

| Work package | Acceptance boundary |
| --- | --- |
| Inventory and contracts | Initial [physical operation inventory](#physical-operation-inventory) complete; tests preserve existing default Text, Wire, packed and dictionary Binary bytes. |
| Configurable physical plan | Initial [portable profile declarations](#portable-physical-profile-declarations) complete: stable IDs, typed registry, role/section bindings, existing compiler validation. General parameter and policy declarations remain. |
| Application-controlled version notification | A format-specific hook or application envelope reader reports the version; an application callback may select the required contextual class translation profiles, install approved schemas and authorize compatibility changes before affected classes are resolved. The physical plan is fixed for the operation. The existing `read_asset_document` envelope seam is qualified by `configured_version_notification()` for two synthetic historical layouts, absent/observing callbacks, application rejection, independent contexts, byte limits and rollback. No new notification API or physical format switch is needed for this case; additional in-format hooks should be driven by actual layouts. |
| Schema integration | Use the [portable declaration transport](schema-definitions.md) and live descriptors for contextual class layouts. Do not confuse source wire shape with native CType or infer unknown unframed bytes. Persist only the supported data contract, with registered native bindings. |
| Historical acceptance | Obtain representative authorized consumer fixtures and documented layouts. Build minimal profiles and codecs needed to load them; compare decoded values, graph/resource identity and re-emitted bytes with the existing implementation. |

Additional general-purpose components should be driven by these acceptance
fixtures. In particular, specialized image/header/payload encoding,
collection byte-extent/implicit-length strategies and class-dependent positional
field plans remain real work. A successful synthetic profile is not proof of
historical compatibility. The existing compiled format APIs remain supported
throughout this milestone.

## Strict Unicode scalars and counted strings

`stream/unicode.hpp` supplies `read_unicode_scalar()` and
`write_unicode_scalar()` for UTF-8, UTF-16 little-endian and UTF-16 big-endian.
These encode Unicode scalar values, not arbitrary integers or UTF-16 surrogate
code units. UTF-8 must use the shortest valid representation; isolated
surrogates, out-of-range values, malformed continuation bytes and truncation
are rejected. The scalar reader consumes at most its caller-supplied remaining
byte extent, without seeking or rollback. No normalization, BOM interpretation,
replacement characters or automatic endian detection are performed.

The existing semantic string interface remains a byte string. Opt into the
following codec only when that string is intended to contain valid UTF-8:

```cpp
const auto codec_ptr = unicode_length_string(
    decimal_index(), StreamCharacterEncoding::UTF16_BE,
    StreamCharacterLengthUnit::SCALAR_VALUES);
```

The independently configurable prefix counts encoded payload bytes, code units,
or Unicode scalar values. For `A` followed by U+20AC and U+1F600:

| Encoding | Bytes | Code units | Scalar values |
| --- | ---: | ---: | ---: |
| UTF-8 | 8 | 8 | 3 |
| UTF-16 LE or BE | 8 | 4 | 3 |

The example emits `3;` followed by the octets `00 41 20 AC D8 3D DE 00`.
`CODE_UNIT_COUNT` and `SCALAR_VALUE_COUNT` distinguish these contracts from
byte lengths and logical collection counts. They are not index-codec boundaries.
A byte/code-unit extent that cuts through a character is invalid; the reader
will not consume the next field to complete it. A scalar-count framing requires
knowledge of the character decoder to find the end of the payload.

`m_maxString` bounds the semantic UTF-8 byte count and `m_maxGraphBytes`
bounds the encoded payload bytes (the containing document also bounds its
physical prefix and payload). The writer stages the transcoded payload before
publishing its length, so invalid input and payload-limit failures publish
nothing. Transport failures can publish partial output and a failed read does
not rewind. These raw representations conservatively report `BINARY_ONLY`:
valid Unicode does not imply a text-grammar-safe field. Use a suitable enclosing
representation transformation where needed. Legacy arbitrary-byte string
codecs are unchanged. UTF-32, pluggable/stateful character encodings, Unicode
scalar index adapters, bit-length-counted character payloads, reflected codec
parameters, and a final Unicode-aware Text grammar remain separate work.

## Configurable fixed-width signed and byte integers

`stream/numeric.hpp` adds signed bit encoding and independently configurable
physical byte widths. `CBitSignedCodec(5, order)` encodes values -16 through 15
as two's-complement bit patterns. Its significance order is independent of the
cursor's physical packing order. It uses the existing structured cursor errors,
rejects overflow before writing, and skips exactly its fixed bit extent.

`fixed_width_integer(3, StreamByteOrder::BIG_ENDIAN_ORDER)` is an ordinary
`CStreamIntegerCodec` which encodes three bytes regardless of the requested
native integer shape. Native widths are still 1, 2, 4 or 8 bytes. For unsigned
inputs the physical range is 0 through 16777215; for signed inputs it is
-8388608 through 8388607. For example:

```cpp
const auto codec_ptr = fixed_width_integer(3, StreamByteOrder::BIG_ENDIAN_ORDER);
codec_ptr->write(out, 0x123456, {4, StreamSignedness::UNSIGNED_VALUE});
// Wire bytes: 12 34 56
```

Widening sign-extends signed values, and both writing and reading reject values
outside the requested destination width. Returned patterns use the original
native width, not a sign-extended 64-bit pattern. Invalid write values publish
no bytes; read errors do not rewind a sequential input stream. Both codecs use
ordinary C++ instances without generated code. The byte codec composes with
`framed_integer()` and other existing adapters. Existing default integer
encodings are unchanged; additional variable-length encodings, arbitrary byte
permutations, reflected parameters and document-level bit transport are still
separate work.

## Canonical variable-length integers and Unicode indices

`stream/variable_integers.hpp` provides `base128_integer(order)` and
`base128_index(order)`. Both encode seven payload bits per octet with the
high bit marking continuation. `StreamByteOrder` selects the significance
order of the seven-bit groups (not their internal bit order). For example,
624485 encodes as `E5 8E 26` in little-endian group order and `A6 8E 65` in
big-endian group order. Signed native shapes use ZigZag; the little-endian
encoding agrees with the existing Wire integer encoding. The new index
codec retains the existing unsigned 32-bit index range. Both reject
nonminimal representations, truncation and overflow. A read consumes no
more octets than the native width requires in base 128, but does not rewind
on failure. Existing default codecs are unchanged.

`unicode_scalar_index(encoding)` treats the integer as a Unicode scalar
value directly, reusing the strict UTF-8 or UTF-16 LE/BE encoder and decoder.
For instance, `0x1F600` encodes as `F0 9F 98 80` in UTF-8. This codec has
an intrinsic boundary but is binary-only: arbitrary scalars include control
characters. Surrogates and values above `0x10FFFF` are not representable;
there is no dense remapping, and a length or index falling in those ranges
must be rejected. This is an optional specialized numerical representation,
not a replacement for the general count codec.

Both index factories compose with existing framing. For example,
`length_prefixed_string(framed_index(unicode_scalar_index(
StreamCharacterEncoding::UTF8), base64_field(quoted_field())))` writes
`"BQ=="Hello` for `Hello`. The raw string payload remains arbitrary bytes.
These factories are ordinary C++ components; recursive reflected parameters
and document-level bit transport are still separate work.

## Dictionary, schema and section services

The following components configure document-level knowledge and section
placement. They are independent of the scalar encodings above.

### Opt-in embedded class dictionary verification

A sectioned Binary profile with revision greater than 1 may set
`CBinaryConfiguration::m_pClassDictionaryDigest` to a trusted immutable digest
implementation, for example `crc32_digest()`. The class section ends with an
algorithm identity and digest, each independently framed by a little-endian
32-bit byte count. Header flag bit 26 distinguishes this policy. The digest
covers `canonical_class_dictionary()` (v1), not the dynamic type vocabulary,
resource contents, object payload or native implementation. It is checked on
inspection and before native reconstruction. Successful inspection reports
`m_classDictionaryEvidence`; a missing, malformed, or mismatching digest rejects
the document. The selected reader algorithm is never chosen by the document.
Legacy revision 1 bytes and unvalidated profiles are unchanged. This is
mismatch detection, not cryptographic authentication.

The independent `m_pClassDescriptionDigest` policy (header flag bit 27)
adds one evidence record for each embedded class in dictionary order, after
any global digest. It uses `canonical_class_description()` (v1), including
ancestry but not unrelated classes. Both policies can be enabled together
or separately; inspection exposes the verified records keyed by class name.
Failure of any configured check rejects the document. Neither policy validates
native C++ bindings or dynamic property vocabularies.

For an external or versioned-external schema, `m_pClassDescriptionDigest`
requires the `CLASSES` section even though it no longer contains layouts. Its
contents are an index-encoded count and name/evidence pairs in class-name
order. Each concrete class whose object body is written contributes a digest
of its selected property layout and ancestry. The ordinary class-name codec
encodes the name; the evidence record uses the independent bootstrap format
above. A reader verifies the candidate selected by its own context before
interpreting each corresponding body (including statically typed embedded
objects). Missing evidence and mismatches are errors; version comparisons
remain independent. Inspection does not resolve native classes, so it reports
these records in `m_unverifiedClassDescriptionEvidence`, not the verified map.
The table provides no property layout. Unused evidence need not be resolved.
Bare documents and external global ordered dictionary checks are not supported
by this policy. Dynamic-property vocabularies remain outside its scope.

The schema digest binding slots resolve trusted `CStreamDigest` instances,
including application-owned algorithms registered with `addComponent`.
`lo6rs.external.v1` retains packed value encodings but has a section directory;
binding its class digest adds the class evidence section ahead of objects by
default. An explicit section order must include it. Global ordered dictionary
validation also supports fixed externally supplied indexed class dictionaries
(see below); it does not apply to the name-based external schema policy.
These are opt-in profiles; no legacy base or default is replaced.

### External resource-mapping evidence

`<lo6rs/binary/resource_mapping_validation.hpp>` provides
`resource_mapping_digest_section(sectionName, catalogIdentity, digest, provider)`.
The caller registers this as an ordinary extra Binary section in a revision-2
(or newer) profile. The trusted provider returns an optional ordered vector of
optional stable resource identities for the given operation context. A missing
mapping fails; a present empty catalog is valid. The section contains only the
algorithm identifier and digest of the canonical v1 mapping, including its
configured catalog identity and every slot. It validates the candidate before
object reconstruction, including when physically placed after objects.
Inspection also requires the candidate because custom section states are
currently decoded during inspection. The section's reader-knowledge contract
requires exact mapping knowledge and declares verification evidence without
providing the mapping. It does not install catalogs, retrieve resources, or
implement resource-index encoding; the application is responsible for using
the same mapping to interpret any indices. Providers are trusted host callbacks;
external effects and mutation of the mapping during an operation are not
managed by the section.


### Independent string dictionary encodings and fixed external dictionaries

The original offset-directory string section remains the default. In a
sectioned Binary revision greater than 1, set both `m_pStringEntryComponent`
(`CStreamStringCodec`) and `m_pStringCountComponent` (`CStreamIndexCodec`)
to replace it with a count followed by independently framed entries in index
order. The count and entry codecs must work consecutively without other
section services or the pool being built. The entry representation is
independent of the encoding of indices in object/class data. Flag bit 29
selects this representation; the existing custom-component flag is also set.
The two new reflected bindings are `dictionary.string.entry` and
`dictionary.string.count`. For example, a decimal count and quoted Base64
entries preserve raw bytes while exposing text-compatible framing. The
original offsets setting is unused by the counted variant (its configured
flag is still compared). The physical plan must be agreed in advance.

Alternatively, `m_externalStrings` supplies an optional ordered vector of
strings from trusted application code, once per operation. A missing mapping
is an error; an empty supplied mapping is distinct from an absent mapping.
The writer preinstalls the ordered mapping and rejects unlisted strings.
The `STRINGS` section then contains only a digest record using the required
`m_pStringDictionaryDigest`. Flag bit 28 selects this mode, which is mutually
exclusive with counted embedded entries. The digest covers
`canonical_string_dictionary()` (v1): domain string `lo6rs.string-dictionary.v1`,
64-bit big-endian count, then each raw entry with a 64-bit big-endian byte
length (the domain string is length-prefixed as well). Duplicates are invalid.
The reader verifies its own supplied mapping before reading dependent sections;
inspection also requires that mapping and reports verified evidence in
`m_stringDictionaryEvidence`. The section does not supply the entries.

For class indices, `m_externalClasses` supplies a fixed parent-first vector
of `CBinaryClassLayout` records from trusted host code. It uses the existing
indexed class representation (`m_schemas == EMBEDDED`), with storage choice
independent of this legacy enum name. It requires `m_pClassDictionaryDigest`
and a sectioned revision greater than 1. Flag bit 30 selects this mode.
The `CLASSES` section omits the count and class records; it starts with the
existing dynamic type vocabulary count/records, then the required global
class dictionary evidence, then optional per-class evidence in dictionary
order. The global digest covers the entire supplied class mapping including
unused classes, not just encountered classes. Writers must find all used
classes in the candidate with matching parent and own property layouts;
readers verify the supplied candidate before object reconstruction and use
existing native reconciliation. Inspection requires the candidate and
reports the verified evidence. Class indices, dynamic vocabulary encoding,
resource references and original legacy representations are otherwise unchanged.

Both external providers return session-owned snapshots, not borrowed mutable
mappings. The host may choose a different candidate for a subsequent operation;
a mismatched candidate fails even if the same names exist in different order.
Limits apply to candidate data and canonical fingerprint inputs as well as
physical document bytes. No source file locator, fetching, catalog installation,
cryptographic authentication or automatic negotiation is implied. The provider
callbacks may be selected in C++ configuration or by the host-registered
reflected bindings below. Existing named external-schema policies remain distinct.

A reflected Binary profile can select a host-registered external mapping with
`dictionary.string.source` or `dictionary.class.source`. Register a
`shared_ptr<const CExternalStringDictionaryProvider>` or
`shared_ptr<const CExternalClassDictionaryProvider>` using `addComponent()`.
The string provider requires `dictionary.string.digest`; the class provider
requires `schema.digest.dictionary`. These slots select trusted callbacks, not
filesystem paths or executable declarations. Profile preparation does not call
providers; each document operation samples its provider once. The prepared plan
retains the provider's shared ownership, not the registry. Missing registrations,
wrong component families, empty callbacks and incompatible policies fail during
preparation. Callback captures must remain valid for the plan's lifetime.

### Independently encoded embedded class metadata

For sectioned Binary revision greater than 1, set both
`m_pClassStringComponent` and `m_pClassIndexComponent` to encode the embedded
class section independently of object strings and indices. The selected string
codec encodes names, property names, recursive type tags/settings and dynamic
vocabulary tags; the selected index codec encodes class counts, parent indices
(parent index plus one, zero for none), field counts and type cardinalities.
Object-level class references continue to use the document's ordinary index
codec. Bit 31 of the sectioned header selects this mode; the custom-component
flag is also set. Neither codec's identity is implicitly inferred from those
flags: as before, the physical profile must be agreed in advance.

The class string codec must be self-delimiting for consecutive values and must
not require the document string pool, schema extents or section services.
The class section consequently no longer depends on the string section in this
mode. The class and dynamic vocabulary logical ordering is unchanged, as are
canonical class fingerprint inputs. The two codecs must be supplied together;
this mode is currently restricted to embedded class layouts, not externally
supplied class dictionaries or named external schemas.

Reflected profiles select the independent class codecs with
`dictionary.class.string` and `dictionary.class.index`. These bindings are
independent of `dictionary.string.entry` and `dictionary.string.count`.
The same prepared profile may therefore use different representations for
class definitions, string dictionary entries and object-level references.

The separate `canonical_dynamic_vocabulary()` v1 fingerprint input uses the
length-prefixed domain `lo6rs.dynamic-vocabulary.v1`, a 64-bit big-endian
entry count and ordered pairs of length-prefixed tag plus recursive canonical
semantic type description. Empty/duplicate tags and excessive depth or size
fail. This scope covers neither native implementations nor dynamic property
values and does not alter the existing canonical class fingerprints.

### Independent dynamic vocabulary evidence

For a sectioned Binary profile with indexed class references, revision greater
than 2, `m_pDynamicVocabularyDigest` adds a digest record after the optional
whole-class-dictionary and per-class records. It covers exactly the embedded
ordered dynamic vocabulary, including an empty vocabulary. This works with
embedded or fixed external indexed class layouts and with the independent
embedded metadata codecs. It does not apply to the named external schema mode.
All 32 current header flag positions are allocated; this policy is part of the
explicitly agreed revision-3-or-newer custom profile rather than a new flag.
The custom-component bit is set, and missing/excess evidence is rejected by
record parsing and complete section consumption. A reader must not infer this
policy from a revision number alone.

Inspection exposes `m_dynamicVocabularyEvidence` only on successful verification.
Structural knowledge analysis declares the embedded vocabulary and, when enabled,
its verification capability under `DYNAMIC_VOCABULARY` / `document dynamic types`.
Verification checks the stored vocabulary, not the dynamic property values or
the reader's native type implementations. Existing native reconciliation remains
necessary before constructing objects.
The reflected `schema.digest.dynamic` binding selects this independent digest
component, subject to the same indexed-class and revision requirements.

### Verified resource index references

`indexed_resource_mapping_section(section_name, catalog_name, digest, provider)`
selects an external ordered mapping for one catalog in an agreed sectioned
Binary revision greater than 3. The catalog scope is the native list's
programmatic name. The supplied identity strings must use the native codec's
selected name domain (canonical human spelling for retaining resources by
default, legacy programmatic spelling in the explicit migration mode, or
programmatic spelling for ordinary Binary named-list descriptors).

The immutable `CResourceIndexMapping` owns its exact ordered candidate. Wire
code zero denotes a null reference; all other codes are the mapping's
zero-based slot plus one, encoded by the ordinary document index codec.
Missing slots cannot be referenced. Present empty or duplicate identities
are invalid for indexed resolution (the older evidence-only section can
still fingerprint such mappings). Native catalog slot numbers are independent
of these wire codes. After decoding a verified code to its identity, the
native descriptor resolves that identity in the reader's existing catalog.
The writer samples its provider once before object traversal; the reader
samples once while decoding the mapping evidence. The mapping is installed in
that section's document-local state only after successful digest verification.
Object reconstruction depends on the indexed section; duplicate indexed
catalog scopes and old revisions fail preparation. Unselected catalogs retain
the named-reference path. The resource mapping contains identities, not
resource payloads, and does not install native catalogs or load their contents.
The profile and selected name domain must be agreed in advance; revision alone
is not a profile identifier. Existing evidence-only resource sections and
revision-1 default representations are unchanged.

### Independently stored external dictionaries

`CStoredStringDictionaryCodec` (`lo6rs/binary/dictionary_storage.hpp`) and
`CStoredClassDictionaryCodec` (`lo6rs/binary/class_dictionary_storage.hpp`)
encode standalone ordered dictionaries, with independently selected count and
string/metadata codecs. They expose `encode`, `decode`, `write` and bounded
`read`; the supplied physical extent is exact, independent of logical counts.
They do not borrow the document string pool or any section services, and their
text-compatibility capability combines the complete count and entry encodings.
The class layout includes parent indices (zero for no parent, slot plus one
otherwise), ordered local properties and recursive semantic type layouts. It
excludes the separately embedded dynamic vocabulary and native implementations.

For example, construct a standalone string codec using `decimal_index()` and
`framed_string(base64_field(quoted_field()))`, call `write()` on an explicitly
opened binary or text-compatible output stream, and later use `read()` with
its known physical extent. `stored_string_dictionary_provider()` and
`stored_class_dictionary_provider()` adapt trusted host byte callbacks to the
existing typed external providers (also usable through the reflected source
bindings). Nullopt is unavailable; malformed bytes are errors. Configuration
never invokes the source or opens document-supplied paths. The main document's
existing digest policy verifies the decoded ordered dictionary, regardless of
how its external bytes were encoded. Staging avoids publication on semantic or
codec failure, but output transport failure can partially write a stream.

### Independent physical section buffers

For sectioned Binary documents, `encodeGraphSections(root)` (or its owning-
graph overload), `encodeTreeSections(root)`, `encodeForestSections(roots)` and
`encodeObjectSections(object)` perform the normal single traversal and return
`CBinarySectionBuffers`: exact ordinary header bytes and owned named section
blobs. Forests may be empty; tree/forest identity and direct-object recovery
constraints are unchanged. Bare formats have no section directory and reject
these APIs. The prepared profile determines physical order; map iteration
order is irrelevant.

`loadSections(header, source, context)` validates the exact supplied header,
magic/revision, complete offset directory, disabled slots and total byte
budget before invoking a `BinarySectionSource`. The trusted callback receives
one section name and exact expected size, in physical order. Return nullopt
for a missing section; an empty string is valid for a zero-length section.
A wrong extent is an error. The callback is responsible for respecting its
allocation bound and may select a file, memory buffer or transport. The
header is supplied separately by the host; no path is chosen implicitly.
These APIs validate physical structure, not semantic contents or agreement
of all representation flags. Ordinary reconstruction performs those checks.

`joinSections()` validates the complete named inventory and concatenates the
ordinary bytes, when needed for compatibility. `readGraphSections()`,
`readTreeSections()`, `readForestSections()` and `readObjectSections()` instead
borrow a nonseekable sequential view over the original buffers and use the
normal reader, including digest checks, context transactions and direct-object
rollback. This avoids an additional contiguous document copy; the normal
decoder still stages individual sections. It is not constant-memory streaming
from external destinations.

`publishSections(buffers, destination, context)` validates the whole physical
inventory before invoking the host's `CBinarySectionDestination`. It stages
the header and all sections in physical order, then calls `commit()` once.
Any exception during staging or commit invokes `rollback()` and is propagated.
The destination is a single-publication transaction: staging must remain
private, commit must publish all sections or leave the previous snapshot
unchanged, and rollback must discard private staging without throwing.
Borrowed byte/name views are valid only for each call. A host may implement
this with generation-specific files and a separately atomically published
manifest, for example. Ordinary stream writes cannot guarantee atomicity
across files; LO6RS supplies the transaction orchestration, not a concrete
filesystem transaction or manifest format.

### Reflected indexed-resource sections

A `CPhysicalIndexedResourceDefinition` supplies its own component identity,
physical section name, catalog identity, registered digest and mapping-source
identities. The registry accepts trusted `ResourceMappingProvider` components
through `addComponent<ResourceMappingProvider>()`. For example, a declaration
can select `lo6rs.crc32-iso-hdlc.v1` and an application-owned provider ID;
include the definition's component ID in `m_profile.m_extraSections` and
select an agreed Binary revision greater than 3. Preparation resolves both
dependencies but does not call the provider. The prepared section copies the
configuration; subsequent declaration edits do not change it. The provider
must still return the correct mapping for each operation. A matching mapping
is required even for inspection. A provider is trusted host code, not a path
or executable reconstructed from the profile. Native catalog installation
and payload retrieval remain application responsibilities.

### Explicit nested document scopes

`CContext::nestedDocumentInheritingKnowledge()` starts an independent physical
operation while retaining semantic compatibility policies and the enclosing asset
transaction. It consumes one depth level and constructs a fresh execution
context: identity bindings, traversal callbacks, physical services, lexical
state and format-private data are not inherited. Identity encoding starts at
sequential. The host selects the child plan and
frame explicitly; parent dictionaries are not implicitly shared. A failure in
an inherited read must propagate to the outer asset transaction; catching it
and continuing is not an independent savepoint.

`nestedDocumentIsolated(options)` (default-constructed options when omitted)
selects separate semantic knowledge. It accepts `CSerializationOptions`, not
a live `CContext`. Its depth, string, collection, blob and byte limits cannot
exceed the enclosing limits. It rejects external identity bindings and reuse
of the parent's asset environment. Explicit child
options can select a different asset environment, whose transactions are
independent of the parent. Use a bounded, complete-consumption frame (e.g.
`length_framed_field()` or `base64_field(quoted_field())`) to enforce the outer
payload extent. The child limit is a ceiling, not a reservation from an
aggregate budget. Publication and arbitrary host callback effects are not
rolled back by these context helpers.

### Versioned self-describing Binary candidate

`CBinaryConfiguration::selfDescribing()` selects the existing LO6B header and
revision 5, the embedded string and class dictionaries, numeric graph identities,
length-framed fields and compatible schema evolution of `dictionary()`, plus
CRC32 global class-dictionary, individual class-description and dynamic-type
vocabulary checks. No external mapping is required for these dictionaries.
Inspection verifies the evidence without constructing native objects. It does
not authenticate data or verify resource contents, native implementations, or
every object byte. Existing `dictionary()` and `default_binary_format()` retain
their revision-1 bytes. Revision 5 is an explicitly selected candidate, not a
format autodetection mechanism or a finalized compatibility promise.

The common document facade exposes the candidate as
`CDocumentConfiguration::selfDescribingBinary()`. Reflected profiles select
`lo6rs.binary.v2` as their base; the unchanged `lo6rs.binary.v1` base remains
available. The base identifier is a registry name, not the on-disk revision
number (which is 5 for this candidate). Configurations remain ordinary data
and require explicit preparation before use.

### Text envelope with portable runtime schema (prototype)

`CTextRuntimeSchemaEnvelope` in `lo6rs/text_runtime_schema.hpp` writes one
ordinary Text tree and the source asset environment's portable runtime
schema. The fixed header is `LO6T-RUNTIME-1\n`; the next part is a decimal
byte extent terminated by `;` followed by an ordinary Text encoding of
`CSchemaDocument`, a newline, then a decimal byte extent and ordinary Text
tree. `readSchema()` inspects only the prelude, without installing classes.
`readTree()` explicitly uses the caller's trusted schema registry and allowed
native bases and installs the declarations before reading the tree within
one asset transaction. An invalid payload rolls back the declarations.
Concatenated envelopes have independent extents; malformed separators and
trailing non-whitespace within the tree frame are rejected. The writer stages
the complete document before publishing it. The source must have published
runtime definitions; in-flight new classes are rejected.

This is a prototype, not the final self-describing Text default: it includes
portable runtime declarations supported by the existing schema registry,
not all native class descriptions, dynamic vocabularies or resource mappings.
Native base implementations and the host's authorization/compatibility policy
remain prerequisites. Duplicate already installed classes are rejected by
existing schema installation rules. No automatic compatibility transition,
format switch or file access occurs. Revision 1 byte counts require adjustment
when edited. `CTextRuntimeSchemaEnvelope::mergeFriendly()` explicitly selects
`LO6T-RUNTIME-2\n` followed by two consecutive `indented_field("  ")`
enclosures (schema, then tree). There is no extra separator and no byte count.
Both sides select the same revision before the operation; cross-revision
reads are rejected. Schema inspection stops before the next enclosure.
Tests edit a scalar to a different textual length, reconstruct in a fresh
asset environment, and check rollback after malformed or truncated edits.
This is still a portable-runtime-schema tree prototype, not a full native
schema description, graph grammar or final default.

Both revisions also provide explicit graph operations (`writeGraph`,
`readGraph`, `readGraphSchema`) with distinct `LO6T-RUNTIME-GRAPH-1\n`
and `LO6T-RUNTIME-GRAPH-2\n` headers and the same two-section framing.
The payload is the ordinary inline Text graph, preserving shared identities
and cycles. The `CObjectGraph` writer overload retains existing graph identities.
A graph reader rejects a tree envelope and vice versa; neither interprets a
header as permission to switch plans. Graph schema inspection stops before the
payload; runtime declarations are installed within the same asset transaction
as reconstruction and exact payload validation. The graph must be returned as
an owning `CObjectGraph`. Native classes and their layouts still come from
host knowledge in these two revisions.

`CTextRuntimeSchemaEnvelope::withClassLayouts()` explicitly selects revision 3
(`LO6T-RUNTIME-3\n` for trees and `LO6T-RUNTIME-GRAPH-3\n` for graphs).
The three indented sections are portable runtime declarations, selected class
layouts, and the ordinary Text payload. The class section uses the existing
`CStoredClassDictionaryCodec` with decimal count and quoted-string components;
its contents are textual counted metadata, not a new reflected class factory
or final merge-friendly schema grammar. Inspect the runtime declarations with
`readSchema()` or `readGraphSchema()`, then call `readClassLayouts()` on the
same stream. These inspection calls do not install definitions. The full reader
bounds the complete envelope, stages runtime installation, then verifies every
supplied class entry before native payload reconstruction. All object bodies
(including embedded graph values) must be covered by a matching layout. The
existing host class allowlist remains in effect. Unresolved classes are not
admitted by revision 3; older revisions retain their existing policies.

The writer observes actual object bodies during the ordinary traversal and
includes their ancestor classes in parent-first order. Class and field names
are the selected human-readable Text spellings. Recursive type shapes use the
existing Binary semantic layout vocabulary (including programmatic names for
reference targets). The comparison is exact over those recorded fields and
shapes, rather than digest-only validation. It does **not** prove complete
CType equivalence: scalar range/default metadata, human enum spellings,
dynamic property vocabulary, retained unknown fields and catalog mappings
are not covered; unsupported types fail rather than receive guessed shapes.
Native implementations, allowed runtime bases, external resources and any
application-selected compatibility profiles remain host knowledge. A layout
mismatch or malformed dependent payload rolls back runtime schema installation.
No existing default or physical plan is changed.

All three envelope revisions now also support ordered forests and direct-object
bodies. `writeForest`/`readForest` and `readForestSchema` select the distinct
`LO6T-RUNTIME-FOREST-1/2/3` headers. The payload is an ordinary Text tree
section with one traversal budget and identity set across roots; an empty
forest is valid. Roots cannot alias one another. `writeObject`/`readObject`
and `readObjectSchema` select `LO6T-RUNTIME-OBJECT-1/2/3`. The payload is a
quoted selected Text class name immediately followed by the ordinary direct
object body. The supplied destination must already be an authoritative,
visible class with that exact selected identity and pass the host allowlist.
No new root is created. The whole frame is validated before direct native
publication; malformed data or extra body bytes reject without publishing
registered native fields or staged definitions. All modes use the same
explicit revision, layout checks (revision 3), asset transaction and overall
byte bound. A direct destination used inside an inherited transaction must
remain unpublished until outer success; the asset context alone cannot undo
arbitrary native effects of a successful nested operation. No graph identity
semantics are added to forests or direct bodies.

`withExtendedClassLayouts()` explicitly selects revision 4, with the same
three indented parts and a distinct `-4` header in each document mode. It
extends the existing type shape recursively, including contained collection
and bitfield member types. For known `CIntegerType` descriptors, settings
append `bounds-default` and the exact minimum, maximum and initial value as
decimal integer strings (no floating conversion). For known `CFloatType`
float/double descriptors, append `bounds-default-bits` and the three decimal
unsigned IEEE-754 bit-pattern words, preserving even signed zero. Unrecognized
numeric descriptors append `shape-only` instead of claiming bounds/defaults.
For named enumerations append `text-names-default`, the default's programmatic
name, and pairs of programmatic and human-readable choice names sorted by
programmatic name. Native enum ordinals are not part of this named evidence.
The existing sorted programmatic-name shape remains present. Exact comparison
includes these additions even when a particular constraint or choice is not
exercised by the object payload. Revisions 1–3 and Binary retain their existing
representations. This is still selected evidence: other defaults, custom
constraints, dynamic vocabulary, bitfield human names and resource mappings
remain unverified. Metadata is still counted, not the final editable grammar.

`withScalarAndBitfieldLayouts()` selects revision 5, using the same three
indented sections and explicit `-5` mode headers. All revision 4 numeric and
named-enum evidence is retained. Known plain and explicit-default Boolean and
string descriptors append `default` followed by the Boolean spelling `true`
or `false`, or the exact string bytes (including escaped control characters).
The supported string storage types are `std::string`, `memory::String` and
`std::pmr::string`; allocator identity is not serialized. Known `CStringType`
descriptors append `byte-limit-default`, the decimal maximum content byte
count, and `null` or `value` followed by the exact nonnull default string.
The null and empty defaults remain distinct. Other Boolean/string/C-string
descriptors append `shape-only`; arbitrary custom constraints are not guessed.
Each bitfield member appends `text-name` and its human-readable name to the
existing programmatic name/offset/width settings; its contained type is
extended recursively. The comparison covers this metadata independently of
which actual object values are used. Revisions 1–4 and Binary are unchanged.
The descriptor's C-string maximum excludes the terminating NUL. These are
still selected layout checks, not an arbitrary CType exporter. Other scalar
and aggregate defaults, contextual dynamic vocabulary and resource knowledge,
and a non-counted editable metadata grammar remain separate work.

## Wire negotiation and session prototypes

These opt-in prototypes do not make the default Wire representation a
negotiated replication protocol.

### Initial negotiated Wire dictionary decision tree

`lo6rs/stream/wire_dictionary.hpp` defines a typed, single-exchange protocol
for an ordered string dictionary. Both peers explicitly agree on a scope,
stored dictionary codec, digest and limits. An authoritative endpoint owns
an immutable mapping and offers its scoped digest. The receiver either
matches a locally available candidate or requests synchronization. In the
latter case the authority transfers independently encoded dictionary bytes;
the receiver decodes, validates and checks their canonical digest before
confirming agreement. The authority gates its dependent mapping until it
receives a match reply or transfer confirmation; the receiver gates its
mapping until a match or verified transfer. Invalid, mismatching or
out-of-order messages do not advance state. These typed tokens identify the
pending scope and digest, not a security nonce, peer identity or proof of
exact equality. CRC32 remains only mismatch evidence. A transport can reject
or explicitly retry a failed exchange; the following prototype layers
provide bounded message bytes, class synchronization, ordered subjects and
receiver-side replay. Timeouts, actual network transport, resource mapping
negotiation and a final protocol remain separate work. The old static Wire
profile is unchanged.

`negotiated_string_dictionary_provider()` bridges either endpoint to the
existing external string dictionary configuration. A prepared Binary format
retains the endpoint through the provider and receives no mapping until the
endpoint is ready. Dependent documents continue to verify their own digest.
The match and synchronization branches both reconstruct a cyclic graph with
identical physical bytes to a directly supplied fixed mapping. This is a
synchronous session contract, not a thread-safe networking transport.

### Versioned Wire negotiation and capture prototype

`CWireMessageCodec` (`lo6rs/stream/wire_messages.hpp`) serializes the typed
messages as one `LWN1` frame: four ASCII magic bytes, network-order unsigned
32-bit body byte count, one kind byte, followed by the scope, digest algorithm
identity and digest bytes (each a network-order unsigned 32-bit byte count
followed by that many bytes). These three token fields must be nonempty.
Kind 1 is an offer; kind 2 is a reply, followed by a decision byte (0 match,
1 request); kind 3 is a transfer, followed by a counted arbitrary-byte
payload; kind 4 is a confirmation. Kinds 1 and 3 are authority-to-receiver,
2 and 4 receiver-to-authority. The frame reader consumes exactly one frame,
without seeking, and a known enclosing extent can further restrict its size.
A standalone decode rejects trailing bytes. The codec validates framing and
limits, not the negotiated path, scope or digest; endpoints do those checks.
Malformed input does not rewind a transport. Writers stage complete frames.

`lo6rs/stream/wire_class_dictionary.hpp` uses the same decision implementation
with `CStoredClassDictionaryCodec` and canonical ordered class fingerprints,
including inheritance and recursive property type descriptions. Class layouts
are not native factories; negotiation does not install native implementations.
`negotiated_class_dictionary_provider()` exposes the immutable agreed layout
snapshot through the existing external class dictionary interface.

`CWireNegotiationAuthority` and `CWireNegotiationReceiver`
(`lo6rs/stream/wire_session.hpp`) take ordered lists of fresh string/class
endpoints selected by the application. Distinct scopes and the order are
agreed in advance. One authority offers each subject; request/transfer/
confirmation finishes before the next subject. Both match and synchronize
branches are available independently for each subject. Wrong directions,
wrong scopes, duplicates, already started subjects and out-of-order messages
are rejected. The host must not independently drive endpoints handed to a
session. `session_string_dictionary_provider()` and
`session_class_dictionary_provider()` retain the session, check the selected
scope/type, and become available only after all subjects have agreed.

`CWireCaptureCodec` (`lo6rs/stream/wire_capture.hpp`) encodes a negotiation-only
recording as `LWC1`, a network-order 32-bit message count, then consecutive
`LWN1` frames in observed order (both directions). Both aggregate bytes and
message count are bounded. A capture codec does not validate the path;
`replay_wire_receiver()` constructs a new receiver from fresh explicitly
selected starting subjects and compares each generated reply/confirmation to
the recorded one. A missing matched dictionary, different branch, incomplete
exchange or surplus message fails. It publishes the session only after the
entire replay agrees. Subjects are exclusively handed to the replay helper;
on failure they must be discarded. A capture may depend on the initial
mapping and chosen protocol; it does not contain an implicit native schema
or automatically select a physical plan. There is no timestamp, authentication
or replay-protection guarantee, network transport, dynamic renegotiation,
resource-map exchange, or final production Wire specification.

### Dependent Wire graph prototype

`CWireGraphWriter` and `CWireGraphReader` (`lo6rs/stream/wire_graph.hpp`)
prepare an ordinary sectioned Binary graph configuration with the selected
session-wide string and class providers. The application selects the scopes,
revision and digest policies in advance; preexisting external providers are
rejected rather than silently overwritten. No graph is written or read before
complete agreement. The `LWG1` frame is four ASCII magic bytes, a network-order
unsigned 32-bit payload byte count, and the unchanged Binary graph payload.
The writer stages the graph before publishing; the reader bounds the payload
and rejects incomplete consumption before committing its outer asset read
transaction. An inherited asset transaction still does not provide an
independent savepoint. Each graph has fresh object identities and physical
state. Multiple frames may be carried consecutively over a nonseekable stream.
A separately stored `LWC1` transcript may be replayed to obtain the session
needed to interpret saved `LWG1` frames, provided the matched starting
knowledge is available. The older transcript and graphs are separately stored; the mixed recording
container described below combines them. Neither is a live transport, final
Wire specification or default-format change. Network I/O errors can partially
publish a frame and require host recovery.


### Batched lexical reconciliation prototype

`CReconciliationSnapshot`
(`lo6rs/stream/wire_reconciliation.hpp`). It represents unique keys and arbitrary
value bytes in unsigned-byte lexical order, independent of native slot order.
Canonical evidence uses u64 big-endian counts and length-prefixed byte fields.
Domain strings are `lo6rs.reconciliation.value.v1`,
`lo6rs.reconciliation.range.v1` and `lo6rs.reconciliation.snapshot.v1`.
The value domain contains one counted value; range domain contains the entry
count and counted key/value-digest pairs; snapshot domain contains the entry
count and counted key/raw-value pairs. The domain itself is counted. The
snapshot evidence deliberately does not depend only on cached value digests.

`CWireReconciliationContract`, `CWireReconciliationAuthority` and
`CWireReconciliationReceiver` select an explicit host-agreed scope, digest,
fanout (default eight), snapshot and field byte limits, maximum entries,
queries and rounds. Open key ranges have independently optional bounds.
No implicit order remapping occurs in the existing full-transfer strategy.
A matching offer needs no refinement. A mismatching offer is followed by
numbered batches of authoritative pivot key/digest pairs and receiver
range digests/pivot match flags. All unresolved branches are batched together;
for small ranges the remaining keys are all pivots. Empty authoritative gaps
that differ are removed in the final patch. The patch carries complete
changed or missing values and disjoint open removal intervals. The receiver
stages changes, recomputes whole-snapshot evidence and publishes only on a
match. The authority waits for confirmation. Invalid messages do not advance
state. A fresh full-transfer session is a host-selected fallback, not an
implicit state-machine transition. Excessive batches are rejected, not split.

`CWireReconciliationCodec` uses `LWR1` + network-order u32 body byte extent.
The body contains a kind byte (1 batch, 2 reply, 3 patch), counted scope,
algorithm and digest, then network-order u32 sequence. Counts and text
lengths in this physical codec are network-order u32. A range contains lower
then upper bound; each has a 0/1 presence byte and, if present, a counted key.
Batch: query count; each query contains a range, pivot count, and counted
key/digest pairs. Reply: answer count; each answer contains range-digest
count, counted digests, and exactly one strict 0/1 flag per pivot (one fewer
flag than digests). Patch: removal count and ranges, then update count and
counted key/value pairs. `LWN1` supplies the offer, initial reply and final
confirmation using the reconciliation evidence domain; the strategy is
selected in advance. The receiver returns the original token on successful
patch acceptance, which is wrapped as `CWireDictionaryConfirmation` for
transmission. Wrong scope, phase, sequence, extent, pivot order, arity,
overlapping ranges, duplicate updates, malformed flags and extra bytes are
rejected. Transport failures are not rewound.

`CWireReconciliationCaptureCodec` uses `LRC1` + network-order u32 event count,
then chronological events, each with family byte (0 LWN1, 1 LWR1) and exactly
one frame. Full-replacement transfer is not part of this capture strategy.
`replay_reconciliation_receiver()` compares every generated response with
its recorded response from a fresh explicitly supplied candidate. Matched
ranges require the corresponding initial knowledge; only transferred values
are contained in the patch. Incomplete or divergent replay cannot publish
an endpoint. Payloads remain separately stored.

`reconciliation_string_entries()` represents string or live resource identity
sets as key/empty-value entries. `reconciled_string_dictionary_provider()`
and `reconciled_resource_mapping_provider()` use the agreed canonical order,
return unavailable before agreement, and reject nonempty values in this
name-only adapter. Resource names must also be nonempty; zero still denotes a
null reference in the Binary indexed mapping. Native resources are resolved
through existing catalog lookup; no new native catalog entry is installed or
deleted. No new production default or network socket transport.

### Named class entries and mixed Wire sessions

`reconciliation_class_entries()` encodes each class as a key (stable class
name) and a value containing ASCII magic `LCE1`, a network-order u32 parent
name byte count, the parent name bytes (empty for a root), and one stored
class dictionary record encoded with network-order u32 counts and
length-prefixed raw strings. The one-entry dictionary has no numerical parent
reference; its name must match the key. The value contains only locally
introduced properties and recursive type descriptions, not copied ancestral
fields. `reconciled_class_layouts()` visits keys in unsigned-byte lexical
order and emits ancestors before children with remapped indices. Missing
parents, cycles, duplicate names or inherited fields, invalid local records
and context limits reject the mapping. `class_reconciliation_contract()`
validates initial and staged final layouts before agreement, not merely before
native graph reconstruction. No native factories or historical slots are
transferred. A trusted snapshot validator must be deterministic and side-effect
free. The ordinary Binary document still checks its own schema digests.

`CWireMixedAuthority` and `CWireMixedReceiver` select a fixed ordered list of
fresh full-transfer string/class or typed reconciliation string/class/resource
endpoints. The entire session gates dependent dictionary and resource
providers. The host must not independently mutate handed-over endpoints.
If an exchange fails, discard the session and endpoints; a refinement budget
failure may require a new explicitly selected session. No automatic fallback.
`CWireMixedMessageCodec` retains LWN1 and LWR1 frames. A host-registered
reconciliation contract determines the codec and allowed message families for
its scope. The common length-framed scope prefix of an LWR1 frame selects an
existing codec; unknown reconciliation scopes and complete transfers for a
registered reconciliation scope are rejected. The session independently
checks scope, direction, sequence and phase. The ordinary graph reader/writer
accept these sessions without changing the LWG1 graph representation.

`CWireMixedRecordingCodec` uses ASCII `LWM1`, a network-order u32 negotiation
event count, a network-order u32 graph frame count, then exact concatenated
LWN1/LWR1 events and LWG1 graph frames. The negotiation count is positive and
even; events and graph counts share a collection budget and all bytes share a
physical extent budget. Negotiation events alternate authority and receiver;
graph frames originate at the authority and appear only after the negotiation
prefix. Framing validation treats graph bodies as opaque, while
`replay_mixed_wire_receiver()` reconstructs a ready session by comparing exact
responses to each recorded event. Use that session and the ordinary graph
reader to validate and reconstruct each saved graph. Starting candidate
knowledge, the agreed subject list/strategies, digest contracts, and Binary
profile are external; a matched range is not supplied by its checksum. No
renegotiation, timestamps, autonomous protocol discovery, cross-graph
transaction or live socket/recovery policy is included in this prototype.

`CTextRuntimeSchemaEnvelope::withSelectedSchema()` selects revision 6 with
explicit `-6` headers for tree, graph, forest and direct object. It retains the
three indented parts and revision 5 shape evidence. Unlike revisions 1–5,
the writer derives the runtime declaration selection from the same object
body traversal used to collect class layouts, including embedded bodies and
ancestors. Only selected context-owned runtime classes are captured, in their
existing parent-before-child context order. A local parent cannot be omitted.
An empty forest has no declarations or class layouts. Unused context classes
need not be portable and adding one does not change the document. Unsupported
selected declarations still fail before any bytes are published. The reader
retains the same strict layout verification and transactional installation.
The portable declaration registry does not infer arbitrary custom codec
prerequisites; these remain host responsibilities. Native implementations and
named resource catalogs are not embedded by this revision. Legacy defaults,
revisions 1–5, and Binary bytes are unchanged.

## Reflected representation and Text grammar controls

Use these controls when ordinary document traversal is needed with explicitly
configured field representations or supported Text grammar changes. For a
separate ordered body, start with [record layouts](record-layouts.md).

### Reflected Unicode, variable integers and payload framing

The parameterized profile registry additionally supports the following local
component definitions. They use the existing `integer`, `index`, `count`,
`string`/`string.*` and Binary `field` binding slots (subject to the grammar's
existing constraints). All are opt-in and have no effect on previous profiles.

| Definition | Parameters and dependencies |
| --- | --- |
| `CPhysicalBase128IntegerDefinition` | `order` (little/big significance of base-128 groups); signed shapes use ZigZag |
| `CPhysicalBase128IndexDefinition` | `order`; unsigned 32-bit index/count |
| `CPhysicalUnicodeScalarIndexDefinition` | `encoding` (`utf8`, `utf16le`, `utf16be`); only valid Unicode scalars |
| `CPhysicalUnicodeStringDefinition` | `length` (index codec ID), `encoding`, `unit` (`bytes`, `codeUnits`, `scalarValues`) |
| `CPhysicalIndentedFieldDefinition` | `indent`: 1–16 spaces/tabs, exact LF framing |
| `CPhysicalFramedStringDefinition` | `frame` (field codec ID); raw bytes, representation depends on frame |

For example, a Unicode string may use a base-128 length codec and UTF-16 BE
code-unit lengths; a Text-compatible raw string may use a Base64 field whose
outer frame is indented. Indentation alone does not make arbitrary bytes
Text-compatible. A Unicode scalar count codec is deliberately not a dense
integer range; its unrepresentable values are errors. The existing codecs
validate values and parameters, and the registry validates dependency families
and representation compatibility before document I/O. Changing a declaration
only affects subsequently prepared plans. Text, Binary and static Wire can
bootstrap these definitions as ordinary data; none switches its active plan.

### Reflected structural layout policies

A local `CPhysicalTextSyntaxDefinition` binds through `text.syntax` on the
Text base. Its Boolean parameters select swapped brace/bracket roles, colon
assignment and comma separators; indentation is independently specified as
0–32 spaces/tabs. The existing native Text grammar remains the default and
validates the supported token vocabulary. The binding is rejected for Wire
or Binary. Customized grammar is not qualified for opaque Text recovery.

`CPhysicalBinaryLayoutDefinition` binds through `binary.layout` on a Binary
base. It supplies a complete set of structural choices for the following
fields: magic (empty for bare documents, otherwise four bytes), ordered
built-in section inventory, default string representation, string-table
offset width, object reference encoding, class schema source, property
framing, schema evolution policy and explicit class-version name/value map.
`CPhysicalClassVersion` records use the serialized class name, not a C++ RTTI
name. Exact positional external and versioned-external schemas remain
host-supplied knowledge; a class version does not supply historical properties.

The layout is applied **before** all individual codec and section bindings,
regardless of declaration order. The selected base retains components and
policy fields not covered by the layout. Individual component overrides still
apply, and a separately bound per-class digest may require a class-evidence
section as before. Incompatible retained components or digest prerequisites
are rejected rather than silently cleared. Explicit sectioned layouts require
revision > 1; the chosen revision and complete plan must be agreed externally.
The existing Binary compiler checks the final combined configuration, including
schema/section/framing constraints; it does not infer native definitions or
select a new plan from the file's header. No change to existing profile
record schemas or their default bytes is needed.

### Supplementary Text class layout coverage

The host can select `withClassLayoutPolicy(TextClassLayoutPolicy::SUPPLEMENTARY)`
on a Text runtime-schema envelope of revision 3 through 6. This selection
changes validation, not bytes. An empty class inventory is permitted, and
unused entries do not need to match or resolve locally. Available selected
known layouts (including ancestors) require comparison unless a separate
host mismatch policy resolves the conflict. A missing native class uses the ordinary unknown-class read policy rather
than gaining authorization from the layout inventory. Named-field
recovery retains the original logical class name and observations; a
supplementary writer can re-export the object with only its authoritative
base layout. It does not claim to know the unknown class's complete shape.
Host allowlists and native factory constraints still apply. Exact coverage
is the unchanged default. The physical inventory and portable runtime
schema frames are still required; portable declarations have a separate
installation policy. Supplementary coverage alone does not authorize
advisory mismatches or automatic historical translation.

The separate `withRuntimeDeclarationPolicy(TextRuntimeDeclarationPolicy::ON_DEMAND)`
consults portable declarations only for missing named classes after host
lookup and any host loader. For revisions 3--6 select supplementary layout
coverage before this policy. Existing known classes are not replaced;
selected local ancestors may be reused after comparing their runtime
property descriptors and parent. Unused declarations do not require
native bridges or available codec implementations. If a selected declaration
cannot be materialized because required knowledge or permission is missing,
ordinary named-class recovery may still proceed under a permissive host
policy. Invalid materializable definitions or conflicting selected
ancestors still fail. Portable definitions are data, not instructions to
change mode or native bindings. The entire document shares the existing
asset transaction. This is a reader policy, not a new physical revision;
legacy eager installation remains the default. Unusable portable metadata
is not yet preserved alongside recovered objects on subsequent re-export.


### Application handling of Text class layout mismatches

On revisions 3--6, `withClassLayoutMismatchHandler()` supplies a trusted,
synchronous application callback, independently of the coverage and runtime
installation policies. The event contains the resolved `CClassInfo`, the
stored local class entry, both parent names and the current effective
ordered local property descriptions. It compares the selected serialization
profile rather than C++ offsets or RTTI. All evidence is borrowed for the
call. A matching preselected profile needs no event. Exact coverage checks
all supplied entries before payload decoding; supplementary coverage consults
only encountered known classes and their ancestors, including embedded values,
before binding their fields. Missing supplementary entries and unused entries
do not trigger mismatch events.

For example, an application that recognizes a particular historical layout
can stage a registered or dynamically built migration in the active context:

```cpp
const auto envelope = CTextRuntimeSchemaEnvelope::withSelectedSchema()
    .withClassLayoutPolicy(TextClassLayoutPolicy::SUPPLEMENTARY)
    .withRuntimeDeclarationPolicy(TextRuntimeDeclarationPolicy::ON_DEMAND)
    .withClassLayoutMismatchHandler(
        [](const CTextClassLayoutMismatch& event, const CContext& active) {
            // Application code identifies the exact historical layout.
            if (!recognizes_historical_layout(event))
                return TextClassLayoutMismatchAction::REJECT;
            active.transitionCompatibility(CompatibilityMode::TRANSLATED);
            active.selectCompatibility(event.m_class, "v1");
            return TextClassLayoutMismatchAction::RECHECK;
        });
```

`recognizes_historical_layout` and `v1` in this illustration are supplied by
the application. The asset context must authorize the transition and the
profile must be available and valid. The handler may also return `ACCEPT` to
explicitly waive this layout comparison for an unshimmed class (not field
decoding), or `REJECT`. `RECHECK` requires the new effective layout to match;
a no-op or incorrect shim still fails. Accepted evidence is cached only for
that effective class layout in this document. A selected shim anywhere in a
class's inheritance chain requires exact supplied layout evidence, even in
permissive mode. Contradictory supplied evidence rejects before the mismatch
handler, and a callback that selects an incompatible shim cannot waive the
contradiction by returning `ACCEPT`. Missing supplementary evidence is not a
contradiction. `withClassLayoutMismatchPolicy(ALLOW_MISMATCH)` (with the scoped
`TextClassLayoutMismatchPolicy` enum) explicitly bypasses layout mismatch
events and comparisons of equality for unshimmed classes, but not description
construction, identity, coverage, syntax, authorization or field validation.
The default remains `REQUIRE_MATCH` without a handler. No new physical
revision is introduced.

The handler receives the active asset transaction. Select shims only for the
reported class, before binding that class's fields; do not change other
classes, reenter the reader, or retain event views. The core rechecks the
resolved identity after a callback. It cannot undo arbitrary external effects.
Context changes are published only after successful complete decoding and
validation. Unknown names still follow the existing host loader, on-demand
portable declarations and permissive recovery; this event does not yet
handle unresolved names, conflicts in portable runtime declaration
installation, or custom descriptors that cannot be described. Binary and
Wire mismatch handling are unchanged.

`CTextClassLayoutMismatch` is also a native `CEvent`. A trusted handler can
explicitly forward that borrowed event to any `CEventListener`, including a
CObject, with `listener.receiveEvent(event)`. The reader does not broadcast
it to objects or subscribe listeners implicitly. The handler still owns the
compatibility decision and access to the active transaction. Event delivery
alone never authorizes a mismatch. The evidence lifetime is unchanged.
Although `CEvent` is now a reflected `CObject`, this borrowed diagnostic
has a distinct inspection-only descriptor and cannot be serialized or
constructed by a document reader. Applications can define ordinary owned
event records with reflected fields for Text, Binary or Wire transport; the
receiver explicitly chooses whether and where to deliver them.

### Reflected Text schema envelope configuration

`<lo6rs/text_schema_configuration.hpp>` provides the ordinary reflected
`CTextSchemaConfiguration` record (declaration version 1). Its `revision`
selects the already implemented envelope revisions 1--6; `layoutPolicy`,
`declarationPolicy`, and `mismatchPolicy` select the independent reader
policies above. Decode the record strictly with an independently selected
bootstrap format, inspect/approve it in the host, and call `prepare()` to
obtain a separate envelope. `prepare(handler)` attaches an optional trusted
native callback; no executable handler, mode transition, class allowlist,
or asset context is persisted. An approved allow-mismatch setting still
requires successful normal payload decoding.

The declaration defaults to revision 1 with exact/eager/require-match
policies, matching the original envelope. Revisions 1--2 have no layout
inventory; reject supplementary coverage, allow-mismatch and a layout
handler there. On-demand declarations may be selected without layouts;
when layouts exist, on-demand requires supplementary coverage. Unknown
versions, invalid revisions/enum values and retained supplemental fields
are rejected rather than ignored during preparation. The prepared object
is unaffected by subsequent edits to the configuration. No existing
physical-profile record, envelope revision or default format is modified.

### Tagged optional Text metadata (revision 7)

`CTextRuntimeSchemaEnvelope::withOptionalSchemaSections()` selects revision 7,
including the mode-specific tree/graph/forest/direct-object magic. The fixed
physical grammar is the magic line followed by the following sections, in
order; each tag occupies its own exact LF-terminated line and is followed by
one existing indented frame (`|` opening and dedented `.` terminator):

| Tag | Content | Presence |
| --- | --- | --- |
| `schema` | Selected portable runtime declarations (revision 6 encoding) | Optional |
| `layouts` | Selected class layout evidence (revision 5 semantics) | Optional |
| `payload` | Mode-specific Text document body | Required |

By default the writer emits both metadata sections even when empty. A human editor may
remove an entire tag and its frame without editing byte counts. No unknown,
repeated, reordered or malformed leading section tags are accepted in a
complete read. The payload frame ends the record; the next record is not
consumed. Section presence is independent of reader policy. The factory
retains exact coverage and eager installation; select supplementary coverage
and on-demand declarations for editing workflows. Exact coverage still
requires evidence for each encountered class and its ancestors, even if the
layout section is omitted. Omitted portable definitions are not installed;
missing required decoding knowledge is resolved only through existing host
policies. Present incompatible layouts still require an authorized mismatch
resolution. The schema/layout inspection methods return empty declarations
or entries when the corresponding section is absent, without consuming the
next tag; inspection alone does not validate the rest of the record.

`CTextSchemaConfiguration` declaration version 1 also accepts revision 7;
its reflected fields and the bytes of revisions 1--6 are unchanged. No
revision is selected from input data; the host prepares the envelope first.

### Presence-aware metadata inspection

For all seven revisions, `inspectTreeMetadata`, `inspectGraphMetadata`,
`inspectForestMetadata` and `inspectObjectMetadata` return `CTextSchemaMetadata`.
Its optional `m_runtimeDeclarations` and `m_classLayouts` distinguish absent
sections from present empty ones. The earlier `read*Schema()` and
`readClassLayouts()` inspection methods retain their existing signatures and
empty-on-omission behavior. The new inspection consumes the entire prelude
through the mandatory payload tag in revision 7 and leaves the payload frame
untouched. It shares its parser with normal reads; unknown or out-of-order
tagged sections and aggregate prelude byte-budget violations reject. It
neither installs runtime declarations nor compares native definitions,
invokes compatibility handlers or validates the payload. A subsequent full
read starts at the document header, not the current payload position. An
inspection result describes supplied evidence, not verified compatibility.

### Explicit Text metadata emission

For revision 7, `withMetadataEmission(TextSchemaEmission::ALL)` (the default),
`DECLARATIONS_ONLY`, `LAYOUTS_ONLY`, or `NONE` selects the sections written.
The payload is always emitted; omitted metadata is not encoded or computed.
Declaration-only selection follows encountered class identities and ancestors
without describing their layouts. Layout-only and payload-only output do not
require portable declaration codecs. The application must supply all
indispensable knowledge when reading such a document. This is a writer policy
only: reader coverage, declaration consultation, mismatch callbacks and
reconstruction authorization are unchanged. An exact reader may reject a
document without required layout evidence. The new selection is a C++
prepared-envelope option; the existing reflected configuration declaration
version 1 continues to prepare the default `ALL` and retains its fields and
bytes. Earlier physical revisions reject this option.

### Version 2 reflected Text schema configuration

`CTextSchemaConfigurationV2` is a distinct ordinary reflected record with
version 2, an embedded `CTextSchemaConfiguration` (version 1) and a
`TextSchemaEmission` choice. Its `prepare(handler)` first validates the
embedded settings using their original contract, then applies emission for
revision 7. Earlier revisions support only `ALL`; unsupported versions,
invalid choices and supplemental fields reject. The original version 1
record, its property layout, and its prepared bytes are unchanged. Use a
separately selected bootstrap plan and explicit host approval. The record
never supplies executable callbacks, event routing or permissions.

### Independent IEEE floating bit-pattern bindings

`CStreamValueConfiguration::m_pFloatingBits` is an optional prepared value
binding. A reflected profile can select the same component with the
`floating.bits` slot (e.g. `lo6rs.integer.base64-le.v1` for a Text-compatible
quoted Base64 representation, or a local fixed-width big-endian definition).
It encodes the IEEE-754 binary32 or binary64 bit pattern as an **unsigned**
value of the corresponding storage width; this is not a numeric conversion.
A width-constraining component rejects patterns it cannot represent. The
semantic descriptor still validates the decoded value; this does not authorize
nonfinite or otherwise invalid values. A null binding retains the native
floating codec even when ordinary integer encoding changes. Fixed-width
components can widen a binary32 pattern without changing its meaning. No
implicit narrowing, quantization or change of packing order is performed.
The binding is checked for representation and boundary compatibility before
I/O, and sectioned Binary custom-component revision constraints still apply.
Configured Text with this binding cannot replay opaque native Text values.
The ordinary byte-stream session is used; it is not yet a shared bit cursor.

`CBitFloatingCodec<float>` and `CBitFloatingCodec<double>` in
`<lo6rs/stream/numeric.hpp>` are the corresponding fixed-bit building blocks
for memory and sequential stream cursors. A codec's significance order is
independent of the cursor's physical packing order. The 32/64-bit extent
allows unaligned reads, writes and skips; the caller explicitly aligns
before an ordinary byte codec. Failed reads leave the destination unchanged,
with terminal I/O errors as defined by the stream cursor. These exact
representations preserve signed zero, subnormals and raw nonfinite bit
patterns at the primitive layer; semantic type validation remains the
caller's responsibility. No reflected property or document operation yet
selects this bit-cursor codec automatically.

### Independent Boolean representations

`<lo6rs/stream/booleans.hpp>` supplies `CStreamBooleanCodec` and
`integer_boolean(codec, bytes, false_bits, true_bits)`. The latter maps false
and true to distinct unsigned integer patterns at semantic widths of 1, 2, 4
or 8 bytes. The child component determines the physical representation and
framing, including text tokens, fixed width, or variable width. A nonzero
false pattern is valid: no other pattern is implicitly interpreted as true.
Duplicate patterns, out-of-range patterns and missing child codecs reject;
physical narrowing is checked by the child codec. Invalid or truncated
input fails rather than coercing to a Boolean.

Use `CStreamValueConfiguration::m_pBooleans` for a direct configuration or a
profile-local `CPhysicalBooleanDefinition` with properties `integer`, `bytes`,
`falseBits` and `trueBits`, bound to the `boolean` slot. Preparation resolves
the integer dependency through the typed registry, snapshots the parameters,
and checks representation and boundary compatibility. Text cannot select a
binary-only component and consecutive Binary values cannot use unframed
separator-dependent decimal tokens. Custom Binary revision requirements still
apply. Configured Text with a custom Boolean binding cannot replay opaque
native Text values. Null binding leaves native defaults unchanged. Ordinary
integer and floating-point representations are independent. This is a
byte-stream value component, not shared bit-level property execution.

### Bit-framed reflected direct objects

A prepared Wire-grammar stream profile may opt into a shared bit cursor for
ordinary reflected direct-object operations. For example:

```cpp
using namespace lo6rs::serialization;
auto configuration = CStreamConfiguration::native(StreamGrammar::WIRE);
configuration.m_values.m_pIntegers =
    fixed_width_integer(2, StreamByteOrder::BIG_ENDIAN_ORDER);
configuration.m_bitObject = CStreamBitObjectConfiguration{
    CBitBooleanCodec(2, StreamValueBitOrder::MOST_SIGNIFICANT_FIRST, 1, 2),
    StreamBitOrder::MOST_SIGNIFICANT_FIRST,
    StreamPaddingBit::ZERO, StreamPaddingBit::ONE};
const CCompiledStreamFormat plan(configuration);
const auto bytes = plan.encodeObject(source);
std::istringstream input(bytes);
plan.readObjectStrict(input, bytes.size(), destination);
```

`source` and `destination` are objects with the same known reflected layout;
the illustrated two-octet integer codec must be suitable for their values.
Boolean scalar codecs use the configured fixed-bit patterns on a shared cursor.
All ordinary byte operations explicitly align to the next octet using the
chosen internal padding. Consecutive Boolean fields need no alignment between
them. Byte codecs retain their independent encoding choices. The prefix (by
default a varuint index, independently replaceable by `m_pLength`) stores the
meaningful bit count, including internal alignment but excluding final padding.
Packing order and final padding are independent. The complete direct-object
extent, prefix and payload, must fit the caller's byte budget.

Writing stages the body in one reflected traversal before publishing the
frame. Reading stages the bounded frame, checks final padding and uses the
existing reflected read transaction; invalid patterns, incorrect alignment,
truncation, unconsumed bits and extra bytes are rejected before registered
values are committed. Concatenated frames need no seeking. The ordinary
byte-stream bridge does not support seeking or putback. A custom codec cannot
borrow the active bit cursor through an independently framed stream.

This is an opt-in direct-object capability, not a new default Wire protocol.
The class and physical plan must be known before I/O. Mixed profiles reject
Text, a simultaneous byte Boolean binding, and graph/tree/forest operations;
unknown-field recovery is not supported by this positional representation.
Reflected profile declarations for the mixed-object choice, arbitrary
property-level bit selection, graph and nested plan integration remain future
work. Ordinary profiles and their serialized bytes are unchanged.

## Verification of the preceding stream-component checkpoint (`d33389a`)

The following two sections record historical implementation evidence, not the
latest regression result. See the [current status](status.md#verification-scope)
and [refactor ledger](development/understandability-progress.md) for current
qualification boundaries.

- TDD: the new component, custom section, and framing tests each failed to
  compile against the preceding implementation, then passed after the relevant
  API and behavior were added. No failing intermediate changes were committed.
- Clang 17 Debug: 14 targeted CTest suites passed, including configured Binary,
  component composition, codecs, graph/tree, custom format and unknown data
  regressions; 13/13 engine-free ALife acceptance suites passed (20.42 s).
- Clang AddressSanitizer + UndefinedBehaviorSanitizer with leak detection:
  standalone `stream_components.cpp` passed. GCC C++20 `-O1`, warnings enabled:
  the same test passed.
- Independently compiled the same cyclic graph fixture at the previous
  checkpoint (`4242fd7`) and the new source: 313-byte revision-1 dictionary
  documents were identical (SHA-256
  `d92536cf462fd926b5d68818e33546d2954cef891173f7269f458dd68506b7bc`).
  This is one compatibility witness, not an exhaustive byte-equivalence proof.
- Full regression, optional scripting adapters, performance and cross-platform
  qualification were not repeated; clang-format was not installed.

## Verification of generalized boundaries and collection components

- TDD: initial shared boundary/frame tests and later collection tests failed
  against the preceding implementation (missing APIs). Additional negative
  tests compiled and failed before independent index validation and the
  exactly-once framing-adapter checks were added. All pass now; no red commit.
- Focused Clang Debug regression: 15/15 suites, including the executable
  `stream_boundaries` documentation example and previous configured Binary,
  graph/tree, custom format, image and unknown-field tests. Tests cover all
  256 byte values in escaped framing, independent skipping of a removed field,
  nested marked collections, every truncated prefix of a nested collection,
  malformed markers, fixed-array/optional cardinality and read limits.
- Fresh engine-free ALife: 13/13 suites (23.73 s). Revision-1 dictionary
  Binary (8010 bytes) and a marked-collection/escaped-field profile (8234
  bytes) reconstruct the same reproductive world, weak aliases and level tree
  and match the packed control after another 40 generations (6546-byte initial
  packed checkpoint). No gameplay changes were introduced.
- Existing Text and Wire graph output is compared byte-for-byte in the focused
  component tests; existing packed Binary graph/tree compatibility remains
  covered. Configured Text rejects replacement collection framing until its
  discovery parser has migrated. No promotion of the new Binary to the
  legacy `format<CBinary>()` entry point.
- Full regression, optional engine configurations, other platforms and
  performance qualification remain outstanding; clang-format was unavailable.
- Focused Clang AddressSanitizer/UndefinedBehaviorSanitizer with leak
  detection: stream component tests passed. Independent compilation of the
  cyclic-graph golden fixture reproduced the preceding 313-byte revision-1
  Binary document byte-for-byte (SHA-256
  `d92536cf462fd926b5d68818e33546d2954cef891173f7269f458dd68506b7bc`).
  This is a compatibility witness, not exhaustive format qualification.
