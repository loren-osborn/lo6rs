# Consumer-defined class and property metadata

This is the implemented authoritative-registration portion of [design §15](design-decisions-2026-11-25.md#15-consumer-defined-class-and-property-metadata-2026-11-27). Metadata belongs to definitions, not individual instances. The consumer chooses its own vocabulary, required and optional attributes, and semantic types; LO6RS does not prescribe layout versions, historical aliases, or application meaning.

## Contents

- [Required integration change](#required-integration-change)
- [Complete example](#complete-example)
- [Registration and lifetime](#registration-and-lifetime)
- [Inspection and persistence](#inspection-and-persistence)
- [Verification](#verification)
- [Metadata evidence from an independent format](#metadata-evidence-from-an-independent-format)

## Required integration change

Every program registering LO6RS classes (including consumers of the comprehensive reflection header) must provide exactly one externally linked `lo6rs::application_metadata_schema()` in a translation unit. For applications that do not need additional metadata:

```cpp
#include <lo6rs/metadata_contract.hpp>
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()
```

This is separate from the allocation provider (`LO6RS_DEFINE_DEFAULT_ALLOCATOR()` or the application's allocator functions). A memory-only application or a value-only application using narrow `reflection/scalar_types.hpp`, collection descriptors and `runtime_value.hpp` without class registration does not need a metadata provider. Neither provider is silently supplied by the installed or embedded core target. Missing and duplicate metadata providers fail at link time. LO6RS-owned tests/examples link a shared, format-independent empty provider object except where they exercise a custom contract.

## Complete example

The following single-TU example can also be split into an application provider TU and any number of class definition TUs. The same header configuration must be used in all reflection-using TUs.

<!-- lo6rs-example: metadata_contract -->

```cpp
#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
LO6RS_DEFINE_DEFAULT_ALLOCATOR()

const CMetadataSchema& lo6rs::application_metadata_schema() {
    static const CMetadataSchema schema{
        {{"version", "Layout Version"}, MetadataTarget::CLASS_DEFINITION,
         integer_type<int>(1, 100), true},
        {{"units", "Units"}, MetadataTarget::PROPERTY, string_type(), false},
        {{"priority", "Priority"}, MetadataTarget::PROPERTY,
         integer_type<int>(0, 10), true}
    };
    return schema;
}

struct CExample : CObject {
    int m_length = 7;
    LO6RS_DECLARE_CLASS(CExample, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CExample, "Example", "Example")
    LO6RS_CLASS_METADATA("version", 1);
    LO6RS_PROPERTY_NAMED(m_length, "length", "Length", integer_type<int>(0, 100));
    LO6RS_PROPERTY_METADATA_NAMED("length", "priority", 4);
    LO6RS_PROPERTY_METADATA_NAMED("length", "units", std::string("cm"));
LO6RS_END_CLASS()

int main() {
    const auto& cls = CExample::GetStaticClassInfo();
    const auto& length = cls.property("length");
    std::cout << lo6rs::memory::any_cast<int>(cls.metadata("version").m_value) << '\n';
    std::cout << lo6rs::memory::any_cast<std::string>(length.metadata("units").m_value) << '\n';
    return lo6rs::memory::any_cast<int>(length.metadata("priority").m_value) == 4 ? 0 : 1;
}
```

Compile with `c++ -std=c++20 -Iinclude -Iembedded/ilcpl/include example.cpp -o example` from the repository root. Supply values of the exact native type (`std::string`, not a string literal's pointer type); semantic validation uses `CType::validateBoxed`, and descriptor-owned values are copied with `CType::copyBoxed`. Custom copyable `CNativeTypeBase<T>` implementations may provide metadata types even without serialized value codecs. The `bool required` in `CMetadataDefinition` is independent of a type's semantic default. Optional attributes have no implicit default.

`MetadataTarget::BOTH` applies a key to both class and property definitions with the same requirement and type. Independent definitions for the same key in disjoint target domains are allowed; overlapping programmatic or human-readable names are rejected. `metadata_schema().definitions()` enumerates the contract. Its `find(key, target)` returns a nullable descriptor pointer. Each class and property exposes `metadataValues()`, `findMetadata(key)` (null if absent), and `metadata(key)` (throws `std::out_of_range` if absent). A validated `CMetadataValue` contains its programmatic key, `lo6rs::memory::any` value and shared semantic type descriptor.

## Registration and lifetime

The provider returns an immutable, first-use schema with application lifetime. LO6RS calls the provider once, including when only the built-in reflection root is used. It can be invoked before `main()` from another translation unit. Never use a dynamically initialized global schema or recursively request class registration while constructing the contract. Independent scalar and custom value descriptors are tested; object-dependent or resource-dependent metadata schema construction and recursive provider entry remain unverified. Supply provider-backed storage and keep custom type dependencies alive through static descriptor teardown. The ordinary single-threaded registration contract still applies.

Native declaration macros accumulate metadata before `LO6RS_END_CLASS()`; property metadata must name an already declared own property. Native final-validation failures print the class, property (when relevant) and key, then fail startup. Invalid builder operations carry contextual exception messages. `CClassInfo::addMetadata` and `addPropertyMetadata` are the builder APIs for `register_runtime_class`; they use the same validation before publication. Rejected authoritative registrations do not add catalog entries. Metadata cannot be changed or new properties added after publication. Class metadata is not inherited; inherited properties expose their original definition and metadata. Optional defaults, class metadata inheritance/override policies and other extension namespaces are deliberately not implemented.

The internal root, built-in unknown placeholder, metadata inspection nodes and macro-generated unknown placeholders are exempt from **required** application keys. For a manually defined recovery-only placeholder, declare the type using `LO6RS_DECLARE_CLASS_NO_BRIDGES` and end its native descriptor with `LO6RS_END_UNKNOWN_CLASS()` before `LO6RS_REGISTER_UNKNOWN(Base, Placeholder)`. Ordinary native and runtime class definitions must use strict validation, not this exemption. Any metadata supplied even by exempt descriptors is validated against the contract. The graph recovery reader now reports missing required programmatic keys on its shared `CUnknownClass` and `CUnknownProperty` descriptors. See [unknown recovery](unknown-recovery.md). Inferred metadata capture is available through a consumer-supplied read-scoped hook (see below); no metadata defaults are fabricated.

## Inspection and persistence

The opt-in `metadata::CSnapshot` projection includes `metadata attribute` children under the owning class/property. Its C++ `Node::attribute` carries the copied typed value and its descriptor; the general reflected inspection UI shows the attribute name and type tree, not yet a formatted native value. Snapshot nodes remain read-only. The contract does not automatically write descriptor metadata into object files; consumer formats can consult the definition metadata as needed. Historical compatibility profiles retain their independent responsibilities.

## Verification

`tests/metadata_contract/` exercises a nonempty provider in a different TU, required/optional values, custom CType, invalid/missing keys, duplicate definitions/assignments, wrong targets, inherited property access, publication rollback, sealed metadata, internal exemptions, typed snapshots, pre-main diagnostics and missing/duplicate link providers. Use `ctest --test-dir build -R 'metadata|reject_.*metadata_provider' --output-on-failure` after building. Independent installed and source consumers explicitly provide an empty contract. See [testing.md](testing.md) and [verification-history.md](verification-history.md) for actual execution scope.

### Metadata evidence from an independent format

`CSerializationPolicy::m_captureUnknownMetadata` is an optional trusted, read-scoped
callback invoked once per inferred class/property definition after the
population is collected. It receives the class-qualified property set, a
nullable property pointer (null for an unresolved class), and the originating
format. The consumer parses its own physical metadata placement and returns
`CSerializedMetadata` records (logical key, original value bytes, optional
independently interpreted `lo6rs::memory::any`). The core validates known metadata against
the linked schema and attempts ordinary bounded complete-value decoding when
supported. No graph resolution or speculative object construction is used for
value-only decoding. An independently decoded value still needs the exact
native type and semantic validation. No metadata is automatically written in
the default object format; custom writers can retrieve preserved source records
and emit them in their own layout. The hook does not itself parse or preserve
an arbitrary external metadata envelope.

The shared inferred class/property exposes raw `metadata` entries with a status
(valid, unknown key, duplicate key, invalid value, unsupported encoding) and
`findMetadata` for validated values only. Duplicate values are all kept but
none validated. Invalid or absent required keys remain soft diagnostics. Raw
bytes are bounded by per-value and aggregate read limits; callback failure or
budget violation rejects transactionally. Valid evidence remains provisional,
not an authoritative descriptor or a fabricated default. The ordinary
`metadata::CSnapshot(recovered_object)` projects a population's evidence and
missing-key diagnostics, including typed attribute copies and original source
bytes on read-only snapshot nodes.


For live inspection of the authoritative `CClassInfo`, `CProperty` and `CType`
objects, see [self-reflection](self-reflection.md). Initializing the internal
metaclasses uses the existing linked provider but does not impose consumer
metadata requirements on the internal classes. The provider's own typed
attribute values and persistence policy remain separate contracts.
