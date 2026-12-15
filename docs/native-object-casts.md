# Native object casts

Use `lo6rs::object_cast<T>(pointer)` to query a live `CObject` for a declared
native C++ subobject. `lo6rs::shared_object_cast<T>(owner)` performs the same
query while retaining the original shared ownership control block. Include
`<lo6rs/reflection/object_base.hpp>` for just the casting contract, or the
normal reflection/umbrella header for native class declarations.

```cpp
if (auto* enemy_ptr = lo6rs::object_cast<CEnemy>(object_ptr)) {
    // Use CEnemy's native interface.
}
if (auto enemy_ptr = lo6rs::shared_object_cast<CEnemy>(object_owner_ptr)) {
    // Use the same object while retaining its existing owner.
}
```

`T` is a CObject-derived **class**, not a pointer or a reference. Both
operations are `noexcept`; an incompatible type or null source returns an
empty pointer, not an exception. A const source yields a const destination
regardless of whether the requested target is explicitly const. Neither
operation removes constness. Successful casts adjust the pointer to the actual
native base/derived subobject, including nonzero base offsets and virtual
bases. A failed shared cast returns an empty owner, even for a null alias;
no new control block is constructed from a raw address. Cast only live,
fully constructed objects, not a stale borrowed address.

## Native and reflected ancestry are different

`GetClassInfo()` and `CClassInfo::isA()` describe the semantic class hierarchy.
Use them to select properties, factories, profiles, and editor behavior. The
native query uses a LO6RS-owned `detail::CNativeClassId` token and a virtual address query for the
actual declared native subobject. It never consults a reflected class name,
contextual shim, registry position or logical ancestry to decide native
pointer validity. A runtime-defined class can extend its reflected layout
without extending its compiled native layout. Its native base remains a valid
cast target; the contextual descriptor itself is not its native type.

The token is a process/linkage-local native **class** identity, not a native
callable/value type or stable file identifier.
Do not persist it, order serialized classes by its address, or use it as an ABI
promise across independently loaded modules. No second class registration is needed.
A token is available before `GetStaticClassInfo()` or descriptor metaclasses are
constructed, avoiding initialization recursion (descriptors are themselves
CObjects). ILCPL's native callable/type identity is unchanged.

## Declaring cast targets

The usual `LO6RS_DECLARE_CLASS`, `LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES`, and
`LO6RS_DECLARE_CLASS_NO_BRIDGES` macros emit the query automatically. The
specified parent must be the real accessible native reflected parent. Generated
unknown and runtime subclasses inherit that native query. Runtime bridges also
expose their actual internal runtime-storage interface through a dedicated
capability, not through the native class token.

For a manually described native bridge, declare the native cast separately
from its dynamic `GetClassInfo()` implementation, in its public declaration:

```cpp
struct CManualBridge : CEnemy {
    LO6RS_DECLARE_NATIVE_CAST(CManualBridge, CEnemy);
    // Existing constructor, contextual GetClassInfo(), and native behavior.
};
```

Use this declaration when registering `CManualBridge` as a native type,
binding its own members, or casting to it directly. An undeclared derived class still exposes its declared native bases;
it does not claim to expose the undeclared subclass. Explicit native class
registration and reflected member/method binding diagnose missing target
cast declarations at compile time. Do not forge native address queries or
substitute a logical reflected parent for the actual C++ parent.

Concrete `CCapabilityType<Derived, Base>` descriptors obtain a native query
from the existing CRTP implementation. `object_cast` can check their native
identity before a metaclass is published. `descriptor_cast` retains its
additional registered-metaclass requirement for live self-reflection.

## Optional independent compiler verification

Include `<lo6rs/config.hpp>` for numeric `LO6RS_HAS_RTTI` and
`LO6RS_HAS_EXCEPTIONS`. Define `LO6RS_VERIFY_NATIVE_CASTS=1` consistently in
all LO6RS-using translation units of an RTTI-enabled debug program to compare
successful native queries with standard `dynamic_cast`, including pointer
adjustment. This is opt-in (default 0) to avoid changing inline definitions
just because different translation units enable compiler RTTI differently.
It is rejected when compiler RTTI is unavailable; `NDEBUG` removes the
assertion. Compile all inline library definitions with consistent configuration
and assertion policy. No native cast uses standard RTTI for its result.

The reflected native hierarchy is a single accessible declared parent chain;
other non-reflected native bases can be present, including virtual inheritance.
Verification requires unambiguous targets within that declared chain. Null
queries are not asserted equal to compiler RTTI because undeclared subclasses
and unlisted native branches are not promised cast targets. Explicit tests
compare negative cases where equivalence is expected. Arbitrary cross-casting
between unrelated polymorphic classes remains an application/compiler concern.

## Qualification and limitations

The complete standalone [native cast test](../tests/native_object_cast.cpp)
is built with compiler RTTI disabled when the standard any backend is selected.
It checks nulls, incompatible classes, const propagation, multiple and virtual
inheritance, unregistered subclasses and shared ownership. The complete
[reflected integration test](../tests/native_cast_reflection.cpp) checks real
registered properties, misleading reflected ancestry, manual bridges, runtime
slots and concrete semantic descriptors. Run them using:

```sh
ctest --test-dir build -R '^lo6rs_native_(object_cast|cast_reflection|cast_rtti_verification)_tests$' --output-on-failure
```

The standalone target uses two translation units to check identity and also
works without compiler exceptions. Exact inline-object validation now compares
the native exact-class token, independently of class metadata or the ancestor
cast query. Declared derived classes, generated unknown bridges and runtime
bridges cannot masquerade as the exact declared inline class. A class passed
as the statically requested inline type must have its own native declaration.
With compiler RTTI available, exact checks additionally compare `typeid` to
detect an undeclared derived instance seen through a declared base reference.
Without RTTI such an undeclared instance cannot in general be distinguished;
passing it as an exact inline value violates the native declaration contract.
No vtable inspection or compiler RTTI requirement is introduced. All translation
units must agree on the build configuration; recompile after the new virtual
exact-identity query. Custom handwritten native declarations should use
`LO6RS_DECLARE_NATIVE_CAST` rather than implementing only `nativeAddress`.
The existing full reflection regression is compiled without RTTI on the
qualified non-MSVC standard-any configuration. Compiler exceptions are still
required by its legacy callers. Full external matrix qualification remains
outstanding; see [portability restoration](development/portability-restoration.md).

The unused `CProperty::offset()` diagnostic was removed rather than silently
changing its complete-object semantics. Typed member address access remains.
