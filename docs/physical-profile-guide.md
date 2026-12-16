# Preparing and storing physical profiles

A physical profile describes **how** reflected data is represented. It does
not define a new native class, change the semantic type of a property, or
choose the class's application mode. Use this guide when an application must
store a format declaration separately from the objects it will read or write.

For an explicitly ordered native record built from these physical codecs, see
[ordered positional record layouts](record-layouts.md). Its typed executable
plans are currently distinct from portable reflected profile declarations:
storing a physical component definition does not store a native callback or
member binding.

## Choose the appropriate configuration

| Need | Use |
|---|---|
| Select a standard profile or supply C++ component instances | `CDocumentConfiguration`, then `CPreparedSerializationPlan` |
| Save a selection of existing named components | `CPhysicalProfile`, then `CPhysicalComponentRegistry::compile` |
| Save typed component parameters as well as their bindings | `CParameterizedPhysicalProfile`, then `CPhysicalComponentRegistry::compile` |
| Dispatch application requests through a virtual object policy | `CSerializationRegistry` and [named modes](named-serialization.md) |

The physical component registry resolves versioned component identities. The
serialization mode registry maps unsigned application request IDs to prepared
plans. They solve different problems; neither is a file-format detector.

Include `<lo6rs/physical/declarations.hpp>` when inspecting or editing
portable profile records without preparing a format. It contains the reflected
schemas, including the registration needed to decode the declarations.
Include `<lo6rs/physical_profiles.hpp>` when resolving component identities,
registering native factories, or compiling an executable plan. The original
include still provides the complete interface. Merely inspecting a declaration
never calls a component factory.

## Checked profile configuration

Use `registry.tryConfigureProfile(profile)` for either a plain or parameterized
profile to obtain a `CResult<CDocumentConfiguration>` before preparing a plan.
Unknown component IDs, invalid parameter values, incompatible component families,
dependency cycles, and declaration budget violations return structured errors.
Parameterized definitions are resolved in a private registry; neither a successful
nor a failed configuration publishes those IDs to the caller's registry.

A custom typed factory registered through
`tryAddDefinitionFactory<Definition, Interface>` receives its declared
`CDefinitionDependencies` and a `CCallStackDebugContext&`. Its construction
callback returns `CResult<std::shared_ptr<const Interface>>`; use
`available.tryGet<Interface>(id)` to resolve dependencies and propagate their
failures without unwinding. The existing `addDefinitionFactory` and `compile`
interfaces remain compatibility entry points. A legacy callback is not
automatically converted into a result-native implementation.

## A complete example: a three-byte signed integer

The application already knows the representation of the profile declaration
itself (the bootstrap format). It writes that declaration using standard Text,
reads it back using the same plan, validates and compiles it, and only then
uses the new plan to read and write data. This example uses a 32-bit native
property with a signed three-byte big-endian physical encoding. The native
semantic type remains unchanged.

<!-- lo6rs-example: portable_profile -->

