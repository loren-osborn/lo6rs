# Optional scripting bridges

> **Experimental, tested with Duktape and Node-hosted V8; local Lua 5.4 runtime acceptance also available.** The core does not select, include, link,
> initialize, or own a JavaScript engine. See [development direction](roadmap.md)
> for the remaining scripting interoperability work.

This guide is for developers exposing native objects to trusted scripts, calling
script functions from C++, or selecting an optional engine. The core's native
reflection, persistence and runtime class mechanisms work without any engine.
This is trusted-script integration, not a security sandbox; see the
[verification and boundaries](#verification-and-boundaries) before exposing native objects.
For implementation boundaries, see the [contributor source map](development/source-layout.md#optional-adapters).

## Contents

- [Architecture and build](#architecture-and-build)
- [Native properties, methods and custom values](#native-properties-methods-and-custom-values)
- [Generic/dynamic fields](#genericdynamic-fields)
- [Semantic defaults and bitfields](#semantic-defaults-and-bitfields)
- [Native-to-script calls](#native-to-script-calls-engine-neutral)
- [Runtime methods with an optional engine](#runtime-methods-with-an-optional-engine)
- [Engine-neutral script class declarations](#engine-neutral-script-class-declarations)
- [V8 through Node-API](#v8-through-node-api)
- [Lua 5.4](#lua-54-experimental)
- [Verification and boundaries](#verification-and-boundaries)
- [Engine-neutral implementation map](#engine-neutral-implementation-map)

## Architecture and build

`lo6rs::scripting::CSession` provides engine-independent value conversion,
reflected method calls, lifetime-checked object tokens, and generic property
operations. Its `CValue` variant represents null, boolean, number, string,
object token, list token and recursive array. An adapter translates its
engine's values to/from this representation. It does not define the native
property semantics or serialization grammar.

The optional `CDuktapeEngine` adapter embeds Duktape and builds JavaScript
wrappers for explicitly bound native objects. Enable it with
`-DLO6RS_WITH_DUKTAPE=ON`; normal builds do not need an engine. Run the demo
with `--script` to exercise native fields and methods. The optional `CNodeEngine` uses the same `CSession` via Node-API, without
linking Duktape. Both share the JavaScript wrapper protocol and native operation dispatch.
The JavaScript-specific bridge is private to these source-built adapters; it
does not add an SDK dependency to the header-only core.

Standalone builds tolerate missing requested scripting SDKs: CMake reports
why the adapter is unavailable, omits its build target, and CTest records
its dependent tests as skipped. Standalone builds default to `AUTO`, which
enables installed SDKs on the next configure; explicit OFF disables discovery.
Embedded consumers without LO6RS tests default to OFF. The configure and Make test summaries include
remediation, and `ctest --test-dir build -V -L optional-scripting` displays
individual skip reasons. Set the required `LO6RS_WITH_*` flags to ON and use
`-DLO6RS_REQUIRE_SCRIPT_ENGINES=ON` to require those adapters (particularly before building their explicit
targets). See [build options](build.md#options-and-optional-adapters).

```cpp
lo6rs::scripting::CSession session;
// Register any application-specific conversions before exposing objects.
lo6rs::scripting::CDuktapeEngine js(session); // optional adapter
js.bind("hero", hero);                       // mutable native object
js.bind("observer", std::as_const(hero));    // read-only view of same object
js.evaluate("hero.damage(12)");
```

The default `CDuktapeEngine()` owns a private session. The explicit constructor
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

Direct numeric method arguments and native-to-script callable results now use
ILCPL's checked conversions. For integer arguments, the default absolute
rounding tolerance is `1/256`; an integer-shaped decimal string such as
`"56"` or `"56."` is accepted, but `"56.0"` and `"56e0"` are not. Floating
arguments can accept fractional and scientific notation. The resulting native
value must still satisfy the LO6RS semantic descriptor's bounds. Adjust the
call policy with `CSession::setCallConversionPolicy()`; a tolerance of zero
requires exact integers. Property assignment and `decodeValue()` retain their
strict numeric input rules and do not acquire these coercions. The legacy
`CValue` transport still represents script numbers as `double`, and therefore
rejects integer-shaped numeric inputs outside its safe-integer range. Numeric
strings can carry exact larger native integers, but returning them through
this legacy numeric transport may fail. Engine-specific numeric category and
width metadata and the complete neutral ILCPL handle vocabulary are not
exposed by this transport. Overload ranking itself now uses ILCPL.

### Overloaded and invocation-only methods

Give each candidate an explicit native member pointer, with the same stable
script name and display name. For example, for a class `CExample` with
`int choose(int) const` and `int choose(double) const`:

```cpp
LO6RS_NATIVE_METHOD_NAMED("choose", "Choose",
    static_cast<int (CExample::*)(int) const>(&CExample::choose));
LO6RS_NATIVE_METHOD_NAMED("choose", "Choose",
    static_cast<int (CExample::*)(double) const>(&CExample::choose));
```

Place these rows in its class registration block. Ordinary `LO6RS_METHOD_NAMED`
rows with semantic descriptors can participate in the same group. A call with
`"56."` selects the integer candidate, `"56.0"` or `56.25` selects the floating
candidate, and a plain `56` is ambiguous in the existing untyped-double
protocol. The unique best candidate must be no worse in every supplied argument
and better in at least one; defaults and result types do not resolve ties.
No losing candidate's custom converter or method is executed. Semantic
validation is performed on the winner and failure is not a fallback.

A native-only method does not need serialization support for its types. Use
`LO6RS_NATIVE_METHOD(method, "Display name")`, optionally with one
`native_parameter<T>(name[, default])` per argument, for the non-overloaded
case. Built-in primitive and CObject conversions and session-local custom
converters support this route. Mutable scalar reference cells and arbitrary
native pointer/ownership representations are not added to the legacy engine
protocol. Native string-view arguments borrow the string during the call;
a reverse call's returned string must be owning. See [the integration
contract](ilcpl-integration.md#native-signatures-and-registration).

`session.nativeHandle(token)` exposes the retained ILCPL identity to native
code, with the registered C++ type and public base conversions. Pass
`session.nativeObjectRegistry()` and that handle to a native ILCPL member
binder when the caller needs native invocation outside the LO6RS semantic
adapter. The registry reference is borrowed from the session; do not replace
an object's lifetime policy. Const and mutable views have one ILCPL identity,
not one ID per script token. Expiry remains observable after address reuse.

To exchange identities and retained callbacks with an independent ILCPL
binding, include `<lo6rs/scripting/native_boundary.hpp>`. Share the registry
via `session.nativeObjectRegistryOwner()`; use `session.nativeToken(handle)`
for an already exposed object. These operations preserve borrowing, access
and identity, and do not register arbitrary native objects as CObjects.
`to_native_boundary` and `from_native_boundary` explicitly project the common
value subset; unsupported values and numeric precision loss are rejected.
For a shared session `session_ptr`, a retained engine callable can be exported
and an independent neutral callable imported:

```cpp
// session_ptr is the shared CSession used by engine.
auto native = lo6rs::scripting::export_native_callable(
    session_ptr, engine.retainGlobalCallable("behavior"));
// Supply native to an ILCPL binding or ilcpl::invoke_callable.
engine.bindHostCallable("peerBehavior",
    lo6rs::scripting::import_native_callable(session_ptr, native));
```

The wrappers do not own the session; keep it and the original engine alive
for successful calls. They retain the callable lease and translate failures at
the adapter boundary. See [neutral interoperability](ilcpl-integration.md#explicit-neutral-interoperability)
for the precise common subset, numeric limits, error and lifetime rules.
Actual Node/Duktape, Node/Lua and Duktape/Lua shared-session tests exercise
this integration alongside an independent ILCPL Node binding.

For a custom copyable native value (e.g. a `CPoint` with `m_x` and `m_y`), register
paired conversions in the engine-neutral session. The following assumes Point
has the usual reflected descriptor and paired serialization codecs:

```cpp
using namespace lo6rs::scripting;
session.registerValueConversion<CPoint>(
    [](const CPoint& p) -> CValue { return Array{double(p.m_x), double(p.m_y)}; },
    [](const CValue& v) -> CPoint {
        const auto& a = std::get<Array>(v);
        if (a.size() != 2) throw std::invalid_argument("expected two coordinates");
        auto coordinate = [](const CValue& v) {
            auto n = std::get<double>(v);
            if (!std::isfinite(n) || std::trunc(n) != n || n < 0 || n > 100)
                throw std::invalid_argument("invalid coordinate");
            return static_cast<int>(n);
        };
        return {coordinate(a[0]), coordinate(a[1])};
    });
```

Then `marker.point = [5, 6]` can update a reflected `CPoint` member in JavaScript.
The same pair works in native method arguments and results (including
invocation-only types), and nested supported collections. For semantic types
this is a fallback for unsupported `TypeKind::VALUE` types; it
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

When recovery explicitly promotes an instance's unknown field, the
engine-neutral session includes it in `describe`, and `get`/`set` use the
validated typed representation with the exact original logical key. Typed
assignment also updates the bytes through the originating codec. This does
not declare an authoritative field or invent a default. A raw edit clears
its promotion, so subsequent typed access rejects until it is promoted
again. The adapters' wrapper property list is captured when first exposed;
it is not a live schema registry. The reserved `lo6rsProperties.get(object, key)`
and `.set(object, key, value)` operations resolve the typed field at each call;
a native method retains its ordinary JS name if a recovered field shares it.
See [unknown recovery](unknown-recovery.md#instance-level-typed-reflection).

Generic properties retain an opaque value in the originating named-field
codec. They do not acquire an inferred C++ type just because a script sees a
number or array in their spelling. The script API therefore uses **encoded
value text**, not JavaScript's JSON or implicit type inference.

```cpp
auto token = session.bind(hero);
session.genericAdd(token, "Quest state", "[1; 2;]");
auto keys = session.genericKeys(token);
auto value = session.genericGet(token, "Quest state");
session.genericSet(token, "Quest state", "42");
session.genericErase(token, "Quest state");
```

Both adapters expose these operations through a reserved global,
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
can explicitly select one through `CSession(&serialization::format<MyFormat>())`.
Binary-only builds retain ordinary scripting support but cannot create generic
fields without a suitable configured codec. The shared serialization helpers
are also used by the editor, which separately provides undo/redo. Script edits
are native mutations, **not** entries in an editor's undo history. Opaque
reference tokens are neither inferred nor rewritten; the original graph
context requirements continue to apply.

## Semantic defaults and bitfields

Method parameter names and independent defaults are registered in the core
reflection layer. Trailing optional arguments may be omitted; an explicitly
passed null/undefined is a value, not omission. See [semantic types](semantic-types.md).
Packed values are detached arrays in declaration order, with named field access
through engine-neutral `CSession::getBitfield` and `setBitfield`. Both optional
adapters expose `lo6rsBitfield.get(object, property, member)` and
`lo6rsBitfield.set(object, property, member, value)`. The adapter never computes
bit masks or validates enum codes itself. Read-only bindings still apply.

## Native-to-script calls (engine-neutral)

`CSession::Callable` is a synchronous function from an `Array` of bridge values
to a bridge `CValue`. `invokeCallable` converts validated boxed native arguments
using their `CParameter` descriptors, fills omitted trailing defaults, invokes
the supplied callable, then converts and validates its return value:

```cpp
std::vector<CParameter> parameters{
    {integer_type<int>(0, 100), Passing::VALUE, "energy", {}},
    {integer_type<int>(0, 10), Passing::VALUE, "bias", lo6rs::memory::any(2)}
};
auto result = session.invokeCallable(
    [](const scripting::Array& args) -> scripting::CValue {
        return std::get<double>(args.at(0)) + std::get<double>(args.at(1));
    }, *integer_type<int>(0, 110), parameters, {20});
// lo6rs::memory::any_cast<int>(result) == 22
```

The callback sees only engine-neutral values. This first contract accepts
named value parameters (not native reference parameters), supports void results
via `std::monostate`, and rejects invalid counts, names, defaults, values and
return types. Argument checks occur before invocation; a callback may have side
effects before a return validation error. Exceptions propagate. It does not
own script functions, create a security sandbox or provide asynchronous calls.

Both optional adapters implement `callGlobal(name, args)` using the
same value algebra, including arrays and already-bound object/list tokens. The
name is resolved at invocation time, not a persisted function identity. Example:

```cpp
scripting::CDuktapeEngine engine(session);
engine.evaluate("function decision(energy,bias){return energy+bias;}");
auto value = session.invokeCallable(
    [&](const scripting::Array& args){return engine.callGlobal("decision", args);},
    *integer_type<int>(0, 110), parameters, {20});
```

The application must keep the engine and session alive on their owning thread.
Do not persist engine pointers or handles. A native C++ virtual override can
explicitly delegate to `invokeCallable`; `tests/javascript_conformance/custom_values.cpp` demonstrates a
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
Host-registered class descriptors can install engine-neutral callbacks; the
optional JavaScript adapter now also supports script-originated authoritative
class definitions through generic host calls, as described below.

The [revised design §9](design-decisions-2026-11-25.md#9-authoritative-runtime-defined-classes-and-optional-scripting)
separates authoritative runtime-defined classes from unknown recovery objects.
A successfully defined script class is not an inferred object or soft error.
Both can reuse lower-level dynamic property storage, but native script bridges
are opt-in, with explicitly extensible methods and the same early consumer
metadata contract as native classes. Unknown placeholders retain their separate
recovery obligations. The engine-neutral dispatch and host-supplied behavior slice is implemented;
script-defined schemas use the separate engine-neutral declaration interface below.


## Runtime methods with an optional engine

The engine-independent `RuntimeMethod` and `dispatch_runtime_method` APIs in
[runtime classes](runtime-classes.md#runtime-method-dispatch) let an explicitly
opted-in native virtual method select its implementation from an authoritative
runtime class. A host callback can adapt that signature using the existing
`CSession::invokeCallable`, passing the current instance as a bound token and
its validated parameters to `CDuktapeEngine::callGlobal`. The overload taking
a `CMethod` works for both semantic and native-only generated signatures. The engine is not
part of the runtime class descriptor's core type system.

`tests/javascript_conformance/runtime_classes.cpp` contains a complete working example: one compiled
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

This earlier host-registered example also remains supported. The next section
describes the separate, engine-neutral class declaration interface.

## Engine-neutral script class declarations

Include `<lo6rs/script_class_declarations.hpp>` explicitly to use
`scripting::CClassDeclarations`. This is a dependency-free interface over the
existing `CSession`, `CValue` and `Array` bridge algebra, and is not a JavaScript
parser or an engine-specific schema API. A native test double can use it without
linking any engine. A consumer can expose it to any script adapter.

The positional declaration vocabulary is a stable script-facing protocol.
The native builder interprets records as named, borrowed fields; it resolves
the native parent and class metadata, assembles properties, binds methods,
and only then publishes the descriptor. Validation remains staged in this
order rather than pre-evaluating later fields. Consumers must not mutate the
input declaration from callbacks during definition. Rejection does not publish
a partial definition; arbitrary callback side effects are not transactional.

The host owns a `std::shared_ptr<CSession>`, supplies a callable resolver, and
explicitly authorizes native bases and exposes semantic type factories. For
example, assuming `CNativeDecision` is a published native base with a generated
extensible `decide` method:

```cpp
using namespace lo6rs;
using namespace lo6rs::scripting;

// session_ptr is a shared_ptr<CSession>; resolve is a host-supplied
// CClassDeclarations::CallableResolver, returning a checked CSession::Callable.
CClassDeclarations definitions(session_ptr, resolve);
definitions.allowBase(CNativeDecision::GetStaticClassInfo());
definitions.allowType<int>("threshold", [](CSession& s, const std::optional<CValue>& initial) {
    auto type_ptr = integer_type<int>(0, 100);
    return initial ? integer_type<int>(0, 100,
                        lo6rs::memory::any_cast<int>(s.decodeValue(*type_ptr, *initial))) : type_ptr;
});
```

The consumer-defined type factory receives the optional explicit default as a
script value and returns a semantic descriptor, or rejects the declaration.
Use `CSession::decodeValue` for the ordinary conversion and validation contract.
Custom types can use existing registered conversions; no new built-in semantic
vocabulary is imposed. A factory must honor or reject an explicit default; it
must not silently discard it. Native bridge selection uses the exact published
programmatic parent name and requires an exposed native base. A published
runtime parent may be used if its ultimate native base is exposed. The normal overload uses the generated bridge; the exceptional explicit factory overload is available when necessary, and the host is responsible for its compatibility.

`definitions.define(array)` accepts the following record (all names are
nonempty strings; references use programmatic names):

| Record | Fields, in order |
|---|---|
| Class | programmatic name, human name, parent, properties, metadata, methods |
| Property | programmatic name, human name, type key, default array, metadata |
| Default array | `[]` uses the factory's default; `[value]` specifies a default (including explicit null where permitted) |
| Metadata entry | key, script value |
| Method entry | native method name, host-resolved callable key |

Properties, metadata and methods are arrays of their respective records.
Metadata is decoded through the linked consumer contract, including custom
conversions, and ordinary class publication enforces required keys. Methods
must correspond to explicitly extensible native signatures. The resolver
returns an engine-neutral callable accepting the receiver token followed by
validated parameters; result conversion uses the native signature and any
optional semantic constraints. Inheritance,
required method checks, read-only const receivers and native runtime defaults
use existing core contracts. Failed declarations do not publish their class;
external side effects of consumer callbacks are not rolled back.

### Optional engine binding

The adapter now provides a generic `bindHostCallable(name, callable)` API,
exposed as `lo6rsHost.call(name, ...args)`. It has no special knowledge of class
registration. Each Duktape, Node or Lua adapter owns its own registry even if
several adapters borrow the same `CSession`. A registered host callable is
invoked in place, so mutable captured state persists across calls. Duplicate
names and empty callables are rejected; an unregistered name produces an
error rather than running a default handler. The JavaScript adapters also
reject names beginning with `__lo6rs_`.
This is synchronous trusted-script integration, not a guarantee of general
reentrancy or thread safety. A host may bind a callback accepting a single declaration array
and returning the published programmatic class name. For example:

```cpp
// definitions_ptr is a shared_ptr<CClassDeclarations> configured as above;
// engine is a CDuktapeEngine or CNodeEngine using the same session.
engine.bindHostCallable("defineClass", [definitions_ptr](const Array& args) -> CValue {
    if (args.size() != 1)
        throw std::invalid_argument("expected one declaration");
    return std::string(definitions_ptr->define(std::get<Array>(args.front())).name().m_programmatic);
});
```

A trusted script can then define the class, rather than only providing a
function implementation. This example assumes the host's metadata contract is
empty (otherwise supply the required class/property metadata records).

```javascript
function hunt(self, energy) {
    return energy < self.threshold ? 1 : 2;
}
lo6rsHost.call('defineClass', [
    'ScriptHunter', 'Script hunter', 'NativeDecision',
    [['threshold', 'Threshold', 'threshold', [10], []]],
    [], [['decide', 'hunt']]
]);
```

### Persistent callables and generated dispatch

The optional adapter's `retainGlobalCallable(name)` returns an engine-neutral
`CSession::Callable` which roots the **current function object**, including its
closure, independently of subsequent global rebinding. Copies share a root;
the last handle removes the root on the owning thread. The handle does not own
the engine. Invocation after engine destruction or from another thread throws.
For example, a trusted class resolver can capture a weak engine reference:

```cpp
[weak = std::weak_ptr(engine)](std::string_view name) -> scripting::CSession::Callable {
    auto active_ptr = weak.lock();
    if (!active_ptr) throw std::runtime_error("script engine expired");
    return active_ptr->retainGlobalCallable(name);
}
```

`tests/javascript_conformance/runtime_classes.cpp` (`script_class_declarations`) uses this resolver and
`allowBase(NativeDecision::GetStaticClassInfo())` to exercise the generated
native derivative, class-specific dispatch and strict tree reconstruction in
all ordinary formats. A separate test verifies closure state, copies, errors,
heap finalization after the last handle, and engine expiry. `callGlobal`
remains deliberately late-bound for callers wanting that behavior.

Avoid retaining the engine through permanent descriptors. `CClassDeclarations`
stores a weak session reference. The host must ensure engine/session operations
and teardown occur on their owning thread without concurrent or destructive
reentrant use. Off-thread last-handle destruction, or a failed root cleanup,
leaves the root to be released with the heap; it never enters another thread's
engine. Rooting arbitrary anonymous functions directly through the value algebra,
general reentrancy, arbitrary object-literal marshaling, sandboxing, class
redefinition and unloading remain open. Closure state is not serialized.

No scripts or callable identifiers are automatically executed from a data file.
A trusted application may use its existing `CSerializationPolicy::m_loadGraphClass` callback
to load a separate definition source by serialized class name. The resulting
registered class participates in ordinary graph reconstruction and persistence;
when the definition is withheld, capable formats may recover an inferred class
instead. `tests/script_class_declarations.cpp` exercises this in independent
producer/consumer processes without any JS engine. The optional Duktape test
exercises real script-originated declarations with different layouts and
method implementations on the same native bridge. This declaration format is
an initial adapter-neutral API, not a mandatory surface syntax for scripts.

### Application-defined species acceptance

The [ALife guide](../examples/alife/README.md#independently-authored-javascript-species)
shows a trusted script that declares two classes above the native genetic
creature. The application chooses the native base, semantic factories and
startup registration policy. Its classes, defaults, metadata and virtual
movement implementations are supplied by JavaScript, with no per-species
compiled bridge. Strict reconstruction in fresh processes requires the
compatible script; no serialized class name executes code. The sample uses
ordinary runtime arrays and inherited native scalar fields. An attempted
`self.genome.loci` access to its native embedded object fails with `type has
no JavaScript conversion`; safe embedded-object views are a separate open
interop capability. These are runtime-defined reflected object classes, not
arbitrary new fundamental `CType` implementations in JavaScript.


## V8 through Node-API

The experimental `lo6rs_node` source target is enabled with
`-DLO6RS_WITH_NODE=ON` or automatically when the SDK is available in AUTO mode (standalone default). It requires Node.js and the matching
`node_api.h` development headers. The target uses Node-API v8 and is compiled
into a **Node native addon**, not a standalone V8 embedding executable. Linux
has executable evidence; the macOS addon-link configuration remains untested.
The installed header-only core does not import any Node headers or library.

```sh
cmake -S . -B build-node -DLO6RS_WITH_NODE=ON -DLO6RS_REQUIRE_SCRIPT_ENGINES=ON
cmake --build build-node --target lo6rs_node_tests lo6rs_alife_node
ctest --test-dir build-node -R 'lo6rs_node_tests|lo6rs_alife_node_' --output-on-failure
```

A native addon host supplies an exclusive fresh realm object and a function
that evaluates source text in that realm, for example the `node:vm` context
and evaluator in `tests/node_runner.js` or `examples/alife/node_cli.js`. The C++
constructor is `CNodeEngine(napi_env, napi_value realm, napi_value evaluator)`
for an owned Session, or the same arguments followed by `CSession&` for a
borrowed Session. Both realm and evaluator must originate in that `napi_env`;
construct, use and destroy the adapter on the owning Node thread before its
environment shuts down. A borrowed session must outlive the adapter. Each
realm can be initialized only once. Hosts must not destroy an adapter from
inside a running adapter callback. The VM context is **not** a security
boundary. The addon supplies its normal linked memory and metadata providers.
V8's own heap remains engine-managed; provider-controlled native storage is
separate. See the shared conformance fixture and the ALife Node entry point
for complete host examples.

The same methods are available on both adapters: `bind`, `bindListItem`,
`evaluate`, `callGlobal`, `hasGlobalCallable`, `retainGlobalCallable`, and
`bindHostCallable`. `evaluate` returns only a primitive/null/undefined;
ordinary calls use the shared tagged `CValue` algebra (including arrays and
bound tokens). Node preserves retained functions using private realm roots;
last-handle release on the owning thread drops the root. Adapter destruction
also clears those roots, and native callback data remains weakly associated
with the destroyed adapter until the JS functions are collected. A stale
native wrapper or retained callable rejects use. Do not assume asynchronous
execution, general reentrancy, Node worker support, identical non-ASCII string
encoding across engines, or security isolation. Embedded native CObject views,
external script lazy-loading, arbitrary JavaScript CType definitions and general
function-value marshaling remain separate work. The core's trusted on-demand
class loader remains available, independently of these adapters.

The ALife Node CLI uses the same species declarations, native simulation and
persistence code as the Duktape executable, without a new serialized class
layout. Enable both engine options to exercise the cross-engine replay test.
QuickJS remains a candidate JavaScript adapter; no verified QuickJS adapter
is included. Lua is a separately implemented language adapter.

The historical [Lua research probe](research/lua-integration-probe-2026-11-28.md)
exercised the existing language-neutral class and callable contracts before
implementation of the experimental adapter described in the next section.
The probe itself is not a production adapter.


## Lua 5.4 (experimental)

`-DLO6RS_WITH_LUA=ON` enables the source-built `lo6rs_lua` target. It uses
matching public Lua 5.4 headers and library through CMake FindLua. No Lua SDK
or implementation is required by `lo6rs::core`. Like the other adapters, it
borrows an engine-neutral `CSession` or owns a private one. `CLuaEngine` has
`bind`, `bindListItem`, `evaluate`, `callGlobal`, `hasGlobalCallable`,
`retainGlobalCallable` and `bindHostCallable`. Lua chunks return a value
explicitly; no return means null. This is trusted, synchronous execution on
the owning thread, not a sandbox or a coroutine/multithread API.

Example (with a previously reflected `CActor` and live `actor` instance):

```cpp
lo6rs::scripting::CSession session;
lo6rs::scripting::CLuaEngine lua(session);
lua.bind("actor", actor);
lua.evaluate("function behavior(self) return self.energy >= 25 end");
auto behavior = lua.retainGlobalCallable("behavior");
auto result = behavior({session.bind(actor)});
```

Lua scripts use native userdata for object and list tokens. Properties use
`actor.energy`; methods use `actor:method(arg)`. Native methods win a name
collision; `lo6rsProperties.get/set` gives explicit property access. The
`lo6rsBitfield`, `lo6rsGeneric` and `lo6rsHost.call` tables expose the same
Session operations as the JS wrappers. Returned arrays are detached
value tables, not live element proxies; write the whole changed array back.
Plain dense one-based tables are accepted (including empty tables); holes,
non-array keys, metatables and excessive nesting/length are rejected.
`lo6rsNull` represents null within an array, while scalar null is `nil`.
Lua integers outside the shared safe-number interval are rejected rather
than silently rounded; native 64-bit integer marshaling remains a future
language-neutral design decision. Object tokens retain Session's access and
lifetime checks; they do not own referenced objects. List tokens borrow the
same catalog lifetime as the other adapters.

Registry references retain actual functions/closures, with copies sharing
a root. The last owning-thread handle releases it, and calls after engine
destruction reject. Ordinary native errors are returned to a Lua wrapper
which raises after the C++ callback returns; protected calls report script
errors. Raw global lookup avoids running global-table metamethods outside
protected execution. Lua's allocation-failure/nonlocal-error handling,
C API allocation budgets and general reentrancy are not qualified. Lua's
internal allocator remains its own; adapter C++ shared objects use the
LO6RS provider. Do not use arbitrary untrusted scripts, and do not interpret
this experiment as production OOM safety or full Lua/JS API parity.

ALife's `genetic-species.lua` defines exactly the same logical classes and
behavior as `genetic-species.js` with Lua indexing. The separate process
replay test mixes Lua, Duktape and Node-hosted V8 through Text/Binary/Wire.
It compares canonical state, not language source or engine-owned closure
state. Lazy external class loading, embedded reflected subobject navigation,
full Lua SDK and platform qualification remain open. See the [ALife guide](../examples/alife/README.md#running-species-under-lua)
and verification history. The local Lua 5.4.7 runtime tests used temporary
ABI declarations (not shipped); a normal official SDK build remains to be
verified. The ordinary SDK detection is unchanged: see the
[explicit local verification override](build.md#local-runtime-only-lua-verification).
The Lua adapter uses the same ILCPL-backed retained callable identities as
both JavaScript adapters, so mutable native callable captures persist across
Lua invocations. Shared-session tests also cover direct cross-engine callback
invocation and mixed semantic/native overloads without relying on serialization.


## Verification and boundaries

`tests/scripting_extensions.cpp` exercises the core without an engine, including
custom nested values, methods, bounds, const/expired bindings, generic mutation
and persistence. `tests/javascript_bridge.cpp` exercises shared JavaScript protocol dispatch,
name/token validation and adapter-local registration without an engine SDK.
Run it even when neither JavaScript engine is enabled:

```sh
cmake --build build --target lo6rs_javascript_bridge_tests
ctest --test-dir build -R '^lo6rs_javascript_bridge_tests$' --output-on-failure
```

The shared suite in `tests/javascript_conformance/` and its `tests/duktape.cpp`
entry point are compiled for each enabled JavaScript adapter. Both exercise
the same operations through real JavaScript, including stateful host callbacks. The Duktape-specific GC finalizer
probe runs only in Duktape; both adapters verify retained-root removal. The alternate-format and binary-only contracts in
`tests/build_contracts/editor_formats.cpp` verify format independence.

This is trusted-script integration, **not a security sandbox**. It does not
provide instruction/memory quotas, sandbox policy, or arbitrary runtime synthesis of native virtual overrides. Persistent function handles in both adapters are available for trusted scripts (see below). Declared C++ virtual extension points use the generated native bridges in the core. Duktape uses nonlocal error handling internally; unusual
engine failures such as allocation failure are not exhaustively tested. The
long-term engine choice remains open. Script-defined class registration and virtual method bridges remain independent of any chosen engine.

## Engine-neutral implementation map

Include `<lo6rs/scripting.hpp>` for the usual scripting API, or use the
narrower `<lo6rs/scripting/value.hpp>` for the value algebra alone and
`<lo6rs/scripting/session.hpp>` for native reflected access. Both are installed
as part of the engine-free core. The value header does not require native
object definitions or a configured serialization inventory.

| Component | Responsibility |
|---|---|
| `scripting/value.hpp` | Null, booleans, numbers, strings, borrowed identity tokens, arrays and reflected descriptions. |
| `scripting/session.hpp` | Public Session: property access, method invocation, generic edits and format context. |
| `scripting/native_boundary.hpp` | Explicit neutral value and callable interoperability with independent ILCPL bindings. |
| `scripting/detail/object_bindings.hpp` | Session-local non-owning object views, access checks and stable token indices. |
| `scripting/detail/numeric_conversion.hpp` | Checked native numeric conversion in both directions, using the same fundamental-type inventory. |
| `scripting/detail/value_conversion.hpp` | Recursive semantic and native-only conversions, session-local custom converters. |
| `scripting/detail/method_resolution.hpp` | Adapter candidate assessment for ILCPL overload ranking. |

Session owns both the bindings and converter registry. Conversion receives
the relevant bindings for object pointers; it does not store a reference to
another Session. Expired object slots are never recycled. The value algebra
and conversions do not depend on an engine SDK. Implementation headers under
`detail/` are not independent public extension APIs.

The adapters' private host-callable registry is separate from Session: a
native operation registered in one adapter is not automatically exposed in
another that borrows the same Session. Engine-specific wrappers translate
arguments, and registry invocation uses the registered callable instance
rather than copying its mutable state. See the
[developer adapter map](development/source-layout.md#optional-adapters).

### Checked ILCPL calls

Use `try_to_native_boundary` and `try_from_native_boundary` to convert single
values, or `try_invoke_native(session, handle, arguments)` to convert, invoke
and project the return. Check the returned LO6RS result before reading its
value. A failed conversion stops before dispatch. A rejected call reports
`NATIVE_INVOCATION_FAILED` with the engine message or ILCPL fallback and any
argument index in the diagnostic context. The neutral API retains conversion
and invocation categories separately. The script projection maps both void
and explicit null to the script null alternative. Foreign, expired and
unexposed object handles cannot grant access. The session's object registry
execution scope covers the entire conversion and call.
