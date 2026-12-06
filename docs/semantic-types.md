# Semantic defaults, parameters, enumerations and bitfields

A `CType` is a native representation **and** a semantic contract. Its `size()` and
`alignment()` describe storage; its default describes the preset value when
no other value is supplied. This is conceptually like Go's zero value in
purpose, not in bit representation or numeric value.

Read this guide when declaring or extending a reflected value descriptor.
Choose the semantics of the native value independently from where it is stored.
For the native lifetime contract of custom descriptors, see
[runtime-owned values](runtime-values.md); for declaring a property, see the
[Quick Start](quickstart.md#start-with-a-native-object).

## Contents

- [Default values](#default-values)
- [Properties and function parameters](#properties-and-function-parameters)
- [Enumerations](#enumerations)
- [Packed fields](#packed-fields)
- [Editors and scripts](#editors-and-scripts)
- [Associative collections](#associative-collections)
- [Image and byte-buffer values](#image-and-byte-buffer-values)
- [Geometry and owned C strings](#geometry-and-owned-c-strings)
- [Intentional dynamic instance properties](#intentional-dynamic-instance-properties)

For implementation and narrow include paths, see the
[reflection implementation map](architecture.md#reflection-implementation-map).

## Default values

```cpp
#include <lo6rs/lo6rs.hpp>
using namespace lo6rs;

auto opacity_ptr = integer_type<int>(0, 100, 100);
auto probability_ptr = integer_type<int>(0, 100, 50);
auto visible_ptr = boolean_type(true);
auto label_ptr = value_type(std::string("Untitled"));
auto scale_ptr = float_type<double>(0.0, 10.0, 1.0);
int value = lo6rs::memory::any_cast<int>(opacity_ptr->defaultValue()); // 100
opacity_ptr->resetValue(&value); // already-constructed native storage only
```

Defaults participate in semantic descriptor equality, so `opacity` and
`probability` are different types for the purpose of interning and type-specific
editor selection. Explicit bounded scalar defaults are validated at declaration.
Without an explicit scalar default, choose zero if legal, otherwise the nearest
bound to zero. For ordinary copyable value types, native value initialization is
the fallback; `value_type(initial)` explicitly configures a plain value descriptor
for a copyable, equality-comparable type. The supplied `T` must have its usual
paired serialization codecs to be used as a serialized property. A custom
semantic descriptor may override `defaultValue()` and include the default in
`equals()`. Fixed arrays compose element defaults; sequences are initially empty,
optionals disengaged, and nullable pointers and indices null. Enumeration defaults
are described below. Non-nullable references, noncopyable values and other types
without a valid context-independent default can throw when asked for a boxed
default. The library does not select a resource or fabricate an object lifetime.
Void has no stored value. Stateful PMR native values use the LO6RS provider when
producing default snapshots, within the allocator support described in [memory.md](memory.md).

Three concepts are intentionally independent:

| Concept | Example |
|---|---|
| Type default | Opacity defaults to 100 |
| Native constructor/member initializer | A creature begins with 20 energy |
| Function parameter default | `heal` with no amount supplied uses 10 |

Native C++ constructors and class factories retain their existing initialization
semantics. `CProperty::reset(object)`, `CType::resetValue(initialized_storage)`,
`editor::CSession::reset(property)` and `insertDefault(collection, index)` are
explicit uses of type defaults. The editor records reset and insertion in the
ordinary undo history. Intentional dynamic properties reset to their registered
type default with the same undo/redo contract; inferred unknown properties do
not have authoritative defaults. Managed properties still use their registered setter.
This is not raw-memory construction, universal noncopyable-value support, or
an implicit reset of omitted serialized fields. `readDefault(stream, ...)` is the
existing parser for a value without a current snapshot; it does not mean "return
the semantic default". Missing fields still follow the selected serialization
schema/compatibility profile.

## Properties and function parameters

Properties expose an internal name, human-readable name, descriptor and typed
member access. `property.offset(object)` reports a byte offset relative to the
complete live native object; it is a diagnostic, not a persistent offset or ABI
contract. It is calculated from the actual addresses, including inherited
members, rather than assuming C++ `offsetof` is valid on polymorphic classes.

Each `CParameter` has `m_pType`, `m_passing`, `m_internalName` and an optional boxed
`m_defaultValue`; it has no human-readable name or storage offset. Register
actual parameter names explicitly using `parameter`:

```cpp
struct CActor : CObject {
    int m_energy = 20;
    int heal(int amount) { m_energy = std::min(100, m_energy + amount); return m_energy; }
    LO6RS_DECLARE_CLASS(CActor, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CActor, "Actor", "Actor")
    LO6RS_PROPERTY_NAMED(m_energy, "energy", "Energy", integer_type<int>(1, 100, 20));
    LO6RS_METHOD(heal, "Heal", integer_type<int>(1, 100),
                 parameter("amount", integer_type<int>(1, 30, 5), 10));
LO6RS_END_CLASS()
```

Here the amount's type default is 5, but invoking the reflected method with no
arguments uses 10. Supplying an explicit argument takes precedence. A parameter
without an independent default is required; the type default is never silently
substituted. A method accepts between `requiredParameters()` and
`parameters().size()` positional arguments. Names must be nonempty and unique;
required parameters must precede optional ones. Value and const-reference
parameters can have copyable default values. Mutable references cannot use a
boxed default: they require an actual mutable native reference. Default metadata
is validated before publication; explicit arguments are validated before invocation.
The legacy method registration form still works with required parameters named
`arg0`, `arg1`, etc. Supply all names using `parameter(...)` when using the new
form. Named metadata does not imply named-call syntax. Script overload groups
are selected by ILCPL native scoring; semantic descriptors add validation to
the selected signature. Invocation-only methods do not require a CType; see
[the integration contract](ilcpl-integration.md#native-signatures-and-registration).

## Enumerations

`CEnumeratedType<T>` (formerly `CEnumType<T>`, retained as an alias) describes
named discrete values over a C++ enum or ordinary non-Boolean integral storage.
For example:

```cpp
enum class Behavior : std::uint8_t { IDLE = 0, FORAGING = 2, FLEEING = 7 };
auto behavior_ptr = enum_type<Behavior>({
    {Behavior::IDLE, {"idle", "Idle"}},
    {Behavior::FORAGING, {"foraging", "Foraging"}},
    {Behavior::FLEEING, {"fleeing", "Fleeing"}}
}, Behavior::FORAGING);
```

Names and codes must be unique, and the configured default must be a legal
choice. If omitted, the first declared choice is the default (not necessarily
zero). `enum_type<int>` can describe the same semantics without a C++ enum.
`enum_type(static_labels, chosen_default)` also supports compile-time labels.
`choices()`, `enumValue(internal_name)` and `enumName(boxed_value)` expose the
vocabulary. Human-readable serialization uses human-readable choice names; Binary and Wire now use programmatic choice names for semantic enumerations. Scripts use internal names. Invalid codes and names are rejected. This preserves named choice identity even when the native code changes. Consumer formats can explicitly choose a historical numeric encoding or supply a stable external mapping. Raw C++ enum codecs without a semantic descriptor have no named vocabulary and retain their integral representation.

A choice may use `{"seekingFood"}` instead of `{"seekingFood", "Seeking Food"}`. The one-argument `CName` constructor uppercases an initial ASCII lowercase letter and inserts spaces before subsequent ASCII capitals; digits and non-ASCII bytes are unchanged. Explicit labels remain authoritative, e.g. `{"maxHP", "Maximum HP"}`. Generated labels participate in the same duplicate checks and persistence semantics.

## Packed fields

Include `<lo6rs/bitfield.hpp>` or the umbrella header. The type is a single
unsigned integral storage unit of at most 64 bits. Offsets are measured from
the least-significant bit, independent of native machine byte order. Each field
has both names, its bit offset and width, and its semantic `CType`. A field's
boxed native type can be wider than its bit width.

```cpp
auto status_ptr = bitfield_type<std::uint16_t>({
    {{"visible", "Visible"}, 0, 1, boolean_type(true)},
    {{"behavior", "Behavior"}, 1, 3, behavior_ptr},
    {{"bias", "Bias"}, 4, 4, integer_type<int>(-8, 7, -3)},
    {{"energy", "Energy"}, 8, 7, integer_type<unsigned>(0, 127, 85)}
});
auto packed = status_ptr->defaultValue();
packed = status_ptr->bitfieldSet(packed, "bias", -8);
int bias = lo6rs::memory::any_cast<int>(status_ptr->bitfieldGet(packed, "bias"));
```

`CBitfieldType<U>` validates a declaration, composes its default from its
field-type defaults, and supports named boxed access without fabricating a
pointer to an individual bit. Field types must be Boolean (exactly one bit),
signed/unsigned integer descriptors, or enum descriptors. Widths must fit
both the field's native representation and the containing storage. Invalid
widths, overlaps, duplicate names, impossible defaults and enum codes that
cannot fit are rejected at declaration. Runtime values must satisfy both their
semantic bounds and the bit-width representation. Signed values use explicit
two's-complement extraction, including the 64-bit signed minimum. Unassigned
bits are reserved zero; nonzero reserved bits are rejected rather than silently
lost. There is no dependence on compiler-defined C++ bitfield layout.

The complete packed value is validated before editing, and the candidate is
validated before assignment. Adjacent fields remain unchanged. To recover a
native value corrupted outside reflection, reset the entire value rather than
attempting individual edits on an invalid value. `bitfieldMembers()` and
`bitfieldMember(name)` expose field metadata; no address is exposed. Metadata
snapshots report member names, widths, offsets and associated types without
constructing arbitrary application defaults.

For example, the readable Text representation is a structured named value:

```text
{
  "Visible" = true;
  "Behavior" = "Foraging";
  "Bias" = -8;
  "Energy" = 85;
}
```

All fields must be present exactly once. Text accepts field reordering; readable
codecs without a next-field facility use declaration order. Unknown, duplicate,
missing or invalid fields are rejected. Binary and Wire encode semantic fields individually when the descriptor includes an enum, so native codes and bit positions can change without changing the logical choice. Purely numeric packed descriptors still encode the packed unsigned storage through the integral codec.

## Editors and scripts

Register the native packed member with `LO6RS_PROPERTY` as usual. Existing
serialized-value editors can display/edit the entire structured value. For a
field-specific UI use `editor::CSession::bitfieldValue`, `editBitfield` or
`editBitfieldText`; the packed property is the transaction unit, so undo/redo
restores the whole prior value. No specific GUI backend is required. Automatic
checkbox/dropdown widgets in every graphical backend are not yet implemented.

The engine-independent scripting session exposes `getBitfield(token, property,
member)` and `setBitfield(...)`. The complete packed value is a detached array
of semantic values in declaration order, not a live JavaScript proxy. Assigning
an entire array validates shape, types and values; modifying a returned array
in place does not mutate the native object until it is reassigned. The optional
Duktape adapter exposes a thin `lo6rsBitfield.get(object, property, member)` /
`lo6rsBitfield.set(object, property, member, value)` helper. The core owns the
field interpretation and validation. Both named access and whole-value
assignment enforce read-only object bindings and managed setters. Method
defaults apply to engine-neutral calls and adapter calls alike; passing `null`
or `undefined` explicitly is not omission of an argument.

See [ALife](../examples/alife/README.md) for a live packed status property,
[optional scripting](scripting.md) for the engine boundary, and
`tests/semantic_defaults.cpp` for positive and negative contracts. These APIs
are provisional. Arbitrary noncopyable reflected member construction is outside the current
required scope. Context-dependent reference defaults and rich specialized UI widgets remain open. Authoritative runtime-defined classes support ordinary typed defaults and trusted script-defined layouts; context-dependent runtime construction and persistence of engine-owned closure state remain separate work. Enumeration labels may omit the human-readable name; `CName{"seekingFood"}` derives `Seeking Food` deterministically. Explicit labels override this behavior.

## Associative collections

`map_type<K,V>(key_type, mapped_type)` and
`unordered_map_type<K,V>(key_type, mapped_type)` reflect ordinary native maps,
including supported PMR variants. Their entries are key/value pairs rather
than indexed sequence elements. The initial key vocabulary is integral,
enumeration and standard/provider/PMR strings; native ascending comparators
and standard equality semantics are required. Arbitrary stateful comparators,
mutable object keys and floating-point keys are not accepted by these codecs.

Each entry uses exactly two framed elements, using the selected format's
ordinary sequence hooks; unordered maps emit in ascending key order, independent
of bucket order. Duplicate keys and invalid descriptors/values fail before
assignment. Reflected replacement constructs a new container with the
existing destination allocator, then swaps it into place. This supports
copy-constructible but deliberately nonassignable mapped values, such as
`CResourceIndex` and vectors of indices, without relying on a standard library's
map node-reuse strategy. A native `CObject` with such members must likewise
implement its own copy assignment by staging replacement collections (see
ALife's `CGenome`); an implicit container assignment is not portable.
`CType::entries`, `composeEntries`, `mapSet`, `mapErase` and
`mapRename` return snapshots or staged values. `editor::CSession` provides
`setMapEntry`, `eraseMapEntry` and `renameMapKey` with normal undo/redo.
Script values use arrays of `[key, value]` pairs, including nonstring keys.
Mapped values participate in graph traversal, native-base discovery, embedded
recovery and resource-reference visits; map keys are not mutable navigation
addresses. Key-based navigation into mapped objects and specialized GUI map
widgets are not yet implemented. No default encoding for preexisting types changed.

## Image and byte-buffer values

`<lo6rs/image.hpp>` provides `CByteBuffer` (owned provider-backed bytes) and
`CImage` (dimensions, named pixel format, packed pixel bytes and optional inline
RGBA palette). `byte_buffer_type()` and `image_type()` are normal copyable
semantic descriptors; typed replacement participates in ordinary editor undo.

```cpp
const std::array<std::uint8_t, 8> rows{1, 2, 3, 0, 4, 5, 6, 0};
auto image = lo6rs::CImage::fromRows(1, 2, lo6rs::PixelFormat::RGB8, rows, 4);
// image.m_pixels.m_bytes == {1, 2, 3, 4, 5, 6}; padding is not persistent.
```

Images use packed top-to-bottom rows, left-to-right pixels. Supported layouts
are `indexed8`, `rgb565-le`, `rgb8`, `rgba8`. The palette is inline straight-alpha
RGBA8, 1–256 entries for a nonempty indexed image. Indices must be in range.
RGB565 words are little endian; channel byte order is explicit, alpha straight;
color space is unspecified. A named palette resource can be modeled separately
in the consumer class. Empty dimensions must both be zero. No native texture,
renderer or SDK handle is part of persistent data.

`CContext::m_maxBlobBytes` (default 16 MiB) bounds bulk values and the combined
image pixels/palette, independently of ordinary sequence counts. Hex fallback
also respects `m_maxString` (two characters per byte). Reads check dimensional
arithmetic and byte limits before allocating and validate exact payload size,
palette size and indices before replacing a destination. The optional editor
can replace an image with a validated owned value; image preview/crop widgets
and application-specific scripting conversions are not built in. Custom
script value conversion registration works for these descriptors.

## Native assignment

Typed property assignment uses native storage directly for descriptors that
explicitly support it. Managed setters, self-assignment and custom descriptors
without that capability retain the existing boxed-value path. Fixed-array
assignment and restoration use the element descriptor's native assignment
hooks, which default to its previous boxed snapshot behavior. Array assignment
retains the rollback snapshot and semantic validation.

## Geometry and owned C strings

`CPoint2<T>` and `point_type<T>(component)` expose two real native components
through the fixed-array contract, including component validation, scripting and
editing. Component enumeration snapshots the actual native members, without
first boxing a temporary array. Geometry descriptors also reuse the typed array
composition, default and read helpers without boxing the intermediate array.
`polygon_type` is an ordinary ordered sequence of points; it does not
impose a winding or topology policy. `CRgba8` / `rgba8_type()` represent four
8-bit channels, with opaque alpha as the semantic default. These are reusable
semantic values, not a claim about historical Velocity struct layouts.

`CString` / `cstring_type()` represent nullable owned NUL-terminated text.
Null and empty are distinct. Explicit copies from valid C strings are supported;
embedded NULs and over-limit strings are rejected. No writable raw pointer or
borrowed lifetime is exposed. Scripting and ordinary serialization use the
nullable string value contract.

## Intentional dynamic instance properties

`configure_dynamic_properties({{"label", string_type()}, {"count", integer_type<int>()}})`
selects an immutable, process-wide title vocabulary before title I/O. By default
it is disabled, with no dynamic allocation in ordinary objects. The vocabulary
is shared by all `CObject` instances, including authoritative runtime classes.
The vocabulary rejects an empty or duplicate tag, null descriptors, descriptors
without owned-value support, zero-sized storage and zero or non-power-of-two
alignment before it is installed. These are the same layout preconditions used
by independently allocated runtime values and authoritative runtime properties.
Custom descriptors remain responsible for accurately reporting native layout
and constructing a valid lifetime.

An entry has a name, explicit stable type tag and an owned typed `CRuntimeValue`;
there is no implicit inference, class mutation, or missing-definition warning.
Two objects may use the same entry name with different registered types.
Native names (programmatic and human), recovered names, duplicates and the
reserved section name may not be shadowed. `addDynamicProperty`,
`setDynamicProperty`, `eraseDynamicProperty`, `renameDynamicProperty` and
`dynamicProperties()` provide explicit access. Retyping is erase/add, not an
implicit coercion. Configure once at title startup; simultaneous different title
vocabularies and reconfiguration are not supported by this implementation.

Dynamic entries participate in `reflected_properties`, `reflected_property`,
ordinary typed editing, scripting, graph discovery, tree reconstruction and
resource retention. `CReflectedPropertyView::dynamic()` distinguishes them from
promoted recovery fields; view addresses are borrowed until mutation. Editor
`addDynamic`, `eraseDynamic` and `renameDynamic` are undoable; the undo record
retains value snapshots (and thus any owning references). There is no separate
writable raw pointer or native member offset. Application-specific physical
section syntax and specialized UI remain separate extension work.
