# Lists and associative collections

LO6RS distinguishes a collection's **semantic storage** from its serialized
representation. A sequence in a file is not necessarily a list in memory.
Native C++ containers remain supported; applications do not have to replace
`std::array`, `std::vector`, `std::map` or `std::unordered_map` to use reflection.
See [semantic types](semantic-types.md) for their descriptors and
[ordered record layouts](record-layouts.md) for physical collection boundaries.

## Choosing storage

| Storage | Descriptor or interface | Identity |
|---|---|---|
| `std::array<T,N>` | `array_type<T,N>()` | Position, fixed size |
| `std::vector<T,A>` | `sequence_type<T,A>()` | Position, variable size |
| `CFixedList<T,N>` | `fixed_list_type<T,N>()` | Position, fixed size |
| `CVariableList<T>` | `variable_list_type<T>()` | Position, variable size |
| `CList<T,Tag>` | `CListBase`, `list_item_type()` for references | Named, stable slots |
| `resources::CResourceList` implementations | Retaining resource indices | Named, stable slots, residency |
| Native ordered/hash maps | `map_type()`, `unordered_map_type()` | Key equality |
| `CMap<K,V>` | `map_value_type()` / `CVirtualMap` | Unique typed keys |

The first four rows are ordinary value collections. The two LO6RS-native
positional types are aliases of `CPositionalList<Storage>`, using `std::array`
and the provider-backed `memory::Vector`, respectively. Lists are not CObjects.
They may contain CObjects, using the appropriate element descriptor, and may
be registered as ordinary properties on CObjects.

## The common list interface

`CVirtualList` is the common polymorphic access contract. `size()` is live
cardinality, `ids()` enumerates valid IDs in the implementation's order, and
`elementType()` describes what `itemAddress(id)` addresses. `copyItem()` uses
that descriptor's copy contract; it is not a guarantee that every possible
list element is copyable. In particular, a resource list may address an owned
payload slot rather than the payload, without loading it. Use its retaining
resource API for payload access.

`indexSemantics()` distinguishes positions from stable slots. An insertion or
erasure in a positional list may shift later IDs. Named `CList` and resource
lists retain their existing stable-ID behavior; a registry view may instead
have positional IDs. Use `ids()`, not the interval `[0,size())`, to enumerate
an arbitrary list. `fixedExtent()` reports a compile-time or otherwise fixed
cardinality when the implementation advertises it, not the current size of a
resizable list. `editable()` describes generic element replacement, while
`canInsertAt()` and `canErase()` separately describe structural edits. Neither
implies that any particular proposed value or operation is valid.

`CListBase` is the named-list specialization. It retains name lookup,
registration and named insertion; its existing consumers are unchanged.
`CFixedList` and `CVariableList` do not have names or registry entries. For
resources, use [retention, borrowing and purge](catalogs.md) rather than generic
value operations. The common interface borrows storage; no address or index
lifetime is extended by accessing it. In particular, positional structural
edits may invalidate all earlier addresses.

## Ordinary reflected list properties

Give a positional list its intended element descriptor at construction. Its
property descriptor must describe the same element semantics; mismatches are
rejected, not silently coerced. A fixed list's descriptor-based default uses
the element descriptor's semantic default. The native `at()` accessor permits
ordinary C++ mutation; generic `assignItem()` checks the element descriptor.
As with other native members, direct edits can bypass semantic constraints.

The following complete example uses both list variants. It demonstrates
polymorphic access, checked structural edits, and a Wire object round trip.

<!-- lo6rs-example: virtual_lists -->

```cpp
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/lists.hpp>
#include <cassert>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;

struct CSample : CObject {
    CFixedList<int, 2> m_dimensions{integer_type<int>(1, 100), {4, 5}};
    CVariableList<int> m_values{integer_type<int>(0, 100), {1, 2}};
    LO6RS_DECLARE_CLASS(CSample, CObject);
};
LO6RS_BEGIN_CLASS(CSample, "Sample")
LO6RS_PROPERTY(m_dimensions, "Dimensions", (fixed_list_type<int, 2>(integer_type<int>(1, 100))));
LO6RS_PROPERTY(m_values, "Values", variable_list_type<int>(integer_type<int>(0, 100)));
LO6RS_END_CLASS()

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

int main() {
    CSample source;
    CVirtualList& fixed = source.m_dimensions;
    CVirtualList& values = source.m_values;
    assert(fixed.fixedExtent() == 2 && !fixed.canInsertAt());
    assert(!values.fixedExtent() && values.canInsertAt());
    values.insertAt(1, 7);
    values.eraseId(0);
    assert(memory::any_cast<int>(values.copyItem(0)) == 7);
    bool rejected = false;
    try {
        fixed.assignItem(0, 0);
    } catch (const std::exception&) {
        rejected = true;
    }
    assert(rejected && source.m_dimensions.at(0) == 4);
    const auto& wire = format<CWire>();
    std::stringstream bytes;
    write_object(bytes, source, wire);
    CSample target;
    read_object(bytes, target, wire);
    assert(target.m_dimensions.at(1) == 5 && target.m_values.size() == 2);
    assert(target.m_values.at(0) == 7 && target.m_values.at(1) == 2);
}
```

