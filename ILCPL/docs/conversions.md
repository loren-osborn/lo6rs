# Primitive and enumeration conversions (B5)

`<ilcpl/conversions.hpp>` converts direct `BoundaryValue` instances to native
arithmetic types, `std::string_view`, `std::nullptr_t`, and registered enums.
No CType, engine SDK, RTTI or native exception handling is needed to report
ordinary invalid conversions.

```cpp
ilcpl::BoundaryValue value = ilcpl::CNumber{56.003L, {}};
const auto converted = ilcpl::convert<int>(value);
if (converted) {
    // *converted.m_value == 56; rank == ConversionRank::ROUNDED
}
```

`CConversionResult<T>` contains an optional native value, a conversion rank
and a structured `ConversionError`. Failure carries no value and has rank
`incompatible`. Check the result before using its value. These results provide the primary ranking for the
[B7 overload resolver](overloads.md).

## Numeric policy

- The configurable, absolute integer tolerance defaults to exactly 1/256.
  The boundary is inclusive, independent of magnitude and symmetric about
  zero. It must be finite, nonnegative and less than 1/2. The result is rounded
  to the nearest integer and range-checked before native conversion.
- Signed and unsigned integral transports retain all 64 bits. Integer range
  checks use integral comparisons, not an intermediate floating representation.
  Float-to-integer checks use exclusive power-of-two upper bounds; converting
  an integer maximum to a float can otherwise round past its valid range.
- Overflow, nonzero-to-zero floating underflow and nonfinite integer inputs
  fail. NaN/infinity are disabled for floating destinations by default, but
  `m_bAllowNonfinite` can enable them where representable.
- `m_bAllowLossy` defaults to true. It permits precision loss and rounding
  within the configured integer tolerance; setting it false rejects both.
  Integer-to-float exactness is assessed using binary significand precision.
- Source category, meaningful source width and explicit native type preference
  influence the rank of exact conversions. No preferred category or width
  means equally representable conversions may tie. Non-exact conversions
  receive the rounded or lossy rank even when the target is preferred.
  B7 adds conventional integer-width and finer tie-breaking rules when ranking candidates.
- Boolean is a two-member domain: Boolean values, exact numeric 0/1 and the
  names `True`/`False`, `TRUE`/`FALSE`, `true`/`false` are accepted. Arbitrary
  truthiness and implicit Boolean-to-number conversion are not supported.

## String conversions

An actual string is preferred over a parsed numeric value. `convert<std::string_view>`
borrows the string's storage; the input must outlive the result and remain
unchanged. `convert<std::nullptr_t>` accepts only `CNull`.

Decimal parsing consumes the whole input after trimming ASCII whitespace.
Optional leading signs are accepted. Integer destinations accept `56` and
`56.`, but reject `56.0` and scientific notation. Floating destinations also
accept fractional and scientific notation. Separators, nondecimal bases and
textual NaN/infinity are not accepted in this initial grammar. Integer parsing
uses exact unsigned magnitude arithmetic. Floating parsing uses the classic
locale and a `long double` intermediate for portability across C++20 libraries.
Precision policy is applied to that represented value, not an arbitrary-precision
decimal. It can allocate temporary standard-library stream storage; routing all
such scratch allocations through the application resource remains open.
Both integer and floating parsing return `parsed` rank; B7 prefers integer
destinations for integer-shaped strings, when no better string match exists.

## Enumerations

```cpp
using namespace ilcpl;
enum class Behavior : unsigned { IDLE = 0, HUNTING = 8, FEEDING = 16 };
constexpr CEnumMember<Behavior> members[] = {
    {Behavior::IDLE, "IDLE", "Idle"},
    {Behavior::HUNTING, "HUNTING", "Hunting"},
    {Behavior::FEEDING, "FEEDING", "Feeding"},
};
const CEnumDescriptor<Behavior> descriptor{members};
const BoundaryValue input = std::pmr::string("Feeding");
const auto result = descriptor.convert(input);
// result.m_value == Behavior::FEEDING; descriptor.name(*result.m_value) == "Feeding"
```

Descriptors borrow their member entries and names; those must remain alive
and unchanged. Conflicting names for distinct native values are rejected;
aliases of the same actual value are allowed. The first matching member supplies
its display name, or symbol if no display name exists. Conversion accepts
matching typed enumeration values, exact integers corresponding to declared
members, or either registered name. It rejects unknown values, unrelated enum
types and fractional values (no tolerance rounding for enum members). Only
the actual native values exist: `16` is Feeding in this example; `2` is not.
Automatic numbering, flag-combination validation and packed-field composition
are deferred. Name strings are supplied by the application and not localized
by ILCPL.

For enum types used by the invocation templates, specialize `CEnumTraits<E>`
with immutable member metadata of static storage duration:

```cpp
template <> struct ilcpl::CEnumTraits<Behavior> {
    static constexpr std::array MEMBERS{
        ilcpl::CEnumMember{Behavior::IDLE, "IDLE", "Idle"},
        ilcpl::CEnumMember{Behavior::HUNTING, "HUNTING", "Hunting"},
        ilcpl::CEnumMember{Behavior::FEEDING, "FEEDING", "Feeding"}};
};
```

Define the specialization before binding signatures that use the enum. Then
`convert<Behavior>`, free/static functions, member functions, constructors and
`CScriptFunction` support the enum as a direct by-value type. A typed enum
result carries its actual signed/unsigned integer and native type identity,
plus a borrowed display name (or symbol fallback) from the static metadata.
Bindings without native enums, such as Node, emit that stable name as a string.
The name is not used to validate a typed enum input: type identity and actual
value are authoritative. Invalid native enum returns report `return_conversion`;
invalid native enum arguments to a reverse call are rejected before execution.
Numeric inputs must be exact declared values; ordinary numeric overloads can
rank higher than conversion to an enum. No automatic enum discovery or mutable
runtime metadata registry is provided. Static metadata and names must remain
available throughout the lifetime of the transported values.

The tests cover representative ranges, precision, grammar, enum validation,
source preferences and ordinary errors in both normal and no-RTTI/no-exceptions
configurations. Allocation failure in exception-disabled standard-library
operations is not covered by this conversion error contract.
