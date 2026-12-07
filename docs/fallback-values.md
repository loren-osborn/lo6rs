# Canonical fallback values

`<lo6rs/fallback_value.hpp>` defines `CFallbackValue` and `CFallbackStorage`,
the common in-memory representation used for promoted unknown properties and
permissive contextual storage overrides. Native CObject members, intentional
runtime-defined native properties and method transport retain their existing
representations.

The four alternatives are:

```cpp
using CFallbackStorage = std::variant<double, std::uint64_t,
    std::shared_ptr<CObject>, localization::CLocalizedString>;
```

A `CFallbackValue` also retains the precise immutable `CType` descriptor.
The descriptor, not the alternative index, determines how a value is interpreted.
The fallback vocabulary is deliberately small; the semantic vocabulary remains
extensible. This is a storage abstraction, not a new binary file format and
not a guarantee that each fallback object is smaller than its original native
value.

| Storage | Meaning determined by the descriptor |
| --- | --- |
| `double` | Native float/double and integral values at most 32 bits wide, except Boolean, named enumerations and packed bitfields. |
| `std::uint64_t` | Full-width integral values, Boolean, named enumerations and packed words. |
| `std::shared_ptr<CObject>` | Shared native object identity, including null, or a privately owned compound-value box. |
| `localization::CLocalizedString` | Source text with optional localization context, or ordinary nonlocalizable literal text. |

## Numeric and object identity

Signed integers and negative enumerators use the mathematical modulo-2^64
unsigned encoding. For instance, `int64_t(-1)` is stored as `UINT64_MAX`.
Reconstruction uses the original native type and its validation rules; a
signed `-1` and an unsigned `UINT64_MAX` are not semantically interchangeable.
Enum adapters recover a declared encoded value, never a guessed ordinal;
shifted enumerators therefore retain their original encoded numbers. Booleans
use 0 and 1. The integral adapter rejects noncanonical words or fractional,
out-of-range doubles rather than truncating them. Finite float values are exact
in double; a raw float NaN with an implementation-specific payload is boxed
instead of assuming a width conversion preserves its bits. Native long double
and nonstandard storage can also be boxed.

Shared-object descriptors convert through the original shared control block;
this preserves typed ownership, including aliasing shared pointers and null.
A const, weak or borrowed reference is not automatically converted to a mutable
owning pointer. The fallback system itself does not authorize discovery of
object references: the existing value-only recovery gate is unchanged.

Compound geometry, arrays, sequences, maps, declared variants and custom
native values occupy the object alternative. `CFallbackObject` is an internal
value box (not a separately registered/reconstructed graph node). It retains
one actual `CRuntimeValue` so the original descriptor's lifetime, alignment,
collection operations, semantic identity and physical encoding still apply.
This is an initial implementation of the object alternative, not a recursive
self-reflective property schema for arbitrary discovered compound layouts.
A custom descriptor with its own native lifetime contract that does not opt into compact conversion retains
its initialized native storage and destruction contract in that box.

## Text and null

`CLocalizedString::literal(source)` constructs ordinary text without a
localization key. It bypasses extraction, cannot be added as a translation key,
and always returns its source from a language pack. A nullable `CString`
uses a null shared-object alternative when absent and a literal string when
present, so null and empty are distinct.

The original descriptor reconstructs the original native string type before
encoding, including provider-backed and PMR strings. Ordinary text is emitted by its ordinary string codec, not the
localized key codec. The latter still encodes the original `Source`/`Context`
representation, unchanged; it rejects literal mode instead of silently making
it localizable on read. A localizable string keeps its source and context
regardless of the active language.

## Example and API migration

```cpp
#include <lo6rs/fallback_value.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <cassert>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

int main() {
    auto type = lo6rs::integer_type<std::int64_t>();
    lo6rs::CFallbackValue value(type, lo6rs::memory::any(std::int64_t{-1}));
    assert(std::get<std::uint64_t>(value.storage()) == UINT64_MAX);
    assert(value.get<std::int64_t>() == -1);
    assert(value.descriptor() == type);
}
```

`CGenericProperty::m_pPromoted` is now a
`std::shared_ptr<const CFallbackValue>` rather than a
`std::shared_ptr<const CRuntimeValue>`. Existing read-only `get<T>()`,
`boxed()`, `type()`, `descriptor()` and `address()` operations are retained.
Prefer `boxed()` or the canonical `storage()` for normal value access; legacy
address-based consumers can request a lazily materialized native view, which
is retained for the lifetime of that immutable snapshot. This cache follows
the single-threaded reflection contract. The compound box already owns an
actual native address. To construct a promoted snapshot explicitly, use
`memory::make_shared<CFallbackValue>(descriptor, boxedValue)`. A previously
constructed `CRuntimeValue` can also be moved into a fallback holder.

Native numeric conversion and shared-object conversion are ordinary typed
methods; `CFallbackStorageCapability` generates their erased dispatch slots.
No new virtual method is required on `CType`. Compact conversion is applied
after native validation; native construction failures still fail the operation.
For a custom descriptor with a separate lifetime contract, preserve the native
box unless the descriptor explicitly provides a suitable storage adapter.

## Recovery and serialization boundaries

Both automatic scalar promotion and explicitly approved compound alternatives
use the same fallback holder. Existing candidate proof hooks still receive a
native `CRuntimeValue` to avoid changing custom format-provider signatures.
The initialized value that passed the proof becomes the fallback snapshot;
no value is inferred from the bytes without the existing codec proof. Frozen
contexts validate against the original semantic type and exact numeric ranges,
not the four alternative indices. The original raw token/field layout and
Binary document provenance remain alongside promoted values.

Edits stage a new typed snapshot and new wire evidence before publication.
Undo and redo retain immutable snapshots as before. Unknown values without a
proved descriptor remain opaque. Positional or undocumented physical formats
are not made self-describing by this storage change. Context definitions and
arbitrary runtime-defined compound schemas still need the self-reflection and
serialization work described in the [asset-context guide](asset-contexts.md).
