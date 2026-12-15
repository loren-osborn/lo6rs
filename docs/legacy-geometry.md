# Reading legacy geometry into reflected objects

The historical point, color and polygon adapters are **example-owned** in
[`examples/support/lo6rs_example/legacy_geometry.hpp`](../examples/support/lo6rs_example/legacy_geometry.hpp),
not installed LO6RS APIs. ALife and the qualification tests use them to exercise
independent field representations and indexed interaction views. These
unreleased representations are useful tests, not permanent native format
commitments. New reflected properties do not require the adapters.

The modern `CColor`, `CPoint<T>`, `CLine<T>`, `CRectangle<T>` and `CPolygon<T>`
are ordinary reflected objects. A historical property can still be an array,
a sequence or an optional value rather than a reflected object body. Choose
its historical representation explicitly; do not replace the modern class's
semantic definition with the old storage shape.

## Complete documents: an explicit compatibility profile

Use the public `CSerializedField::adapt()` to define an application-owned
projection for a registered native member. Supply the historical CType,
including its scalar bounds, defaults and collection element types.
The ordinary compatibility-profile engine supplies the field order, names,
physical format, schema description, dictionaries and transaction. No new
geometry-specific parser or permanent descriptor for the modern class is
required. The modern property can use `object_type<CPoint<T>>()` (or the
appropriate ordinary collection descriptor).

<!-- lo6rs-example: legacy_geometry_profile -->

```cpp
#include <lo6rs/lo6rs.hpp>
#include <cassert>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()
using namespace lo6rs;
using namespace lo6rs::serialization;

struct CWaypoint : CObject {
    CPoint<std::int32_t> m_point;
    LO6RS_DECLARE_CLASS(CWaypoint, CObject);
};
LO6RS_BEGIN_CLASS(CWaypoint, "Waypoint")
LO6RS_PROPERTY(m_point, "Point", object_type<CPoint<std::int32_t>>());
LO6RS_PROFILE("legacy", "Legacy point", {
    (CSerializedField::adapt<CWaypoint, CPoint2<std::int32_t>>(
        "Point", point_type(integer_type<std::int32_t>(-10, 10)),
        [](const CWaypoint& owner) {
            CObjectMetadataCoverage::fixedFields().requireSupported(owner.m_point);
            if (owner.m_point.definitionObject() || owner.m_point.GetClassInfo().inspectionOnly())
                throw CError("inspection-only point");
            return CPoint2<std::int32_t>{owner.m_point.m_x, owner.m_point.m_y};
        },
        [](CWaypoint& owner, CPoint2<std::int32_t> value) {
            CObjectMetadataCoverage::fixedFields().requireSupported(owner.m_point);
            if (owner.m_point.definitionObject() || owner.m_point.GetClassInfo().inspectionOnly())
                throw CError("inspection-only point");
            owner.m_point = CPoint<std::int32_t>{value.m_x, value.m_y};
        }))});
LO6RS_END_CLASS()

int main() {
    CWaypoint waypoint;
    CContext historical;
    historical.select(CWaypoint::GetStaticClassInfo(), "legacy");
    CPreparedSerializationPlan plan(CDocumentConfiguration::text());
    const std::string bytes = "{\n    \"Point\" = [\n        -3;\n        4;\n    ];\n}";
    std::istringstream in(bytes);
    plan.readObject(in, bytes.size(), waypoint, historical);
    assert(waypoint.m_point == CPoint<std::int32_t>(-3, 4));
    assert(plan.encodeObject(waypoint, historical) == bytes);

    waypoint.m_point.m_x = 11;
    bool rejected = false;
    try {
        (void)plan.encodeObject(waypoint, historical);
    } catch (const std::exception&) {
        rejected = true;
    }
    assert(rejected);
}
```

The example-owned helper `legacy_geometry_field()` generalizes this projection
to exact coordinate types and native/modern pairs:
`CPoint2<T>`/`CPoint<T>`, `CLine2<T>`/`CLine<T>`, `CRect<T>`/`CRectangle<T>`,
`CRgba8`/`CColor`, and `std::vector<CPoint2<T>, A>`/`CPolygon<T>`. Optional
and vector wrappers compose the conversions recursively. Old array and
sequence descriptors keep the historical physical schema, including in
configured dictionary Binary. A historical class identifier can be selected
with `LO6RS_PROFILE_NAMED` or an explicitly installed compatibility profile;
that identifier is not a new global alias for the modern class.

The original descriptor validates the projected value on write and the
historical value on read. Those constraints apply to the historical profile;
applications must separately express their modern property constraints if they
need the same restrictions during ordinary editing or modern serialization.
The member must be a registered writable native property so the normal
transaction can restore it if a later field rejects. The adapter is for
value geometry, not for object-reference identities or runtime-defined
subclasses. It does not mutate class definitions or choose a representation
based on an unsuccessful parse.

