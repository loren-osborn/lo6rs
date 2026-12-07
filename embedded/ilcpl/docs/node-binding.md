# Optional Node-API binding

The initial Node/V8 reference binding is independent of LO6RS. It uses Node-API
8 or later and is not a dependency of the ILCPL core. The addon test build is
currently supported on Linux and macOS. From the LO6RS repository root:

```sh
cmake -S embedded/ilcpl -B build/ilcpl-node -DILCPL_WITH_NODE=ON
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
its `napi_env` using `ilcpl::node::CBinding::create(env)`, optionally supplying a
shared `CObjectRegistry` for cooperating bindings. `read(napi_value)` returns a
neutral invocation result and `write(BoundaryValue, napi_value&)` creates a
JavaScript value. Failed writes return false; callers embedding the binding
should propagate the failure through Node's exception/error mechanism.

```cpp
// Within an addon initialization function, after checking binding creation:
auto function = ilcpl::CFunction::bind<&add>(types);
auto callable = ilcpl::make_callable([function](std::span<const ilcpl::BoundaryValue> args,
                                              std::pmr::memory_resource* resource_ptr) {
    return function.invoke(args, {}, resource_ptr);
});
napi_value exported_ptr{};
if (!binding_ptr->write(ilcpl::BoundaryValue{callable}, exported_ptr)) {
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
objects.

`capture` retains a particular JavaScript function through a Node reference and
returns a first-class `CCallableHandle`. Native calls can invoke this handle via
`CScriptFunction`. Exported native callables can round-trip without losing their
native callable identity. Separate captures of an ordinary JavaScript function
may produce distinct handles. `captureNamed(receiver, name)` instead retains
an object or function receiver and looks up its property by name on every
invocation. This includes global-name lookup when the receiver is the Node
global object. The property is invoked with the retained receiver as `this`;
ordinary JavaScript property lookup, including getters and inherited properties,
applies. Replacing or deleting the property changes subsequent calls, while a
previously captured closure continues to invoke its original function. Missing
or non-function properties produce `invalid_callable`; exceptions from lookup
or invocation produce `script_exception`. A named handle can be created before
the property exists. Names are nonempty UTF-8 strings and are copied by the
binding. Closure and receiver lifetime are controlled by retained references. A cleanup hook invalidates the environment for outstanding
callables at teardown. The API is single-threaded.

## Registered enumerations

Native by-value enum signatures registered with `CEnumTraits<E>` accept exact
member numbers and registered display or symbol names. Enum results and
arguments supplied to JavaScript callbacks are emitted as the registered
display name (symbol fallback). The adapter does not invent JavaScript enum
objects, ordinal values or implicit numeric casts. A string returned from
JavaScript is checked against the destination enum metadata; an invalid value
reports a TypeError. The typed enum identity is retained in neutral values,
not in the ordinary JavaScript string representation.

## Explicit native numeric casts

An embedding application can publish a casting function with
`binding->exposeNumericCast(function)`, for example as `asNative`:

```javascript
binding.choose(binding.asNative('int', 56));
binding.choose(binding.asNative('double', 56));
```

Unlike a JavaScript Number, the returned opaque numeric wrapper preserves
explicit native type intent when passed into ILCPL. The wrapper can be reused
for multiple calls; it is not an ordinary JavaScript arithmetic operand.
The same checked conversion rules as native `cast_native` apply, including
range checks and the default integer tolerance. Fundamental arithmetic type
names use the existing normalization grammar (for example, `signed int` and
`int` are equivalent). Boolean, void, pointer, enumeration and class casts are
not included in this numeric interface. Unknown names, invalid arguments and
failed conversions raise a JavaScript TypeError. Normal numeric return values
remain Numbers or BigInts; returning a cast through an ordinary native call
does not preserve its JavaScript wrapper or explicit type intent.

## Mutable primitive reference cells

An application can publish a typed cell factory using
`binding->exposeReferenceCell<int>(factory)` (for example as `intReference`).
The factory accepts one initial value and uses the ordinary checked conversion
rules. It creates an owned native arithmetic object in the binding's registry.
For a registered native function `void increment(int& value)`, the script can
then use:

```javascript
const cell = binding.intReference(41);
binding.incrementReference(cell);
console.log(cell.value); // 42
cell.value = 7;
```

The enumerable `value` property accesses the native object, not a copy. It is
read-only on const handles. Failed assignments leave the original value intact.
Arithmetic handles returned by native code also receive this property, subject
to their existing ownership, validity and lifetime contracts. Native reference
and pointer arguments still require compatible handles: ordinary JavaScript
numbers and lookalike objects are not implicitly reference cells. The property
uses the existing Number/BigInt and Boolean representation rules, including
lossless floating-point output. Cells can be retained and exchanged through
shared state. They are not a mechanism for changing the identity of a
JavaScript variable. String and enumeration reference cells are not exposed
by this initial arithmetic interface.

## Explicit shared state

An application may expose a shared `std::shared_ptr<ilcpl::CSharedState>`
using `binding->exposeSharedState(state, object)`. The application chooses
which scripts receive the object. Cooperating binding instances should use
the same native object registry. The exposed object's four methods are
read-only:

| Method | Behavior |
|---|---|
| `get(name)` | Read a retained value, or return `undefined` if absent. |
| `set(name, value)` | Store a retained value and return `true`. |
| `erase(name)` | Remove a value; return whether the name existed. |
| `take(name)` | Remove and return the value, or return `undefined` if absent. |

Names must be nonempty strings and are case-sensitive. Invalid arguments
raise TypeErrors. Explicit null is distinct from absence. `take` removes the
entry before translating its result to JavaScript; if that translation fails,
the entry is still removed. Native objects retain their identity across
binding instances, although each instance has its own JavaScript proxy cache.
Ordinary numeric outputs follow the standard Number/BigInt representation,
not the explicit numeric-cast wrapper. Retained callbacks keep their original
execution environment. Shared variables do not automatically synchronize
engine-private globals or closure state.

The integration tests exercise two cooperating Node binding instances in one
Node environment, including object mutation, callback invocation and object
retention until garbage collection and store release. This is not yet a
cross-language integration test.

## Object proxies

`exposeClass(descriptor, constructor)` publishes a native construction
function. It can be called using JavaScript's `new` syntax; returned proxies
expose one callable member per overload group, named enumerable properties,
and read-only `class` metadata. The initial implementation uses this metadata
fallback rather than a JavaScript prototype hierarchy or `instanceof` contract.
The descriptor's referenced names, member arrays and default argument values
must remain alive and immutable for the environment's lifetime. The same
native identity and access constness reuse a reachable proxy through a weak
cache. A read-only view is a distinct proxy for the same native object and
cannot be upgraded through the adapter. Detached bound methods retain their
receiver. Unregistered class objects can still round-trip as opaque proxies; arithmetic handles expose the reference cell interface above. A derived class
may explicitly expose inherited members using the registered base-conversion
and class-interface contracts. Its proxy retains its original class identity
and access constness.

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
Duktape and Lua adapters, cross-engine integration, nonnumeric casts, automatic inherited member discovery and advanced ownership transfer remain
outstanding. LO6RS's existing production scripting implementation is
unchanged.
