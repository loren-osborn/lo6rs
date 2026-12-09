# LO6RS and ILCPL integration decisions

LO6RS is separating native function invocation from semantic property
reflection. The [Interlanguage Call Portability Layer](../embedded/ilcpl/README.md)
is an independently buildable, in-tree component, with its own tests,
license and [design contract](../embedded/ilcpl/docs/design-contract.md). No separate
repository or separately installed dependency is planned. ILCPL cannot depend
on LO6RS. LO6RS now uses its native type descriptors and signature metadata,
and delegates native invocation, overload ranking, object and callable
identities, and numeric call coercion to ILCPL. Existing semantic validation
and engine-specific value transports remain application adapters. Follow the [ILCPL roadmap](../embedded/ilcpl/docs/roadmap.md).

## Using the native-call layer

Start with the interface that matches the intended operation. These guides
cover ILCPL independently of the LO6RS reflection or serialization layer.

| Operation | ILCPL guide |
|---|---|
| Describe C++ types and signatures | [Type identity](../embedded/ilcpl/docs/type-identity.md), [type catalog](../embedded/ilcpl/docs/type-catalog.md) |
| Bind and invoke a free or static function | [Native functions](../embedded/ilcpl/docs/native-functions.md) |
| Select an overload without executing losing candidates | [Overload resolution](../embedded/ilcpl/docs/overloads.md) and [conversions](../embedded/ilcpl/docs/conversions.md) |
| Expose a native class, methods and constructors | [Native classes](../embedded/ilcpl/docs/native-classes.md) |
| Retain or borrow an existing native object | [Object handles](../embedded/ilcpl/docs/object-handles.md) |
| Retain a callable across a language boundary | [Callables](../embedded/ilcpl/docs/callables.md) |

For LO6RS properties, continue to use semantic `CType` descriptors. An ILCPL
native signature describes which C++ values a function takes; it does not
describe how a property is serialized or validated as an editable value.

## Semantic types and construction

CType describes serializable property types rather than native function
parameters. Native type identity and callable signatures belong to ILCPL.
LO6RS retains responsibility for semantic defaults, optional units, numeric
ranges and increments, property validation, serialization and editing. The
precise distinction between allowed-value increments and editor increments
is a later CType design detail. Expose construction for constructible semantic
values and CObject classes, using their applicable semantic constraints and
defaults; native constructor invocation itself need not depend on CType.

## Application names and wire format

Human-readable wire identifiers are expressed in the developer's language of
origin. They are not localized in memory, on disk or on a network. Any future
translation for multilingual developer tools is exclusively a UI presentation
transformation and does not change the underlying identifier. Changes to wire
names may require a compatibility/migration policy. End-user localization
remains a separate feature.

| Entity | Example C++ symbol | Human-readable name | Wire name policy |
|---|---|---|---|
| Class | `CEnemyCreature` | Enemy Creature | Prefer the symbol name, provisionally; not finalized. |
| Property | `m_currentHealth` | Current Health | Human-readable name. |
| Enumeration member | `MAXIMUM_SPEED` | Maximum Speed | Human-readable name. |
| Resource list | Not required | Creatures | One human-readable name, also the filename. |

Symbol names remain accessible through APIs, chiefly for programming errors
and diagnostics. Human-readable property and enumeration names are normally
explicitly supplied. A convenient default property name may remove `m_`, split
camel case and capitalize words. A default class display name may remove the
leading `C` and split TitleCase. Acronyms and other edge cases are deferred.
These are LO6RS application conventions, not ILCPL native-type naming rules.

## Existing positioned enumerations and flags

The design must describe existing C++ enum values and integral definitions
without renumbering them. An enumeration at bit offset three may have actual
values 0, 8, 16, 24 and 32. Automatic numbering uses the offset as the increment
exponent, rather than defining another logical value. No second ordinal is
stored, used on the wire or implicitly accepted by conversion. Explicit sparse
values and existing flag combinations are also legitimate use cases.
For the example, the native value 16 and its declared names denote the same
member; the number 2 does not. A containing bitfield must not shift already
positioned values a second time. Packed-field composition and independent flag
validation will be refined through the CType redesign. C++ aliases and integral
constants do not establish distinct native overloadable types by themselves.

For languages without enumerated types, the initial conversion policy accepts
declared symbolic names (both human-readable and internal names) and valid
native numeric values, preferring the human-readable name on output. ILCPL
can carry that metadata without depending on LO6RS wire conventions.

## Test integration

When LO6RS tests are enabled, its CMake project builds ILCPL test targets and
registers the ILCPL suites with the same CTest run (`make test` and CI).
The isolated build-contract test is included. Ordinary LO6RS consumers with
tests disabled configure the SDK-independent ILCPL core but not its tests,
Node binding or developer targets. An installed LO6RS package includes the
ILCPL headers and relocatable sibling CMake package. No separate installation
is required. The independent ILCPL package still does not include LO6RS.

## Phase D integration

