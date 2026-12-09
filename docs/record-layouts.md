# Ordered positional record layouts

Use `<lo6rs/stream/record_layout.hpp>` for records whose physical order,
lengths, markers and field encodings are specified by the application. Unlike
native document formats, this layout does not implicitly insert a class
dictionary, property names or collection lengths. It composes existing stream
codecs in a trusted C++-constructed layout, including ordinary native
structures that do not derive from `CObject`.

This is an opt-in structural layer, not a new default serialization mode.
Use the [compiled document interfaces](named-serialization.md) for native
object reconstruction, class policy, graph identities and asset transactions.

## Choose the right level of composition

| Need | Use | Where to learn more |
|---|---|---|
| Encode one scalar, length, or delimiter | Existing physical codec | [Component vocabulary](stream-formats.md#component-vocabulary) |
| Compose one value (for example optional or counted integers) | `CStreamRecordValue<T>` and `record_*` factories | [Value composition](#compose-representations-independently-of-storage) |
| Choose field order and bind storage | `CStreamRecordLayout<Record>` | [Complete record example](#a-complete-record-example) |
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

Next steps are layout-local and derived physical metadata, reflected property
bindings, portable structural declarations and prepared profile integration.
These require explicit storage/dependency identifiers instead of serializing
arbitrary lambdas. Mixed bit/byte operations, conditional choices, nested format policy and
external knowledge services remain open.
No actual historical asset format is claimed to be fully implemented.

The `lo6rs_stream_record_layout_tests` suite covers the original golden bytes,
every truncated prefix, malformed markers/Booleans, dependent counts and
lengths, nonseekable input, snapshots, shared budgets, root/child depth,
composed values, existing count/marker boundaries, allocator-aware storage
and zero-length cases. The complete
example above is compiled as `lo6rs_doc_ordered_record_layout`.
