# Portable runtime-class declarations

LO6RS exposes its authoritative class, property, method, parameter and type
objects through [live self-reflection](self-reflection.md). A published
native definition is still executable-local, immutable metadata: its offsets,
member bindings, factories and invocation callbacks must never be restored
from untrusted bytes. The portable schema document is a transport for
**declarations**, not a replacement class/type registry.

This first version persists context-owned, explicitly defined runtime classes
and their own runtime properties, in parent-before-child order. It is an
ordinary reflected CObject tree of inline value records, so the existing Text,
configured Binary and other compatible object formats can encode the same
schema. No schema-specific parser or physical file grammar is introduced.

The [physical profile declaration](physical-profile-guide.md) is a separate
transport object: it describes encodings and framing rather than class and
property semantics. Choose a bootstrap format for either declaration before
reading it. Compiling a physical declaration does not install a runtime class;
installing a runtime schema does not change the physical plan. The application
coordinates both through its [asset context](asset-contexts.md).

## Basic workflow

A runtime schema describes a semantic class definition, not the values of an
instance. This example defines a local class with an integer property, exports
its declaration, loads it into a second environment and then loads a separate
object using the restored class. A known Text representation is used for both
streams; the native bridge factory is provided by the application. The two
contexts deliberately have independent class identities. The application
explicitly includes `self_reflection.hpp` in its bootstrap translation unit;
portable schema headers do not need to instantiate metaclass initialization
in every translation unit.

<!-- lo6rs-example: portable_runtime_schema -->

```cpp
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/schema_definitions.hpp>
#include <lo6rs/self_reflection.hpp>
#include <cassert>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

using namespace lo6rs;
using namespace lo6rs::schema;
using namespace lo6rs::serialization;

int main() {
    initialize_self_reflection();
    CSchemaRegistry codecs;
    CSerializationOptions source;
    source.knowledge().m_pAssetContext = memory::make_shared<CAssetContext>(
        CompatibilityMode::TRANSLATED);
    const CSchemaNativeBase allowed[] = {
        {&CObject::GetStaticClassInfo(), [](const CClassInfo& cls) {
            return std::make_unique<CRuntimeDefinedObject>(cls);
        }}
    };
    auto class_ptr = std::make_unique<CRuntimeDefinedClass>(
        CName{"Counter", "Counter"}, allowed[0].m_pClass);
    class_ptr->addRuntimeProperty({"count", "Count"}, integer_type<int>(0, 100, 3));
    const auto& original = source.knowledge().m_pAssetContext->addClass(
        std::move(class_ptr), allowed[0].m_factory);
    auto object_ptr = original.create();
    original.property("count").set(*object_ptr, 42);

    auto document = capture_runtime_schema(*source.knowledge().m_pAssetContext, codecs);
    std::stringstream declarations, payload;
    write_object(declarations, document, format<CText>());
    write_tree(payload, *object_ptr, format<CText>(), source);

    CSchemaDocument restored;
    read_object_strict(declarations, restored, format<CText>());
    CSerializationOptions target;
    target.knowledge().m_pAssetContext = memory::make_shared<CAssetContext>(
        CompatibilityMode::TRANSLATED);

    // Parsing declarations alone does not authorize native construction.
    bool rejected_bool = false;
    try {
        install_runtime_schema(restored, target, codecs, {});
    } catch (const CLegacyException&) {
        rejected_bool = true;
    }
    assert(rejected_bool && target.knowledge().m_pAssetContext->classes().empty());

    install_runtime_schema(restored, target, codecs, allowed);
    const auto& installed = *target.knowledge().m_pAssetContext->classes().at(0);
    assert(&installed != &original);
    auto default_ptr = installed.create();
    assert(installed.property("count").get<int>(*default_ptr) == 3);
    auto restored_ptr = read_tree(payload, format<CText>(), target);
    assert(&restored_ptr->GetClassInfo() == &installed);
    assert(installed.property("count").get<int>(*restored_ptr) == 42);
    assert(installed.property("count").type().equals(original.property("count").type()));
}
```

