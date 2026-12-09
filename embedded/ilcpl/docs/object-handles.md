# Native object handles

`CObjectRegistry` registers ordinary native objects without RTTI or LO6RS.
`CObjectHandle` is a copyable retained view; its nonzero `ObjectId` is an
identity, not an address. IDs are allocated monotonically across registries in
one linked program and are never reused. Exhaustion returns an empty handle.
Cooperating bindings use the same registry; separate registries do not
deduplicate one another.

```cpp
ilcpl::CObjectRegistry objects;
auto handle = objects.make<CPoint>(1, 2);
auto readonly = handle.asConst();
// handle.get<CPoint>() permits mutation, readonly.get<CPoint>() does not.
```

`make<T>` owns a newly constructed object; `share` retains an existing
shared ownership control block; `borrow` leaves ownership with the application.
`adopt` transfers an existing default-deleter `std::unique_ptr<T>` into an
exclusive registry entry.
Repeated exposure of an identical address and exact native type within the
same registry preserves identity, including const views. Conflicting ownership
registrations are rejected. For shared objects, two pointers with the same
address and exact type must also share the same control block. Do not create
a fresh `shared_ptr` from a registered raw pointer to expose it again; retain
or copy the original owner (or recover it with `getShared`). A rejected
registration does not replace the existing identity or owner. `alias` creates a dependent view with a retained anchor, without claiming
separate ownership of a subobject. A stable subobject must remain valid while
its anchor is alive; this is an explicit application promise, not automatic
lifetime analysis. Dependent views are invalidated when a borrowed anchor is
invalidated, and preserve constness. `findRegistered` recovers an already
registered exact type/address without creating a new ownership policy.
The application must call `invalidate` on a
borrowed object before its lifetime ends. Borrowed entries remain registered
until explicitly invalidated or the registry is destroyed. All outstanding
views then become unusable. This is a lifetime contract, not automatic
tracking of arbitrary native destructors.

`get<T>()` checks the exact unqualified type, validity and access constness;
it returns null for mismatches. Native callers must retain the handle while
using the returned pointer.

## Registered base conversions

```cpp
objects.registerBase<CDerived, CBase>();
auto derived = objects.make<CDerived>();
auto* base_ptr = derived.getCompatible<CBase>();
```

`getCompatible<T>()` additionally accepts explicitly registered public,
unambiguous base conversions. The C++ compiler performs the pointer adjustment,
including multiple and virtual inheritance. Already exposed objects see newly
registered conversions; repeated registration is harmless. Register each exact
source/destination pair explicitly, even for an indirect base; registrations
are not chained. No downcasts or automatic dynamic type discovery are supplied.
Base access preserves the original handle identity, constness and lifetime.
The registry does not merge separately exposed base subobjects with a derived
object. The shared conversion table remains available to retained handles
after registry teardown.
Bindings retain handles in private proxy storage.

Registry ownership keeps owned/shared objects alive until `collect()` or the
end of the outermost `execution()` guard after all external handles are released.
Native destruction is delayed during nested execution. External shared owners
may prolong lifetime further. Registry teardown invalidates borrowed objects;
retained owning handles may outlive the registry, with destruction at their
final release. An application-provided memory resource must outlive all
handles and registry allocations. Calls are synchronous and single-threaded;
execution guards must not outlive their registry. Engine finalization is implemented for the Node binding. Cycle collection
and automatic transfer into native `unique_ptr` parameters remain later work.

## Exclusive ownership transfer

```cpp
auto native_ptr = std::make_unique<CWidget>();
auto handle = objects.adopt(native_ptr); // native is empty on success
// ... use handle in one or more cooperating language bindings ...
auto restored_ptr = objects.takeUnique<CWidget>(handle);
// On success, all copies of handle and dependent views have expired.
```

`adopt` accepts a mutable, non-array object with a default deleter. It does
not consume the input on a rejected registration. Registry metadata uses the
configured memory resource; the pointee keeps its original allocation and
native deletion policy. An exclusive entry is destroyed normally if all
handles are released without extraction. `takeUnique` requires the exact
native type, a mutable live handle belonging to this registry, and a quiescent
execution boundary (no active guard or collection). It rejects ordinary
registry allocations, shared or borrowed objects, const views, dependent
views and foreign handles. A successful transfer invalidates every view of
the old identity, including dependent subobjects. A later adoption receives a
new ID. Applications must not retain untracked native raw references across
an ownership transfer. Custom deleters, array ownership, transferring into
native parameters remain extensions.
`getShared<T>()` recovers the original control block from a live shared handle
with exact or registered public base access. It rejects incompatible access,
non-shared handles and a non-owning alias of an empty shared pointer. The
returned smart pointer can retain the pointee independently of the registry.
Native shared-pointer factory returns and by-value parameters are supported; see [native objects](native-objects.md).

## Application-guarded borrowed objects

`registry.borrowGuarded(object, weak_lifetime)` registers a borrowed object
with an externally owned weak lifetime sentinel. Its owner must expire no
later than object access becomes invalid. The registry never retains that
owner, and all views and dependent subobjects fail after expiry. A caller must
not artificially extend the lifetime sentinel beyond the underlying object.
The same live object/type can be exposed with both mutable and const access
under the same sentinel; a different sentinel or incompatible ownership for
a still-live record is rejected. Reusing an expired object's address creates
a new identity. The registry's normal invalidation, collection and
single-threaded contract still apply. This is how LO6RS shares its reflected
object lifetimes with ILCPL rather than maintaining an independent identity
registry.
