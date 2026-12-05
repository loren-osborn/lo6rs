# Structural type catalog

`native_type<T>()` describes an exact native type without constructing it or
requiring RTTI. Descriptors have program-lifetime storage; their identity is
independent of which catalog registers them. `CTypeCatalog::registerType<T>()`
records the descriptor and recursively records its constituents, once each.
`find(CTypeId)` returns null for an unregistered identity.

The initial structural vocabulary covers pointers, lvalue and rvalue
references, and const/volatile qualifications. A qualified descriptor points
to the unqualified type and records both qualifiers. Fundamental types, void,
enumerations, classes (including incomplete classes) and unions are leaves.
Arrays, function and member-pointer types retain exact identity as opaque
leaves until their structural operations are needed. Registration does not
reflect constructors, members or inheritance automatically.

```cpp
ilcpl::CTypeCatalog catalog;
const auto& reference = catalog.registerType<CEnemy*&>();
// reference.component() describes Enemy*; its component describes Enemy.
```

The catalog is single-threaded and uses an optional `std::pmr::memory_resource`
for its storage. The resource must outlive the catalog. Allocation failure
uses the C++ standard library's allocation policy; a no-exceptions build does
not promise recovery from exhaustion. Registration may leave already recorded
constituents in the catalog if a later allocation fails. Retrying is safe.
