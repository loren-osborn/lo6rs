# Ordered positional record layouts

Use `<lo6rs/stream/record_layout.hpp>` for records whose physical order,
lengths, markers and field encodings are specified by the application. Unlike
native document formats, this layout does not implicitly insert a class
dictionary, property names or collection lengths. It composes existing stream
codecs in a trusted C++-constructed layout, including ordinary native
structures that do not derive from `CObject`.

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
| Bind ordered physical values to reflected scalar properties | `CReflectedRecordLayout` | [Reflected property example](#bind-an-ordered-layout-to-reflected-properties) |
| Save native reflected objects, graphs, or runtime classes | Compiled document format | [Document operations](serialization.md#choose-a-document-operation) |
| Store a portable physical component configuration | Reflected physical profile | [Physical profile guide](physical-profile-guide.md) |

A value representation describes *how* one value is encoded; a layout describes
*where* values occur and *which storage* they use. A compiled document adds
object identity, schema and reconstruction policy. These layers share codecs;
none of the typed record operations automatically adds a document envelope.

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
        } catch (const CError&) {
            rejected = true;
        }
        assert(rejected);
    };
    rejects([&] { (void)prepared_ptr->decode(golden.substr(0, golden.size() - 1)); });
    rejects([&] { (void)prepared_ptr->decode(golden + "!"); });
    auto inconsistent = record;
    inconsistent.m_values.pop_back();
    rejects([&] { (void)prepared_ptr->encode(inconsistent); });
    CContext limits;
    limits.m_maxDepth = 0;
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
| `record_sequence<Container>(collection_codec, element)` | Existing counted or marker-delimited collection representation |
| `child.asValue()` | Nested record with snapshotted field order |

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
        } catch (const CError&) {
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
    CContext limits;
    limits.m_maxBlobBytes = 2;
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
| Original representation must be preserved independently | Stored metadata member with validation; general preserved-evidence support is pending |

For example, a discriminator may select a one-byte or two-byte integer. If
both widths represent the same number, a derived writer can choose the shorter
one. That is semantic round-trip fidelity, not preservation of the original
width. Select a retained representation instead when byte equality matters.

This initial interface declares one local dependency per dependent field. It
does not analyze arbitrary callback captures, perform automatic expression
inversion, retain original metadata as evidence, or serialize native callbacks.
If an original physical count must survive editing independently of the value,
use a stored field and explicit validation instead. Multi-local expressions,
portable dependency names and reflected bindings are future integration work.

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
  records and composed values execute synchronously against the same stream,
  not separate child output buffers. Failure returns no partial encoded result.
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
- Codecs requiring grammar separators, string pools or external section services
  are rejected. Custom executable values may supply trusted paired callbacks
  using the synchronous operation types in `stream_detail`. This is an
  experimental extension seam, not a portable declaration or a sandbox. Such
  code must honor limits and avoid external side effects if atomicity is required.

## Scope and next integration steps

The typed layout establishes ordered structural execution without changing
`CType`, `CProperty`, native modes or existing persisted bytes. It is **not**
automatic reflected-property or runtime-class binding. Do not use native
accessors to bypass a reflected managed setter or transaction. The reflected
adapter must reuse existing validation, ownership and reconstruction contracts.

Initial typed local values and derived physical metadata are available above.
Next steps are reflected property bindings, portable structural declarations
and prepared profile integration. Portable declarations require stable
explicit storage/dependency identifiers instead of serializing arbitrary lambdas. Mixed bit/byte operations, conditional choices, nested format policy and
external knowledge services remain open.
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
`CObject` rather than an ordinary native record. `CReflectedRecordLayout`
selects properties by their **programmatic** names, independent of member
address, human label or declaration order. The initial implementation supports
arithmetic and enum scalar storage. A runtime-defined scalar property uses the
same binding as a native property. The semantic `CType` still validates the
value; the physical `CStreamRecordValue<T>` only describes its representation.

Every authoritative property must be bound exactly once in this first direct
implementation. A constant marker is additional physical data, not a semantic
property. Missing, duplicate, incompatible or unsupported property bindings
are rejected. The layout retains context-local class definitions and verifies
exact class identity. `prepare()` snapshots the field list. Trusted callback
captures still require stable application state.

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
        &classInfo() == &staticClassInfo()) {
        CReflectedRecordLayout layout(staticClassInfo());
        layout.value("m_x", coordinate_codec()).value("m_y", coordinate_codec());
        return std::make_shared<const CCompiledDocumentFormat>(layout);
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

    CReflectedRecordLayout alternate(CCoordinatePair::staticClassInfo());
    alternate.value("m_y", coordinate_codec()).value("m_x", coordinate_codec());
    application.registerClassMode(mode, alternate);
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
    application.removeClassMode(mode, CCoordinatePair::staticClassInfo());
    application.registerClassMode(mode, CCoordinatePair::staticClassInfo());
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
effects and input position are not rolled back. The layout currently rejects
retained generic/dynamic properties, selected compatibility field profiles,
borrowed document traversal services and unsupported ownership-bearing
properties rather than dropping them silently. Portable layout declarations,
record-local metadata binding to reflected storage, compound properties,
implicit nested selection and graph/tree integration remain separate work.
A compiled structural plan reports `directOnly()` and rejects unsupported
configuration, graph/tree/forest or permissive recovery operations before I/O.
