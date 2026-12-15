# Live descriptor self-reflection

LO6RS's authoritative `CClassInfo`, `CProperty`, `CType`, `CMethod` and `CParameter` objects derive
from `CObject`. They are not copies of the older `metadata::CSnapshot` nodes.
The same descriptor identities used by native reflection, contextual class
construction and serialization can be inspected using ordinary object views,
reflected properties, and reflected methods.

Live identity and read-only inspection are the foundation of self-reflection.
[Portable runtime-class declarations](schema-definitions.md) can now be saved
and reconstructed separately from the executable-local definitions. Neither
mechanism changes compiled object layouts.

## Bootstrap

```cpp
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/self_reflection.hpp>

// During single-threaded application initialization, before creating views:
lo6rs::initialize_self_reflection();
```

The opt-in header and explicit initialization preserve the existing header-only
and value-only consumer contract. Merely creating a native CType or
`CRuntimeValue` does not register any classes or require an application metadata
provider. Before initialization, attempting to ask a descriptor for its
metaclass raises `std::logic_error`. Native value operations remain available.
Applications that opt in must supply the usual linked metadata and allocation
providers. Internal metaclasses do not require application-specific metadata
attributes. Repeated successful initialization is idempotent. Call bootstrap
before publishing descriptor views to editors or scripts, not while parsing a
document. As with ordinary class startup registration, a bootstrap failure is
an application configuration error; previously published classes remain
published. Reserve the `lo6rs::` metaclass names for the library.

The `CClassInfo` metaclass is itself a `CClassInfo`: its `GetClassInfo()` returns
that same singleton. `CProperty`, `CType`, `CMethod` and `CParameter` likewise have permanent
metaclasses whose parent is the ordinary `CObject` class definition. The
concrete numeric metaclasses derive reflectively from `CType`.

The registry's normal name and publication checks remain in force. The
metaclasses become additional global registry entries when initialized; this
does not globally publish any context-local application definitions. Registry
positions are not persistent identifiers.

## Traverse the actual definitions

For an existing reflected application object:

```cpp
using namespace lo6rs;
const CClassInfo& definition = object.GetClassInfo();
const CProperty& declaration = definition.property("health");
const CType& semantic_type = declaration.type();

CObjectView view(declaration);
auto field = reflected_property(view, "type");
auto type_owner = memory::any_cast<TypePtr>(field.boxed());
// type_owner.get() == &semantic_type
```

Class-definition inspection exposes `programmatic`, `human`, `parent`, and
`published` properties and the const methods `properties`, `methods`,
`constructible`, and `nativeDefinition`. The `methods` method returns the
actual visible method descriptors, including individual overloads. The `properties` method returns the actual inherited and
own property addresses in the existing reflection order. Property-definition
inspection exposes `programmatic`, `human`, `type`, `runtime`, and
`presentation`. The `type` member contains the original shared semantic
descriptor, not a newly constructed equivalent object. Actual class and
property names are ordinary nonlocalized wire identifiers.

The generic CType metaclass exposes const methods for `kind`, `semanticKind`,
`size`, `alignment`, `nullable`, `elementType`, `keyType`, `mappedType`,
`alternativeCount`, `alternativeType`, `supportsOwnedValue`, `fixedExtent`,
`referencedClass`, `pointeeConst`, `orderedKeys` and `objectReferenceKind`.
Native-only inspection methods expose `numericBounds`, `choices`, and
`bitfieldMembers`; the latter returns a borrowed span valid while its type
descriptor is alive. Computed values use ordinary reflected
methods rather than fabricated member addresses or cached copies of metadata.
The standard fixed-width integer and float/double concrete metaclasses also
expose `minimum`, `maximum` and `initialValue` with their actual native result
types. In particular, a uint64 maximum is not rounded through a double or a
platform-dependent long double. The script number conversion still applies its
existing exact-representability checks; C++ inspection can retrieve full-width
values.

`CMethod` exposes `programmatic`, `human`, nullable `returnType`, and
`returnPassing`; its const inspection methods include `parameters`, `isConst`,
`runtimeExtensible`, `requiresRuntimeImplementation` and `requiredParameters`.
`CParameter` exposes `name`, nullable `type`, and `passing`, plus `hasDefault`
and a native-only `defaultArgument` method returning an owned optional boxed
snapshot through the established copy contract. A native-only signature has
no invented semantic CType: its result and parameter descriptors may be null.
The exact ILCPL signature and executable invocation APIs are unchanged.
Method and parameter identities are stable after their declaring class is
published. Neither metaclass permits an instance factory or reflected edits.
`CParameter` now has a constructor (the existing positional brace initializers
remain supported); it is no longer a C++ aggregate.

## Concrete descriptor identity and checked casts

Use [native object casts](native-object-casts.md) when only a physical native
subobject query is needed. `descriptor_cast` additionally requires a published
concrete metaclass and now uses that native query to verify the C++ subobject.
Include `lo6rs/reflection/descriptor_cast.hpp` in consumers that only need
this checked cast; include `lo6rs/self_reflection.hpp` in the application
bootstrap that initializes or registers descriptor metaclasses. The narrow
header does not initialize them implicitly.

