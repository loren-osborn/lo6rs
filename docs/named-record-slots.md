# Named and nullable structural collection slots

Use this opt-in byte-oriented composition when a file preserves *positions*,
including absent positions, and stores a name only for a present item. This is
not a map, a resource catalog or a graph-reference representation. If a file
has ordinary unnamed elements, use `record_sequence()` directly. If it uses
an empty class discriminator to encode a null pointer, see
[owning reflected objects](record-layouts.md#bind-recursively-owned-reflected-objects).

## The physical contract

Choose these parts independently:

| Part | API | Meaning |
|---|---|---|
| Collection extent | `record_sequence()` | Encoded count, external fixed count or other qualified boundary; count includes absent slots. |
| Presence | `record_boolean()` or an explicit Boolean value codec | Only a present slot has subsequent name/body bytes. |
| Name | `record_string()` or an explicit string value codec | A slot name is not a class discriminator. An optional trusted predicate accepts known names before reading the body. |
| Body | Any compatible `CStreamRecordValue<T>` | Scalar, nested record, or privately constructed reflected object. |
| Duplicates | `record_named_slots(..., NamedSlotDuplicates::REJECT)` or `ALLOW` | Exact name equality among present slots, never a change in ordering. |

`record_named_slot()` combines the middle three parts into an optional
`CNamedRecordItem<T>`. `CNamedRecordSlots<T>` is an ordinary vector of those
optional items. A present item may have an empty name if its string codec and
name predicate allow it; that is different from an absent slot. No hidden
count, marker, class ID, sorting or deduplication is added by the name policy.
The duplicate check runs on decoded private storage before publication; an
unknown name rejects before its body is decoded. A trusted predicate may
capture an immutable allowed-name catalog, but it does not perform name-to-ID
translation, register assets or resolve identities. Names are compared as
exact strings; localization and case folding are application policies.

## Use ordinary reflected properties

`CReflectedRecordLayout::namedSharedObjects()` binds a direct native
`std::vector<std::string>` property and a nullable
`std::vector<std::shared_ptr<T>>` property in one physical field. Both properties
must have matching extents; absent entries must have empty names, and present
entries must decode nonnull objects. The pair is staged and validated together
with the remaining parent properties. Use the ordinary sequence and shared
object descriptors; no special semantic slot descriptor is needed. An exact
body uses `asSharedValue<T>()`; for polymorphism substitute an independently
configured `record_binary_shared_object<T>()`.

In the example below the count is a little-endian uint32, presence is one
byte (`0` or `1`), and each present name has a uint32 byte length followed by
that many bytes and a mandatory NUL. Each body is one uint8. There is a tail
byte immediately after the collection.

<!-- lo6rs-example: named_record_slots -->

```cpp
#include <lo6rs/serialization/record_layout.hpp>
#include <lo6rs/stream/record_named_slots.hpp>
#include <cassert>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()
using namespace lo6rs;
using namespace lo6rs::serialization;

struct CItem : CObject {
    std::uint8_t m_value{};
    LO6RS_DECLARE_CLASS(CItem, CObject);
};
LO6RS_BEGIN_CLASS(CItem, "Item")
LO6RS_PROPERTY(m_value, "Value", integer_type<std::uint8_t>());
LO6RS_END_CLASS()

struct CParent : CObject {
    std::vector<std::string> m_names;
    std::vector<std::shared_ptr<CItem>> m_items;
    std::uint8_t m_tail{};
    LO6RS_DECLARE_CLASS(CParent, CObject);
};
LO6RS_BEGIN_CLASS(CParent, "Parent")
LO6RS_PROPERTY(m_names, "Names", sequence_type(string_type()));
LO6RS_PROPERTY(m_items, "Items", sequence_type(shared_object_type<CItem>()));
LO6RS_PROPERTY(m_tail, "Tail", integer_type<std::uint8_t>());
LO6RS_END_CLASS()

int main() {
    const auto byte = record_integer<std::uint8_t>(little_endian_integer());
    CReflectedRecordLayout item(CItem::GetStaticClassInfo());
    item.value("m_value", byte);
    auto slot = record_named_slot(
        record_string(length_prefixed_terminated_string(little_endian_index32())),
        record_boolean(integer_boolean(little_endian_integer(), 1, 0, 1)),
        item.asSharedValue<CItem>());
    using Slots = CNamedRecordSlots<std::shared_ptr<CItem>>;
    auto slots = record_named_slots(
        record_sequence<Slots>(counted_collection(little_endian_index32()), slot),
        NamedSlotDuplicates::REJECT);
    CReflectedRecordLayout parent(CParent::GetStaticClassInfo());
    parent.namedSharedObjects("m_names", "m_items", slots).value("m_tail", byte);

    CParent source;
    source.m_names = {"a", "", "b"};
    source.m_items = {std::make_shared<CItem>(), nullptr, std::make_shared<CItem>()};
    source.m_items[0]->m_value = 7;
    source.m_items[2]->m_value = 9;
    source.m_tail = 42;
    const unsigned char expected[] = {3,0,0,0, 1,1,0,0,0,'a',0,7, 0,
                                       1,1,0,0,0,'b',0,9, 42};
    const std::string bytes(reinterpret_cast<const char*>(expected), sizeof(expected));
    assert(parent.encodeObject(source) == bytes);
    CParent target;
    std::istringstream input(bytes + "!");
    parent.readObject(input, bytes.size(), target);
    assert(input.get() == '!' && target.m_names == source.m_names);
    assert(target.m_items.size() == 3 && !target.m_items[1]);
    assert(target.m_items[0]->m_value == 7 && target.m_items[2]->m_value == 9);
    assert(target.m_tail == 42);

    auto previous = target.m_items[0];
    bool rejected = false;
    std::istringstream truncated(bytes.substr(0, bytes.size() - 1));
    try {
        parent.readObject(truncated, bytes.size(), target);
    } catch (const CLegacyException&) {
        rejected = true;
    }
    assert(rejected && target.m_items[0] == previous && target.m_tail == 42);
}
```

## Counts from preceding fields

Native staging records may instead store `CNamedRecordSlots<T>` directly.
Compose `record_named_slots(record_sequence<Slots>(count, slot), policy)`
inside a `valueFrom()` factory selected by an earlier typed local. The count
then does not appear a second time, and is the number of positions rather than
the number of nonnull entries. See [typed locals and dependent metadata](record-layouts.md).
The direct parallel-vector reflected binding currently takes a prepared slot
sequence codec, not a local-dependent codec factory.

## Limits and preservation

The standard sequence enforces collection limits before constructing items;
name, payload and presence codecs share the bounded stream and context.
Ordinary reflected descriptor validation and transactional replacement remain
in force. The pair is restricted to direct, unmanaged native properties with
the exact storage above. It supports the existing exclusive contextual profile
selection but not managed setters, runtime-owned properties or other list
wrappers. It preserves positions, not shared identities: repeated objects and
cycles reject when using the built-in reflected owning-body codecs. Existing
owned subtrees with unsupported metadata reject before replacement.

The paired binding stages the slot vector and the corresponding property
vectors; aggregate allocation accounting across fields remains open. Trusted
custom callbacks must respect the same private-storage and identity contracts.
No portable Binary schema fingerprint is inferred for these compositions.
Resource-name-to-index policies, reflected local-dependent pairs, unflagged
named arrays, managed/runtime fields, structural graph references and actual
consumer whole-asset acceptance are not qualified by this example. No default
native format changes.