The declaration and object streams are independent in this example. Installation
is a separate successful operation; if loading the payload later fails, the
already installed schema is not rolled back. Use the [document-header
transaction](#installing-a-schema-from-a-document-header) below when schema
installation and payload reconstruction must succeed or fail together. An
unavailable class is not permission to install an arbitrary declaration:
use an authorized base and a supported type vocabulary, or the appropriate
[unknown-data recovery](unknown-recovery.md) policy.

`CSchemaDocument` is also supported by the compiled dictionary Binary facade:
`default_binary_format().encodeObject(document)` and its bounded
`readObject(stream, extent, document)` counterpart. A class schema must be
parsed under strict field policies. Do not request permissive/ignore decoding
of an untrusted schema document. An ignored field cannot be recovered by the
installer; the installer rejects retained generic and dynamic fields in all
schema records.

The four public record types have their own ordinary internal class definitions
and can be inspected or edited like other CObjects. Registration is lazy when
the record descriptors are first needed. Use `CSchemaDocument::GetStaticClassInfo()`
if the application needs these definitions in the registry before loading a
polymorphic document. Like other internal definitions, they do not require
application-specific metadata attributes. Installation of application classes
still enforces the application's metadata contract.

## Record vocabulary, version 1

| Record | Persisted fields |
| --- | --- |
| `CSchemaDocument` | `version`, ordered `classes` |
| `CSchemaClass` | `programmatic`, `human`, `parent`, `parentLocal`, own `properties` |
| `CSchemaProperty` | `programmatic`, `human`, `presentation`, `type` |
| `CSchemaType` | `kind` (stable codec key), ordered `arguments` |

Names use their original programmatic and human spellings, never translations.
`parentLocal` distinguishes an earlier record in this document from an
explicitly authorized native base. Inherited properties are not duplicated.
Native identity is resolved by name against the supplied allowlist, not a
compiler-dependent type name or an index in the process-global registry.
Property order and presentation are retained. Each property references a
reconstructed semantic descriptor; the usual descriptor interning can share
identical instances. The format does not promise preservation of distinct
addresses of semantically equal descriptors across processes.

The argument vocabulary is a serializable discriminated variant of `uint64_t`,
`double` and `std::string`. It is a restricted data-only transport for schema
parameters. It is not a new fallback representation: runtime property recovery
still uses the four-alternative `CFallbackValue` with its actual CType. Schema
records already have a structural CObject representation, so arbitrary object
pointers are intentionally absent from their argument vocabulary.

### Standard type codecs

| Key | Arguments |
| --- | --- |
| `i8`, `u8`, `i16`, `u16`, `i32`, `u32`, `i64`, `u64` | Three words: minimum, maximum, initial value |
| `f32`, `f64` | Three finite doubles: minimum, maximum, initial value |
| `bool` | One canonical word, 0 or 1, for the initial value |
| `string` | Zero arguments for the standard descriptor; one string for an explicit initial value |
| `localized-string` | Zero arguments for the standard localized descriptor |

Signed words use the same modulo-2^64 representation as the fallback system;
for example, `INT64_MIN` is `0x8000000000000000`. Reconstruction rejects words
that cannot be canonically represented in the requested native width. All
numeric constraints and defaults are validated using their actual native
types. Floating parameters must be finite and exactly representable in the
requested width. Numeric capture uses the registered concrete metaclass
identities and exact native bounds; it does not round through `long double`.
The standard float codecs reject nonfinite bounds instead of approximating
or dropping them.

## Extending the type vocabulary

The application can approve additional native storage/descriptor families
without modifying the schema parser or adding another virtual method to CType.
For example, a particular supported point descriptor can have its own stable
codec key:

```cpp
using Point = CPoint2<int>;
codecs.addType<Point>("example.point.v1",
    [](const CType& type) -> std::optional<SchemaArguments> {
        auto expected_ptr = point_type(integer_type<int>(-2, 5));
        if (type.equals(*expected_ptr))
            return SchemaArguments{};
        return std::nullopt;
    },
    [](const SchemaArguments& arguments) {
        if (!arguments.empty())
            throw CError("invalid point schema arguments");
        return point_type(integer_type<int>(-2, 5));
    });
```

The capture callback returns no match or a portable argument list. The rebuild
callback returns a `TypedType<T>` for a known compiled storage type. The registry
checks the owned-value layout and exercises its actual default construction and
validation contract. Capture reconstructs the candidate and checks semantic
equality in both directions; a missing codec, an ambiguous match or a changed
semantic descriptor fails instead of exporting a lossy declaration. Duplicate
keys are rejected. On installation, the typed factory adds a runtime property
through the existing template API, preserving compile-time codec availability
and native storage checks. No new C++ type is manufactured at runtime.

Callbacks are trusted application code, not a scripting or execution facility
for files. They must validate their arguments, remain independent of ephemeral
object identities and resource state, and avoid external side effects. The
installer cannot reverse arbitrary callback effects. Do not encode process
addresses, type names derived from compiler RTTI, or executable pointers as
arguments. Consumers are responsible for choosing stable keys and evolving
their custom codecs compatibly. The capture registry is consulted during
schema export only, not during normal CType capability or property dispatch.

## Installation and security boundary

- The target must have a mutable translated or permissive asset context. The
  ordinary strict policy and frozen snapshots cannot publish new definitions.
- All records are installed in one class-only savepoint. The installer builds
  a private inventory retaining existing definitions; a failure in the last
  record does not expose the first record to the surrounding read, even when
  the caller catches the exception. A successful batch replaces only the
  working class inventory, preserving other staged mode, profile, catalog and
  observation state. Copies of the active `CContext` see the complete new
  inventory. Outside an asset read, installation owns the transaction; inside
  one, it joins that transaction. Nothing reaches the long-lived asset context
  until the outermost operation succeeds. A later payload error rolls back
  the schema together with any header-selected compatibility mode. A local
  parent must still precede its child in the same schema batch.
- The native base allowlist supplies trusted bridge factories. Child records
  inherit their native ancestor's approved factory. Existing class publication
  and runtime slot validation rules remain in force. A consumer-provided
  factory is trusted; its actual instance compatibility is checked by
  `CClassInfo::create()` as usual, not by executing arbitrary constructors
  during schema installation.
- The portable schema import path rejects shadowing globally published class
  names and the reserved `lo6rs::` namespace. Existing explicitly configured
  native compatibility profiles remain the mechanism for historical native
  name/layout migrations. Independently loaded runtime schemas may still use
  identical names in different contexts.
- Missing or forward parent references, duplicate classes/properties, invalid
  constraints, unsupported codec keys, wrong argument representations and
  unsupported version numbers fail. Class, aggregate property and argument
  counts, inheritance depth, individual string sizes and aggregate string bytes
  are bounded by Context limits. Serialized input must also obey the ordinary
  physical document byte limits.
- The imported class definitions and their parent links have the same ownership
  behavior as other context-local definitions. Native instances retain their
  class descriptors after the context owner is released. No global class
  registration is performed for imported declarations.

## Installing a schema from a document header

Use the existing bounded `read_asset_document` transaction to combine physical
header discovery, portable schema reconstruction and dependent object loading.
For example, an application-defined versioned envelope can contain a version
byte, a previously validated length-delimited configured Binary schema section,
and a native Text tree payload:

```cpp
using namespace lo6rs;
using namespace lo6rs::serialization;
using namespace lo6rs::schema;

// The caller supplies a trusted CSchemaRegistry, native-base allowlist and
// schema extent from the envelope (schema_size); the existing Binary reader
// checks that extent against its limits. The outer read bounds the whole file.
CSerializationOptions options;
options.knowledge().m_pAssetContext = memory::make_shared<CAssetContext>(
    CompatibilityMode::STRICT, CompatibilityMode::TRANSLATED);
auto root_ptr = read_asset_document(input, options,
    [&](std::istream& in, const CContext& active) {
        if (in.get() != '2')
            throw CError("unsupported envelope version");
        active.transitionCompatibility(CompatibilityMode::TRANSLATED);
        CSchemaDocument schema;
        default_binary_format().readObject(in, schema_size, schema, active);
        install_runtime_schema(schema, active, codecs, bases);
        return read_tree(in, format<CText>(), active);
    });
```

A `m_prepareAssetRead` callback can also install a trusted schema; the nested
installer does not invoke the outer preparation callback again. The source
stream is not rewound on error. The savepoint covers class declarations only,
not arbitrary effects of user callbacks. Do not reenter or mutate the outer
context through captured callbacks while a schema batch is being built. A
change to the outer class inventory or compatibility mode during staging is
rejected. This example defines no new standard file format: the application
chooses the envelope and physical components. It demonstrates the transaction
boundary for application-controlled version handling. Its independently
encoded sections are chosen by the application in advance; it is not a
mechanism for switching an active physical plan based on the version. A
historical file need not contain a portable schema: the application can
select pre-registered class translation modules instead.

## Deliberate boundaries and next milestone

Version 1 is an independently serializable set of runtime class declarations,
not a full saved `CAssetContext`. It does not persist selected compatibility
profiles, learned range/override evidence, catalogs, dynamic-property tag
schemas, executable method bodies or runtime implementation callbacks. Class
and property attributes are not yet included; capture rejects explicit
attributes and own profiles/methods rather than discarding them. Required
application metadata continues to be checked on reconstruction. Capturing
classes with installed runtime method overrides fails. Native class definitions
are identified by their approved parent identity, not cloned from a file.

General automatic compound reconstruction is intentionally not implemented:
consumer-registered codecs establish the storage contract for each additional
shape. A future fully generic fallback-backed structural type can extend this
vocabulary without relying on arbitrary native template instantiation. The
current schema transport is sufficient to exercise persisted class declarations,
exact scalar types, and explicitly approved compound descriptors in both the
native Text and dictionary Binary serializers.

The next principal development milestone is [configurable serialization](stream-formats.md#next-configurable-serialization-milestone).

The `CTextRuntimeSchemaEnvelope` prototype supports trees, graphs, ordered forests and direct objects.
Use `writeGraph()`/`readGraph()` for shared references or cycles, selecting
counted or merge-friendly framing before I/O. `readGraphSchema()` inspects
only the portable runtime declarations without installation. For example:

```cpp
const auto envelope = CTextRuntimeSchemaEnvelope::mergeFriendly();
envelope.writeGraph(output, root, codecs, source_options);
auto graph = envelope.readGraph(input, codecs, bases, target_options);
```

Retain the graph owner while using its nodes. The runtime declarations and
graph reconstruction share the same asset transaction. The target must
explicitly authorize the native bases and contextual runtime definitions;
this envelope does not install native class descriptions or change policies.

For opt-in selected class shape evidence, use `withClassLayouts()` instead
of `mergeFriendly()`. The additional layout section includes the selected
ordered fields of encountered native and runtime classes and their ancestors.
It uses the existing semantic layout vocabulary, not a complete portable
CType declaration. The reader compares layouts against the host's selected
classes; it neither creates native definitions nor selects a translation.
`readClassLayouts()` consumes the section after runtime-schema inspection.
Missing and incompatible layouts fail inside the outer asset transaction.
See [stream formats](stream-formats.md) for scope and limitations.

For a forest, pass a span of distinct root pointers to `writeForest()`;
`readForest()` returns an owning vector in document order. An empty forest
is valid, but repeated identities and borrowed references are not. For a
caller-owned direct object, use `writeObject()` and `readObject()`; the
selected class name is checked against the existing destination. Both modes
support all three revisions, with mode-specific `readForestSchema()` and
`readObjectSchema()` inspection. The direct reader checks the complete body
extent before registered native publication. Runtime declarations and
layout verification retain the same transactional rules as trees and graphs.

`withExtendedClassLayouts()` selects revision 4 for every document mode. It
adds exact native integer/float descriptor bounds and initial values and
paired named-enum spellings/default to the recursive layout evidence. This
is not a request to install those native types. Plain or unrecognized numeric
storage descriptors explicitly supply shape only. Other semantic metadata
and the final editable class grammar remain outstanding.

### Document-selected portable declarations

The opt-in revision 6 Text runtime-schema envelope uses the same portable
record vocabulary, selecting only context-owned runtime classes reached by
object traversal and their ancestors. The existing standalone
`capture_runtime_schema()` still exports the entire context. Selection is by
authoritative class identity, not by a checksum or matching spelling. A
selected local parent is required in the same batch. Unsupported unused
classes do not prevent writing the selected document; unsupported selected
classes do. Custom codec prerequisites and trusted native bases remain host
knowledge. See [Text envelopes](stream-formats.md#text-envelope-with-portable-runtime-schema-prototype).

### On-demand consultation in Text envelopes

The standalone `install_runtime_schema()` function retains its strict
whole-document installation contract. An explicitly configured Text
runtime-schema envelope can instead select `TextRuntimeDeclarationPolicy::ON_DEMAND`
(with `TextClassLayoutPolicy::SUPPLEMENTARY` if layouts are present). It
indexes the bounded declaration inventory and selects a missing class's
local ancestor closure. The installer can reuse an already authoritative
runtime ancestor only if its parent and own property names, order,
presentation and semantic types match. New definitions use the original
trusted native bridge allowlist and class-only savepoint within the enclosing
asset transaction. A missing codec key (`CSchemaRegistry::hasCodec()`),
local ancestor or authorized native bridge leaves the name unresolved
rather than making an unrelated schema prerequisite mandatory. The host's
existing reconstruction policy decides whether unresolved named classes
can be recovered. Invalid materializable declarations and conflicting
ancestors are errors. Unused declarations need not be installed. No native
binding or frozen context is modified, and no file data authorizes a mode
transition.
