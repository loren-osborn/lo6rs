# Native object handles

`ObjectRegistry` registers ordinary native objects without RTTI or LO6RS.
`ObjectHandle` is a copyable retained view; its nonzero `ObjectId` is an
identity, not an address. IDs are allocated monotonically across registries in
one linked program and are never reused. Exhaustion returns an empty handle.
Cooperating bindings use the same registry; separate registries do not
deduplicate one another.

```cpp
ilcpl::ObjectRegistry objects;
auto handle = objects.make<Point>(1, 2);
auto readonly = handle.as_const();
// handle.get<Point>() permits mutation, readonly.get<Point>() does not.
```

`make<T>` owns a newly constructed object; `share` retains an existing
shared ownership control block; `borrow` leaves ownership with the application.
Repeated exposure of an identical address and exact native type within the
same registry preserves identity, including const views. Conflicting ownership
registrations are rejected. `alias` creates a dependent view with a retained anchor, without claiming
separate ownership of a subobject. A stable subobject must remain valid while
its anchor is alive; this is an explicit application promise, not automatic
lifetime analysis. Dependent views are invalidated when a borrowed anchor is
invalidated, and preserve constness. `find_registered` recovers an already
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
objects.register_base<Derived, Base>();
auto derived = objects.make<Derived>();
auto* base = derived.get_compatible<Base>();
```

`get_compatible<T>()` additionally accepts explicitly registered public,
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
execution guards must not outlive their registry. Automatic engine finalization,
cycle collection and ownership transfer remain later work.
