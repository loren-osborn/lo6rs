# Shared application state

`CSharedState` is an opt-in neutral variable store. Cooperating bindings can
publish and retrieve the same boundary values using one shared object registry.
Engine-private closures and execution state are not copied into this store;
callable handles retain their original engine lease instead.

`set(name, value)` copies a value into the store, retaining object and callable
handles. Empty names and invalid handles are rejected. An explicit null is a
stored value distinct from an absent name. `get(name, resource)` returns a
retained copy (strings use the requested memory resource). `take(name)` removes
an entry and transfers its retained value, preserving its string allocator;
`erase(name)` releases the store's reference. Names are exact and case-sensitive.
The store and its memory resource must outlive values that retain that resource.

```cpp
ilcpl::CObjectRegistry objects;
ilcpl::CSharedState shared;
auto point = objects.make<CPoint>(2, 3);
shared.set("position", point);
// Two bindings can retrieve the same native identity, without copying Point.
auto first = shared.get("position");
auto second = shared.get("position");
```

Owned/shared object destruction follows the registry's outermost-execution
contract. Releasing a value in the store cannot destroy an object while another
binding holds its handle. Borrowed-object expiry remains explicit; a previously
stored borrowed handle may later expire. The store does not extend borrowed
lifetimes. Mutable primitive references are supported in the member invocation
layer via native cell handles. Native unique ownership can be adopted and extracted at a quiescent boundary
(see [object handles](object-handles.md#exclusive-ownership-transfer)). A
successful extraction expires all retained handles, even those in shared state.
Automatic ownership consumption by a native argument, synchronization of
engine globals, independent cross-engine store tests and cycle collection
remain future work.

The [Node binding](node-binding.md#explicit-shared-state) provides a tested
explicit script interface to this store. Two cooperating Node binding
instances can exchange values through it; tests with distinct standalone
ILCPL scripting bindings remain pending. LO6RS separately exercises actual
Node, Duktape and Lua pairs through its application-owned session and uses
an independent ILCPL Node binding with the same guarded object registry.
See [neutral interoperability](../../../docs/ilcpl-integration.md#explicit-neutral-interoperability).
Those tests qualify the application adapter, not a standalone cross-engine
`CSharedState` implementation.
