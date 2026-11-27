# Optional JavaScript bridge

> **Experimental, tested with Duktape.** The core does not select, include, link,
> initialize, or own a JavaScript engine. See [development direction](roadmap.md)
> for future script-defined classes and native virtual dispatch.

## Architecture and build

`lo6rs::scripting::Session` provides engine-independent value conversion,
reflected method calls, lifetime-checked object tokens, and generic property
operations. Its `Value` variant represents null, boolean, number, string,
object token, list token and recursive array. An adapter translates its
engine's values to/from this representation. It does not define the native
property semantics or serialization grammar.

The optional `DuktapeEngine` adapter embeds Duktape and builds JavaScript
wrappers for explicitly bound native objects. Enable it with
`-DLO6RS_WITH_DUKTAPE=ON`; normal builds do not need an engine. Run the demo
with `--script` to exercise native fields and methods. Another adapter may
use the same `Session` without depending on Duktape.

```cpp
lo6rs::scripting::Session session;
// Register any application-specific conversions before exposing objects.
lo6rs::scripting::DuktapeEngine js(session); // optional adapter
js.bind("hero", hero);                       // mutable native object
js.bind("observer", std::as_const(hero));    // read-only view of same object
js.evaluate("hero.damage(12)");
```

The default `DuktapeEngine()` owns a private session. The explicit constructor
borrows the supplied session: keep it alive and at a stable address until the
engine is destroyed. Sessions and adapters are single-threaded; object tokens
are session-local, non-owning, and must not be persisted or exchanged between
unrelated sessions. Native objects must outlive their use, not necessarily the
session; an expired token reports an error. Mutable and read-only views have
distinct tokens. A read-only view cannot set native or generic fields or call
non-const native methods. This is shallow C++ const access, not a transitive
permission system for every object reachable via a mutable native pointer.

## Native properties, methods and custom values

Native properties and methods use their **programmatic** names. The bridge
checks numeric safe-integer ranges, semantic bounds and argument types.
Arrays and vectors map to recursive arrays, optional values to a value or
null, and enumerations to programmatic choice names. Collection reads are
snapshots: assign the modified array back to update the native value. Object
references resolve to already exposed objects with compatible access; list
references are typed tokens, not arbitrary integers. Raw pointer lifetime
remains the application's responsibility.

For a custom copyable native value (e.g. a `Point` with `x` and `y`), register
paired conversions in the engine-neutral session. The following assumes Point
has the usual reflected descriptor and paired serialization codecs:

```cpp
using namespace lo6rs::scripting;
session.register_value_conversion<Point>(
    [](const Point& p) -> Value { return Array{double(p.x), double(p.y)}; },
    [](const Value& v) -> Point {
        const auto& a = std::get<Array>(v);
        if (a.size() != 2) throw std::invalid_argument("expected two coordinates");
        auto coordinate = [](const Value& v) {
            auto n = std::get<double>(v);
            if (!std::isfinite(n) || std::trunc(n) != n || n < 0 || n > 100)
                throw std::invalid_argument("invalid coordinate");
            return static_cast<int>(n);
        };
        return {coordinate(a[0]), coordinate(a[1])};
    });
```

Then `marker.point = [5, 6]` can update a reflected `Point` member in JavaScript.
The same pair works in native method arguments and results, and nested supported
collections. This is a fallback for unsupported `TypeKind::value` types; it
never replaces built-in numeric, collection, enum, or reference semantics.
Registration is keyed by native C++ type within the session, not a global
registry. Both functions are required; duplicate registrations are rejected.
Converters must validate their own representation (including narrowing) and
return only bridge-supported values. The native descriptor validates the
converted result before assignment or invocation. Conversions are separate
from serialization codecs; neither implies the other. Inline CObject values,
move-only snapshots, arbitrary JavaScript objects, and arbitrary native
reference passing are not supported by this extension.

## Generic/dynamic fields