The production dependency and application-adapter integration are implemented
without changing persistent identifiers or requiring an engine SDK in core.
The independent ILCPL library does not include LO6RS headers.

| Responsibility | Owner and contract |
| --- | --- |
| Native type and exact signature identity | ILCPL static descriptors; LO6RS semantic types may expose an optional native descriptor. |
| Native call execution | ILCPL `invoke_prepared_member` and `CAdaptedCallable`; LO6RS supplies checked native argument holders and optional semantic validators. |
| Overload selection | ILCPL `rank_assessed_overloads`; LO6RS assesses its existing structural values, semantic enums and object/list tokens without executing losing candidates. |
| Object identity | Session-owned ILCPL registry; reflected native types and public base adjustments are installed on exposure. The script token table preserves existing numbering and access. |
| Retained callables | ILCPL handle/directory for native method adapters, engine leases, host functions and runtime callbacks. Engine-specific root cleanup and error translation remain in the adapter. |
| Persistence and semantics | LO6RS CType, property descriptors, construction and validation. No invocation-only type needs a codec. |

### Native signatures and registration

`CMethod::nativeSignature()`, `nativeReceiverType()` and
`nativeMemberPointerType()` record the exact C++ types, including constness,
references and `noexcept`. `registerNativeTypes(catalog)` registers their
constituents in a caller-owned ILCPL catalog. `CType::nativeDescriptor()` is
optional and describes underlying storage, not the semantics of the type.

Existing `LO6RS_METHOD` and `LO6RS_METHOD_NAMED` rows supply semantic descriptors
for each parameter and result. These are optional **constraints** on a call,
not the native signature. `LO6RS_NATIVE_METHOD` and `LO6RS_NATIVE_METHOD_NAMED`
register a native method without any CType. Its parameters are inferred from
the member pointer; optionally supply `native_parameter<T>(name[, default])`
for each parameter. Defaults are trailing, exact-type, copyable values and
cannot supply mutable references. Non-owning default values must remain valid
for the descriptor's lifetime. The native result accessor is
`nativeSignature().m_pReturnType`; `semanticReturnType()` returns null for a
native-only method. `returnType()` is the legacy semantic accessor and rejects
native-only methods. The metadata snapshot marks native-only parameters/results
without constructing fictional semantic descriptors. The text method editor
requires semantic descriptors; native callers can use boxed invocation.

Use an explicit member pointer and the same programmatic/display name for each
signature in an overload group. `methodOverloads(name)` lists the visible
candidates; `method(name)` requires a unique signature. Derived declarations
hide the inherited group of the same name. Default arguments, registration
order and result type do not break ranking ties. A read-only receiver excludes
mutable methods; a mutable receiver prefers the nonconst overload when the
other scores are equal. Duplicate signatures or inconsistent group display
names are rejected. Existing generated virtual rows still have unique keys.

`CSession` ranks supplied arguments without executing native methods, custom
converters or semantic validators. Only the unique winner is prepared and
invoked. If its semantic validation fails, the call fails rather than falling
back to another signature. Structural/optional/enum/list scoring is the LO6RS
adapter's policy, not a promise of arbitrary C++ implicit conversion. Numeric
scoring and conversion use ILCPL; the `1/256` default absolute tolerance remains
configurable. Property assignment and explicit `decodeValue()` remain strict.

### Objects and retained calls

`CSession::nativeHandle(token)` returns the same guarded native identity as
its script token. Native class registration installs the exact object type and
public base adjustments; a runtime-defined class exposes its nearest declared
native ancestor, not a new compiled C++ type. Mutable and const tokens retain
the same ID. Expired identities cannot be revived by address reuse. Borrowed
CObjects are not kept alive by the session. `nativeObjectRegistry()` exposes a
borrowed reference to the session's registry for typed ILCPL invocations; do
not replace its lifetime policy or re-register the same object under an
incompatible type/ownership. A copied session shares the registry and copies
the token table; new token indices in either copy are local to that copy.

The rich `CValue`/boxed transport remains a checked application adapter. ILCPL
`CAdaptedCallable<Signature>` uses retained ILCPL identities while preserving
exact native transport types. It rejects reconstruction with another signature
and rejects neutral `BoundaryValue` invocation of that adapted identity. Existing
engine roots, thread checks, expiry diagnostics and LO6RS exception conventions
remain intact. This is not an implicit conversion from all ILCPL neutral values
to LO6RS values. An ordinary native-only method can use supported primitive
numbers, booleans, owning/borrowed strings, guarded CObject pointers/references,
and session-registered custom converters. Other types require an explicit
adapter; arbitrary native pointers and mutable non-object reference cells are
not silently converted into script values. Reference results of copyable scalar
values are snapshots in the legacy engine protocol. String views borrow their
input for the synchronous call; a reverse script call requires an owning string
result. Native-only C++ calls retain exact reference results.

### Explicit neutral interoperability

