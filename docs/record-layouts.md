# Ordered positional record layouts

Use `<lo6rs/stream/record_layout.hpp>` for records whose physical order,
lengths, markers and field encodings are specified by the application. Unlike
native document formats, this layout does not implicitly insert a class
dictionary, property names or collection lengths. It composes existing stream
codecs in a trusted C++-constructed layout, including ordinary native
structures that do not derive from `CObject`.

For a task-oriented path through nested values, contextual selection, metadata
and failure contracts, see [advanced programming workflows](advanced-workflows.md).

This is an opt-in structural layer, not a new default serialization mode.
Use the [reflected binding](#bind-an-ordered-layout-to-reflected-properties)
for direct `CObject` payloads. Use the [compiled document interfaces](named-serialization.md)
for class policy, graph identities and document reconstruction.

## Choose the right level of composition

| Need | Use | Where to learn more |
|---|---|---|
| Encode one scalar, length, or delimiter | Existing physical codec | [Component vocabulary](stream-formats.md#component-vocabulary) |
| Compose one value (for example optional or counted integers) | `CStreamRecordValue<T>` and `record_*` factories | [Value composition](#compose-representations-independently-of-storage) |
| Choose field order and bind native storage | `CStreamRecordLayout<Record>` | [Complete record example](#a-complete-record-example) |
| Bind ordered physical values to reflected properties | `CReflectedRecordLayout` | [Reflected property example](#bind-an-ordered-layout-to-reflected-properties) |
| Save native reflected objects, graphs, or runtime classes | Compiled document format | [Document operations](serialization.md#choose-a-document-operation) |
| Store a portable physical component configuration | Reflected physical profile | [Physical profile guide](physical-profile-guide.md) |

A value representation describes *how* one value is encoded; a layout describes
*where* values occur and *which storage* they use. A compiled document adds
object identity, schema and reconstruction policy. These layers share codecs;
none of the typed record operations automatically adds a document envelope.

**Suggested reading order:** start with the [complete native record](#a-complete-record-example),
then [value composition](#compose-representations-independently-of-storage) and
[derived metadata](#physical-only-metadata-derived-lengths-and-counts). For CObjects,
continue with [reflected property binding](#bind-an-ordered-layout-to-reflected-properties).
Read [recursive definitions](#declare-a-recursive-record-grammar-once) and
[owning properties](#bind-recursively-owned-reflected-objects) only when your
format requires them.

For collections with independently encoded names, presence flags and owning
slots, see the [named record slots guide](named-record-slots.md).

For bounded reversible byte transforms, optional DEFLATE, planar/stride
rearrangement, inclusive length framing, computed digest fields and checked
indexed byte regions, see [byte transforms and computed framing](byte-transforms.md).
These are opt-in physical components that compose with `record_framed()`.

## A complete record example

This format contains a marker, byte extent, raw payload, signed coordinate,
count and optional integers. The count is not encoded a second time. Each
element's presence representation is independent of its integer encoding.
The example specifies the bytes independently of the layout and checks
concatenation, truncation, inconsistent counts and snapshot lifetime.

<!-- lo6rs-example: ordered_record_layout -->

```cpp
#include <lo6rs/stream/record_layout.hpp>
#include <lo6rs/metadata_contract.hpp>
#include <cassert>
#include <cstdint>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

using namespace lo6rs::serialization;

struct CRecord {
    std::uint32_t m_size{};
    std::string m_payload;
    std::int16_t m_coordinate{};
    std::uint8_t m_count{};
    std::vector<std::optional<std::uint16_t>> m_values;
    bool operator==(const CRecord&) const = default;
};

int main() {
    CStreamRecordLayout<CRecord> layout;
    auto integers_ptr = little_endian_integer();
    auto presence = record_boolean(integer_boolean(integers_ptr, 1, 0, 1));
    auto element = record_optional(record_integer<std::uint16_t>(integers_ptr), presence);
    layout.constant("marker", std::uint8_t{0x42}, integers_ptr)
        .integer("size", &CRecord::m_size, integers_ptr)
        .bytes("payload", &CRecord::m_payload,
               [](const CRecord& record) { return std::size_t(record.m_size); })
        .integer("coordinate", &CRecord::m_coordinate, integers_ptr)
        .integer("count", &CRecord::m_count, integers_ptr)
        .collection("values", &CRecord::m_values,
                    [](const CRecord& record) { return std::size_t(record.m_count); }, element);

    const CRecord record{3, "abc", -9, 2, {std::uint16_t{0x1234}, std::nullopt}};
    const unsigned char bytes[] = {0x42, 3, 0, 0, 0, 'a', 'b', 'c',
                                   0xf7, 0xff, 2, 1, 0x34, 0x12, 0};
    const std::string golden(reinterpret_cast<const char*>(bytes), sizeof(bytes));
    auto prepared_ptr = layout.prepare();
    assert(prepared_ptr->encode(record) == golden);
    assert(prepared_ptr->decode(golden) == record);
    std::istringstream adjacent(golden + golden + "!");
    assert(prepared_ptr->readPrefix(adjacent) == record);
    assert(prepared_ptr->readPrefix(adjacent) == record);
    assert(adjacent.get() == '!');

    // Editing the builder does not change an existing prepared plan.
    layout.constant("extra", std::uint8_t{0x55}, integers_ptr);
    assert(prepared_ptr->encode(record) == golden);
    assert(layout.encode(record) == golden + '\x55');

    auto rejects = [](auto action) {
        bool rejected = false;
        try {
            action();
        } catch (const CLegacyException&) {
            rejected = true;
        }
        assert(rejected);
    };
    rejects([&] { (void)prepared_ptr->decode(golden.substr(0, golden.size() - 1)); });
    rejects([&] { (void)prepared_ptr->decode(golden + "!"); });
    auto inconsistent = record;
    inconsistent.m_values.pop_back();
    rejects([&] { (void)prepared_ptr->encode(inconsistent); });
    CSerializationOptions limits;
    limits.limits().m_maxDepth = 0;
    rejects([&] { (void)prepared_ptr->decode(golden, limits); });
}
```

## Compose representations independently of storage

| Interface | Responsibility |
|---|---|
| `CStreamRecordValue<T>` | Paired trusted read/write operations for a value without a record-member binding |
| `CStreamRecordLayout<Record>` | Ordered fields, native accessors, validation and dependencies on preceding fields |
| `prepare()` | Copy the current layout into a const snapshot |
| `asValue()` | Snapshot a layout as a nested value representation |

`<lo6rs/stream/record_values.hpp>` exposes the reusable byte-oriented values
without the record builder. The stream-components umbrella includes the layout.
Use `value(name, accessor, representation)` to bind any compatible value.
An accessor returns mutable storage on read and the same type by const
reference or value on write.

| Value operation | Behavior |
|---|---|
| `record_integer<T>(codec)` | Integral value using a consecutive integer codec |
| `record_boolean(codec)` | Boolean with independent physical patterns |
| `record_string<String>(codec)` | Independent self-delimiting string codec |
| `record_bytes<String>(size)` | Raw bytes with a fixed extent |
| `record_optional(element, presence)` | Optional value with independently selected Boolean encoding |
| `record_sequence<Container>(count, element)` | Fixed-count sequence, no implicit count prefix |
| `record_extent_sequence<Container>(extent, element, minimum, maximum)` | Count-free sequence occupying an exact byte extent |
| `record_sequence<Container>(collection_codec, element)` | Existing counted or marker-delimited collection representation |
| `child.asValue()` | Nested record with snapshotted field order |

### Mixed byte-string and scalar conventions

Different fields of the same semantic type may independently choose physical
representations. For a neutral record with `std::string m_plain, m_label;`
and `bool m_enabled;`, for example:

```cpp
CStreamRecordLayout<Record> layout;
layout.constant("signature", std::uint32_t{0x42004100}, little_endian_integer())
    .string("plain", &Record::m_plain, length_prefixed_string(little_endian_index32()))
    .string("label", &Record::m_label,
            length_prefixed_terminated_string(little_endian_index32()))
    .value("enabled", &Record::m_enabled,
           record_boolean(integer_boolean(little_endian_integer(), 1, 0, 0xff)));
```

The signature bytes are `00 41 00 42`; equal `abc` strings are encoded as
`03 00 00 00 61 62 63` and `03 00 00 00 61 62 63 00` respectively.
The Boolean uses exactly `00` or `FF`. No signature or terminator is stored
as an extra semantic property. The same string value codec can be passed to
`CReflectedRecordLayout::value()` for an eligible direct property selected by
an exclusive class profile. `tests/mixed_record_strings.cpp` demonstrates a
public `CStreamRecordValue` composition mapping an enum with an 8-bit underlying
type to a 16-bit wire ordinal with an application-defined valid domain. This
is not an automatically inferred portable schema description. The ordinary
native defaults and graph/class discriminator contracts remain unchanged.

Compose these operations for a sequence of optional integers, a single optional
record, a sequence of nonnullable records, or a sequence of sequences. The
layout's `collection(name, accessor, count, element)` obtains the count from
preceding fields. Alternatively pass an existing `CStreamCollectionCodec`,
for example `counted_collection(varuint_index())` or `marked_collection`,
when the collection encodes its own count or item boundaries. A count expression returning `std::size_t(record.m_count) + 1`
is legitimate if the wire count omits an implicit final slot; that convention
belongs to the application. The original `nullableRecords` convenience method
composes `collection` with `record_optional(child.asValue(), record_boolean(codec))`.
It snapshots the child when the field is added.

For a sequence with a known byte extent but no item count, use
`record_extent_sequence`. The extent is supplied by the application or a
preceding typed local, not emitted again by this codec. For example, a field
containing four bytes of little-endian 16-bit words can use:

```cpp
const auto word = record_integer<std::uint16_t>(little_endian_integer());
const auto words = record_extent_sequence<std::vector<std::uint16_t>>(
    4, word, 1, 3);
```

This representation is also usable with variable-size elements. The reader
consumes the exact extent, leaving the next field untouched, and rejects a
partial final element. The writer must produce exactly that extent; neither
padding nor truncation is implicit. The optional minimum and maximum item
counts default to zero and the largest representable `std::size_t`; the
operation's collection limit further restricts the maximum. Every repeated
element must consume and emit at least one byte. Zero-byte extents are
permitted for empty collections if the minimum permits them. Unlike an
operation byte budget, the supplied extent is an actual physical boundary.
No stable Binary schema description is inferred by this initial codec.
For a count-free named block, see the
[ordered line grammar](ordered-line-grammar.md#count-free-bounded-block-collections-experimental).


The methods `integer` and `string` bind the corresponding value components.
`constant` emits and verifies an integral marker without semantic storage;
`check` runs a predicate without consuming bytes. `bytes` obtains a raw extent
from earlier fields. A zero count or extent still requires empty storage on write.

Ordinary `std::string` and `std::vector`, LO6RS `memory::String` and
`memory::Vector`, and PMR strings/vectors can be used with compatible value
representations. String assignment retains the destination allocator. Sequence
reads construct allocator-aware elements directly in the private container
when it supplies an ordinary reference; proxy storage such as `vector<bool>`
uses a temporary. Layout field storage and snapshot control blocks use the
LO6RS allocation provider. `std::function` captures, existing string codec
temporaries and staged `std::string` output do not promise to use that provider.
Record construction and optional-contained values follow native allocation contracts.

## Physical-only metadata: derived lengths and counts

Sometimes a length, count or discriminator is part of the representation but
not part of the semantic record. Do not add a redundant member solely to hold
it. A `CStreamRecordLocal<T>` is a typed identity for temporary metadata.
`local(name, key, codec, derive)` reads that value into private record-local
storage; on write it calculates the value from the source record and encodes
it using the same representation. `valueFrom(name, accessor, key, factory)`
then binds a field to a representation selected by the earlier local.
Use `valueFrom(name, accessor, std::tuple{key1, key2}, factory)` when a
representation depends on multiple values; the factory receives the typed
locals in tuple order. All keys must already be declared in this layout.
`valueAsLocal(name, accessor, key, codec)` encodes an ordinary semantic field
once and copies its read or write value into the same private local storage.
The reflected counterparts omit the native accessor and use a programmatic
property name.

For example, a two-byte big-endian length followed by exactly that many raw
payload bytes needs only a string in the native object. There is no second
length prefix. The range check is explicit, before narrowing the length.

<!-- lo6rs-example: record_local_metadata -->

```cpp
#include <lo6rs/stream/record_layout.hpp>
#include <lo6rs/stream/numeric.hpp>
#include <lo6rs/metadata_contract.hpp>
#include <cassert>
#include <cstdint>
#include <limits>
#include <sstream>
#include <string>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

using namespace lo6rs::serialization;

struct CPayload {
    std::string m_data;
};

int main() {
    CStreamRecordLocal<std::uint16_t> length;
    auto integer = record_integer<std::uint16_t>(fixed_width_integer(2, StreamByteOrder::BIG_ENDIAN_ORDER));
    auto derive = [](const CPayload& record) {
        if (record.m_data.size() > std::numeric_limits<std::uint16_t>::max())
            throw CError("payload length does not fit");
        return static_cast<std::uint16_t>(record.m_data.size());
    };
    auto raw = [](std::uint16_t size) { return record_bytes<>(size); };
    CStreamRecordLayout<CPayload> layout;
    auto rejects = [](auto action) {
        bool rejected = false;
        try {
            action();
        } catch (const CLegacyException&) {
            rejected = true;
        }
        assert(rejected);
    };
    rejects([&] { layout.valueFrom("data", &CPayload::m_data, length, raw); });
    layout.local("length", length, integer, derive)
        .valueFrom("data", &CPayload::m_data, length, raw);
    rejects([&] { layout.local("duplicate", length, integer, derive); });

    auto prepared_ptr = layout.prepare();
    const std::string golden{"\x00\x03" "abc", 5};
    assert(prepared_ptr->encode({"abc"}) == golden);
    assert(prepared_ptr->decode(golden).m_data == "abc");
    assert(prepared_ptr->encode({""}) == std::string(2, '\0'));
    std::istringstream adjacent(golden + std::string(2, '\0') + "!");
    assert(prepared_ptr->readPrefix(adjacent).m_data == "abc");
    assert(prepared_ptr->readPrefix(adjacent).m_data.empty());
    assert(adjacent.get() == '!');
    rejects([&] { (void)prepared_ptr->decode(golden.substr(0, 4)); });
    rejects([&] { (void)prepared_ptr->decode(golden + "!"); });
    rejects([&] { (void)prepared_ptr->encode({std::string(65536, 'x')}); });
    CSerializationOptions limits;
    limits.limits().m_maxBlobBytes = 2;
    rejects([&] { (void)prepared_ptr->decode(golden, limits); });
    rejects([&] { (void)prepared_ptr->encode({"abc"}, limits); });
}
```

A count works the same way: the factory returns `record_sequence<Container>(count,
element)` instead of `record_bytes<>(size)`. A discriminator can choose between
compatible value representations. Local keys are copied by identity, not by
name or type; two separately constructed keys of the same type are distinct.
Names describe diagnostic fields, not a portable identifier namespace.

A local must be declared before its consumer and may be declared only once in
one layout. Missing, forward, duplicate and moved-from keys are rejected during
layout construction. The same key can be used in multiple independent layouts.
Each root or nested record invocation creates its own private local frame; no
values are retained by the key or prepared layout between operations. The
frame and its value/control-block allocations use the LO6RS allocator provider;
a stored value's internal allocations follow that value's own contract.

The derivation callback receives the complete source record on write, and must
return exactly the local's type. The read side decodes the physical local,
without invoking the derivation callback. Use a lossless representation for
metadata needed by a dependent field. Factories receive only the previously
available typed local (by const reference); they must return a compatible
`CStreamRecordValue<T>` and may reject unsupported values. Check arithmetic
and narrowing explicitly, and do not retain references to local storage.

Choose storage according to what must survive reconstruction:

| Physical field | Binding |
|---|---|
| Value is part of the semantic record | `value()` / `integer()` / `string()` and related native accessors |
| Required invariant marker | `constant()` |
| Length, count or choice that can be recomputed | `local()` followed by `valueFrom()` |
| Semantic field also needed as a later dependency | `valueAsLocal()` followed by `valueFrom()` |
| Original representation must be preserved independently | Stored metadata member with validation; general preserved-evidence support is pending |

For example, a discriminator may select a one-byte or two-byte integer. If
both widths represent the same number, a derived writer can choose the shorter
one. That is semantic round-trip fidelity, not preservation of the original
width. Select a retained representation instead when byte equality matters.

The single-key overload remains supported. Multiple local dependencies are
explicit and typed; no arbitrary callback capture analysis, automatic expression
inversion, original-byte evidence retention, or serialized native callbacks
are implied. If an original physical count must survive editing independently
of the value, use a stored field and explicit validation. Portable expression
and dependency declarations remain future integration work. Reflected bindings
use the same local mechanism below. Read-side dependency factories must check
untrusted values and arithmetic before selecting a codec; complete semantic
validation still runs before publication.

## Validation and execution contract

- The mutable builder must not be edited concurrently with execution. Use
  `prepare()` to publish a const snapshot. Child layouts are copied before
  binding. This freezes the field plan, not external state referenced by
  trusted callbacks or custom codec objects.
- Accessors, predicates and count/extent expressions must depend only on earlier
  decoded values when controlling subsequent operations. Check arithmetic before
  returning `std::size_t`. Arbitrary C++ expressions are not analyzed for
  dependencies. Callbacks must not retain operation or record references.
- `decode` requires exactly one record and uses the supplied buffer size as
  its byte budget. `readPrefix` consumes one record from a consecutive,
  potentially nonseekable stream using `m_maxGraphBytes` as its limit. Neither
  publishes partial storage; failed prefix reads may consume bytes. Zero-byte
  records are valid and do not advance the stream; repeated reads need an
  independent count or progress check.
- `encode` stages one bounded output at the outer publication boundary. Nested
  records and consecutive composed values execute synchronously against the
  same stream. Explicitly framed or transforming values can stage separately
  bounded payloads; they do not create independent object identity scopes. Failure returns no partial encoded result.
  Dependent raw extents are rejected before resize if they exceed remaining
  physical capacity. The actual extent of a nonseekable input may be smaller
  than the configured limit; truncation still fails.
- `m_maxGraphBytes` limits total physical bytes per operation, `m_maxBlobBytes`
  individual raw payloads, and `m_maxString` decoded strings. Independent string
  codecs receive the remaining physical budget at entry and retain their own
  temporary allocation contracts. These are not aggregate heap or work budgets.
  `m_maxCollection` limits each sequence; a present optional requires a nonzero
  allowance. `m_maxDepth` counts record nesting, including the root; fixed
  optional and sequence wrappers do not independently consume record depth.
- Independently consecutive codec bindings reject codecs requiring grammar
  separators, string pools or external section services. `record_scalar<T,F>()`
  can instead use a native Text scalar when the explicitly selected enclosing
  layout supplies its separators. Custom executable values may supply trusted
  paired callbacks using the synchronous operation types in `stream_detail`. This is an
  experimental extension seam, not a portable declaration or a sandbox. Such
  code must honor limits and avoid external side effects if atomicity is required.

## Scope and next integration steps

The native typed layout operates on explicitly bound storage; it does not
automatically enumerate reflected properties or infer an executable layout from
a runtime class. For CObjects, use the [reflected adapter](#bind-an-ordered-layout-to-reflected-properties),
which has explicit value, inline and qualified owning bindings, rather than
native accessors that bypass managed setters or transactions. Existing default
format contracts remain unchanged.

Initial typed local values and derived physical metadata are available above
and through the reflected adapter. Explicit nested reflected bodies, recursive
shared ownership and external schema selection are described below. Supported opt-in embedded document selection is
covered in [named modes](named-serialization.md); it is not arbitrary document
integration. Bounded mixed bit/byte execution is available through [stream
components](stream-formats.md#stream-backed-mixed-bit-and-byte-execution).
Portable structural declarations require stable explicit storage/dependency
identifiers instead of serializing arbitrary lambdas. Generalized conditional
choices, structural graph references and additional external knowledge
services remain open.
No actual historical asset format is claimed to be fully implemented.

The `lo6rs_stream_record_layout_tests` suite covers the original golden bytes,
every truncated prefix, malformed markers/Booleans, dependent counts and
lengths, nonseekable input, snapshots, shared budgets, root/child depth,
composed values, existing count/marker boundaries, allocator-aware storage,
zero-length cases and derived local metadata, including invalid dependencies,
overflow and repeated/nested record isolation. The complete examples are compiled
as `lo6rs_doc_ordered_record_layout` and `lo6rs_doc_record_local_metadata`.

## Bind an ordered layout to reflected properties

Use `<lo6rs/serialization/record_layout.hpp>` when the storage is an actual
`CObject` rather than an ordinary native record. For a native class, start with
`CReflectedRecordLayout::forClass<MyClass>()`; if the descriptor is obtained at
runtime, use `CReflectedRecordLayout(cls)`. Both select properties by their
**programmatic** names, independent of member
address, human label or declaration order. Supported storage includes arithmetic
and enum scalars, ordinary and allocator-aware strings, `CByteBuffer`, and
sequences and optionals composed recursively from these value-only types
(excluding `std::vector<bool>`, which has no ordinary sequence descriptor).
Explicit exact-class [inline object bodies and vectors](#embed-a-reflected-class-body-inside-another-layout) and [owning native fields](#bind-recursively-owned-reflected-objects) use dedicated bindings. A runtime-defined property uses the same value-only binding as a native property. The
semantic descriptor must expose the corresponding collection or optional
structure; an opaque descriptor with identical native storage is not enough.
The semantic `CType` still validates the
value; the physical `CStreamRecordValue<T>` only describes its representation.

Every property of the authoritative native definition must be bound exactly
once for the native constructor. A constant marker is additional physical data, not a semantic
property. Missing, duplicate, incompatible or unsupported property bindings
are rejected. The layout retains context-local class definitions and verifies
exact class identity. `prepare()` snapshots the field list. Trusted callback
captures still require stable application state.

### Layout construction and execution at a glance

The public declaration in `serialization/record_layout.hpp` is arranged by
these tasks; the implementation follows the declaration and private state.

| Task | Operations |
|---|---|
| Start with a native class | `forClass<T>()` or the class-descriptor constructor |
| Start with an explicitly selected effective definition | `forContextualClass<T>(context)` or `forContextualClass(cls, context)` |
| Choose the outer grammar | `sequenceFields<F>()`, `textDelimitedFields()`, `textListBody()`; omit framing for consecutive byte fields |
| Bind physical fields in order | `value()`, `arrayElement()`, `inlineObject()`, `inlineObjects()`, `inlineList()`; explicit Text envelope variants when needed |
| Construct owned tree children | `sharedObject()`, `sharedObjects()`, `namedSharedObjects()`; use the corresponding owning codecs, not inline value codecs |
| Declare dependencies and validate | `local()`, `valueAsLocal()`, `valueFrom()`, `checkValues()`, `constant()` |
| Freeze a reusable layout | `prepare()` (an owning immutable snapshot, independent of future builder changes) |
| Reuse a body in another layout | `asValue<T>()`, `asTextValue<T>()`, `asUniqueValue()`, `asSharedValue<T>()` |
| Execute or select it | `encodeObject()` / `readObject()` directly, or `registry.registerClassLayout(mode, layout)` for a named mode |

For native checked field codecs and properties, `tryEncodeObject(object, context)`
stages the bytes and returns a `CResult<std::string>`. Class mismatch,
incomplete bindings, metadata coverage, budget and checked validation failures
are propagated as errors, with no partially encoded body returned. The
`encodeObject` compatibility entry point delegates to this path. Custom
legacy callbacks and nested owning or inline bodies not yet migrated can still
use their original exception contract.

You need only the operations for your chosen storage and grammar. An ordinary
fixed byte record does not require Text envelopes, supplementary metadata,
recursive factories or document-level dispatch. The builder may execute directly
with the same validation; preparation is useful for reusing a completed layout
or handing it to another component. Neither constructor inspects instance values
or chooses a fallback representation.

This example defines a reflected coordinate class with a class-provided default
Wire representation, then uses an independent application registry to change
that representation without changing the class or its semantic types. The
physical example is intentionally not the legacy built-in point format.

<!-- lo6rs-example: reflected_record_layout -->

```cpp
#include <lo6rs/serialization/modes.hpp>
#include <cassert>
#include <cstdint>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

using namespace lo6rs;
using namespace lo6rs::serialization;

struct CCoordinatePair : CObject {
    std::int32_t m_x = 0, m_y = 0;
    LO6RS_DECLARE_CLASS(CCoordinatePair, CObject);
    CSerializationRegistry::Plan selectSerialization(
        unsigned int mode, const CSerializationRegistry& registry,
        CSerializationRegistry::Plan plan_ptr) const override;
};
LO6RS_BEGIN_CLASS(CCoordinatePair, "Coordinate pair")
LO6RS_PROPERTY(m_x, "X", integer_type<std::int32_t>(-100, 100));
LO6RS_PROPERTY(m_y, "Y", integer_type<std::int32_t>(-100, 100));
LO6RS_END_CLASS()

auto coordinate_codec() {
    return record_integer<std::int32_t>(
        fixed_width_integer(2, StreamByteOrder::BIG_ENDIAN_ORDER));
}

CSerializationRegistry::Plan CCoordinatePair::selectSerialization(
    unsigned int mode, const CSerializationRegistry& registry,
    CSerializationRegistry::Plan plan_ptr) const {
    if (mode == DefaultSerializationTypes::WIRE &&
        &GetClassInfo() == &GetStaticClassInfo()) {
        CReflectedRecordLayout layout(GetStaticClassInfo());
        layout.value("m_x", coordinate_codec()).value("m_y", coordinate_codec());
        return std::make_shared<const CPreparedSerializationPlan>(layout);
    }
    return CObject::selectSerialization(mode, registry, std::move(plan_ptr));
}

int main() {
    CCoordinatePair source, destination;
    source.m_x = -4;
    source.m_y = 9;
    constexpr auto mode = DefaultSerializationTypes::WIRE;
    CSerializationRegistry standard, application;
    const std::string original("\xff\xfc\x00\x09", 4);
    assert(source.serialize(mode, standard) == original);

    auto alternate = CReflectedRecordLayout::forClass<CCoordinatePair>();
    alternate.value("m_y", coordinate_codec()).value("m_x", coordinate_codec());
    application.registerClassLayout(mode, alternate);
    const auto bytes = source.serialize(mode, application);
    assert(bytes == std::string("\x00\x09\xff\xfc", 4));
    assert(source.serialize(mode, standard) == original);
    std::istringstream input(bytes + "!");
    destination.deserialize(input, bytes.size(), mode, application);
    assert(destination.m_x == -4 && destination.m_y == 9 && input.get() == '!');

    // 101 fits the physical integer codec but violates the semantic property.
    std::istringstream invalid(std::string("\x00\x09\x00\x65", 4));
    bool rejected_bool = false;
    try {
        destination.deserialize(invalid, 4, mode, application);
    } catch (const std::exception&) {
        rejected_bool = true;
    }
    assert(rejected_bool && destination.m_x == -4 && destination.m_y == 9);

    // Explicitly bypass the class's custom default using the ordinary mode.
    application.replaceOrdinaryClassMode(mode, CCoordinatePair::GetStaticClassInfo());
    assert(source.serialize(mode, application) == default_stream_wire().encodeObject(source));
}
```

The class's exact-identity guard avoids imposing its two-field layout on a
subclass that may introduce additional properties. The application registry
also matches exact identities. See [named serialization](named-serialization.md)
for precedence, replacement and lifetime rules.

Read a reflected record with a known byte extent. All decoded property values
and the extent are validated before invoking setters. Publication uses
`CProperty::assign` and the existing `CPropertySnapshot` restore contract;
failed assignments restore registered values. Unregistered callback side
effects and input position are not rolled back. A native fixed body rejects
retained generic data and dynamic properties it cannot represent, selected
compatibility profiles, borrowed document traversal services and unqualified
ownership-bearing properties rather than dropping them silently. Explicit
inline object bodies, value lists and direct shared-owning trees are supported
below. Dynamic properties require an explicit qualified suffix or supplementary
carrier; a fixed primary body alone cannot preserve them. Structural graph
references, resource indices, associative containers and variants are not yet
supported by the ordinary value binding. Value-only fixed
arrays support whole and interleaved element bindings as described below.
Portable layout declarations and broader Binary/Wire nested selection remain
separate work. Native Text documents can opt into [nested class selection](named-serialization.md#opt-in-nested-text-document-bodies).
A compiled structural plan reports `directOnly()` and rejects unsupported
configuration, graph/tree/forest or permissive recovery operations before I/O.


## Direct structural layouts for selected class shims (experimental)

`CReflectedRecordLayout::forContextualClass(cls, context)` (or the
two-argument constructor) binds an exact, explicitly selected
contextual class description instead of the native property list. The effective
names and inherited fields come from the shared `detail::fields` resolver used
by named serialization. In this overload, use **effective serialized field
names**, including the human names of unshimmed inherited fields, not native
programmatic identifiers. The physical order remains under application control.
For example, if the selected profile exposes `Width` and `Height`:

```cpp
auto layout = CReflectedRecordLayout::forContextualClass<Asset>(game_context);
auto scalar = record_integer<int>(fixed_width_integer(2, StreamByteOrder::BIG_ENDIAN_ORDER));
layout.value("Height", scalar).value("Width", scalar);
auto plan_ptr = layout.prepare();
auto bytes = plan_ptr->encodeObject(source, game_context);
std::istringstream input(bytes);
plan_ptr->readObject(input, bytes.size(), destination, game_context);
```

This fragment assumes the application has registered `Asset`, selected its
profile in `game_context`, and has exact-class `source` and `destination`
instances. `tests/contextual_record_layout.cpp` is a complete compiled consumer
example with independent game contexts, inherited profiles, constraints and
failure cases.

- Preparation requires at least one selected profile in the class hierarchy.
  The layout retains a frozen snapshot of asset profile definitions (or
  permanent registered profiles). It requires the same selected definition
  identities at execution. Independently installed lookalike definitions are
  not interchangeable. Preparing inside an active asset read is unsupported.
- Every applicable direct property must be bound exactly once (or completely
  split into array elements). Names outside the selected description, duplicate
  mappings, synthetic adapters, and managed setters are rejected. Native
  omitted fields are untouched on success and failure. Typed dependency and
  complete-record validation callbacks use the same contextual field names.
- Reads require the exact supplied extent. Wrong context and malformed fields
  reject before publication; if a read-start callback changes a selected
  definition, the mismatch rejects and the staged change is rolled back.
  Positional formats without schema evidence cannot detect two byte-identical
  interpretations; the application is responsible for selecting the context.
- Standalone direct value records and qualified native shared-owning tree
  bindings are supported. Arbitrary embedded compound replacement, synthetic
  or translated mappings, Text structural envelopes,
  supplementary carriers, automatic nested selection and dictionary evidence
  remain unsupported. `binaryDescription()` intentionally returns no exact
  description for this contextual API until schema integration is qualified.
  No default serializer or editor behavior changes.

## Fixed-array elements and transforming frames

A single native property need not occupy a single consecutive extent. For a
value-only `std::array<T, N>` with an exact `array_type<T, N>` semantic
shape, use `value(name, record_array<N>(element))` for an unprefixed
consecutive array, or `arrayElement<T, N>(name, index, element)` for each
individual element in physical order. `arrayElementFrom<T, N>(name, index,
std::tuple{keys...}, factory)` uses earlier typed locals to select the element
codec. The resulting complete property is validated and assigned once, not
edited element-by-element in the published object. Whole-property and split
bindings cannot overlap. Missing or repeated indices, incompatible storage,
invalid indices, and collection/byte limits reject. Prepared plans retain their
own binding inventory. An element type with ownership/reference semantics is
not made eligible by wrapping it in an array.

For example, a reflected class has `std::uint16_t m_rows` and two
`std::array<std::string, 3>` properties `m_payloads` and `m_indices`.
The following declaration emits a row count, three lengths, then alternating
payloads and indices. Empty payloads have empty indices; otherwise the index
byte count is the row count. No temporary native record or game-specific
codec is necessary. `CChannels` registers the fields using ordinary public
reflection macros and `array_type<std::string, 3>(string_type())`.

```cpp
CReflectedRecordLayout layout(CChannels::GetStaticClassInfo());
auto integer_ptr = little_endian_integer();
CStreamRecordLocal<std::uint16_t> rows;
std::array<CStreamRecordLocal<std::uint8_t>, 3> lengths;
layout.valueAsLocal("m_rows", rows, record_integer<std::uint16_t>(integer_ptr));
for (std::size_t i = 0; i < lengths.size(); ++i) {
    layout.local("length-" + std::to_string(i), lengths[i],
                 record_integer<std::uint8_t>(integer_ptr),
                 [i](const CReflectedRecordLayout::CValues& values) -> std::uint8_t {
                     const auto size = values.get<std::array<std::string, 3>>("m_payloads")[i].size();
                     if (size > 8)
                         throw CError("payload length exceeds format limit");
                     return static_cast<std::uint8_t>(size);
                 });
}
for (std::size_t i = 0; i < lengths.size(); ++i) {
    layout.arrayElementFrom<std::string, 3>(
        "m_payloads", i, std::tuple{lengths[i]},
        [](const std::uint8_t& length) { return record_bytes<>(length); });
    layout.arrayElementFrom<std::string, 3>(
        "m_indices", i, std::tuple{lengths[i], rows},
        [](const std::uint8_t& length, const std::uint16_t& row_count) {
            if (length > 8 || row_count < 1 || row_count > 8)
                throw CError("invalid dependent extent");
            return record_bytes<>(length ? std::size_t(row_count) : 0);
        });
}
auto plan_ptr = layout.prepare();
```

The complete executable regression is
[`tests/reflected_array_layout.cpp`](../tests/reflected_array_layout.cpp),
including byte-exact expectations, invalid bindings, invalid values, failure
atomicity and managed setters. No additional field names or counts are inserted
by the structural machinery. Stable fixed-array and element descriptions include
physical order; instance-dependent factories do not yet provide an automatic
stable Binary schema description.

`record_framed(inner, frame_ptr, maximum_decoded_bytes)` composes any typed
record value with an existing independently bounded `CStreamFieldCodec`.
For example, `record_framed(record_array<2>(word),
base64_field(quoted_field()), 4)` wraps two 16-bit words in a quoted Base64
payload. The outer record retains its physical byte budget; the decoded
payload is separately bounded by the explicit maximum and the context limit,
and must be consumed in full. A frame must support independent skipping and
honor the existing exactly-once continuation and staging-budget contracts.
No new framing grammar or compression dependency is implicit. Consumer-defined
transforming frames may use this same adapter, subject to their own decoded
allocation limits. Re-encoding is not a promise of preserving an original
compressed extent. Retained original representations, codec-specific
fidelity, contextual structural layouts, and portable transform descriptions
remain separate work. The adapter conservatively reports no automatic stable
Binary schema evidence for arbitrary frame callbacks.

## Object metadata preservation

A layout is a physical contract, not permission to discard information. Fixed
field bindings alone do not include an open-ended property section. Compact
Binary/Wire bodies and application-defined fixed layouts without a metadata
component reject a decorated object even when all declared properties fit their
codecs. Default compact Text geometry bodies now compose an optional extension
that can retain tagged dynamic properties. A read into an existing object with
unsupported metadata rejects before replacing that object.

Use `<lo6rs/serialization/metadata_coverage.hpp>` for the object-body
capability vocabulary. `CReflectedRecordLayout::metadataCoverage()` and
`CPreparedSerializationPlan::metadataCoverage(context)` describe the actual
selected body, independent of the named mode ID. The latter delegates to the
prepared structural, Text/Wire or Binary plan. For example:

```cpp
const auto plan_ptr = registry.select(color, DefaultSerializationTypes::WIRE);
const auto coverage = plan_ptr->metadataCoverage();
if (coverage.m_dynamicProperties == DynamicPropertyCoverage::NONE &&
    !color.dynamicProperties().empty()) {
    // This requested representation cannot preserve this object's state.
    // The writer will reject it; do not silently choose another format.
}
```

| Coverage | Meaning |
|---|---|
| `DynamicPropertyCoverage::NONE` | No dynamic property section; fixed bodies and legacy component descriptors reject additional entries. |
| `DynamicPropertyCoverage::TAGGED_VOCABULARY` | Ordinary reflected traversal or an explicitly composed dynamic extension emits names, tags and values. Both participants need the corresponding registered type vocabulary. Actual codec ranges, reference semantics and limits still apply. |
| `RetainedDataCoverage::NONE` | No qualified replay mechanism for retained generic data. Fixed bodies reject even an attached generic metadata record with no field payloads. |
| `RetainedDataCoverage::COMPATIBLE_PROVENANCE` | A replay mechanism is available, subject to matching source grammar, schema, context, document identities and other existing recovery checks. |

The fixed-body guard is shared by ordered reflected layouts and the legacy
array-shaped color descriptor. Ordinary reflected traversal uses its actual
tagged dynamic-section contract and verifies the entries against the
registered vocabulary. This is not a caller-supplied assertion of preservation.
The existing opaque replay checks remain authoritative. Compatible configured
Text and the initial native dictionary Binary recovery profile can report
compatible provenance; the Binary report depends on the operation environment
(including whether the title has enabled dynamic properties). Packed Binary
and Wire do not have that recovery mechanism.

Coverage is scoped to **one object body**, not an entire graph or a proof of
semantic fidelity. A nested body has its own contract; an ordinary document
can carry dynamic properties of an ordinary embedded object but cannot make
a fixed legacy descriptor preserve those properties. The explicit inline
layout checks apply recursively to children and collection elements. Prepared
root/direct and tree/graph outputs stage their bytes before publication; a
low-level streaming `write_object` call is not a transactional stream writer.
No arbitrary native callback is analyzed or certified by this query.

The reader uses the same explicitly selected representation as the writer.
Ordinary reflected bodies decode dynamic entries via the registered vocabulary;
unknown tags reject. A compact body does not try another grammar after a failed
read. There is no implicit fallback. Text bodies with an empty dynamic bag and
all existing Binary/Wire bodies retain their previous bytes. An
application may explicitly choose ordinary reflected serialization instead
(see the [complete color example](semantic-types.md#reflected-color-and-application-defined-representations)).
Portable dynamic-section declarations, broader information-coverage analysis,
and additional explicitly selected alternative/supplementary representations
are future work; they must describe both the write and corresponding read mechanism.

## Optional Text dynamic property extension

`CReflectedRecordLayout::textDynamicExtension()` composes the reusable
`CTextDynamicExtension` component from
`<lo6rs/serialization/text_dynamic_extension.hpp>` after the complete primary
framed native Text body. An undecorated point keeps exactly its old bytes. A
line with additional properties can now be written as:

```text
[
    [
        -3;
        4;
    ] + {
        "Label" = "text" "Start";
    };
    [
        1;
        -2;
    ];
] + {
    "Description" = "text" "Entrance";
}
```

Each extension entry has the form `"name" = "tag" value;`. The tag selects
its authoritative `CType` in the title's existing dynamic property vocabulary.
Values use that descriptor's native Text representation. Entries are sorted by
name on write, indentation follows the enclosing sequence, and the complete
block is omitted when there are no dynamic properties. The marker is a suffix
of the **complete primary body**, not necessarily the first line. Reading
allows whitespace at that boundary, leaves the next non-whitespace enclosing
delimiter untouched and uses no seeking or speculative decoding. An explicitly
bounded read may end immediately after the primary value without setting EOF
on the internal stream. A supplied byte extent still must be satisfied exactly.

Select native `sequenceFields<CText>()` or `textDelimitedFields(...)` before
enabling the extension. This implementation does not certify arbitrary unframed codecs,
configured lexical services, or binary/wire layouts: their boundary grammars
must explicitly support the suffix before they can use it. Adding the component
updates `metadataCoverage()` to `TAGGED_VOCABULARY`; retained generic data
remains unsupported. Duplicate/reserved property names, collisions with native
names/labels, unknown type tags, malformed values, truncation and exhausted
limits reject. Native fields and the dynamic bag are parsed into private storage
and published in the same property transaction. A missing extension means a
complete empty bag, not a request to merge with a previous instance. If a fixed
layout lacks the component, the previous rejection contract still applies.

The default Text bodies of `CColor`, `CPoint<T>`, `CLine<T>` and
`CRectangle<T>` opt in to the extension. Child point bodies in lines and
rectangles independently select their registry policies and their own extension
capabilities; a custom child body without metadata support still rejects.
Existing compact Binary/Wire layouts do not use this suffix. The legacy
array-shaped property bridges do not yet use class-specific suffixes. Opt-in
[native Text document dispatch](named-serialization.md#opt-in-nested-text-document-bodies) preserves them. The ordinary reflected document grammar already
has its own dynamic section. A future configured Binary/Wire supplementary
mechanism may carry missing child properties in a serialization-local
ancestor or document extension, identified by stable structural path or
serialized identity; it must not modify live enclosing objects or silently
invent a historical format extension. No such mechanism is implemented here.

## Punctuation-delimited Text bodies and object identification

A specialized body does not intrinsically contain its class name. Define the
body with `textDelimitedFields(open, close, separator)`; this native Text
component accepts matched `()`, `[]` or `{}` and separators `,`, `;`, `:`, `-`
or `|`. Physical steps, not semantic checks, occupy fields. Whitespace is
presentation; the writer uses canonical punctuation spacing. A hyphen after
an unframed scalar requires whitespace before it to distinguish a separator
from a numeric sign/exponent. `+` is reserved for a metadata suffix at the
end of a complete body. Native numeric/Boolean token boundaries are scoped to
the selected record and restored on exit. Arbitrary trusted value codecs must
honor those boundaries; this is not a general grammar ambiguity proof.

Select `textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL)` for
`"name" = tag(value);`. Bare ASCII identifier tags are emitted directly;
other tags are quoted. The tag still resolves the registered dynamic CType;
no implicit aliases or conversions are introduced. The existing default
`TAG_THEN_VALUE` spelling remains available and is not auto-detected. The
same extension coverage and transaction apply to either spelling.

`CTextKnownClassName` belongs to the enclosing exact-type value context.
`inlineTextObject<T>()`, `inlineTextObjects<T>()` and `asTextValue<T>()`
accept an omitted name, the exact programmatic class name, or an explicitly
configured context-local alias. The writer can omit or emit it. A different
name is an error, even if it names another registered class. The target type
is already known; no runtime class factory lookup is necessary. Qualified or
template class names are quoted rather than silently shortened. The alias
`CPoint` below denotes the exact `CPoint<std::int32_t>` in this specific
context, not every point specialization in the registry. These aliases are
not automatically global names. Native vector elements use the same policy;
LO6RS-native positional-list structural bindings remain future work.

The following compiled example constructs the specialized line representation
entirely from reusable components. Its plain and decorated bodies use the
same plan. The optional root identifier is outside the body.

<!-- lo6rs-example: structural_text_objects -->

```cpp
#include <lo6rs/reflected_geometry.hpp>
#include <lo6rs/serialization/text_object.hpp>
#include <cassert>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()
using namespace lo6rs;
using namespace lo6rs::serialization;

int main() {
    using Point = CPoint<std::int32_t>;
    using Line = CLine<std::int32_t>;
    using Mode = DefaultSerializationTypes;
    configure_dynamic_properties({{"string", string_type()}});
    CSerializationRegistry registry;
    CReflectedRecordLayout point(Point::GetStaticClassInfo());
    const auto number = record_scalar<std::int32_t, CText>();
    point.textDelimitedFields('(', ')', ',')
        .value("m_x", number).value("m_y", number)
        .textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL);
    registry.registerClassLayout(Mode::TEXT, point);
    const auto child_ptr = registry.selectInlineLayout(Point{}, Mode::TEXT);
    CReflectedRecordLayout line(Line::GetStaticClassInfo());
    line.textDelimitedFields('(', ')', '-')
        .inlineTextObject<Point>("m_start", *child_ptr, {"CPoint", false})
        .inlineTextObject<Point>("m_end", *child_ptr, {"CPoint", false})
        .textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL);
    registry.registerClassLayout(Mode::TEXT, line);
    Line source{{-3, 4}, {1, -2}};
    const CTextKnownClassName name{"CLine", true};
    assert(encode_text_object(line, source, name) == "CLine((-3, 4) - (1, -2))");
    source.addDynamicProperty("Description", "string", std::string("A line property"));
    source.m_start.addDynamicProperty("Label", "string", std::string("A point property"));
    const auto bytes = encode_text_object(line, source, name);
    Line restored;
    std::istringstream in(bytes + ";");
    read_text_object(line, in, bytes.size(), restored, name);
    assert(restored == source && in.get() == ';');
    assert(restored.m_start.dynamicProperty("Label").m_value.get<std::string>() == "A point property");
    assert(restored.dynamicProperty("Description").m_value.get<std::string>() == "A line property");

    // A new standalone definition requires an unambiguous canonical class name.
    const auto definition = encode_text_definition(source, registry, Mode::TEXT);
    std::istringstream factory_input(definition);
    auto object_ptr = read_text_definition(factory_input, definition.size(), registry, Mode::TEXT);
    assert(&object_ptr->GetClassInfo() == &Line::GetStaticClassInfo());
    assert(dynamic_cast<const Line&>(*object_ptr) == source);
}
```

The definite-type example emits:

```text
CLine((-3, 4) + {
    "Label" = string("A point property");
} - (1, -2)) + {
    "Description" = string("A line property");
}
```

The terminating semicolon, if present, belongs to the enclosing property or
collection grammar, not this body. The writer can use `CPoint(...)` by
selecting `m_bEmit = true` on the embedded envelopes; the reader accepts both.
`CColor(-3, 4)` or the canonical name of a different point specialization is
rejected before publication. Standalone factory definitions instead emit
`"lo6rs::CLine<std::int32_t>"(...)`. `read_text_definition()` requires the
canonical name, checks visibility, expected base, constructibility and the
class authorization callback before invoking a factory, resolves the selected
structural layout and reconstructs privately. Mode selection must not depend on
unread instance values. These helpers are bounded standalone operations, not
ordinary tree/graph traversal or shared-reference envelopes. For the latter,
use the separate [opt-in document context](named-serialization.md#opt-in-nested-text-document-bodies),
which retains native null, identity, ownership and factory scheduling. The ordinary
reflected Text grammar remains unchanged. No new geometry default or binary
encoding is promoted. These components currently require native Text services,
not arbitrary configured lexical profiles.

## Compound values, derived metadata and record invariants

Use the existing `record_string`, `record_sequence` and `record_optional`
value factories directly with supported reflected properties. Nested element
constraints remain the responsibility of the authoritative `CType`, not the
physical codec. The binder rejects native storage that could carry object or
catalog references; a collection of optional integers is a value, but a
collection of owning object pointers is not. PMR staging uses the LO6RS
provider for direct PMR values; publication uses the descriptor's normal
assignment and restoration contracts. This is not a guarantee about all
allocations inside arbitrary native callbacks or nested allocators.

`<lo6rs/stream/record_blob.hpp>` provides two representations of generic
`CByteBuffer` values. This opt-in header includes the byte-buffer descriptor;
the general `record_values.hpp` header remains independent of native reflection:

- `record_blob(size)` reads/writes exactly that many raw bytes with no prefix.
- `record_blob(index_codec)` uses the selected count encoding followed by raw
  bytes. It is independent of string encodings and collection item markers.

Both enforce `m_maxBlobBytes` and the remaining byte budget before resizing
read storage. The blob limit is distinct from `m_maxString`. A trusted layout
can use the fixed-extent factory with a previously decoded count. The
byte-buffer semantic type has not acquired an image-specific meaning.

The same `CStreamRecordLocal<T>` keys used in native layouts work with
`CReflectedRecordLayout::local()` and `valueFrom()`. The writer's derivation
receives a `CReflectedRecordLayout::CValues` view of the complete source;
`get<T>(programmatic_name)` reads a typed property. On read the value is
obtained from the stream, kept privately in the operation, and used by an
explicitly dependent later property. No extra semantic member is required.
The derived value must fit its physical codec, and arithmetic/narrowing
must be checked by the application. Like native locals, these are not
portable expression declarations or retained evidence of noncanonical bytes.

Use `checkValues()` to register a complete-record constraint which throws on
rejection. It sees the same typed read-only interface on write and read. It
runs after individual semantic validation, before output staging or read
publication, and again after managed setters have executed. A failed
post-assignment check uses the existing snapshot rollback path. Such checks
must be deterministic, free of external side effects, and must not retain
views or references beyond the callback. A check is specific to this
representation; it does not install a global class invariant or validate
unrelated edits. Normal reflected setters are not an atomic transaction for
arbitrary external side effects; a restore callback can itself fail.

The following application-owned grayscale frame example uses ordinary
reflected dimensions and generic bytes. It chooses a compact direct record
layout only for its application registry. The application defines the
pixel interpretation and cross-field invariant, while LO6RS supplies the
structural mechanism.

<!-- lo6rs-example: reflected_compound_layout -->

```cpp
#include <lo6rs/serialization/modes.hpp>
#include <lo6rs/stream/record_blob.hpp>
#include <cassert>
#include <limits>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

using namespace lo6rs;
using namespace lo6rs::serialization;

struct CGrayFrame : CObject {
    std::uint16_t m_width = 1, m_height = 1;
    CByteBuffer m_pixels;
    LO6RS_DECLARE_CLASS(CGrayFrame, CObject);
};
LO6RS_BEGIN_CLASS(CGrayFrame, "Grayscale frame")
LO6RS_PROPERTY(m_width, "Width", integer_type<std::uint16_t>(1, 255));
LO6RS_PROPERTY(m_height, "Height", integer_type<std::uint16_t>(1, 255));
LO6RS_PROPERTY(m_pixels, "Pixels", byte_buffer_type());
LO6RS_END_CLASS()

int main() {
    auto dimension = record_integer<std::uint16_t>(
        fixed_width_integer(1, StreamByteOrder::BIG_ENDIAN_ORDER));
    auto length = record_integer<std::uint16_t>(
        fixed_width_integer(2, StreamByteOrder::BIG_ENDIAN_ORDER));
    CStreamRecordLocal<std::uint16_t> pixel_count;
    CReflectedRecordLayout layout(CGrayFrame::GetStaticClassInfo());
    layout.value("m_width", dimension).value("m_height", dimension)
        .local("pixel-count", pixel_count, length,
            [](const CReflectedRecordLayout::CValues& values) -> std::uint16_t {
                const auto size = values.get<CByteBuffer>("m_pixels").m_bytes.size();
                if (size > std::numeric_limits<std::uint16_t>::max())
                    throw CError("pixel count exceeds its physical encoding");
                return static_cast<std::uint16_t>(size);
            })
        .valueFrom("m_pixels", pixel_count,
            [](const std::uint16_t& size) { return record_blob(size); })
        .checkValues([](const CReflectedRecordLayout::CValues& values) {
            // Semantic bounds (1..255) make this multiplication safe.
            const auto expected = std::size_t(values.get<std::uint16_t>("m_width")) *
                values.get<std::uint16_t>("m_height");
            if (values.get<CByteBuffer>("m_pixels").m_bytes.size() != expected)
                throw CError("pixel count does not match dimensions");
        });

    CSerializationRegistry application;
    constexpr auto mode = DefaultSerializationTypes::BINARY;
    application.registerClassLayout(mode, layout);
    CGrayFrame source, restored;
    source.m_width = 2;
    source.m_height = 2;
    source.m_pixels.m_bytes = {0, 128, 255, 1};
    const std::string golden("\x02\x02\x00\x04\x00\x80\xff\x01", 8);
    assert(source.serialize(mode, application) == golden);
    std::istringstream input(golden + "!");
    restored.deserialize(input, golden.size(), mode, application);
    assert(restored.m_width == 2 && restored.m_height == 2 &&
           restored.m_pixels == source.m_pixels && input.get() == '!');

    // Four available bytes but inconsistent semantic dimensions.
    auto invalid = golden;
    invalid[0] = 3;
    std::istringstream malformed(invalid);
    bool rejected_bool = false;
    try {
        restored.deserialize(malformed, invalid.size(), mode, application);
    } catch (const std::exception&) {
        rejected_bool = true;
    }
    assert(rejected_bool && restored.m_width == 2 &&
           restored.m_pixels == source.m_pixels);
}
```

The actual published program is built as `lo6rs_doc_reflected_compound_layout`.
This is a deliberately simple independent example, not a definition of a
canonical LO6RS image class or a promise of compatibility with any legacy
image file. The class's ordinary Text and Wire modes remain unchanged.

## Embed a reflected class body inside another layout

Use `object_type<T>()` for an ordinary by-value reflected property and
`sequence_type<T>(object_type<T>())` for a vector of these values. A custom
record body is not a complete document: it contributes only its ordered
fields, without an additional class marker, string/class dictionary,
identity table or asset-read transaction.

- `child.asValue<T>()` snapshots a known exact native class's complete body
  as a composed value for a native ordered layout.
- `parent.inlineObject<T>(name, child)` binds one authoritative inline
  object property to that body.
- `parent.inlineObjects<T>(name, boundary, child)` binds a vector of the
  exact class to an existing counted or marker-delimited collection codec.
  The optional second template argument selects a supported allocator.
- `registry.selectInlineLayout(prototype, mode)` resolves application
  overrides before the class's virtual selector and returns an owning
  structural snapshot. It rejects ordinary complete document plans and
  wrong-class selections. Prepare from a known prototype independent of
  unread fields; there is no automatic per-instance policy discovery.

The enclosing layout owns ordering, the shared byte budget and publication.
Each inline body consumes one depth level. Its own complete binding and
semantic checks still apply, and nested values are decoded in private
staging objects. The parent publishes a whole native value through its
registered property assignment; the child setters do not run on the
original embedded object. The current implementation conservatively checks
both existing and newly assigned inline values for generic or dynamic
metadata and class visibility before allowing replacement. It also checks
nested layout invariants again after outer setters. A malformed later
field does not publish an earlier child. Restoration uses the existing
managed-setter contract: a setter must support restoring the old value
without corrupting other restored state. Arbitrary side effects cannot be
rolled back, and consumed input is not rewound.

The following example selects an application-defined point representation,
then reuses it for a whole line. The semantic line uses ordinary reflected
objects, and the wire body contains just the four coordinates.

<!-- lo6rs-example: reflected_inline_layout -->

```cpp
#include <lo6rs/serialization/modes.hpp>
#include <cassert>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

using namespace lo6rs;
using namespace lo6rs::serialization;

struct CLocation : CObject {
    std::int32_t m_x = 0, m_y = 0;
    LO6RS_DECLARE_CLASS(CLocation, CObject);
};
LO6RS_BEGIN_CLASS(CLocation, "Location")
LO6RS_PROPERTY(m_x, "X", integer_type<std::int32_t>(-100, 100));
LO6RS_PROPERTY(m_y, "Y", integer_type<std::int32_t>(-100, 100));
LO6RS_END_CLASS()

struct CSegment : CObject {
    CLocation m_start, m_end;
    LO6RS_DECLARE_CLASS(CSegment, CObject);
};
LO6RS_BEGIN_CLASS(CSegment, "Segment")
LO6RS_PROPERTY(m_start, "Start", object_type<CLocation>());
LO6RS_PROPERTY(m_end, "End", object_type<CLocation>());
LO6RS_END_CLASS()

int main() {
    auto coordinate = record_integer<std::int32_t>(
        fixed_width_integer(1, StreamByteOrder::BIG_ENDIAN_ORDER));
    CReflectedRecordLayout location(CLocation::GetStaticClassInfo());
    location.value("m_y", coordinate).value("m_x", coordinate);
    CSerializationRegistry application;
    constexpr auto mode = DefaultSerializationTypes::WIRE;
    application.registerClassLayout(mode, location);
    const CLocation prototype;
    auto location_ptr = application.selectInlineLayout(prototype, mode);
    CReflectedRecordLayout segment(CSegment::GetStaticClassInfo());
    segment.inlineObject<CLocation>("m_start", *location_ptr)
           .inlineObject<CLocation>("m_end", *location_ptr);
    application.registerClassLayout(mode, segment);

    CSegment source, restored;
    source.m_start.m_x = -4;
    source.m_start.m_y = 9;
    source.m_end.m_x = 3;
    source.m_end.m_y = 5;
    const std::string golden("\x09\xfc\x05\x03", 4);
    assert(source.serialize(mode, application) == golden);
    std::istringstream input(golden + "!");
    restored.deserialize(input, golden.size(), mode, application);
    assert(restored.m_start.m_x == -4 && restored.m_start.m_y == 9 &&
           restored.m_end.m_x == 3 && restored.m_end.m_y == 5 && input.get() == '!');
    std::istringstream truncated(golden.substr(0, 3));
    bool rejected_bool = false;
    try {
        restored.deserialize(truncated, golden.size(), mode, application);
    } catch (const std::exception&) {
        rejected_bool = true;
    }
    assert(rejected_bool && restored.m_start.m_x == -4 && restored.m_end.m_x == 3);
}
```

The program above is registered as `lo6rs_doc_reflected_inline_layout`.
This is the initial explicit byte-oriented nested structural path. It is not
an automatic override of every object reached through an ordinary Text,
Binary or Wire document. Those document readers/writers retain their current
representations. Configured dictionary, lexical Text and graph traversal
services, arbitrary polymorphic references, inline runtime-defined class
storage, and other compound families are not yet supported by this path.

## Compose positional reflected lists

For a property declared with `variable_list_type(object_type<T>())`,
`inlineList<T>(name, boundary, child)` uses the selected collection boundary
and an immutable snapshot of an exact native child body. Unlike the native
vector binding, it reconstructs the `CVariableList<T>` wrapper using the
same semantic element descriptor. The operation validates both descriptor
identity and the full list value. `inlineTextList<T>()` adds the same
optional exact name policy used by `inlineTextObjects<T>()`. It accepts a
Text-compatible collection boundary and a framed native Text child.

For a class with exactly one property, `textListBody<T>(name, child, identity)`
uses the native Text collection as the complete primary representation.
The layout must be empty and unframed; additional physical fields, locals or
framing cannot be added afterward. A complete-body check and the optional
Text dynamic suffix can be attached. The wrapper imposes the existing
signed 32-bit positional index bound in addition to the context's collection
limit, and shares the structural byte budget with the child layouts.

This is how [CPolygon](semantic-types.md#reflected-polygons) keeps its old
single list representation while using independently selected reflected point
bodies. It remains a direct structural path: no identity tables, ordinary
nested policy dispatch or additional configured lexical/representation services
are enabled by the new binding. Explicit ordinary reflection remains the
alternative if the selected compact child body cannot retain the required
metadata; there is no implicit fallback.

## Sequence-framed heterogeneous fields

`sequenceFields<F>()` uses the selected native format's sequence boundary and
item grammar around the ordered physical fields. Validation-only checks are
not counted as physical items. `record_scalar<T, F>()` reuses the native
arithmetic codec within such a grammar; in Text a scalar is not intrinsically
self-delimiting, so do not concatenate adjacent unframed text scalars. These
operations select the static native format, not an enclosing configured
document's dictionary services. They share the normal bounded operation.
The [reflected color example](semantic-types.md#reflected-color-and-application-defined-representations)
uses these facilities to preserve the old compact array body without making
color-specific exceptions to the reflected layout engine.

`CStreamRecordLayout::suffix(name, accessor, codec)` appends an independently
encoded value *after* all primary fields, including the closing sequence
boundary if present. Suffixes share the same operation, depth and byte limits
and are included in prepared snapshots. They do not contribute to the primary
sequence count. The codec author must ensure the suffix is unambiguously
separated from subsequent values; adding a suffix does not infer a grammar or
change the semantic meaning of the primary fields.

## Declare a recursive record grammar once

`<lo6rs/stream/recursive_record_values.hpp>` provides
`CRecursiveRecordValues` for trusted, typed self-recursive and mutually recursive
record declarations. Declare each name and native storage type first. Use the
returned non-owning value references when building field codecs, then define
each named value exactly once and prepare an owning entry point. All declarations
must be defined before preparation; the definition set becomes immutable. The
root retains the definitions even after the builder is destroyed. Nested references
do not own the set and therefore do not create a definition-ownership cycle.

The reference adds no physical bytes or class discriminator. It forwards the
same bounded stream and context to the selected codec and charges one depth
level, in addition to any depth charged by that codec. For example, a reference
to a nested `CStreamRecordLayout::asValue()` charges two levels. This also
bounds accidental zero-progress grammar cycles. The ordinary collection,
byte-budget and staging contracts still apply. Unknown, duplicate, incorrectly
typed or incomplete declarations, mutation after preparation, and use of a
reference before preparation or after its definition set expires are errors.
The enclosing operation still owns object and asset-context publication.

<!-- lo6rs-example: recursive_record_layout -->

```cpp
#include <lo6rs/stream/record_layout.hpp>
#include <lo6rs/stream/recursive_record_values.hpp>
#include <lo6rs/metadata_contract.hpp>
#include <cassert>
#include <cstdint>
#include <string>
#include <vector>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

using namespace lo6rs::serialization;

struct CNode {
    std::uint8_t m_tag{};
    std::vector<CNode> m_children;
};
struct CDocument {
    CNode m_root;
};

CStreamRecordValue<CNode> node_value() {
    CRecursiveRecordValues definitions;
    auto child = definitions.declare<CNode>("node");
    CStreamRecordLayout<CNode> node;
    node.value("tag", &CNode::m_tag, record_integer<std::uint8_t>(little_endian_integer()))
        .value("children", &CNode::m_children,
               record_sequence<std::vector<CNode>>(counted_collection(little_endian_index32()),
                                                   child));
    definitions.define("node", node.asValue());
    return definitions.prepare<CNode>("node");
}

int main() {
    CStreamRecordLayout<CDocument> document;
    document.value("root", &CDocument::m_root, node_value());
    CDocument original{{7, {{9, {}}}}};
    const char expected[] = {7, 1, 0, 0, 0, 9, 0, 0, 0, 0};
    const std::string wire(expected, sizeof(expected));
    assert(document.encode(original) == wire);
    auto restored = document.decode(wire);
    assert(restored.m_root.m_children.size() == 1);
    assert(restored.m_root.m_children.front().m_tag == 9);
    assert(document.encode(restored) == wire);
}
```

For mutual recursion, declare both native types before defining either.
Names are preparation-time identifiers only; they need not be written to the
stream. A single definition set can have multiple prepared roots. Use references
inside the same set; composing references from other sets requires separately
retaining and preparing those sets. Trusted callbacks must not capture an owning
root of their own set or reset the depth budget. No automatic portable recursive
schema fingerprint or graph identity is inferred (`binaryDescription()` is
absent). Schema references, graph references and runtime object ownership are
separate mechanisms.

A recursive record may compose reflected factory-body and polymorphic object
codecs. The [owning reflected property](#bind-recursively-owned-reflected-objects)
interface below also supports actual native shared-owning reflected fields.
The ordinary recursive document and graph serializers are unchanged.

## Bind recursively owned reflected objects

`CReflectedRecordLayout::sharedObject()` binds a direct native
`std::shared_ptr<T>` property with `shared_object_type<T>()`. `sharedObjects()`
binds a native vector of these pointers with the corresponding sequence
descriptor. These are explicit owning-field bindings, not an expansion of
`value()` to arbitrary pointer storage. `asSharedValue<T>()` prepares a factory
body for one exact concrete class, compatible with the declared native base T.
Use `record_nullable_shared()` to add independently selected presence framing,
or `record_binary_shared_object<T>()` from
`<lo6rs/serialization/binary_object_values.hpp>` for approved class-name/null
selection. The latter shares the unique-body selector's alias table, exact
class/profile checks and boundary rules.

<!-- lo6rs-example: owned_record_layout -->

```cpp
#include <lo6rs/serialization/record_layout.hpp>
#include <lo6rs/stream/recursive_record_values.hpp>
#include <cassert>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()
using namespace lo6rs;
using namespace lo6rs::serialization;

struct CNode : CObject {
    std::uint8_t m_value = 0;
    std::shared_ptr<CNode> m_pChild;
    LO6RS_DECLARE_CLASS(CNode, CObject);
};
LO6RS_BEGIN_CLASS(CNode, "Node")
LO6RS_PROPERTY(m_value, "Value", integer_type<std::uint8_t>());
LO6RS_PROPERTY(m_pChild, "Child", shared_object_type<CNode>());
LO6RS_END_CLASS()

struct CDocument {
    std::shared_ptr<CNode> m_pRoot;
};
CStreamRecordValue<std::shared_ptr<CNode>> node_body() {
    CRecursiveRecordValues definitions;
    auto child = definitions.declare<std::shared_ptr<CNode>>("node");
    auto presence = record_boolean(integer_boolean(little_endian_integer(), 1, 0, 1));
    CReflectedRecordLayout node(CNode::GetStaticClassInfo());
    node.value("m_value", record_integer<std::uint8_t>(little_endian_integer()))
        .sharedObject("m_pChild", record_nullable_shared(child, presence));
    definitions.define("node", node.asSharedValue<CNode>());
    return definitions.prepare<std::shared_ptr<CNode>>("node");
}
int main() {
    CStreamRecordLayout<CDocument> document;
    document.value("root", &CDocument::m_pRoot, node_body());
    CDocument source{std::make_shared<CNode>()};
    source.m_pRoot->m_value = 7;
    source.m_pRoot->m_pChild = std::make_shared<CNode>();
    source.m_pRoot->m_pChild->m_value = 9;
    const std::string bytes("\x07\x01\x09\x00", 4);
    assert(document.encode(source) == bytes);
    auto target = document.decode(bytes);
    assert(target.m_pRoot->m_pChild->m_value == 9);
    assert(!target.m_pRoot->m_pChild->m_pChild);
    // Recursion of definitions is legal; recursion of object identity is not.
    source.m_pRoot->m_pChild->m_pChild = source.m_pRoot;
    bool rejected = false;
    try {
        (void)document.encode(source);
    } catch (const CLegacyException&) {
        rejected = true;
    }
    source.m_pRoot->m_pChild->m_pChild.reset();
    assert(rejected);
}
```

The outer staged structural write retains a set of encountered object identities
across composed record values, including explicitly framed inner payloads using
the same context. The built-in reflected factory/body codecs claim the object
before emitting its fields. Repeated identities, including a reference back to
a direct root, reject rather than duplicate the object or implicitly add a graph
reference. Explicitly independent nested documents have their own identity
scopes. Arbitrary executable callbacks remain trusted; a callback must not
resolve existing identities, bypass the body codecs or suppress failures. Use
the ordinary graph serializers when shared identity itself must be retained.

On read, the exact class factory creates private storage. The prepared body
validates all decoded fields and publishes to that private object before it is
promoted to shared ownership (using the memory provider for its control block).
The outer record holds these owners until its own extent and semantic checks
succeed. A failed read does not publish partial owners. Direct replacement of a
live parent keeps snapshots of its old pointers and values; outside references
to an old child continue to refer to the old object, not the replacement. Before
replacing old owned subtrees, a bounded inspection rejects attached dynamic or
retained generic data, repeated identities, and unqualified relationship or
collection shapes (borrowed/weak edges, maps and variants). This is deliberately
conservative and not arbitrary recursive metadata merging. An asset read uses
the enclosing transaction and the selected effective definitions; native fallback
is not attempted. Independent profile changes commit only with outer success.

This initial binding requires direct unmanaged native properties throughout an
owning layout, a byte-oriented body, and shared pointers or native vectors of
shared pointers. The native/runtime class factory and contextual profile checks
remain authoritative. Runtime owning-property storage, managed setters, unique
pointer reflected storage, owning list wrappers and graph identity references
are not qualified here. Stable recursive Binary descriptions are not inferred.
No total allocation/object-count limit across the whole tree is added; existing
per-operation byte/depth/collection limits still apply. Replaced trees are
inspected conservatively, so the inspection depth can differ from the physical
codec depth. The regression suite exercises 50 actual reflected parent levels,
mutual class definitions, nullable polymorphic vectors, contextual profiles,
metadata refusal, alias/cycle refusal, truncation and private cleanup.

## External ordered schema selection (experimental)

Use `<lo6rs/serialization/external_record_schema.hpp>` when the physical record
contains an identifier but depends on a separately obtained ordered schema.
This is a standalone direct-record extension, not a replacement for the
existing versioned Binary class dictionaries. Four independent inputs are
needed: the application-selected schema family/scope, the opaque selector bytes,
the actual external description, and a trusted binding of that description to
an executable `CReflectedRecordLayout`. An optional digest is evidence about
those description bytes, not the description itself or permission to switch
compatibility profiles.

The host selects the class, context, provider and evidence algorithm. A
provider returns `CExternalRecordSchema` (key, actual description bytes,
layout), or `std::nullopt` if unavailable. It may reuse a prepared native or
contextual record, or construct one from an approved external declaration.
The provider is trusted application code; LO6RS does not interpret arbitrary
external schema grammars or infer a mapping from a digest. The provider must
bound external I/O and compilation, and ensure the executable layout describes
exactly the supplied schema. A matching digest is not proof of that association
or authentication. A canonicalization convention and digest algorithm must be
agreed with the source of the evidence; LO6RS does not rewrite the description.

For example, given the expected `cls`, the explicitly chosen `context`, a
provider approved by the host, and a bounded body whose extent is known:

```cpp
// The host has already read the selector and evidence from its agreed header.
CExternalRecordSchemaKey key{schema_family, selector_bytes};
CExternalRecordSchemaVerification verification{digest_ptr, header_evidence};
auto plan_ptr = prepare_external_record_schema(key, cls, provider,
                                               verification, context);
plan_ptr->readObject(body_stream, body_extent, destination, context);
```

For an explicitly selector-only format, pass `std::nullopt` instead of
`verification`. No digest is checked in that case; supplying the actual schema
is still mandatory. Keys include a scope so equal selector bytes in unrelated
families need not identify the same schema. Selectors may contain zero bytes.
`prepare_external_record_schema` invokes the provider once for the exact key,
checks the returned identity, class, evidence, byte limits and completeness,
and snapshots the prepared layout. Missing or contradictory information is an
error; no other provider, profile or native plan is tried automatically.
`CReflectedRecordLayout::requireEffectiveDefinition` is the same preflight
used at record execution. If a staged asset-read callback changes the effective
class definition incompatibly, the read rejects and rolls back that change.

Key and evidence fields are subject to `m_maxString`; description bytes to
`m_maxBlobBytes` and `m_maxGraphBytes`. Provider I/O itself is outside these
checks and must be bounded by the provider. The body uses the usual independent
record byte, depth, value and collection budgets. As with existing records,
prepared layout structure is snapshotted; arbitrary mutable state captured by
trusted callbacks is the application's responsibility. The provider is not
called again by the plan's read or write operation.

The complete executable example and error cases are in
[`tests/external_record_schema.cpp`](../tests/external_record_schema.cpp),
including identical binary selectors across two scopes, local and permissive
asset contexts, inherited renamed fields, different physical order, omitted
native fields, a nonseekable header/body stream, wrong evidence, wrong key or
class, missing and incomplete plans, limits, snapshot lifetime and a staged
profile change that rejects before consuming body bytes.

This initial API does not supply a universal external-schema parser/compiler,
automatic class discovery, dependent polymorphic factory selection, a document
header grammar, automatic dictionary/graph integration or exact contextual
Binary layout evidence. Those remain independent roadmap work. Neither the
selector nor a digest can establish unknown unframed field boundaries.

## Class-name-discriminated binary object values (experimental)

Include `<lo6rs/serialization/binary_object_values.hpp>` to compose an approved
class-name string with a consecutive, uniquely owned reflected object body.
This representation does not introduce a graph identity, a second document
header, an extra presence flag, or a body length. The name encoding is a
separate choice: for example, a little-endian 32-bit byte count, optionally
with a mandatory terminating NUL excluded from the count. An empty decoded
name is null only if the application explicitly enables nullability. A
nonnull name selects one exact approved class; there is no fallback lookup.

Assuming `linear_layout` and `step_layout` are complete
`CReflectedRecordLayout` builders for subclasses of `CStrategy`, and `CRecord`
is an ordinary staging struct with `std::unique_ptr<CObject> m_strategy` and
`std::uint8_t m_tail` members:

```cpp
using namespace lo6rs::serialization;
const auto strategy = record_binary_object(
    length_prefixed_terminated_string(little_endian_index32()),
    CStrategy::GetStaticClassInfo(),
    {{"Linear", linear_layout.prepare()}, {"Step", step_layout.prepare()}},
    true);
CStreamRecordLayout<CRecord> record;
record.value("strategy", &CRecord::m_strategy, strategy)
      .value("tail", &CRecord::m_tail,
             record_integer<std::uint8_t>(little_endian_integer()));
```

The alternative table snapshots the complete layouts, requires unique names
and exact concrete classes, and validates base compatibility before use.
Aliases are explicitly selected per edge and may differ from native names;
only the configured spelling is accepted and emitted. Framed Text bodies are
rejected. All body codecs must have unambiguous consecutive boundaries; an
unknown unframed class cannot be skipped. An independent exact body with no
class name may use `asValue<T>()` for native embedded values or
`asUniqueValue()` for private exact factory-owned staging, or
`record_binary_shared_object<T>()` and `asSharedValue<T>()` for explicitly bound
shared-owning native fields. None implies
shared or borrowed graph identity.

Use `read_asset_document` when a context carries an asset context; return the
complete owning staging record only after all subsequent fields, extent checks
and validations succeed. A selected shim must match the prepared child plan
before its factory runs, including inherited profiles. Null is not a request
to instantiate a default class. A failed child body leaves an existing staging
slot unchanged; a later sibling failure destroys the enclosing private record
and rolls back staged context changes. The transport position is not restored.
The name codec honors the enclosing byte and string limits, and a nonnull body
consumes one depth level and enforces the collection/field limits. The codec
also composes with `record_sequence` using a checked count local; nulls are
positions, not removed elements. `tests/binary_object_values.cpp` contains
independent known-answer bytes, both concrete variants, null, nested counted
slots, semantic edits, replacement and truncation tests.

The polymorphic codec intentionally does not claim a stable automatic Binary
schema description. Global object-count/allocation accounting, multiple input
aliases per class, independent class references, graph-reference wire policies,
additional owning reflected-parent storage shapes, mapped/synthetic fields and
portable declarations remain separate work. The qualified direct shared-owning
bindings are described [above](#bind-recursively-owned-reflected-objects); the
ordinary value binding still excludes arbitrary ownership-bearing storage. These APIs are opt-in, not changes to default
Binary, Wire, Text, tree or graph encodings.

### Checked reflected layout construction and execution

Use `CReflectedRecordLayout::tryForClass` or `tryForContextualClass` when
the class or profile is selected at runtime. The checked forms validate
class lifetime, profile selection and property storage before installing a
binding. `trySequenceFields`, `tryTextDelimitedFields`,
`tryTextDynamicExtension`, `tryBitFields` and `tryNamedSharedObjects`
report invalid combinations as results; invalid packed property groups are
rejected before any member of the group is installed.

For execution, `tryPrepare`, `tryAsValue`, `tryAsSharedValue`,
`tryAsUniqueValue`, `tryEncodeObject` and `tryReadObject` propagate
checked definition, codec and storage errors. Bounded record reads stage the
decoded values before publication and roll back changes on a checked failure.
`tryEncodeSupplemented<CBinary/CWire>` and
`tryReadSupplemented<CBinary/CWire>` also validate the supplementary
metadata inventory, its byte and collection budgets, and any changes to
metadata made by native setters. The two streams retain their original
physical representation.

These are migration-stage APIs: legacy user-supplied callbacks and some
nested descriptor and Text operations still use their historical contracts,
and the full reflected serialization dependency chain is not yet usable
with compiler exceptions disabled. Prefer result-native callbacks and
descriptors when composing checked layouts. The existing convenience
operations remain compatibility entry points.
