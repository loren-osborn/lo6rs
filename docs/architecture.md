# Architecture

> **Current API guide.** See [status](status.md) for limitations and [development direction](roadmap.md) for future requirements.

This guide introduces the core architecture, type and class contracts, and
where to find their implementations. Read it before modifying native reflection
or choosing how to represent an application value.

## Contents

- [Portability rationale](#portability-rationale)
- [Mental model](#mental-model)
- [Vocabulary](#vocabulary-what-each-object-describes)
- [Native code and metadata](#native-code-and-metadata)
- [Reflection implementation map](#reflection-implementation-map)
- [Type composition](#type-composition)
- [Lists](#lists)
- [Design boundaries](#design-boundaries)
- [Resource-list and collection distinction](#resource-list-and-collection-distinction)
- [Compile-time enum label lists](#compile-time-enum-label-lists)

## Portability rationale

LO6RS treats compiler exceptions and RTTI as valuable optional language
facilities, not defects. Independent reflection metadata is required for
property semantics, construction, serialization and editing beyond standard
RTTI. Independence from compiler RTTI is therefore a deployment decision.
Likewise, the result architecture aims to retain substantially equivalent
recoverable error semantics on targets that cannot enable exceptions. Native
exception mode uses the same structured diagnostic and throws at the terminal
failure site so a debugger can inspect the original stack before unwinding.
This is the established design; legacy call chains are still being converted.
See [error handling](error-handling.md) and
[portability restoration](development/portability-restoration.md).

## Mental model

Start with a native object and its descriptors, not a serialization format or
an editor. A C++ member holds the data; the corresponding property describes
how to access it; its type descriptor supplies semantics. A class descriptor
collects these definitions. Registration makes that class available to the
rest of the library.

```text
Native Door instance         Registered Door class (CClassInfo)
  int strength = 40   <---->   CProperty: strength / Strength
                                     |
                                     v
                               CType: bounded int, 0..100
                                     |
              +----------------------+--------------------+
              |                      |                    |
          serialization           editing              scripting
```

**Mandatory class contract.** Every class participating in LO6RS object
reflection must inherit directly or indirectly from `lo6rs::CObject`.
`CClassInfo` describes such a class, and reflected property bindings access
its instances through the common object interface. This is a requirement,
not an optional registration style. `CClassInfo`, `CProperty` and `CType`
themselves participate in that object model.

A `CType` can describe an ordinary C++ value that does not inherit from
`CObject`. Likewise, native resource payloads and explicit structural
record layouts can encode ordinary C++ types without registering them as
reflected object classes. These are value and encoding facilities, not
exceptions to the class-reflection contract.

LO6RS uses the independent ILCPL library for native invocation and type
identity. ILCPL can bind native classes without a common base and does not
depend on LO6RS. Its native bindings do not constitute LO6RS class
registration. See [ILCPL integration](ilcpl-integration.md).

The same descriptor can be used by multiple properties. The reflection
mechanism does not create a second copy of ordinary native members. It also
does not make arbitrary native assignments validated; the descriptor is
consulted when a caller uses a reflected operation.

Four distinctions prevent much confusion when reading the code:

| Distinction | Consequence |
|---|---|
| Native storage vs. semantic type | Two `int` members can have different allowed ranges, defaults and meanings. |
| Native object vs. named resource | Shared object pointers model object identity and ownership; resource indices retain named catalog entries, not loaded payload ownership. |
| Object topology vs. file representation | A tree forbids repeated identities; a graph preserves aliases and cycles. Text, Binary and Wire are encoding choices, not topology choices. |
| Missing schema vs. authoritative runtime class | Recovery retains evidence from a file; runtime registration publishes a trusted definition. A recovered placeholder is not an executable script class. |

The allocation provider supplies library-managed storage. The separate
metadata provider supplies the application's class/property attribute schema.
Neither chooses a serializer, editor backend or scripting engine. Those are
independent application decisions.

For a complete native example, start with [Door](quickstart.md#start-with-a-native-object).
For implementation changes, the [source layout](development/source-layout.md)
points to the header that owns each responsibility.

## Vocabulary: what each object describes

The names below refer to different responsibilities, even when they cooperate
in a single operation. A `CType` is a descriptor, not a base class for every
native value it can describe.

| Term | Responsibility | Typical example or next guide |
|---|---|---|
| `CObject` | Live reflected instance, with native members and optional instance metadata | A door, point or game entity |
| `CClassInfo` | Published definition of a participating class, its base, factory and properties | `CDoor::GetStaticClassInfo()` |
| `CProperty` | One named member/accessor binding with a semantic descriptor | `strength` / `Strength` |
| `CType` | Semantic value contract: validation, copying, defaults and supported traversal | `integer_type<int>(0, 100)` |
| `CMethod`, ILCPL native signature | Reflected callable and native invocation contract; semantic constraints are separate | [Invocation](ilcpl-integration.md) |
| `CVirtualList`, `CVirtualMap` | Common access to library-owned collections, without requiring CObject inheritance | [Collections](collections.md) |
| Named resource catalog / retaining index | Stable entry identity, retain count and separately loaded payload | [Catalogs](catalogs.md) |
| Physical codec / structural layout | Encode a value / order and bind encoded values | [Record layouts](record-layouts.md) |
| Prepared document / serialization registry | Execute document framing and reconstruction / select an application mode and exact-class policy | [Persistence guide](persistence-guide.md) |
| Compatibility context | Choose the effective historical class description, catalogs and permitted recovery | [Asset contexts](asset-contexts.md) |

### Three different kinds of metadata

- **Definition metadata** is application-defined typed information about a
  class or property. The linked [metadata provider](metadata-contract.md)
  validates the vocabulary when definitions are published.
- **Dynamic properties** belong to an individual instance. Their tags select
  registered semantic types; ordinary reflected documents can carry them
  when the reader has the required vocabulary. [Dynamic property editing](editor-scripting.md#dynamic-properties)
  uses the same instance view.
- **Retained generic or recovered data** is evidence from a read whose layout
  or fields cannot yet be fully interpreted. It is not a trusted new class
  definition. See [unknown recovery](unknown-recovery.md). A fixed structural
  body must reject information it cannot preserve; see [metadata coverage](record-layouts.md#object-metadata-preservation).

The live class, property and type descriptors are themselves reflected objects
for [self-reflection](self-reflection.md); that does not require values described
by them (such as an `int` or a `CVariableList`) to derive from `CObject`.
The [Type naming direction](development/naming-conventions.md#descriptor-and-collection-naming-direction)
reserves the suffix for actual CType implementations. Some existing registration
and transport record names predate this convention; see the review findings
rather than treating every `*Type` class name as a descriptor.

A runtime-defined class is a published authoritative definition, not another
name for dynamic properties or retained evidence. It has an applicable native
base/factory and may introduce an additional property layout. See
[runtime classes](runtime-classes.md#definitions-versus-instances).

## Native code and metadata

LO6RS intentionally distinguishes a native value's storage from its semantics. `CType` is a runtime descriptor; `CProperty` locates a member and references a type descriptor; `CClassInfo` describes a participating `CObject` class. Two `int` members can have different bounds, and distinct semantic list references are not just integers. `CMethod` holds exact ILCPL native signatures, retained invocation adapters and optional semantic constraints on arguments and the result. Native methods and members remain ordinary C++.


Two user-defined categories are supported: purpose-built subclasses of `lo6rs::CObject` with macro-registered fields and optional methods, and copyable value types with paired serialization codecs. The latter do not need a virtual table, base class, or property-by-property metadata. See `demo::CPoint` in the demo.

Use `LO6RS_DECLARE_CLASS(CDerived, CBase)` inside the native definition and `LO6RS_BEGIN_CLASS(CQualifiedName, "Human Name")` / `LO6RS_END_CLASS()` in exactly one implementation TU. `LO6RS_PROPERTY_NAMED(m_member, "member", "Human Name", descriptor)` and `LO6RS_METHOD(method, "Human Name", return_descriptor, argument_descriptors...)` capture the symbol spelling; templates check member types and signatures. Macro-generated accessors are used instead of nonportable `offsetof` on polymorphic types. Member byte size/alignment come from the descriptor; `CProperty::address(object)` accesses the actual live member without requiring a complete-object offset.

See [semantic types and defaults](semantic-types.md) for configurable presets, named parameters, enumerations and packed fields.

For callable overloads, use `LO6RS_METHOD_NAMED("script_name", "Display Name", (explicit_member_pointer), result, arguments...)` with explicit `static_cast` signatures and a shared name to expose an overload group. ILCPL ranks the group at script invocation; ambiguous calls fail. `LO6RS_NATIVE_METHOD` and `LO6RS_NATIVE_METHOD_NAMED` need no semantic descriptors. See [the integration contract](ilcpl-integration.md#native-signatures-and-registration).

For native names that differ from persistent names, use `LO6RS_BEGIN_CLASS_NAMED(CNative, "OldName", "Human Name")`, `LO6RS_PROPERTY_NAMED(m_member, "member", "Human Name", descriptor)`, and `LO6RS_PRESENTED_PROPERTY_NAMED` (same leading arguments followed by the presentation policy and descriptor). `LO6RS_PROPERTY_METADATA_NAMED("member", key, value)` addresses the persistent property name. The analogous `LO6RS_RESOURCE_PROPERTY_NAMED` and `LO6RS_PRESENTED_RESOURCE_PROPERTY_NAMED` preserve managed resource field names and their setter contract. `LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CBase, CPlaceholder, "OldPlaceholder", "Unknown")` preserves the placeholder identity.

The registration block exposes `builder_ptr` for explicit advanced registrations. Names are canonical; programmer names identify scripting members, human names identify textual fields. Do not translate the latter while saving.

For virtual methods intended as runtime extension points, use the scoped `DEFINE_EACH_METHOD_FOR_LO6RS(X)` list at the class terminator instead of separately registering the method or writing a bridge. `LO6RS_END_CLASS()` generates both native bridge families. Header-visible `LO6RS_DECLARE_INHERITABLE_METHODS` supports inheritance across translation units. See [generated native bridges](runtime-classes.md#generated-native-bridges) for the row syntax and exceptions.

Each class has a function-local singleton accessor. Its initializer asks for the base descriptor first, builds its own metadata, then inserts it into the class registry. Eager dependency is restricted to inheritance: cooperative class type descriptors store an accessor rather than invoking it during construction. A static registrar calls the accessor at startup. The registry itself is safe to construct on first use. Root and bases precede descendants; unrelated ordering is unspecified. Stable programmatic or human names, not runtime registry positions, should be persisted.

Class descriptors are built once and published at a stable address. All
builder operations, including factory replacement and adding compatibility
profiles, reject post-publication mutation. `CClassInfo` is non-copyable
and non-movable: the registry, inherited descriptors and runtime object
layouts refer to its identity. Build a new descriptor through its builder
operations rather than copying an existing one. Native `CObject` instances
retain their ordinary native copy/assignment contracts. See the
[runtime registration contract](runtime-classes.md#registration-contract).

For a class contained in a static archive, use `LO6RS_LINK_CLASS(QualifiedName)` in a linked consumer TU or an equivalent linker retention mechanism. Otherwise the linker may never extract the object file. See `tests/build_contracts/positive.cpp` and `archive.cpp`. This is tested on the available toolchains, not a universal guarantee against arbitrary linker flags, dynamic module unloading or C++ deferred initialization. Avoid invoking cooperative accessors from metadata constructors. Class and list startup operations are not generally concurrent.

The [revised design §15](design-decisions-2026-11-25.md#15-consumer-defined-class-and-property-metadata-2026-11-27)
requires an application-provided linked metadata contract available at the first
native registration, with typed required/optional class and property attributes.
This contract is implemented for native and late-registered authoritative
classes; see [consumer metadata](metadata-contract.md) for integration and validation.
Inferred class/property definitions
are separate from authoritative runtime definitions (§§7 and 9); see
[late-bound reflected classes](runtime-classes.md) for current support.

### Native event listeners

Every `CObject` also implements the lightweight `CEventListener` interface
from `<lo6rs/event_listener.hpp>`. Applications include `<lo6rs/event.hpp>`,
derive reflected events from `CEvent`
and override `void receiveEvent(const CEvent&)` in interested objects. The
inherited implementation ignores all events. Delivery is synchronous, the
argument is borrowed, and callers choose the recipients and lifetime. There
is no implicit broadcast or subscription registry. `CEvent` is itself a
reflected `CObject` with no declared fields; derived events declare their own
class and payload properties and use the normal serialization machinery.
Reconstruction never automatically delivers an event. Transient events with
borrowed operation-specific data must be inspection-only, not transferable.
`CEventListener` remains a native-only interface. Generated unknown and runtime-derived
objects inherit their native base's event handling. Script-visible or
runtime-defined event overrides are a separate future integration decision.
The event foundation and reflected event base change the native C++ ABI;
rebuild all consumers. The lightweight listener header remains usable without
reflection; the event header now requires the ordinary reflection contracts.

## Reflection implementation map

`reflection.hpp` is the convenient full native-reflection entry point.
The narrower headers under `include/lo6rs/reflection/` separate semantic
value operations, object lifetime and class publication. Include the owning
header when implementing or extending a particular responsibility.

| Header | Responsibility |
|---|---|
| `type.hpp` | `CType`, nonvirtual specialized-operation facade and common erased value/storage contract |
| `type_capabilities.hpp`, `type_capability_bindings.hpp` | Independent C++20 concepts, fixed-slot capability tables and compile-time descriptor binding |
| `native_type.hpp` | `CNativeTypeBase<T>`, `CNativeType<T>`, native boxing, allocation-aware snapshots, codec dispatch and weak interning |
| `scalar_types.hpp` | Integer, floating-point, Boolean, string and explicit defaults |
| `array.hpp`, `sequence.hpp`, `associative.hpp`, `optional.hpp`, `variant.hpp` | Collection, optional and discriminated variant descriptor families |
| `enumeration.hpp` | Named choices over native enum or integral storage |
| `native_pointer.hpp` | Native pointers without an invented persistent identity |
| `object_references.hpp`, `reference_codecs.hpp` | Borrowed/shared/weak descriptors and physical reference codecs |
| `dynamic_properties.hpp` | Title-wide type vocabulary and owning property bags |
| `object_base.hpp`, `object.hpp`, `object_view.hpp` | Lightweight `CObject` identity, optional dynamic state and borrowed views |
| `property.hpp` | Native or authoritative runtime property access, read-only descriptor fields and managed setters |
| `native_call_value.hpp`, `method_parameters.hpp`, `method.hpp` | Native transport metadata, optional semantic constraints, exact reference-result transport and ILCPL-backed invocation |
| `compatibility.hpp` | Serialized-field adapters and named compatibility profiles |
| `class_info.hpp` | Inherited class definition, metadata validation and class-dependent object operations |
| `registry.hpp`, `bridge_contract.hpp` | Class publication and factory contracts |
| `../self_reflection.hpp` | Opt-in live metaclasses and registered concrete descriptor identities |
| `unknown_object.hpp` | Built-in unknown class and explicit permissive factory requirements |
| `macros.hpp` | Native declarations, class registration and generated engine-neutral bridges |
| `../runtime_value.hpp` (relative to the reflection directory) | Independently owned native value storage |

Semantic `CType` and `CRuntimeValue` need neither a configured codec inventory
nor native class registration. `CNativeTypeBase<T>` and its concrete codec-backed
subclasses select the application's configured formats, but independent scalar
and collection values do not register classes. When using only these narrower
value headers, the allocation provider is still required for provider-backed
storage; the class metadata provider is not required. Class registration
(including the comprehensive reflection header's built-in unknown root)
continues to require the application's linked metadata contract. Include
`reflection/macros.hpp` for class declaration/registration and generated
bridges; include the relevant type-family headers for the properties and
parameters being declared. `object.hpp` alone defines storage and identity,
not the class registry or class-dependent member definitions.

`CClassInfo`, `CProperty` and `CType` now derive from the lightweight CObject
base and have opt-in live read-only metaclasses. The class metaclass reflects
itself; concrete numeric descriptors expose exact native bounds and defaults.
See [live self-reflection](self-reflection.md) for bootstrap and checked casts.
Live method and parameter descriptors use the same read-only identity contract.
[Portable runtime-class declarations](schema-definitions.md) transport safe
schema data independently of native executable bindings; imported classes
are published only in their target asset environment.
Semantic definitions remain distinct from executable factories, offsets and
invocation bindings. Persistent runtime-class declarations now cover supported
semantic codecs; persistence of all compatibility-environment services remains
a separate task.

## Type composition

The existing hierarchy is deliberately described here, not the proposed future
C++ type-expression model. `CType` is a type-erased semantic descriptor for
native storage; `CNativeTypeBase<T>` implements common native lifetime and codec
operations. Specialized descriptors add constraints or structure. `TypePtr`
and `TypedType<T>` are shared-pointer aliases, not additional base classes.
The interfaces distinguish native storage, boxed values, structural inspection,
reference relationships and serialization. A descriptor's optional capabilities
are not inferred solely from `typeid(T)`. Concrete callers use C++20 concepts
and ordinary methods; erased callers use one shared generated capability table
per descriptor implementation. See [compile-time capabilities](semantic-types.md#compile-time-capabilities). Generalized cv qualifiers, unrealized
template constructors and independent type realization/binding are future design
work, deliberately excluded from the cognitive clarity refactor. See
[semantic types](semantic-types.md) for the current families and
[the extension contract](runtime-values.md#custom-type-descriptors) for native
value lifetime requirements.

Implemented factories in `reflection.hpp` / `serialization.hpp` / `lists.hpp` include `integer_type<T>`, `float_type<T>`, `boolean_type`, `string_type`, `value_type<T>`, `object_type<T>`, `object_pointer_type<T>`, `array_type<T,N>`, `sequence_type<T>`, `optional_type<T>`, enum and list item types, `shared_object_type<T>()`, `weak_object_type<T>()` and `resource_index_type<Ref>()`. Ordered/hash maps, owned byte buffers/images, points/lines/rectangles/polygons/colors, discriminated variants, localized strings, nullable owned C strings and title-wide dynamic properties are described in [semantic types](semantic-types.md). Check `tests/types.cpp` for exact examples, including const pointees. Composition retains the child descriptor rather than reconstructing semantics from its native type. A bounded integer in an array is still bounded; an array of typed list indices retains the target list.

Inline reflected objects use the exact native class representation. Indirect object access accepts compatible derived classes via C++ RTTI and checked conversions. The pointer's native storage and the pointed-to object are not conflated. The [implemented polymorphic tree/graph revision](text-format-revision.md) lets LO6RS reconstruct indirect derived objects inline, without replacing actual class layouts with application-level discriminator records. A by-value native member still cannot hold an arbitrary larger derived class; tree ownership/storage selection must respect C++ representation. Mutable reference method parameters require an addressable native value; const references and return references have separate passing metadata. This implementation does not model every possible C++ pointer/reference/cv/array expression or every form of inheritance. For non-object native pointers, `native_pointer_type<T>(pointee_descriptor, nullable)` composes the pointee type, including nested pointers and const pointees. These descriptors do not invent persistent identity or automatically expose raw pointers to JavaScript; a serializable property requires an explicit paired codec. A complete general C++ type algebra is deliberately not claimed.

Type checking at registration is compile time; validation of dynamic values, object compatibility and list membership occurs at reflected boundaries. Native assignment can bypass range checks and notifications. Published class definitions are immutable; their builder operations reject mutation, and class descriptors cannot be copied or moved. Semantic type descriptors are shared as `const CType` values; custom descriptor implementations must uphold immutability themselves. Standard descriptor factories weakly intern immutable equivalent descriptors per native type. Equivalent simultaneously live descriptors share identity; when all owners release a descriptor it may be recreated later. Custom descriptors may use `canonical_type<T>` if `equals` is pure, symmetric and includes all semantic parameters. `lo6rs::memory::any` is used for copyable values, snapshots and invocation. CObject identity is observed using a weak lifetime token in `CObjectView`; script tokens retain typed guarded ILCPL handles using that same lifetime contract; copy construction creates a distinct identity, and copy assignment preserves the destination token and shared ownership control block. Purpose-built concrete CObjects normally support default construction, copy construction and copy assignment, not necessarily equality comparison. For resource-bearing members, use the checked resource setter in an explicit assignment operator; for collections of nonassignable resource indices, construct a replacement collection and swap. See the [ALife native copy conventions](../examples/alife/README.md#native-object-copy-conventions). A raw native pointer still requires valid lifetime management by its owner.

## Lists

See the [collection guide](collections.md) for `CVirtualList`, unnamed fixed and variable positional lists, and their reflected property descriptors. `CListBase` specializes the common interface for named lists; it remains the identity contract for catalog references.

`CList<T, Tag>` owns named entries. Slots are stable and are not reused after removal. `CListIndex<Tag>` is a distinct, compact signed index type with `-1` as null. `CListBase` provides runtime enumeration, names and IDs. Entries have programmatic and human names; duplicate identities are rejected. The native list accessor supplies actual storage for `list_item_type`. Different lists can share element types; distinct tags offer compile-time discrimination, while actual list identity and membership still require runtime checks. `CContextListIndex<Tag>` with `contextual_list_item_type` retains a context-owned named catalog; the compact legacy positional index remains non-owning. See [asset contexts](asset-contexts.md).

`class_list()` and `list_list()` expose read-only list views over the registries. `class_registry()` and `list_registry()` provide direct enumeration. Ordinary lists also expose type-erased copy, insert, assign and erase operations, with an `editable()` capability. Registry and resource-catalog lists are read-only through that generic interface. `metadata::CSnapshot` (opt-in header `lo6rs/metadata.hpp`) builds ordinary reflected read-only inspection nodes from class, property, type, method, profile, format and list metadata, with retain counts and residency for resource catalog entries. It is a point-in-time projection, not the mutable live metadata itself. List registration must not expose a destroyed list; keep a list alive for the lifetime of its references.

For current demand-loaded resources use `StaticResourceList` or `DynamicResourceList` with `CResourceIndex` (see [catalogs.md](catalogs.md)). Use `CVariableList`, `CFixedList` or a native container for ordinary owning collections: positional membership is not permanent named identity. The earlier eager-lease resource API has been removed; see the [migration notes](catalogs.md#migration-from-the-eager-lease-api).

## Design boundaries

The default core is header-oriented and has no GUI or scripting dependency. Applications may initialize an editor session with a backend, or never instantiate an editor. Standard streams carry serialized data; serialization mode tags are fixed for a linked application; per-operation format and compatibility selections are dynamic. No stable binary plugin ABI, mandatory global GUI, hot swap or universal object garbage collector is required.

### Serialization extension boundary (design target)

Keep default Text, Binary and Wire formats, and permit consumer customization
at value-codec, structural and full-format levels. Core reflection, allocation,
retention and reconstruction semantics are independent of physical identifiers,
framing and record order. Reuse unchanged format components and provide shared
reconstruction operations for alternative layouts. Unknown-property capture,
interpretation and reference discovery depend on format/schema capabilities;
do not require every custom format to support recovery. The existing configured
format mechanism is a starting point, not yet verification of all such layouts.
See [serialization](serialization.md) and the [governing specification §7](design-decisions-2026-11-25.md#7-serialization-compatibility-and-unknown-data).

## Resource-list and collection distinction

The registered `CResourceList` interface supports static and dynamic catalogs and the permanently resident class registry. `CMasterResourceList` is a separate read-only, dependency-ordered registered list. Per-instance `std::vector<T>` collections do not acquire resource catalog identity, sorting, or tombstone constraints. See the current [catalog guide](catalogs.md) for policy templates and `CResourceIndex`. Shared and weak object pointers preserve a single native control block; they do not share ownership of exclusive resource payloads. Reflected custom types can override editors by property/type and backend without changing their codecs.

## Compile-time enum label lists

For enums whose labels are known at compile time, include
`<lo6rs/static_enum.hpp>` and declare the immutable vocabulary explicitly:

```cpp
enum class AnimationState { IDLE, WALKING };
inline constexpr lo6rs::CStaticEnumLabels ANIMATION_LABELS(std::array{
    lo6rs::CEnumLabel{AnimationState::IDLE, "idle", "Idle"},
    lo6rs::CEnumLabel{AnimationState::WALKING, "walking", "Walking"}
});
static_assert(ANIMATION_LABELS.find("Walking", true) == AnimationState::WALKING);
```

Register the corresponding member using `LO6RS_PROPERTY(state, "Animation State",
lo6rs::enum_type(ANIMATION_LABELS))`. The `consteval` constructor rejects empty
lists, empty names, duplicate enum values, and duplicate names in either naming
domain. Declaration order is retained, including for non-contiguous enum values.
The macro captures the unqualified enumerator name; `CEnumLabel` is also available
for an explicitly supplied programmatic name. `find` and `name` can be used
during constant evaluation and return `std::optional`
for absent entries. Labels should refer to static-lifetime strings. Reflection
copies the label strings into the ordinary immutable semantic enum descriptor,
so text/binary serialization, editor validation and descriptor equality use the
existing implementations. This is an immutable compile-time vocabulary, not a
resource catalog or an owning object collection. It does not auto-register a
separate global list. The existing runtime `enum_type(vector)` API remains useful
for application-defined vocabularies. See `tests/static_enum.cpp` and the
negative build tests for invalid declarations.

`CName` values retain their public mutable strings for application-side construction. The constructor and publication boundaries (class, property, method, profile, enumeration, list and catalog registration) reject either empty naming domain, including invalidated or moved-from inputs. Published registry names are exposed as const values.