The existing `CCapabilityType<Derived, Base>` compile-time bridge now supports
one explicitly registered metaclass accessor per concrete descriptor class.
It does not search a list, perform a hash lookup, or use `dynamic_cast` to
select the descriptor's reflected class. An unregistered concrete descriptor
truthfully reports its base CType identity; its exact generated static accessor
rejects absent registration. Only registered concrete identities authorize a
checked downcast:

```cpp
using Integer = lo6rs::CIntegerType<std::int32_t>;
if (auto integer_ptr = lo6rs::descriptor_cast<Integer>(&semantic_type)) {
    auto minimum = integer_ptr->minimum();
    auto maximum = integer_ptr->maximum();
    // ... inspect exact bounds ...
}
```

The helper is available for CRTP descriptors satisfying
`SelfReflectableDescriptor`. It returns null for a null source, an unregistered
target, or an incompatible reflected class. The metadata test is followed by a native address query; an incompatible
compiled subobject also returns null even if logical ancestry matches. It does not qualify the entire library as RTTI-free.
Do not downcast a custom class based on an inherited generic static accessor.

The bootstrap registers the standard 8/16/32/64-bit signed and unsigned
integer aliases, plus float and double. For other concrete CRTP descriptor
classes, explicitly choose a stable name and configure their read-only
inspection interface:

```cpp
using Descriptor = lo6rs::CSequenceType<int>;
const auto* meta_ptr = &lo6rs::register_type_descriptor_class<Descriptor>(
    {"example::CIntSequenceType", "Example Integer Sequence Type"},
    [](lo6rs::CClassInfo& info) {
        info.addMethod({"component", "Component"}, &Descriptor::capElementType,
                       lo6rs::object_pointer_type<const lo6rs::CType>());
    });
```

Registration associates all instances of that exact native descriptor class
with the published metaclass, including already interned descriptors. It does
not change their semantic equality, native value layout, constraints, or
wire encoding. Repeating the same registration name returns the original
metaclass without rerunning its configuration callback. A different name,
duplicate registry name, or failed configuration does not replace a published
identity. Do not use compiler RTTI names as portable schema identifiers.

## Ownership, mutation and serialization boundaries

Definition objects are always read-only through `CObjectView`, even when a
trusted C++ caller owns a nonconst builder. All five base metaclasses expose
`definitionReadOnly()` as a const reflected method, including for concrete
CType metaclasses through inheritance. This is the read-only status of the
**descriptor object**, not `CProperty::readOnly()`, which describes the
mutability of the field on an application instance. The public checked
`setDynamicProperties()` path rejects descriptor objects; the trusted internal
snapshot/rollback replacement APIs are not general-purpose editing APIs.
Portable `schema::CSchemaClass`/`CSchemaProperty` records remain separate
ordinary data; changing a detached record never changes a live native binding. Existing builder APIs continue to
allow explicit unpublished construction; published class mutation rules are
unchanged. The new read-only property binding borrows a real stable const
subobject, rejects mutable addresses and assignment/restore, and is limited to
inspection-only classes. The built-in metaclasses have no instance factory.
The ordinary object reader and writer reject live definition objects before
body I/O. Do not deserialize untrusted data directly into published native
metadata or persist native offsets, function pointers, factories or vtables.

Class and property views are borrowed with the existing lifetime token. A
context-owned class's instances keep its definition alive as before, and the
class owns its property descriptors. Destroying the last owner expires
borrowed metadata views. Copying the shared type pointer retains the actual
CType. Borrowed child and parent pointers do not create ownership cycles.
Property addresses are stable after publication, not while a builder's vector
is still growing.

Existing editor selection and reference navigation work on these same
objects, with descriptor views forced read-only. Scripting can expose them
with the existing `CSession::bind(const CObject&)`; as elsewhere, each
returned object must have been explicitly exposed in that session. A property
or method result does not silently grant access to a new object. ILCPL handles
preserve constness and registered upcasts.

`metadata::CSnapshot` remains available for point-in-time inspection and for
metadata categories not yet covered by live metaclasses. This is not a
migration to a second authoritative descriptor system.

## Implementation and next milestones

The lightweight `reflection/object_base.hpp` defines CObject identity before
CType. Its optional dynamic-property bag has an erased clone/destruction
contract, so copying an ordinary object still deeply copies that bag, and
value-only headers do not import class registration or the format inventory.
The higher-level `reflection/object.hpp` defines operations that require the
complete property bag. `type_capabilities.hpp` alone remains reflection-free;
headers requiring the complete CType necessarily now see the lightweight
CObject base. This intentionally changes descriptor and CObject C++ object
layouts, not persistent data representations. Rebuild C++ consumers.

The five primary descriptor families now support live inspection. Remaining
semantic coverage includes additional concrete descriptor identities,
consumer-defined attributes, profile/override bindings, and other specialized
metadata. [Portable runtime-class declarations](schema-definitions.md) add
explicit scalar and consumer-approved compound reconstruction into a context;
this is not yet independent persistence of every compatibility-environment
service. Further work should be driven by configurable serialization and actual
historical asset layouts, not by reflecting every internal implementation
object speculatively.