Generic properties retain an opaque value in the originating named-field
codec. They do not acquire an inferred C++ type just because a script sees a
number or array in their spelling. The script API therefore uses **encoded
value text**, not JavaScript's JSON or implicit type inference.

```cpp
auto token = session.bind(hero);
session.generic_add(token, "Quest state", "[1; 2;]");
auto keys = session.generic_keys(token);
auto value = session.generic_get(token, "Quest state");
session.generic_set(token, "Quest state", "42");
session.generic_erase(token, "Quest state");
```

The Duktape adapter exposes these operations through a reserved global,
`lo6rsGeneric`, separate from reflected member names:

```javascript
lo6rsGeneric.add(hero, 'Quest state', '[1; 2;]');
lo6rsGeneric.keys(hero); // array of keys
lo6rsGeneric.get(hero, 'Quest state'); // encoded value string
lo6rsGeneric.set(hero, 'Quest state', '42');
lo6rsGeneric.erase(hero, 'Quest state');
```

`keys` and `get` also work for read-only views. Mutation requires a writable
view. Invalid syntax, trailing input, empty/duplicate keys, and collisions with
native/schema names fail before changing the property. The existing opaque
codec determines how to parse and preserve values. Fresh objects use a
configured readable codec supporting opaque fields (Text preferred); a host
can explicitly select one through `Session(&serialization::format<MyFormat>())`.
Binary-only builds retain ordinary scripting support but cannot create generic
fields without a suitable configured codec. The shared serialization helpers
are also used by the editor, which separately provides undo/redo. Script edits
are native mutations, **not** entries in an editor's undo history. Opaque
reference tokens are neither inferred nor rewritten; the original graph
context requirements continue to apply.

## Verification and boundaries

`tests/scripting_extensions.cpp` exercises the core without an engine, including
custom nested values, methods, bounds, const/expired bindings, generic mutation
and persistence. `tests/duktape.cpp` exercises the same operations through real
JavaScript. The alternate-format and binary-only contracts in
`tests/build_contracts/editor_formats.cpp` verify format independence.

This is trusted-script integration, **not a security sandbox**. It does not
provide instruction/memory quotas, sandbox policy, persistent engine function handles, runtime script class registration, or automatic native virtual dispatch. Duktape uses nonlocal error handling internally; unusual
engine failures such as allocation failure are not exhaustively tested. The
long-term engine choice remains open. Future script-defined class registration
and virtual method bridges must remain independent of any chosen engine.

## Semantic defaults and bitfields

Method parameter names and independent defaults are registered in the core
reflection layer. Trailing optional arguments may be omitted; an explicitly
passed null/undefined is a value, not omission. See [semantic types](semantic-types.md).
Packed values are detached arrays in declaration order, with named field access
through engine-neutral `Session::get_bitfield` and `set_bitfield`. The optional
Duktape adapter exposes `lo6rsBitfield.get(object, property, member)` and
`lo6rsBitfield.set(object, property, member, value)`. The adapter never computes
bit masks or validates enum codes itself. Read-only bindings still apply.

## Native-to-script calls (engine-neutral)

`Session::Callable` is a synchronous function from an `Array` of bridge values
to a bridge `Value`. `invoke_callable` converts validated boxed native arguments
using their `Parameter` descriptors, fills omitted trailing defaults, invokes
the supplied callable, then converts and validates its return value:

```cpp
std::vector<Parameter> parameters{
    {integer_type<int>(0, 100), Passing::value, "energy", {}},
    {integer_type<int>(0, 10), Passing::value, "bias", std::any(2)}
};
auto result = session.invoke_callable(
    [](const scripting::Array& args) -> scripting::Value {
        return std::get<double>(args.at(0)) + std::get<double>(args.at(1));
    }, *integer_type<int>(0, 110), parameters, {20});
// std::any_cast<int>(result) == 22
```

