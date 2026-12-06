# Boundary values and binding capabilities

`BoundaryValue` is the initial engine-neutral value vocabulary. Its direct
alternatives are `CNull`, Boolean, `CNumber`, `std::pmr::string` and
`CEnumerationValue`. Native object and callable handles will be added in
Phase C. No particular SDK is required to use the vocabulary.

A `CNumber` carries a `NumericStorage` (signed 64-bit integer, unsigned 64-bit
integer or `long double`) and independent `CNumericPreference` metadata. The
transport preserves every signed and unsigned 64-bit integer without a
floating-point round trip, and floating values within the native `long double`
representation. Infinity, NaN and negative zero are transported unchanged
where supported. This does not yet decide whether any destination accepts
these values; conversion viability belongs to B5. Arbitrary precision and
wider-than-native floating values are not supported in this initial milestone.

The binding supplies the source category and optional semantic width in
bits. `CNumericCapabilities::describe` applies its category, signedness and
width preferences to that metadata, not to the type used for transport.
An untyped language may transport a number using a double without thereby
preferring C++ `double`. A typed language can prefer its actual category and
width, even when its transport type differs. Neither preference implies
representability. Explicit native intent can be recorded in
`CNumericPreference::m_nativeType`; B5/B7 must validate it before conversion
or invocation. An unknown width is represented by an empty optional.

```cpp
ilcpl::CNumericCapabilities untyped;
const auto a = untyped.describe(56.0L, ilcpl::NumericCategory::UNSPECIFIED);

ilcpl::CNumericCapabilities typed;
typed.m_bDistinguishesIntegerAndFloating = true;
typed.m_bPrefersIntegerWidth = true;
const auto b = typed.describe(56.0L, ilcpl::NumericCategory::INTEGER, 32);
// Same numeric transport; different overload preference metadata.
```

Enumeration values preserve a native `CTypeId` and one actual signed or
unsigned integer value, including pre-positioned values. No separate ordinal
is stored. Enum membership checks and symbolic conversions are B5 work.
Strings may use an application-selected polymorphic memory resource; as with
ordinary PMR containers, the resource must outlive the string, and copies
follow standard allocator propagation rules. Void, undefined and omitted
arguments remain deferred; null is not a synonym for any of them.

This milestone does not implement conversions, overload resolution, SDK
integration, or a callable ABI. It establishes the shared value representation
against which those behaviors will be tested.
