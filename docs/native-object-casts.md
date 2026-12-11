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

`classInfo()` and `CClassInfo::isA()` describe the semantic class hierarchy.
Use them to select properties, factories, profiles, and editor behavior. The
native query uses an ILCPL `CTypeId` token and a virtual address query for the
actual declared native subobject. It never consults a reflected class name,
contextual shim, registry position or logical ancestry to decide native
pointer validity. A runtime-defined class can extend its reflected layout
without extending its compiled native layout. Its native base remains a valid
cast target; the contextual descriptor itself is not its native type.

`CTypeId` is a process/linkage-local type token, not a stable file identifier.
Do not persist it, order serialized classes by its address, or use it as an ABI
promise across independently loaded modules.

## Declaring cast targets

The usual `LO6RS_DECLARE_CLASS`, `LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES`, and
`LO6RS_DECLARE_CLASS_NO_BRIDGES` macros emit the query automatically. The
specified parent must be the real accessible native reflected parent. Generated
unknown and runtime subclasses inherit that native query. Runtime bridges also
expose their actual internal runtime-storage interface.

For a manually described native bridge, declare the native cast separately
from its dynamic `classInfo()` implementation, in its public declaration:

```cpp
struct CManualBridge : CEnemy {
    LO6RS_DECLARE_NATIVE_CAST(CManualBridge, CEnemy);
    // Existing constructor, contextual classInfo(), and native behavior.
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

## Qualification and limitations

The complete standalone [native cast test](../tests/native_object_cast.cpp)
is built with compiler RTTI disabled when the standard any backend is selected.
It checks nulls, incompatible classes, const propagation, multiple and virtual
inheritance, unregistered subclasses and shared ownership. The complete
[reflected integration test](../tests/native_cast_reflection.cpp) checks real
registered properties, misleading reflected ancestry, manual bridges, runtime
slots and concrete semantic descriptors. Run them using:

```sh
ctest --test-dir build -R '^lo6rs_native_(object_cast|cast_reflection)_tests$' --output-on-failure
```

The standalone target currently requires compiler exceptions to parse the
other lightweight object-base operations. The full core still requires
compiler RTTI and exceptions while the [portability restoration](development/portability-restoration.md)
continues. Existing throwing operations internally translate a failed pointer
query into their established error contract; this is not yet the intended
structured-result implementation. Do not enable a full no-RTTI build on the
strength of the narrow test alone.