Unsupported child metadata rejects on write and when replacing an existing
value on read, including metadata on line endpoints, polygon vertices and
optional/vector elements. The legacy fields have no place for that metadata.
The enclosing normal reflected transaction restores registered properties
on failure; a failed read need not rewind the input stream. Use a new modern
format explicitly to preserve additional metadata after migration. The old
reader's dynamic-property vocabulary and outer grammar must still match the
chosen historical profile; this adapter does not invent a vocabulary or
supplementary carrier. Native Text selected-body dispatch and compatibility
profiles currently require separate operations.

## Individual legacy bodies: compose the historical grammar

A standalone old point body can be read through a normal structural layout,
without any legacy CType or callback projection. For example:

```cpp
using Point = CPoint<std::int32_t>;
CReflectedRecordLayout point(Point::GetStaticClassInfo());
const auto coordinate = record_scalar<std::int32_t, CWire>();
point.sequenceFields<CWire>().value("m_x", coordinate).value("m_y", coordinate);
point.checkValues([](const CReflectedRecordLayout::CValues& values) {
    for (auto name : {"m_x", "m_y"}) {
        const auto value = values.get<std::int32_t>(name);
        if (value < -10 || value > 10)
            throw CError("historical coordinate constraint violated");
    }
});
CSerializationRegistry registry;
registry.registerClassLayout(DefaultSerializationTypes::WIRE, point);
```

This body intentionally has no dynamic suffix. Lines and rectangles can
compose exact point layouts, polygons can use the generic list binding, and
colors can bind four scalar channels. Different child layouts can enforce
property-specific historical constraints even when the semantic child class
is the same. This does not yet supply automatic nested Binary/Wire document
selection or replace the dictionary schema with a structural declaration.

## Frozen compatibility tests

The [historical fixture producer](../tests/fixtures/legacy-geometry/README.md)
was compiled against `de1906cd13f84941720ca3b82eb2dd3eca61ddab`, before the
reflected geometry migration. The 27 immutable fixtures contain 12 complete
legacy direct objects, trees and single-root graphs (Text, packed Binary,
Wire, dictionary Binary), plus 15 standalone geometry bodies (Text, packed
Binary and Wire). The modern [acceptance suite](../tests/legacy_geometry.cpp)
loads these files and compares exact output bytes, checks modern class identity,
optional and collection reconstruction, constraints, truncated inputs,
wrong profile selection, unsupported metadata and explicit modern-format
upgrades. These are synthetic historical LO6RS fixtures, not original game
asset files or qualification of every historical title/format.

## Actual consumer migration: ALife

ALife's fertility-zone vertices and terrain-preview boundary now store
`CPolygon<int>` with `CVariableList<CPoint<int>>` vertices. Persisted colors
and the optional ecological waypoint already use reflected values. The
native polygon and color properties now use `object_type<CPolygon<int>>()`
and `object_type<CColor>()`; waypoint uses `optional_type(object_type<CPoint<int>>())`.
Independent `setPropertyFieldType` bindings preserve the historical physical
schema and default bytes. Separate `setPropertyInteractionType` bindings retain
indexed editor paths and rich-script arrays (0–63 for fertility zones and
waypoints, 0–64 for preview boundaries). The modern property validators also
check those bounds, independently of either binding. The lightweight native
point used by containment queries is unchanged. Legacy descriptors remain as
physical and interaction adapters, not canonical semantic property types.
The legacy interaction adapters reject editing values with metadata they
cannot preserve; semantic native assignment is not restricted by their layout.

The three application classes also provide an explicitly selectable
`legacy_geometry` compatibility profile using historical field descriptors.
For example:

```cpp
CContext historical;
historical.select(CFertilityZone::GetStaticClassInfo(), "legacy_geometry");
historical.select(CTerrainPreview::GetStaticClassInfo(), "legacy_geometry");
historical.select(CEcologicalCreature::GetStaticClassInfo(), "legacy_geometry");
```

The independent ALife model contract reads the 36 frozen
[pre-migration ALife fixtures](../tests/fixtures/alife-geometry/README.md)
through the existing default document representation and explicit profiles.
It checks exact bytes, geometry and resource values, truncation, indexed
edits, script arrays, distinct bounds, canonical class identity and undo. The fixture
producer uses the historical revision, not the
migrated implementation.

## Replacement preservation for legacy collection elements

`CType::requireReadReplacement()` checks initialized storage before a read
replaces contents. Legacy component and polygon views reject unrepresentable
metadata; array, sequence, optional, variant, associative, positional-list and
map descriptors propagate that check to contained values. Thus even reading
an empty collection cannot bypass a legacy element's metadata refusal.
This check is separate from ordinary value validation: a read may correct an
out-of-range old coordinate. Ordinary descriptors default to no special
replacement restriction; this is not universal recursive object or reference
preservation. Custom adapters still express their own constraints.

The native ALife fertility polygon, preview polygon and optional waypoint now
also declare independent [property-local validation](semantic-types.md#property-local-validation)
callbacks. They enforce the modern grid bounds without rejecting metadata that
merely exceeds the historical representation. The historical descriptors
continue to enforce their own wire constraints and retain indexed presentation.
Next separate indexed presentation and default physical field selection, then
switch to ordinary reflected descriptors where qualified. This does not promote
a new default document format or complete automatic nested Binary/Wire dispatch.