`CPositionalListType` delegates array/vector composition, validation, resource
reference traversal and physical I/O to the corresponding native descriptors.
There is no added list class header or registration name in the value body.
Native `CCodec` access uses the default `value_type<T>()` element descriptor;
writing a non-default instance that way rejects. Use the explicit list CType
when element semantics matter. Ordinary object descriptors retain their
normal reflection behavior by default; the opt-in
[native Text context](named-serialization.md#opt-in-nested-text-document-bodies)
selects exact-class bodies for embedded values. The same array/vector framing and collection limits apply.

## Native LO6RS maps

`<lo6rs/maps.hpp>` supplies `CVirtualMap` and the owning ordered `CMap<K,V>`.
Maps have keys rather than positional IDs and do not inherit `CVirtualList`
or `CObject`. Independent key and mapped CTypes control validation, copying,
reflection and serialization. The initial implementation uses the same
portable key restrictions as `map_type()` (integers, enums and supported
strings), with the default ascending comparator. Native unordered maps remain
supported through their existing descriptor.

Use `CMap<K,V>::get` to borrow a const value. Use `trySet`, `tryErase` and
`tryRename` for checked edits. Each validates typed arguments, stages a
replacement with the same allocator and publishes only on success. Descriptors
without result support return an unsupported-operation error. The legacy
`set`, `erase` and `rename` methods also accept typed arguments.

Use `const CVirtualMap&` for read-only access across runtime types. The abstract
interface now requires every concrete implementation to provide edits. The
former `editable()` query and throwing defaults have been removed. Dynamic
callers use `containsUntyped`, `getUntyped` (formerly `copyMapped`),
`mappedAddressUntyped`, `entriesUntyped`, `setUntyped`, `eraseUntyped` and
`renameUntyped`. Entries and get return owned snapshots. Borrowed references
and addresses expire on mutation.

Duplicate rename targets,
unknown keys on erase/rename, invalid keys and invalid mapped values reject.
`set` explicitly replaces an existing mapped value. Native mutable `at()`
can bypass descriptor validation; the property descriptor checks all entries
on write. A constructor accepting native storage inherits that storage's
unique-key semantics; use `composeEntries()` to diagnose duplicate input keys.

<!-- lo6rs-example: virtual_maps -->

```cpp
#include <lo6rs/lo6rs.hpp>
#include <cassert>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()
using namespace lo6rs;
using namespace lo6rs::serialization;

struct CScores : CObject {
    CMap<int, int> m_scores{integer_type<int>(1, 9), integer_type<int>(0, 10)};
    LO6RS_DECLARE_CLASS(CScores, CObject);
};
LO6RS_BEGIN_CLASS(CScores, "Scores")
LO6RS_PROPERTY(m_scores, "Scores", map_value_type(integer_type<int>(1, 9), integer_type<int>(0, 10)));
LO6RS_END_CLASS()

int main() {
    CScores source;
    auto& map = source.m_scores;
    map.set(2, 8);
    map.set(4, 8); // duplicate values are fine; keys are unique
    map.rename(4, 5);
    assert(map.size() == 2 && map.get(5) == 8);
    const auto result = map.tryRename(5, 2);
    assert(result.encounteredError() && map.contains(5));
    std::stringstream bytes;
    write_object(bytes, source, format<CWire>());
    CScores restored;
    read_object(bytes, restored, format<CWire>());
    assert(restored.m_scores.values() == source.m_scores.values());
}
```

The wrapper uses the native associative descriptor's existing pair-sequence
format; no class header or extra metadata is emitted. `CMapType` forwards
mapped-value resource traversal and graph traversal to the native descriptor.
Existing editor and scripting associative operations work with the wrapper.
Read/write of constrained instances requires `map_value_type()`, rather than
a raw native codec using default descriptors. Shared mapped object identities
and ordinary reflected dynamic properties round-trip with the existing graph
machinery. Custom structural map grammars, insertion-ordered maps and native
hash wrappers are not implemented by this initial map hierarchy.

## Current boundaries and next steps

The initial positional lists support copyable, assignable elements, and use
signed 32-bit IDs consistent with existing list interfaces. Variable Boolean
lists are not yet supported (packed native vectors have no addressable Boolean
element). Structural edits stage a replacement vector; they do not promise
constant-time append or stable addresses. Native copy/assignment follows normal
C++ value semantics; arbitrary native side effects are not transactional.
Generic property reflection uses the existing collection capabilities, but
new list-specific UI widgets, runtime schema reconstruction of the exact
wrapper storage, arbitrary scalar/fixed-list ordered-layout bindings and exhaustive ownership
qualification remain separate work. The initial `CVirtualMap` and `CMap` hierarchy reuses the native
reflection/editor contracts. `CPolygon<T>` now uses the ordinary variable list infrastructure. The
[structural list bindings](record-layouts.md#compose-positional-reflected-lists)
cover exact native CObject values, including Text identity and suffix composition. See the [roadmap](roadmap.md#owner-approved-class-representation-and-value-class-migration-2026-12-08).