Include `<lo6rs/scripting/native_boundary.hpp>` when an independent ILCPL
binding and LO6RS need to exchange values. `nativeObjectRegistryOwner()`
returns the shared registry owner suitable for a cooperating binding, such
as `ilcpl::node::CBinding::create(env, session.nativeObjectRegistryOwner())`.
Keeping that owner alive does not keep the session or its borrowed CObjects
alive. `nativeToken(handle)` resolves an already-exposed identity in the local
session's token table; it may add a const alias but never a mutable privilege.
Foreign, expired, unexposed and incompatible handles are rejected. Do not
pass raw script token indices between different session token tables.

The two explicit projections `to_native_boundary(session, value)` and
`from_native_boundary(session, value)` cover null, Boolean values, owning
strings, finite numbers and already-exposed guarded objects. Text is copied
into the destination allocator. The numeric projection into the legacy
protocol discards category/width preferences explicitly; integers outside
±(2^53 − 1), nonfinite numbers and floating values that cannot be represented
exactly as a double are rejected. Arrays and resource-list tokens remain
LO6RS-specific; neutral enumeration values and callable identities require
explicit adapters. Unsupported values are not flattened or silently rounded.

Use `export_native_callable(session_ptr, callable)` to expose a retained
LO6RS callable to ordinary ILCPL `invoke_callable` or a neutral binding.
`import_native_callable(session_ptr, handle)` converts in the other direction
and can be passed to an engine's `bindHostCallable`. Both require a shared
`CSession` owner and a valid callable, and retain the callable while holding
only a weak reference to the session. The original engine's root, thread
and expiry rules still apply. The registry execution scope encloses argument
conversion, invocation and result conversion. An exported callable reports
argument conversion (including index), script exception, result conversion
and expired-session errors through `CInvocationResult`; an imported callable
translates a failed result into the existing LO6RS exception contract. A
successful void result imports as legacy null. Neither wrapper changes the
exact-signature contract of `CAdaptedCallable`.

Real Node/V8, Duktape and Lua realm pairs exercise a single session's reflected
object identity, access, overloads, retained closures, generated native-only
virtual implementations and expiry. In addition, the independent ILCPL Node
binding and the LO6RS Node host exchange guarded object handles and callables
through these projections. Neither adapter needs a duplicate object registry.
This verifies LO6RS application-level interoperability, not independent
ILCPL Duktape/Lua reference bindings or general neutral-value parity.

### Generated virtual overrides

The generated entry verifies the exact declaring member-pointer type before
fallback selection or invocation. A generated method row can opt into native-only
value signatures by replacing its result/argument descriptor list with
`NATIVE_METHOD_SIGNATURE` and optional typed `native_parameter` rows. Dispatch
copies/checks the exact native boxes, invokes the retained ILCPL callback and
checks its result; semantic rows retain CType validation. `CSession::invokeCallable`
can consume a `CMethod` descriptor in either case. Required implementations,
optional explicit fallbacks and unique stable runtime keys remain unchanged.
Generated reference-qualified, reference-parameter/result and noexcept virtual
bridges remain outside the existing generated value-signature contract.

### Qualification boundary and next work

This completes the engine-independent Phase D1–D4 application-adapter path.
Phase D5 local qualification is complete: the full configured Linux Clang
Debug build and all 284 CTest entries were accounted for (283 passes, one
PhysicsFS skip, no failures), including all 40 independent ILCPL tests, all
three scripting engines and ALife cross-language replay. The neutral bridge
also passed an independent GCC installed-header regression and an installed-
header Clang ASan/UBSan regression. Duktape used the explicit Debian ABI mode;
Lua used the actual 5.4.7 runtime with temporary local declarations, not
shipped SDK headers. The supplied successful CI run at `57383e4` subsequently
qualified all nine compiler/SDK lanes (including actual Lua, PhysicsFS, Qt and
ImGui SDKs where selected), the instrumented GCC coverage workload, formatting,
generated references and coverage publication. All registered ILCPL tests
passed. This closes initial Phase D; strict-warning CI is a new maintenance
check, not an unfinished invocation feature. The older `CValue`
protocol still carries double numbers, arrays and LO6RS-specific resource and
object tokens; it does not expose every neutral ILCPL value (for example exact
numeric width metadata, arbitrary native references, or callable handles as
script values). These extensions, and the standalone ILCPL Duktape/Lua binding
and independent `CSharedState` cross-engine contracts, are not prerequisites for using the
integrated LO6RS reflection and virtual-call path. They remain separate
capability/qualification work, not evidence that all Phase C features are done.
LO6RS's existing exception/RTTI requirements are not changed by this slice;
ILCPL itself remains buildable without either. Preserve existing tests and wire
names during the subsequent semantic CType redesign.

Both components follow the [shared coding standard](development/coding-style.md).
See the [naming conventions](development/naming-conventions.md) and [ILCPL
mappings](../embedded/ilcpl/docs/naming-conventions.md) for C++ API compatibility mappings and qualification evidence.
