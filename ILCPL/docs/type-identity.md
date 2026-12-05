# Native type identity (B1)

`<ilcpl/type_identity.hpp>` provides `ilcpl::CTypeId` and
`ilcpl::type_id<T>()`. A `CTypeId` is a copyable, equality-comparable token
obtained from a C++ type. There is no default or invalid token, ordering,
serialization, or public numeric representation. Equality and inequality are
constexpr and noexcept; obtaining an identity requires no RTTI, allocation,
exceptions, or construction of a value of `T`.

```cpp
using Alias = int;
static_assert(ilcpl::type_id<Alias>() == ilcpl::type_id<int>());
static_assert(ilcpl::type_id<int>() != ilcpl::type_id<const int>());
static_assert(ilcpl::type_id<int&>() != ilcpl::type_id<int&&>());
```

Identity follows C++ type identity, not spelling or implicit convertibility:

- Aliases for the same type compare equal.
- Distinct types, including distinct class types with identical layouts,
  compare unequal. Qualifiers, pointers, reference categories, array bounds,
  member-pointer owners and function types remain distinct where C++ makes
  them distinct.
- `void`, incomplete classes and function types are supported; no `sizeof(T)`
  or object construction is needed.
- The same type with consistent definitions in separate translation units of
  one linked program compares equal. Distinct internal-linkage types remain
  distinct even when their source spellings match.

The implementation uses the address of a distinct inline template object for
each type, not a compiler-generated type name. Its representation is private.
Tokens are not persistent wire identifiers, and identity across independently
loaded shared libraries or processes is not promised. This avoids committing to
an ABI mechanism before we need one.

B1 supplies identity only: no structural decomposition, name lookup, type
catalog insertion, descriptor, conversion or invocation is implemented yet.
B2 will add recursive structural registration; B3 will address canonical names.

## Verification

`ilcpl.type_identity` checks compile-time type distinctions and cross-translation-
unit equality and inequality at runtime, including release builds where `assert`
may be disabled. `ilcpl.type_identity_no_runtime` repeats the checks with compiler
RTTI and exceptions disabled on supported compilers and verifies those settings
at compilation. `ilcpl.build_contract` checks independent configuration, build,
CTest registration and consumer behavior in an isolated source copy.