The callback sees only engine-neutral values. This first contract accepts
named value parameters (not native reference parameters), supports void results
via `std::monostate`, and rejects invalid counts, names, defaults, values and
return types. Argument checks occur before invocation; a callback may have side
effects before a return validation error. Exceptions propagate. It does not
own script functions, create a security sandbox or provide asynchronous calls.

The optional Duktape adapter implements `call_global(name, args)` using the
same value algebra, including arrays and already-bound object/list tokens. The
name is resolved at invocation time, not a persisted function identity. Example:

```cpp
scripting::DuktapeEngine engine(session);
engine.evaluate("function decision(energy,bias){return energy+bias;}");
auto value = session.invoke_callable(
    [&](const scripting::Array& args){return engine.call_global("decision", args);},
    *integer_type<int>(0, 110), parameters, {20});
```

The application must keep the engine and session alive on their owning thread.
Do not persist engine pointers or handles. A native C++ virtual override can
explicitly delegate to `invoke_callable`; `tests/duktape.cpp` demonstrates a
native abstract interface and concrete host-supplied trampoline. This is not
by itself runtime registration of script subclasses or automatic vtable
synthesis. The subsequent runtime-layout and dispatch slice below selects
implementations by authoritative class identity instead of per-instance
trampoline code.

### Native runtime-class foundation

[Late-bound reflected classes](runtime-classes.md) now supports explicit native
registration and on-demand graph class resolution through a trusted host callback.
The authoritative runtime-layout family now provides ordinary typed reflected
slots, accessible through the existing engine-neutral Session get/set API.
The optional JavaScript adapter is unchanged; scripts cannot yet declare
classes or install runtime method implementations directly. Host-registered
class descriptors can now install engine-neutral callbacks.

The [revised design §9](design-decisions-2026-11-25.md#9-authoritative-runtime-defined-classes-and-optional-scripting)
separates authoritative runtime-defined classes from unknown recovery objects.
A successfully defined script class is not an inferred object or soft error.
Both can reuse lower-level dynamic property storage, but native script bridges
are opt-in, with explicitly extensible methods and the same early consumer
metadata contract as native classes. Unknown placeholders retain their separate
recovery obligations. The engine-neutral dispatch and host-supplied behavior slice is implemented;
script-defined schemas remain a future adapter requirement.


## Runtime methods with an optional engine

The engine-independent `RuntimeMethod` and `dispatch_runtime_method` APIs in
[runtime classes](runtime-classes.md#runtime-method-dispatch) let an explicitly
opted-in native virtual method select its implementation from an authoritative
runtime class. A host callback can adapt that signature using the existing
`Session::invoke_callable`, passing the current instance as a bound token and
its validated parameters to `DuktapeEngine::call_global`. The engine is not
part of the runtime class descriptor's core type system.

`tests/duktape.cpp` contains a complete working example: one compiled
`RuntimeDecision : CRuntimeDefined<NativeDecision>` bridge, two registered
runtime layouts with different threshold defaults, and two JavaScript global
functions. A native virtual call reads the current object's reflected threshold
through a read-only script receiver and executes the function bound to that
logical class. It tests independent implementations, editing the threshold,
read-only enforcement, invalid input/output, JS exceptions, and expiry of the
host owning both engine and session. The host callback captures a weak pointer
to that owning aggregate; it locks it for the duration of each call, reports
expiry instead of dereferencing a dangling engine, and does not retain script
state until process exit. The aggregate declares the session before the engine
so the engine is destroyed first. Named globals are looked up at invocation
time and are not persistent function handles. The host must ensure same-thread,
nonconcurrent use and trusted definitions; no general reentrancy or sandbox
contract is claimed.

This is actual JavaScript method behavior for host-registered runtime classes,
not a JavaScript class declaration API. The next adapter milestone is trusted
script-side declarations of schemas, explicit types/defaults, metadata, native
bridge selection and method bindings using the same core validation contract.