```cpp
#include <lo6rs/physical_profiles.hpp>
#include <cassert>
#include <cstdint>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

struct CReading : CObject {
    std::int32_t m_value = 0;
    LO6RS_DECLARE_CLASS(CReading, CObject);
};
LO6RS_BEGIN_CLASS(CReading, "Reading")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<std::int32_t>());
LO6RS_END_CLASS()

int main() {
    CPhysicalComponentRegistry registry;
    CParameterizedPhysicalProfile declaration;
    declaration.m_profile.m_base = "lo6rs.wire.v1";
    auto integer_ptr = std::make_shared<CPhysicalFixedIntegerDefinition>();
    integer_ptr->m_id = "example.integer24.v1";
    integer_ptr->m_bytes = 3;
    integer_ptr->m_order = StreamByteOrder::BIG_ENDIAN_ORDER;
    declaration.m_definitions = {integer_ptr};
    declaration.m_profile.m_bindings = {{"integer", integer_ptr->m_id}};

    const auto& bootstrap = default_stream_text();
    std::stringstream metadata;
    bootstrap.writeGraph(metadata, declaration);
    // A separate reader process must register the declaration classes.
    (void)CParameterizedPhysicalProfile::GetStaticClassInfo();
    auto graph = bootstrap.readGraphStrict(metadata);
    const auto& restored =
        dynamic_cast<const CParameterizedPhysicalProfile&>(graph.root());
    const auto prepared = registry.compile(restored);

    CReading source;
    source.m_value = 0x010203;
    const auto bytes = prepared.encodeObject(source);
    assert(bytes == std::string("\x01\x02\x03", 3));

    CReading destination;
    std::istringstream input(bytes + "!");
    prepared.readObjectStrict(input, bytes.size(), destination);
    assert(destination.m_value == source.m_value && input.get() == '!');

    // Editing the declaration does not modify an already compiled plan.
    integer_ptr->m_order = StreamByteOrder::LITTLE_ENDIAN_ORDER;
    const auto little = registry.compile(declaration);
    assert(little.encodeObject(source) == std::string("\x03\x02\x01", 3));
    assert(prepared.encodeObject(source) == bytes);

    // An invalid physical width is rejected before any asset I/O.
    integer_ptr->m_bytes = 0;
    bool invalid = false;
    try {
        (void)registry.compile(declaration);
    } catch (const CLegacyException&) {
        invalid = true;
    }
    assert(invalid);

    // The native value is valid but does not fit in the physical encoding.
    source.m_value = 0x800000;
    invalid = false;
    try {
        (void)prepared.encodeObject(source);
    } catch (const CLegacyException&) {
        invalid = true;
    }
    assert(invalid);

    // A truncated bounded read must not overwrite the destination.
    std::istringstream truncated(bytes.substr(0, 2));
    invalid = false;
    try {
        prepared.readObjectStrict(truncated, 2, destination);
    } catch (const CLegacyException&) {
        invalid = true;
    }
    assert(invalid && destination.m_value == 0x010203);
}
```

The two provider macros supply the default allocator and empty metadata
schema for this standalone program. In a larger application, define the
chosen providers only once. See [build and consumption](build.md) and the [quick start](quickstart.md).
The published example is compiled and executed by CTest.

## Preparation and lifetime

1. Select the bootstrap profile and operation outside the declaration. Reading
   a declaration as an object graph does not apply it to the enclosing stream.
2. Inspect or edit the data-only declaration. Its base, component identities,
   parameters and bindings are reflected properties. Profile-local definitions
   are not additions to the host registry.
3. Compile against the host's registered component families and definitions.
   Invalid identities, wrong component kinds, unsupported parameters and
   incompatible combinations fail preparation. Custom factories are trusted
   native code registered by the host, not code embedded in the declaration.
4. Retain the compiled plan. Its component handles are independent of the
   mutable declaration; each operation constructs its own synchronous session.
   A new declaration or edit requires a new compilation.
5. Select the same compatible plan on the receiving side, and supply the
   expected class and external knowledge when required. A physical declaration
   does not by itself describe every semantic property or historical schema.

`readerKnowledge()` on the common plan returns an optional structural knowledge
plan for composed Binary. Text and Wire currently return no such analysis.
A missing schema or dictionary must be supplied by the application; a digest
or version can verify or help select knowledge but does not supply its contents.
See [composed Binary](configured-binary.md) and [asset contexts](asset-contexts.md).

## Limits and further reading

The supported declaration families and slot names are listed under
[portable physical profile declarations](stream-formats.md#portable-physical-profile-declarations).
Not every executable configuration is declaratively representable yet. In
particular, the mixed bit/byte direct-object fixture is an explicit C++ profile,
not a general portable per-property profile. Preparation is not a guarantee
of arbitrary external-format compatibility or lossless unknown-data recovery.
Those require independent format evidence and the appropriate documented
[recovery contract](unknown-recovery.md).
