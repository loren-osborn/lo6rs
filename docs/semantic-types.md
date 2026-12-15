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
- [Localized strings and semantic identity](#localized-strings-and-semantic-identity)
- [Discriminated variants](#discriminated-variants)
- [Intentional dynamic instance properties](#intentional-dynamic-instance-properties)
- [Compile-time capabilities (descriptor authors)](#compile-time-capabilities)
- [Live type descriptor inspection](#live-type-descriptor-inspection)

For ordinary properties, start with defaults and the descriptor factories.
The [collection guide](collections.md) covers list/map storage choices.
The later compile-time capability section is for custom descriptor authors
and generic descriptor consumers, not a prerequisite for declaring a property.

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
member access. Native complete-object offsets are not part of the property API;
use the adjusted live member address instead. Physical stream offsets are separate.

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

For positional storage, the [collection guide](collections.md) covers `CVirtualList`, `CFixedList`, `CVariableList` and native array/vector descriptors. The LO6RS-native map interface remains a separate roadmap item.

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

`<lo6rs/byte_buffer.hpp>` provides `CByteBuffer` (owned provider-backed bytes)
and `byte_buffer_type()` independently of image policy. The ALife example owns
its own `alife::CImage` (dimensions, named pixel format,
packed pixel bytes and optional inline RGBA palette), defined in
[`examples/alife/model/image.hpp`](../examples/alife/model/image.hpp).
`lo6rs::byte_buffer_type()` and `alife::image_type()` are normal copyable
semantic descriptors; typed replacement participates in ordinary editor undo.

```cpp
const std::array<std::uint8_t, 8> rows{1, 2, 3, 0, 4, 5, 6, 0};
auto image = alife::CImage::fromRows(1, 2, alife::PixelFormat::RGB8, rows, 4);
// image.m_pixels.m_bytes == {1, 2, 3, 4, 5, 6}; padding is not persistent.
```

Images use packed top-to-bottom rows, left-to-right pixels. Supported layouts
are `indexed8`, `rgb565-le`, `rgb8`, `rgba8`. The palette is inline straight-alpha
RGBA8, 1–256 entries for a nonempty indexed image. Indices must be in range.
RGB565 words are little endian; channel byte order is explicit, alpha straight;
color space is unspecified. A named palette resource can be modeled separately
in the consumer class. Empty dimensions must both be zero. No native texture,
renderer or SDK handle is part of persistent data.

`CSerializationLimits::m_maxBlobBytes` (default 16 MiB) bounds bulk values and the combined
image pixels/palette, independently of ordinary sequence counts. Hex fallback
also respects `m_maxString` (two characters per byte). Reads check dimensional
arithmetic and byte limits before allocating and validate exact payload size,
palette size and indices before replacing a destination. The optional editor
can replace an image with a validated owned value; image preview/crop widgets
and application-specific scripting conversions are not built in. Custom
script value conversion registration works for these descriptors.

### Application-owned frame classes

The concrete image abstraction has moved out of the core. `CByteBuffer` is a
generic facility; the ALife example retains its own native image codec for
historical compatibility. A new application need not use it.

This example uses only ordinary reflected properties and generic bulk storage.
It defines a grayscale frame with one byte per pixel; the dimensions and pixel
interpretation are application policy. Cross-property validation is explicitly
performed before writing and after reading into a private candidate. It is not
implicitly supplied by individual `CType` constraints.

<!-- lo6rs-example: application_frame -->

```cpp
#include <lo6rs/byte_buffer.hpp>
#include <lo6rs/serialization/modes.hpp>
#include <cassert>
#include <cstdint>
#include <limits>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

using namespace lo6rs;
using namespace lo6rs::serialization;

namespace application {
struct CFrame : CObject {
    std::uint32_t m_width = 0, m_height = 0;
    CByteBuffer m_pixels;
    LO6RS_DECLARE_CLASS(CFrame, CObject);

    bool valid() const {
        if (!m_width || !m_height)
            return !m_width && !m_height && m_pixels.m_bytes.empty();
        return m_width <= std::numeric_limits<std::size_t>::max() / m_height &&
               m_pixels.m_bytes.size() == std::size_t(m_width) * m_height;
    }
};
LO6RS_BEGIN_CLASS(CFrame, "Application frame")
LO6RS_PROPERTY(m_width, "Width", integer_type<std::uint32_t>());
LO6RS_PROPERTY(m_height, "Height", integer_type<std::uint32_t>());
LO6RS_PROPERTY(m_pixels, "Pixels", byte_buffer_type());
LO6RS_END_CLASS()
} // namespace application

int main() {
    application::CFrame source;
    source.m_width = 2;
    source.m_height = 1;
    source.m_pixels.m_bytes = {0, 255};
    assert(source.valid());
    CSerializationRegistry registry;
    for (auto mode : {DefaultSerializationTypes::TEXT,
                      DefaultSerializationTypes::BINARY,
                      DefaultSerializationTypes::WIRE}) {
        const auto bytes = source.serialize(mode, registry);
        std::istringstream input(bytes + "!");
        application::CFrame candidate;
        candidate.deserialize(input, bytes.size(), mode, registry);
        assert(candidate.valid() && candidate.m_width == 2 &&
               candidate.m_pixels == source.m_pixels && input.get() == '!');
    }
    // Independent application policy, without changing the frame definition.
    registry.registerClassDocument(DefaultSerializationTypes::BINARY,
        application::CFrame::GetStaticClassInfo(), CDocumentConfiguration::packed());
    auto packed = source.serialize(DefaultSerializationTypes::BINARY, registry);
    std::istringstream input(packed);
    application::CFrame restored;
    restored.deserialize(input, packed.size(), DefaultSerializationTypes::BINARY, registry);
    assert(restored.valid() && restored.m_pixels == source.m_pixels);
    restored.m_width = 3;
    assert(!restored.valid());
}
```

For custom legacy image layouts, the [ordered structural layer](record-layouts.md)
provides physical composition independently of storage. See the
[compound reflected frame example](record-layouts.md#compound-values-derived-metadata-and-record-invariants)
for independent byte-buffer encodings, derived lengths and cross-property
validation. Nested custom object layouts remain a migration prerequisite.
Neither example promises legacy `CImage` file bytes.

### Migrating the former core image implementation

The former core `CImage`, `PixelFormat`, codec and `image_type()` now live in
[`examples/alife/model/image.hpp`](../examples/alife/model/image.hpp), under
`alife`, outside the installed library. Consumers may vendor the example
under the repository license or implement their own image value. The former
`<lo6rs/image.hpp>` and `<lo6rs/deprecated/image.hpp>` paths have been removed;
this is a source/API migration, not a file-format change. `TypeKind::IMAGE`
remains an available presentation category; it no longer implies a particular
Binary wire shape. The example descriptor explicitly declares `image-v1`
using the [Binary schema capability](configured-binary.md#composition-vocabulary)
for the unchanged codec. New application images should use ordinary reflected
properties and application-owned layouts as shown above. The generic
`CByteBuffer` is not deprecated.

Point, line, rectangle, polygon and color facilities are not deprecated by this change.
Their planned implementation migration preserves their concepts and existing default
representations.


## Native assignment

Typed property assignment uses native storage directly for descriptors that
explicitly support it. Managed setters, self-assignment and custom descriptors
without that capability retain the existing boxed-value path. Fixed-array
assignment and restoration use the element descriptor's native assignment
hooks, which default to its previous boxed snapshot behavior. Array assignment
retains the rollback snapshot and semantic validation.

### Property-local validation

A reusable `CType` describes storage, semantic defaults and its codecs. A native
property may additionally impose an application-specific restriction without
changing the descriptor, class identity, dictionary schema or physical bytes:

```cpp
LO6RS_PROPERTY(m_cell, "Cell", object_type<CPoint<int>>());
LO6RS_PROPERTY_CONSTRAINT(m_cell, [](const CPoint<int>& point) {
    if (point.m_x < 0 || point.m_x > 63 || point.m_y < 0 || point.m_y > 63)
        throw std::invalid_argument("cell coordinate outside the grid");
});
```

Register the callback after the member, before publishing the class. For
programmatic registration, use `CClassInfo::addPropertyConstraint<T>(name,
validator)` with the exact native type. One callback is allowed per own,
writable, non-managed native property. It must be deterministic and inspect the
proposed value without mutation or other side effects; throw to reject it.
A callback is executable-local policy, not a portable schema declaration or an
editor range hint.

`CProperty::validate` and `validateBoxed` check both policies;
`validateConstraint` checks only the additional property constraint. Reflected
assignment (including typed `set`, editor and scripting assignment), standard
reflected document writes/reads, compatibility-profile reconstruction and
reflected structural layouts enforce it. An omitted compatibility-profile field
still belongs to the native object and must satisfy its constraint. Ordinary
inline-object validation also checks the constraints of its children. Exact
rollback uses `restore`, not a new checked assignment. A CType's default is
unchanged; choose a valid default if the property must support reset.

This does not intercept direct C++ writes, raw addresses, independent edits of
borrowed child objects, arbitrary native methods or application-owned custom
codecs that bypass reflected operations. It does not yet publish numeric bounds
for nested editor paths or support runtime declarations or managed setters.
Historical codecs retain their independent wire constraints. ALife now uses
canonical reflected geometry with explicit physical and interaction bindings.

### Independent reflected-field representation

A native property may use an independent physical descriptor with exactly the
same native storage type. For example, ALife keeps historical array bytes without presenting the array
as its semantic CType. The following fragment uses the
[example-owned historical geometry helper](legacy-geometry.md), not an installed
legacy API:

```cpp
LO6RS_PROPERTY(m_cell, "Cell", object_type<CPoint<int>>());
LO6RS_PROPERTY_FIELD_TYPE(m_cell, legacy_point_type(integer_type<int>(0, 63)));
```

Register once after the property and before class publication, or call
`CClassInfo::setPropertyFieldType(name, descriptor)` with its programmatic
name. Null, mismatched, inherited, runtime, read-only and managed bindings
are rejected. `CProperty::type()` remains the native semantic descriptor;
`fieldType()` returns the ordinary physical descriptor (or the semantic one
if no binding is registered). `hasFieldType()` reports an explicit binding.
Ordinary reflected object bodies and Binary field dictionaries use that
physical descriptor, including profiles that merely rename a native field.
Custom profile adapters and explicitly compiled structural records retain
independent representations. The native semantic validation and property
constraint still apply, and both descriptors' replacement guards apply on
ordinary reflected reads. The selected codec must faithfully represent the
native storage; legacy codecs reject metadata they cannot retain. Automatic
permissive field substitution is not supported for an explicitly bound field.
Bindings are trusted executable-local declarations, not portable schemas.

## Geometry and owned C strings

`CPoint2<T>` and `point_type<T>(component)` expose two real native components
through the fixed-array contract, including component validation, scripting and
editing. Component enumeration snapshots the actual native members, without
first boxing a temporary array. Geometry descriptors also reuse the typed array
composition, default and read helpers without boxing the intermediate array.
`CLine2<T>` / `line_type(component)` represent two points, `m_start` and
`m_end`. `CRect<T>` / `rect_type(component)` represent two opposing corners,
`m_first` and `m_second`, without assuming a coordinate-system orientation or
imposing a corner order. Both compose point descriptors and expose their two
points through the fixed-array operations. `polygon_type` represents an ordered
sequence of points, without imposing a winding or topology policy. `CRgba8` /
`rgba8_type()` represent four 8-bit channels, with opaque alpha as the semantic
default. The point, line, rectangle, polygon and color descriptors have explicit
`SemanticKind` identities while retaining their structural array or sequence
contracts. Polygon descriptors compare unequal to ordinary sequences of the
same points. Existing point, polygon and color wire layouts are unchanged.
These are reusable semantic values, not a claim about historical external
struct layouts.

`CString` / `cstring_type()` represent nullable owned NUL-terminated text.
Null and empty are distinct. Explicit copies from valid C strings are supported;
embedded NULs and over-limit strings are rejected. No writable raw pointer or
borrowed lifetime is exposed. Scripting and ordinary serialization use the
nullable string value contract.

For complete legacy documents, use the explicit [historical geometry compatibility profile](legacy-geometry.md)
to reconstruct old native values into ordinary reflected members without
changing the modern semantic class or silently switching formats.

### Reflected points, lines and rectangles

Include `<lo6rs/point.hpp>` for `CPoint<T>` and
`<lo6rs/reflected_geometry.hpp>` for `CLine<T>` and `CRectangle<T>`.
All three are ordinary reflected CObjects with exact native class identities,
using fixed-width integer coordinates or `float`/`double`. Points expose
`m_x` and `m_y`; lines expose `m_start` and `m_end`; rectangles expose
`m_first` and `m_second`. Each line or rectangle endpoint is itself a
reflected point, described by `object_type<CPoint<T>>()`. None of these
classes assumes a coordinate system orientation, winding or corner order.
Register each needed template specialization by calling `GetStaticClassInfo()`
during bootstrap before reading a document that names that class. The
persistent class name uses a fixed-width type spelling (e.g.
`lo6rs::CPoint<std::int32_t>`), not a compiler's RTTI spelling.

The compact direct Text, packed Binary and Wire defaults use the same
sequence framing as the native geometry values above. Text additionally
composes the [optional dynamic suffix](record-layouts.md#optional-text-dynamic-property-extension),
without changing the bytes of undecorated values. A line or rectangle
prepares its endpoint bodies against the caller's registry. A selected
endpoint representation must be an inline structural body compatible with the
outer sequence grammar; an independent document plan is rejected. Previously
prepared parent plans retain their endpoint selections. As with color,
ordinary document traversal retains its default behavior unless the caller
opts into [native Text nested class selection](named-serialization.md#opt-in-nested-text-document-bodies).

<!-- lo6rs-example: reflected_geometry -->

```cpp
#include <lo6rs/reflected_geometry.hpp>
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
    Line line{{-3, 4}, {1, -2}};
    CSerializationRegistry registry;
    const auto original_ptr = registry.select(line, Mode::WIRE);
    const std::string original("\x02\x02\x05\x08\x02\x02\x03", 7);
    assert(original_ptr->encodeObject(line) == original);

    // Choose Y then X, signed 16-bit big-endian, with no endpoint envelope.
    CReflectedRecordLayout layout(Point::GetStaticClassInfo());
    const auto coordinate = record_integer<std::int32_t>(
        fixed_width_integer(2, StreamByteOrder::BIG_ENDIAN_ORDER));
    layout.value("m_y", coordinate).value("m_x", coordinate);
    registry.registerClassLayout(Mode::WIRE, layout);
    const std::string bytes("\x02\x00\x04\xff\xfd\xff\xfe\x00\x01", 9);
    assert(line.serialize(Mode::WIRE, registry) == bytes);
    assert(original_ptr->encodeObject(line) == original);
    Line restored;
    std::istringstream in(bytes + "!");
    restored.deserialize(in, bytes.size(), Mode::WIRE, registry);
    assert(restored == line && in.get() == '!');
    std::istringstream truncated(bytes.substr(0, 8));
    bool rejected = false;
    try {
        restored.deserialize(truncated, 8, Mode::WIRE, registry);
    } catch (const CLegacyException&) {
        rejected = true;
    }
    assert(rejected && restored == line);
}
```

Use `object_type<CPoint<T>>()` for an ordinary reflected property. For a
previously array-shaped point property, `legacy_point_type(coordinate_type)`
(in the [example-owned helper](legacy-geometry.md))
retains the old semantic schema, coordinate constraints and physical body
while the stored native value is now a CObject. It is a transitional binding,
not a class override dispatch point. The fixed body rejects unrepresented
metadata on write. The default point class itself uses the full finite
coordinate bounds of its specialization; narrower constraints remain a
property-specific responsibility. Existing `CPoint2<T>`, `CLine2<T>`, `CRect<T>`
and the native polygon descriptor remain useful for lightweight storage
and independent format qualification. The reflected polygon uses the [unified list hierarchy](collections.md). Equality of these geometry values compares geometric coordinates,
not dynamic or retained metadata; serialization separately enforces its
[metadata preservation contract](record-layouts.md#object-metadata-preservation).

### Reflected polygons

`<lo6rs/polygon.hpp>` defines `CPolygon<T>`, an ordinary reflected CObject with
one property, `m_vertices`, of type `CVariableList<CPoint<T>>`. The list itself
is not a CObject. Its element type is the definite reflected point class,
and it exposes `CVirtualList` access. The class does not impose minimum
cardinality, convexity or winding rules. Applications can impose their own
geometric constraints. Template specializations have canonical names such as
`lo6rs::CPolygon<std::int32_t>` and must be registered before factory reads.

The default direct Text, packed Binary and Wire bodies retain the previous
native polygon bytes for undecorated coordinates. The list is the entire
primary body, not an extra array wrapped around another array. The Text
body retains optional dynamic properties on both the polygon and individual
points. Binary/Wire compact bodies reject unsupported metadata. Each vertex
representation is prepared against the active registry, including an
application's explicit point override. Previously prepared plans retain their
selected child layouts. An independent full document plan is not an inline
vertex body; selecting it as a child rejects without fallback.

<!-- lo6rs-example: reflected_polygon -->

```cpp
#include <lo6rs/polygon.hpp>
#include <cassert>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()
using namespace lo6rs;
using namespace lo6rs::serialization;

int main() {
    using Point = CPoint<std::int32_t>;
    using Polygon = CPolygon<std::int32_t>;
    using Mode = DefaultSerializationTypes;
    Polygon source({{-3, 4}, {1, -2}});
    CVirtualList& vertices = source.m_vertices;
    assert(vertices.size() == 2);
    const std::string compact("\x02\x02\x05\x08\x02\x02\x03", 7);
    assert(source.serialize(Mode::WIRE) == compact);

    configure_dynamic_properties({{"string", string_type()}});
    source.m_vertices.at(0).addDynamicProperty("Label", "string", std::string("Corner"));
    source.addDynamicProperty("Description", "string", std::string("Boundary"));
    auto text = source.serialize(Mode::TEXT);
    Polygon restored;
    std::istringstream in(text + "!");
    restored.deserialize(in, text.size(), Mode::TEXT);
    assert(restored == source && in.get() == '!');
    assert(restored.m_vertices.at(0).dynamicProperty("Label").m_value.get<std::string>() == "Corner");
    assert(restored.dynamicProperty("Description").m_value.get<std::string>() == "Boundary");
    bool rejected = false;
    try {
        (void)source.serialize(Mode::WIRE);
    } catch (const CLegacyException&) {
        rejected = true;
    }
    assert(rejected);

    // Select a more compact/readable vertex grammar for a Text polygon.
    CReflectedRecordLayout point(Point::GetStaticClassInfo());
    const auto coordinate = record_scalar<std::int32_t, CText>();
    point.textDelimitedFields('(', ')', ',').value("m_x", coordinate).value("m_y", coordinate)
         .textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL);
    CSerializationRegistry registry;
    registry.registerClassLayout(Mode::TEXT, point);
    auto specialized = source.serialize(Mode::TEXT, registry);
    std::istringstream alternate(specialized);
    restored.deserialize(alternate, specialized.size(), Mode::TEXT, registry);
    assert(restored == source && restored.m_vertices.at(0).dynamicProperty("Label").m_value.get<std::string>() == "Corner");
}
```

Use `object_type<CPolygon<T>>()` for a reflected polygon property. Ordinary
Text/Binary/Wire documents use ordinary reflected traversal by default.
Opt-in [native Text nested selection](named-serialization.md#opt-in-nested-text-document-bodies)
selects the polygon body as well as its explicit vertex layouts.
The legacy `polygon_type()` descriptor continues to describe native point
vectors. It does not automatically dispatch to the new class. ALife now uses
canonical reflected polygon properties, with `legacy_polygon_type()` bound
independently as a physical codec and indexed interaction view. The earlier
physical schema, coordinate bounds and indexed editing remain available.
See [legacy geometry](legacy-geometry.md#actual-consumer-migration-alife).

### Reflected color and application-defined representations

`<lo6rs/color.hpp>` provides `CColor`, an ordinary `CObject` with four
registered unsigned eight-bit channels (`m_r`, `m_g`, `m_b`, `m_a`). Alpha
initializes to 255. The class uses a generic ordered layout with sequence
framing for its compact direct Text, packed Binary and Wire defaults. An
application can select a different representation without changing the class.
The following complete program registers an unframed BGRA body for this same
class and verifies its default and alternate representations.

<!-- lo6rs-example: reflected_color -->

```cpp
#include <lo6rs/color.hpp>
#include <cassert>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()
using namespace lo6rs;
using namespace lo6rs::serialization;

int main() {
    CColor color{1, 2, 3, 4};
    CSerializationRegistry registry;
    constexpr unsigned int BGRA = 100;
    registry.registerMode(BGRA, CDocumentConfiguration::wire());
    auto layout = CReflectedRecordLayout::forClass<CColor>();
    auto byte = record_integer<std::uint8_t>(
        fixed_width_integer(1, StreamByteOrder::LITTLE_ENDIAN_ORDER));
    layout.value("m_b", byte).value("m_g", byte)
        .value("m_r", byte).value("m_a", byte);
    registry.registerClassLayout(BGRA, layout);
    const std::string bytes("\x03\x02\x01\x04", 4);
    assert(color.serialize(BGRA, registry) == bytes);
    assert(color.serialize(DefaultSerializationTypes::WIRE) ==
           std::string("\x04\x01\x02\x03\x04", 5));
    CColor restored;
    std::istringstream in(bytes + "!");
    restored.deserialize(in, bytes.size(), BGRA, registry);
    assert(restored == color && in.get() == '!');
    std::istringstream truncated(bytes.substr(0, 3));
    bool rejected = false;
    try {
        restored.deserialize(truncated, 3, BGRA, registry);
    } catch (const CLegacyException&) {
        rejected = true;
    }
    assert(rejected && restored == color);

    // Enable a title vocabulary, then attach instance-specific information.
    configure_dynamic_properties({{"text", string_type()}});
    color.addDynamicProperty("Label", "text", std::string("Sunset"));
    assert(registry.select(color, BGRA)->metadataCoverage().m_dynamicProperties ==
           DynamicPropertyCoverage::NONE);
    rejected = false;
    try {
        (void)color.serialize(BGRA, registry);
    } catch (const CLegacyException&) {
        rejected = true;
    }
    assert(rejected);

    // The default Text class policy has the optional typed metadata suffix.
    const auto text = color.serialize(DefaultSerializationTypes::TEXT, registry);
    assert(text.find(" + {") != std::string::npos);
    std::istringstream text_in(text + "!");
    restored.deserialize(text_in, text.size(), DefaultSerializationTypes::TEXT, registry);
    assert(restored == color && text_in.get() == '!');
    assert(restored.dynamicProperty("Label").m_value.get<std::string>() == "Sunset");

    // Explicitly select an ordinary reflected representation for Wire instead.
    registry.registerOrdinaryClassMode(DefaultSerializationTypes::WIRE, CColor::GetStaticClassInfo());
    auto plan_ptr = registry.select(color, DefaultSerializationTypes::WIRE);
    assert(plan_ptr->metadataCoverage().m_dynamicProperties ==
           DynamicPropertyCoverage::TAGGED_VOCABULARY);
    auto full = color.serialize(DefaultSerializationTypes::WIRE, registry);
    std::istringstream decorated(full);
    restored.deserialize(decorated, full.size(), DefaultSerializationTypes::WIRE, registry);
    assert(restored == color);
    assert(restored.dynamicProperty("Label").m_value.get<std::string>() == "Sunset");
}
```

Use `object_type<CColor>()` for ordinary reflected object properties, and
[explicit inline selection](record-layouts.md#embed-a-reflected-class-body-inside-another-layout)
when the enclosing layout should select the child's custom representation.
Ordinary document traversal does not yet select custom class bodies automatically.
For the example's historical array-shaped color properties, `legacy_color_type()`
in the [example-owned geometry helper](legacy-geometry.md) binds `CColor` to
the previous four-component schema and codecs. It is a qualification adapter,
not an installed library API or a class-policy dispatch point. It rejects unsupported
instance metadata rather than silently losing it. The [object metadata coverage
contract](record-layouts.md#object-metadata-preservation) is shared by the compact
layouts and this bridge. Choosing a full reflected body is explicit, never an
automatic fallback. The legacy lightweight
`CRgba8` and `rgba8_type()` remain available to native consumers. Direct
`CColor` serialization in the default Binary mode uses the compact packed
body, not a separate dictionary document. The Text default includes an
optional [dynamic suffix](record-layouts.md#optional-text-dynamic-property-extension).
The reflected polygon is described above; the native polygon descriptor remains available.

## Localized strings and semantic identity

`localization::localized_string_type()` describes `localization::CLocalizedString`
with a stable source key and context (not the translated UI text). The
`LOCALIZED_STRING` semantic kind distinguishes it from ordinary string and
plain native-value descriptors. Its existing native codec remains in use; the
compiled Binary layout identifies it as `localized-string`. See
[localization](localization.md) for translation lookup and collection.

`semanticKind()` is independent of `kind()` and native storage identity. It is
available to editor adapters and metadata inspection. Exact property- and
exact descriptor-specific editor registrations keep their existing precedence;
this change does not require new GUI widgets or introduce a semantic-kind
editor registry.

## Discriminated variants

Include `reflection/variant.hpp` (or the reflection umbrella) to declare an
explicit ordered variant of semantic descriptors over native `std::variant`
storage. Alternatives may repeat a native C++ type with different constraints:

```cpp
using Choice = std::variant<int, std::string, int>;
auto choice_ptr = variant_type(integer_type<int>(1, 10, 3), string_type(),
                               integer_type<int>(100, 200, 150));
Choice value = memory::any_cast<Choice>(choice_ptr->defaultValue()); // index 0, value 3
choice_ptr->assignValue(&value, choice_ptr->composeAlternative(2, 140));
// Index 2 is now active; index 0 would reject 140.
```

The `VariantDescriptor` concept and `CVariantCapability` expose ordered
alternative types, active index, boxed payload, composition and active storage.
Selection is explicit by zero-based ordinal, never inferred from a native type
or a conversion ranking. Defaults use the first descriptor's default.
Alternatives must be copy-constructible and nothrow move-constructible; the
current contract stages validated replacements and then emplaces the selected
alternative. Invalid indices, null descriptors, wrong boxed types, out-of-range
payloads and truncated input are rejected. The prior variant value survives
failed reads. Active child descriptors supply validation, snapshots, serialization
and owned-resource traversal. Native `std::variant` codecs share the same wire
shape; ordinary semantic descriptors use the selected child's codec and constraints.
No claim of general noncopyable alternatives or arbitrary allocator-aware nested
native variants is made.

Text, Binary and Wire encode the variant as a two-item sequence containing a
`uint32_t` ordinal and the selected child's encoded value. Configured Binary
records the ordered child layouts under `variant`. Reordering alternatives is a
schema change and needs an explicit translation. Graph handling visits the
active child and preserves shared object identities; metadata exposes each
alternative. Typed editors can replace the whole boxed variant and record undo.
Dedicated variant widgets, direct script-language variant conversions and map
keys of variant type are not part of this contract.

A declared native variant is **not** a contextual property override. The latter
has an unchanged compiled native member and a separate, optional per-object
[CFallbackValue](fallback-values.md) containing the recovered value; `CReflectedPropertyView` resolves
its effective descriptor. `declaredProperty()` exposes the original declaration
when it exists, while `nativeProperty()` remains null for an override; it is
not safe to use the native member as the effective value. Treating the member address as a native variant would
be invalid. Explicitly approved alternate descriptors can now include compound
and variant values via `CAssetContext::allowPropertyOverride`. This supplies a
context-local property/storage policy rather than a second native CType that
pretends to occupy the original member address. Automatic discovery of
arbitrary compound layouts, full persistent compatibility-environment replacement,
and explicitly safe native constraint relaxation remain separate work. Supported
runtime class declarations can now be saved using [portable schema](schema-definitions.md). See
[asset contexts](asset-contexts.md#explicit-compound-overrides).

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


## Compile-time capabilities

`CType` represents the common native storage, lifetime, semantic validation and
serialization contract. Specialized operations no longer require a virtual
method per operation on the base. Concrete descriptor types implement ordinary
methods, detected by concepts from `reflection/type_capabilities.hpp`. Use a
concrete descriptor when the caller knows the type:

```cpp
#include <lo6rs/reflection/scalar_types.hpp>

using namespace lo6rs;

template <NumericDescriptor D>
std::optional<CNumericBounds> bounds(const D& descriptor) {
    return descriptor.capNumericBounds();
}

CIntegerType<int> percent(0, 100, 50);
auto known = bounds(percent); // direct, statically resolved call
static_assert(PackedFieldDescriptor<CIntegerType<int>>);
static_assert(!PackedFieldDescriptor<CFloatType<double>>);
```

These concepts describe independent operations, not an inheritance hierarchy.
`PackedFieldDescriptor` accepts Boolean, enumerated and semantically bounded
integral storage; it deliberately excludes floating-point and plain unbounded
native descriptors that do not supply integer semantics. The concrete
`CBitfieldField` constructor uses this concept. Its existing erased
`TypedType<T>` overload instead validates the descriptor at runtime. Value
width, field range, enumeration choices and layout still require validation.

When only a `CType` is available (as with a reflected property), use its existing
nonvirtual facade, or test the runtime capability first:

```cpp
auto type_ptr = integer_type<int>(0, 100, 50);
if (type_ptr->hasCapability<CNumericCapability>()) {
    auto limits = type_ptr->numericBounds();
    // Inspect limits before selecting a presentation or an editor.
}
```

The `TypedType<T>` factories intentionally preserve their erased return types.
A concrete descriptor or a shared pointer to it retains compile-time resolution.
`CCapabilityType<Derived, Base>` (in `reflection/type_capability_bindings.hpp`)
uses constrained expressions to build immutable function tables for the
concrete implementation. The single virtual hook on `CType` selects that
shared table; `std::get` resolves the capability slot by type at compile time.
There is no per-instance allocation, search, registration or RTTI in capability
selection. An erased call has the hook and the function-pointer dispatch;
a concrete call can bypass both. Most grouped runtime capabilities indicate
that at least one operation exists, not that every operation in the group
exists; the facade preserves the previous empty/default/throw behavior for
unsupported operations. The variant group requires its full contract.

For custom descriptor authors: derive from `CNativeTypeBase<T>`
for common value operations. `CNativeType<T>` is now the final ordinary native
descriptor; `TypedType<T>` points to the extensible base. Existing custom
derivations and qualified base calls must migrate to `CNativeTypeBase<T>`.
The inherited equality contract for a custom descriptor is identity-only:
override `equals()` to intern instances by semantic configuration. A final
stateless descriptor can compare its own exact declared native class using
`object_cast`; stateful descriptors must additionally compare their settings.
The base preserves boxed storage hooks by default; optimized native lifetime
and assignment operations require explicit overrides. For specialized operations, derive instead from
`CCapabilityType<CMyDescriptor, CNativeTypeBase<T>>`, rename the old specialized
`override` methods to the corresponding `cap...` ordinary methods, and match
the signatures in the capability binding header. For example, implement
`capNumericBounds()` rather than overriding `numericBounds()`. Retain the
usual virtual lifetime, validation, equality and codec implementations.
Capability methods must not call their own erased facade recursively. This
changes the custom-subclass source and binary interface; rebuild all consumers.
The unused `isConst()` method has been removed; pointer constness retains its
separate `pointeeConst()` capability. Invocation-only `copyReference()` and
`objectReferenceFromValue()` also no longer belong to CType. `CMethod` generates
reference-result transport from the exact native return type; use
`method.copyReturnReference(result)` for a semantic snapshot or
`method.returnReferenceObject(result)` for a returned CObject identity. Native
method parameters and result qualifiers are calling-convention information,
not property-type capabilities. The base now has 28 virtual declarations
(including its destructor and capability-table hook), down from 69 before the
refactor. The retained hooks describe the common semantic, storage, lifetime
and I/O contracts, rather than every possible category-specific operation.
Independently defined compile-time
concepts need not inherit from CType at all. Runtime groups currently form a
fixed library vocabulary; arbitrary third-party runtime capability registration
is not claimed. Other existing reflection and native-type facilities still use
RTTI; this refactor does not make the entire library RTTI-free.

## Live type descriptor inspection

CType is now a CObject, while the value described by CType retains its original
native representation. Opt in to [self-reflection](self-reflection.md) to
inspect actual type identities and perform a checked cast to a registered
concrete descriptor without RTTI-based metaclass selection. Numeric metaclasses
expose exact native limits/defaults; the other concrete descriptor families can
be registered explicitly through the compile-time capability bridge. This does
not change the value-only codec or fallback storage contracts.
