# Runtime-owned values

`<lo6rs/runtime_value.hpp>` provides `lo6rs::CRuntimeValue`, a descriptor-backed
owner of one native value in separately allocated storage. It is available
through the common header as well. This is shared low-level infrastructure,
not a `CClassInfo`, a class layout, or an object instance. Both the inferred
and authoritative runtime class families may use it without sharing their
public responsibilities.

## Contents

- [Complete example](#complete-example)
- [Ownership, validation and addressing](#ownership-validation-and-addressing)
- [Custom type descriptors](#custom-type-descriptors)
- [Recovery integration](#recovery-integration)

## Complete example

<!-- lo6rs-example: runtime_value -->

```cpp
#include <lo6rs/lo6rs.hpp>
#include <cassert>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

int main() {
    using namespace lo6rs;
    auto percent_ptr = integer_type<int>(0, 100, 50);
    CRuntimeValue a(percent_ptr);
    assert(a.get<int>() == 50);
    auto b = a;
    b.assign(75);
    assert(a.get<int>() == 50 && b.get<int>() == 75);
    b.reset();
    assert(b.get<int>() == 50);
}
```

Compile with `c++ -std=c++20 -Iinclude -Iembedded/ilcpl/include runtime.cpp -o runtime`. The allocation
and metadata provider macros belong in exactly one translation unit per
application; use the application's existing providers instead when integrating.

## Ownership, validation and addressing

- `CRuntimeValue(TypePtr)` uses the type's semantic default; the explicit
  boxed-value constructor does not require a default. Null descriptors,
  unsupported lifetime contracts, zero sizes and invalid alignment are rejected.
  Plain native descriptors and built-in scalar defaults construct directly in
  owned storage; custom descriptors retain their boxed default hooks.
- The descriptor owns the native size/alignment and lifetime contract. Storage
  uses the linked allocator with those exact parameters. Native values are
  constructed, not zeroed or bit-copied, and destroyed before deallocation.
- `type()` and `descriptor()` expose the descriptor, `boxed()` copies via the
  `CType` snapshot API, and `get<T>()` checks the exact native type. `address()`
  exposes a borrowed const pointer; it is not a C++ member address or a
  native member offset. No mutable raw address is exposed.
- Copy construction and copy assignment create independent native storage
  using the descriptor's copy semantics. Plain `CNativeType<T>` descriptors copy
  directly from the existing value without a temporary `memory::any`. Native
  shared references, if supplied in a standalone value, retain their normal
  native copy semantics. Assignment
  of another holder replaces the entire value and descriptor; `assign(any)`
  preserves the descriptor and validates the replacement, and `reset()` uses
  its semantic default. These operations stage new storage before committing.
  Failed allocation, copying, validation or construction leaves the old value
  intact. Successful replacement invalidates earlier borrowed addresses.
- Move construction/assignment transfers storage without copying native bytes.
  A moved-from holder is empty (false); accessing its value or type throws
  `logic_error`, and it can be reassigned or destroyed. Self assignment is safe.
- Native type mismatch in `get<T>()` is `invalid_argument`; an invalid boxed
  type normally produces `bad_any_cast`. Constraint errors follow the supplied
  `CType` contract. Allocation and unexpected custom-code exceptions propagate.

## Custom type descriptors

`CType` has five optional lifecycle operations: `supportsOwnedValue`,
`constructOwnedValue(void*, const memory::any&)`,
`constructDefaultOwnedValue(void*)`,
`copyConstructOwnedValue(void*, const void*)` and `destroyOwnedValue(void*)`.
The base opts out. `CNativeTypeBase<T>` implements the contract for copyable,
nothrow-destructible native values, including provider-aware PMR copies.
Default construction falls back to `defaultValue()` followed by
`constructOwnedValue()` for custom descriptors. The copy operation defaults
to the existing boxed snapshot and construction
hooks, including for subclasses of `CNativeTypeBase<T>`; custom descriptors may
override it to copy directly if their semantics permit. The plain-native
fast path belongs to the final `CNativeType<T>` descriptor, without RTTI.
Explicit construction must validate the value and either establish exactly one
native lifetime or throw without leaving a live object. Destruction must end
that lifetime without throwing. Custom descriptors not derived from
`CNativeTypeBase` may explicitly implement the same contract. Their ordinary copy,
validation, size/alignment and codec contracts must remain consistent. An
unusable default is not required when an explicit value is provided. The
value holder cannot make an arbitrary noncopyable or unsafe type supported.

Library-managed holder storage and PMR strings/vectors use the provider;
`lo6rs::memory::any` snapshots (standard or Boost backend) and ordinary native STL
payload allocations retain their
normal allocation behavior. This is not a universal allocator interception
mechanism. There is no new resource-retention traversal or object-identity
contract; the existing value-only candidate policy still excludes exposed
object pointers/references/list items and their collection elements.

## Recovery integration

[Unknown recovery](unknown-recovery.md#promoted-values-and-typed-editing)
uses immutable shared handles to [CFallbackValue](fallback-values.md), with native
`CRuntimeValue` storage retained for compound/custom cases, so object copies and
undo snapshots can retain an exact interpretation without sharing mutable
state. Every typed edit creates a new holder and new serialized bytes; raw
edits invalidate the old interpretation. Authoritative multi-property layouts now reuse this holder through
[ordinary reflected runtime properties](runtime-classes.md#authoritative-runtime-layouts).
Inferred promotion still uses a separate snapshot path. Engine-neutral class declarations and native virtual method dispatch are implemented; see [runtime classes](runtime-classes.md) and [scripting](scripting.md). Retained named callables and checked engine expiry are supported by the optional adapters; engine-owned closure state is not serialized. This header does not require a particular
file format or scripting engine.

Tests: `tests/runtime_values.cpp` uses the tracking allocator for exact
allocation/deallocation pairing, over-aligned nontrivial values, PMR payloads,
explicit values without defaults, failed allocations and throwing copies,
and failed population staging after one successful construction.
`tests/unknown_definitions.cpp` and `tests/unknown_framed.cpp` cover graph
promotion, independent edits, replay and undo/redo.
