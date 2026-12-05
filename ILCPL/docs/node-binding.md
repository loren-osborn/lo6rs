# Optional Node-API binding

The initial Node/V8 reference binding is independent of LO6RS. It uses Node-API
8 or later and is not a dependency of the ILCPL core. The addon test build is
currently supported on Linux and macOS.

```sh
cmake -S ILCPL -B build/ilcpl-node -DILCPL_WITH_NODE=ON
cmake --build build/ilcpl-node
ctest --test-dir build/ilcpl-node --output-on-failure
```

For a nonstandard Node installation, supply `ILCPL_NODE_EXECUTABLE` and
`ILCPL_NODE_INCLUDE_DIR` from the same SDK/runtime installation. An embedding
application can link `ilcpl::node` when the option is enabled. The parent LO6RS
test configuration enables this binding and reuses the SDK it has verified
whenever its Node integration is enabled. Core-only builds do not need Node.

## Binding API

Include `<ilcpl/bindings/node.hpp>` in a native Node addon. Create a binding for
its `napi_env` using `ilcpl::node::Binding::create(env)`, optionally supplying a
shared `ObjectRegistry` for cooperating bindings. `read(napi_value)` returns a
neutral invocation result and `write(BoundaryValue, napi_value&)` creates a
JavaScript value. Failed writes return false; callers embedding the binding
should propagate the failure through Node's exception/error mechanism.

```cpp
// Within an addon initialization function, after checking binding creation:
auto function = ilcpl::CFunction::bind<&add>(types);
auto callable = ilcpl::make_callable([function](std::span<const ilcpl::BoundaryValue> args,
                                              std::pmr::memory_resource* resource) {
    return function.invoke(args, {}, resource);
});
napi_value exported{};
if (!binding->write(ilcpl::BoundaryValue{callable}, exported)) {
    // Report the binding failure instead of publishing an invalid value.
    return nullptr;
}
```

JavaScript Numbers have no preferred integer/floating-point category; BigInts
retain integral intent and exact signed or unsigned 64-bit values. Integral
values that fit JavaScript's safe integer range are emitted as Numbers and
larger integral values as BigInts. This preserves numerical value, not the
original JavaScript representation for a small BigInt. Floating-point values
must be representable as binary64 without loss. Strings preserve embedded
NULs; Boolean and null values are distinct. Undefined represents an absent
return value and is rejected as an explicitly supplied argument in this initial
binding. Ordinary JavaScript objects are not implicitly interpreted as native
objects. Registered enum symbol presentation is a later extension.

`capture` retains a particular JavaScript function through a Node reference and
returns a first-class `CallableHandle`. Native calls can invoke this handle via
`ScriptFunction`. Exported native callables can round-trip without losing their
native callable identity. Separate captures of an ordinary JavaScript function
may produce distinct handles. Actual engine global-name lookup and receiver-
bound JavaScript method capture are later extensions; JavaScript callers can
explicitly bind a method before passing it. Closure lifetime is controlled by
retained references. A cleanup hook invalidates the environment for outstanding
callables at teardown. The API is single-threaded.

## Object proxies

`expose_class(descriptor, constructor)` publishes a native construction
function. It can be called using JavaScript's `new` syntax; returned proxies
expose one callable member per overload group, named enumerable properties,
and read-only `class` metadata. The initial implementation uses this metadata
fallback rather than a JavaScript prototype hierarchy or `instanceof` contract.
The descriptor's referenced names, member arrays and default argument values
must remain alive and immutable for the environment's lifetime. The same
native identity and access constness reuse a reachable proxy through a weak
cache. A read-only view is a distinct proxy for the same native object and
cannot be upgraded through the adapter. Detached bound methods retain their
receiver. Unregistered objects can still round-trip as opaque proxies.

Proxy and callable finalizers release retained handles when Node collects
them. The registry processes eligible object destruction at an outermost
invocation boundary; JavaScript reachability changes alone do not guarantee
immediate release. Explicitly invalidated borrowed handles fail subsequent
native access. Engine and native reference cycles are not automatically
collected by ILCPL.

## Errors and current limits

The native wrapper maps argument and return conversion failures, wrong arity
and overload ambiguity to JavaScript TypeErrors. Other failures are reported
as JavaScript Errors with an ILCPL code. A pending JavaScript exception is
consumed and represented as a `script_exception` result (with a diagnostic
string where possible). The tests exercise nested calls and both directions
of error translation with C++ exceptions and RTTI disabled as well as enabled.
The binding's bookkeeping and Node-owned allocations are not yet fully
application-allocator-controlled. The initial optional test addon uses standard
Node and C++ allocations for these parts.

This is the first real SDK slice of C6, not the complete three-engine contract.
Duktape and Lua adapters, cross-engine integration, explicit scripting cast
syntax, full enum integration, inheritance and advanced ownership transfer
remain outstanding. LO6RS's existing production scripting implementation is
unchanged.
