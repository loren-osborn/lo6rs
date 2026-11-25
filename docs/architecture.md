# Architecture

## Native code and metadata

LORRS intentionally distinguishes a native value's storage from its semantics. `CType` is a runtime descriptor; `CProperty` locates a member and references a type descriptor; `CClassInfo` describes a participating `CObject` class. Two `int` members can have different bounds, and distinct semantic list references are not just integers. `CMethod` holds native invocation adapters and descriptors for arguments and the result. Native methods and members remain ordinary C++.

Two user-defined categories are supported: purpose-built subclasses of `lorrs::CObject` with macro-registered fields and optional methods, and copyable value types with paired serialization codecs. The latter do not need a virtual table, base class, or property-by-property metadata. See `demo::Point` in the demo.

Use `LORRS_DECLARE_CLASS(Derived, Base)` inside the native definition and `LORRS_BEGIN_CLASS(QualifiedName, "Human Name")` / `LORRS_END_CLASS()` in exactly one implementation TU. `LORRS_PROPERTY(member, "Human Name", descriptor)` and `LORRS_METHOD(method, "Human Name", return_descriptor, argument_descriptors...)` capture the symbol spelling; templates check member types and signatures. Macro-generated accessors are used instead of nonportable `offsetof` on polymorphic types. Member byte size/alignment come from the descriptor. An overload needs a future explicit binding API. Names are canonical; programmer names identify scripting members, human names identify textual fields. Do not translate the latter while saving.

Each class has a function-local singleton accessor. Its initializer asks for the base descriptor first, builds its own metadata, then inserts it into the class registry. Eager dependency is restricted to inheritance: cooperative class type descriptors store an accessor rather than invoking it during construction. A static registrar calls the accessor at startup. The registry itself is safe to construct on first use. Root and bases precede descendants; unrelated ordering is unspecified. Stable programmatic or human names, not runtime registry positions, should be persisted.

For a class contained in a static archive, use `LORRS_LINK_CLASS(QualifiedName)` in a linked consumer TU or an equivalent linker retention mechanism. Otherwise the linker may never extract the object file. See `tests/build_contracts/positive.cpp` and `archive.cpp`. This is tested on the available toolchains, not a universal guarantee against arbitrary linker flags, dynamic module unloading or C++ deferred initialization. Avoid invoking cooperative accessors from metadata constructors. Class and list startup operations are not generally concurrent.

## Type composition

Implemented factories in `reflection.hpp` / `serialization.hpp` / `lists.hpp` include `integer_type<T>`, `float_type<T>`, `boolean_type`, `string_type`, `value_type<T>`, `object_type<T>`, `object_pointer_type<T>`, `array_type<T,N>`, `vector_type<T>`, `optional_type<T>`, enum and list item types. Check `tests/types.cpp` for exact examples, including const pointees. Composition retains the child descriptor rather than reconstructing semantics from its native type. A bounded integer in an array is still bounded; an array of typed list indices retains the target list.

Inline reflected objects use the exact native class representation. Indirect object access accepts compatible derived classes via C++ RTTI and checked conversions. The pointer's native storage and the pointed-to object are not conflated. Mutable reference method parameters require an addressable native value; const references and return references have separate passing metadata. This implementation does not model every possible C++ pointer/reference/cv/array expression or every form of inheritance. A complete general C++ type algebra is deliberately not claimed.

Type checking at registration is compile time; validation of dynamic values, object compatibility and list membership occurs at reflected boundaries. Native assignment can bypass range checks and notifications. Runtime descriptors are immutable by convention after class publication; no global interning/equivalence algorithm is imposed. `std::any` is used for copyable values, snapshots and invocation. CObject identity is observed using a weak lifetime token in `ObjectView`; copying native objects does not copy an identity token. A raw native pointer still requires valid lifetime management by its owner.

## Lists

`CList<T, Tag>` owns named entries. Slots are stable and are not reused after removal. `ListIndex<Tag>` is a distinct, compact signed index type with `-1` as null. `CListBase` provides runtime enumeration, names and IDs. Entries have programmatic and human names; duplicate identities are rejected. The native list accessor supplies actual storage for `list_item_type`. Different lists can share element types; distinct tags offer compile-time discrimination, while actual list identity and membership still require runtime checks.

`class_list()` and `list_list()` expose read-only list views over the registries. `class_registry()` and `list_registry()` provide direct enumeration. Classes, lists and types are inspectable through their APIs, not yet fully self-reflected as editable CObject instances. List registration must not expose a destroyed list; keep a list alive for the lifetime of its references.

`ResourceCatalog<T,Tag>` layers resource handles over a named list. Identity lookup does not load payloads; users explicitly acquire a residency lease. See [resources](resources.md).

## Design boundaries

The default core is header-oriented and has no GUI or scripting dependency. Applications may initialize an editor session with a backend, or never instantiate an editor. Standard streams carry serialized data; serialization mode tags are fixed for a linked application; per-operation format and compatibility selections are dynamic. No stable binary plugin ABI, mandatory global GUI, hot swap or universal object garbage collector is required.
