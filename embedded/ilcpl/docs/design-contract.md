# ILCPL design contract

This document records the design agreed for the Interlanguage Call Portability
Layer. It is a requirements document, not a claim that the functionality is
implemented. Proposed details and unresolved policies are tracked separately in
[design decisions](design-decisions.md); implementation evidence is tracked in
[the roadmap](roadmap.md).

## 1. Scope and independence

ILCPL is a separate library embedded in the LO6RS repository. It must build
and test without the parent project, including without LO6RS headers, build
scripts, allocation utilities, CObject or CType. LO6RS will eventually consume
ILCPL; the dependency must never run in the opposite direction. No separate
repository, publication, release process or separately installed dependency is
required now.

Use C++20, CMake, and the `ilcpl` namespace. Avoid mandatory third-party
library dependencies. Design for builds with C++ RTTI and exceptions disabled,
and for application-controlled allocation. These are acceptance requirements
for future implementation, not claims about the current LO6RS implementation.
Use independent unit tests, small TDD changes and integration tests in the
consumer. Keep normal builds passing throughout migration.

## 2. Native types and callable descriptors

The provisional public vocabulary is `CNativeType`, `CFunctionSignature`,
`CParameter`, `CFunction`, `CMethod` and `CConstructor`. A CFunction represents
a global or static function without an object receiver. A CMethod represents
an instance member function with receiver requirements. Constructors share
argument binding and overload resolution machinery.

Native type identity is separate from semantic property types and from textual
names. Types are registered as they are encountered, including recursively
registering the constituent types of a signature. For example, `CEnemy*&`
requires descriptors for the reference, pointer and class. Use template-based
identity without requiring RTTI. Support normalized textual lookup, including
qualified names and equivalent spellings, without confusing different type
structures or unrelated types with the same unqualified name. Develop the
coverage of the type system incrementally as concrete tests require it.

Encountering a type need not automatically expose its members or constructors.
Member, base-class and constructor reflection requires supplied metadata.
Ordinary application types may cross the boundary without deriving from any
library class or being serializable. Exposed constructors let a script create
native objects for subsequent calls. The LO6RS-specific semantic construction
interface belongs in the consumer, including CType defaults and validation.

## 3. Boundary values and conversions

Basic values are Boolean, signed and unsigned integers, floating-point numbers,
enumerations, strings and null. Functions can be passed as first-class callable
values. Other native values are represented by handles by default. Retain
source numeric precision and distinguish semantic category from transport
representation. The precise handling of void, undefined and omitted arguments
will be refined when needed.

Language bindings provide their own capabilities and conversion preferences;
the shared implementation must not branch on engine names. A language that
explicitly distinguishes integral and floating values can express that
preference. A language with a single numeric category need not prefer the C++
type used to transport its numbers. Prefer matching source widths when meaningful,
avoid unnecessary narrowing, and use conventional native widths as appropriate.
Resolve exact tie-breaking through tests, rather than registration order.

Implicit floating-to-integer conversion is value-sensitive. The default
absolute distance from the nearest integer is 1/256 (2^-8), configurable and
independent of magnitude. Apply the same rule to positive and negative values;
check representability before conversion. The boundary is provisionally
inclusive. Exact conversion and rounding must be distinguishable in ranking.
A binding's floating-point and integer preferences may affect the choice of
an overload but do not remove destination range constraints.

Initial decimal string grammar permits surrounding whitespace and optional
signs. `56` and `56.` may be converted to integers; `56.0` and `56.25` may not.
Scientific notation is floating-point notation. Parse the entire value; prefer
an actual string overload to implicit numeric parsing. Less common syntax and
thousands separators are deferred. Conversion policies for NaN, infinity,
Boolean, narrowing and precision loss are refined through tests, respecting
source capabilities and destination representability.

The initial ranking categories, best first, are exact or preferred type match,
qualification or promotion, other lossless conversion, near-integer rounding,
other permitted lossy conversion, string parsing, and application-defined
implicit conversion. The last category is a deferred extension. This hierarchy
is a starting policy, not a claim to reproduce every C++ ranking rule.

## 4. Overloads and invocation

For native calls, preserve C++ type-based selection as far as applicable. For
script-originated calls, determine candidate viability from the actual value
and the binding's type preferences. Compare argument conversion sequences;
do not resolve ambiguity by registration order or a summed score. A call that
remains ambiguous reports an error. Return types are not used to choose native
overloads. Apply the same conversion policies to returned values.

One exposed scripting member represents a native overload set, including
visible inherited overloads; explicit native typing or casting can disambiguate.
Keep default argument behavior consistent with C++, including ambiguous calls
that could use multiple signatures. The exact inherited visibility and qualified
base-call policy is open. C++-originated virtual calls already identify a native
signature, so the reverse bridge must preserve that identity instead of
resolving overloads again.

## 5. Object handles, reflection and lifetime

Native representations remain opaque, but exposed interfaces are introspectable.
Provide readable and writable exposed properties as appropriate, named callable
methods, discoverable members, class identification and object identity.
Use the scripting language's reflection and class-query mechanisms when
available; otherwise expose a read-only class property. A single visible method
represents all overloads with that name. Access to an object's native layout is
not implied by reflection of its interface.

Handles use globally unique, non-reused identifiers within the running library
instance. Visibility may be limited to the relevant scripting environment.
Preserve the native identity, constness, type and lifetime of referenced objects.
LO6RS-specific resource list identifiers remain separate from ILCPL handles.

The scripting programmer should not need to manage C++ pointer distinctions or
explicit reference release for ordinary use. Internally preserve value copies,
mutable and const references, nullable pointers and ownership semantics.
Support owned, borrowed and shared values with clearly established lifetime
contracts; do not destroy a borrowed object merely because script references
are gone. Advanced ownership transfer and mutable primitive references are
later milestones. A mutable reference wrapper may supply a native storage
location without changing the original native function signature.

Use hybrid state: ILCPL manages native object identity and transferable shared
variables, while engines may retain their private execution state and closures.
Reference retention and release are automatic through the bindings. Process
eligible destruction when control returns to the invocation manager (outermost
invocation for reentrant calls), after all owning references have been released.
Garbage-collected engines may report release later than script-level
unreachability. Shared state may move between cooperating engines; arbitrary
engine-private state need not be transferable. Cycle management and detailed
borrowed-object tracking remain open.

## 6. Reverse calls and errors

Support named calls, retained callable values and implementations of specific
native virtual signatures. Callable rebinding and retention must respect source
language semantics and caller intent. Preserve callable identity and closure
lifetime. If no script override is present, ordinary virtual methods may use the
applicable native base implementation; pure virtual requirements must be met
before a runtime class can be used. The LO6RS-specific runtime-class policy
remains at its integration boundary.

Use a structured, engine-neutral invocation error mechanism that does not
require C++ exceptions. Invalid script calls must still report errors through
the script language's normal exception/error mechanism even in exception-free
C++ builds. Native failure behavior for reverse calls without an error return
channel, including noexcept functions, needs an explicit contract before those
calls are implemented.

The initial execution model is single-threaded and synchronous. Threading,
async dispatch and coroutine integration are out of scope. Synchronous
reentrant calls are desirable where supported by the engine.

## 7. Enumerations and the LO6RS boundary

Enumeration descriptors preserve the real native values, including sparse and
already-positioned values. If a language lacks enumeration support, accept
registered symbolic names or valid native integer values; prefer the registered
human-readable name on output where provided. A C++ integral constant or
macro alone does not create a distinct native overloadable type. Symbolic
domains may be explicitly described without inventing a new C++ type identity.

For positioned enumerations, the numbering increment may be 2^bit_offset.
At offset three, automatically numbered native values are 0, 8, 16, 24, 32.
No separate logical ordinal is stored, accepted implicitly or exposed. Explicit
native values and combinable flags must be representable. Packed-field
composition, automatic numbering syntax and flag-combination validation are
refined in the appropriate subsystem; the shared invocation layer must not
require a containing CType to understand a native enumeration.

LO6RS owns semantic property types, serialized identifiers, resource lists,
property validation, editing, defaults, units, increments, packed fields and
localization policy. Its human-readable wire names are invariant in memory,
on disk and over a network. UI localization, if later supported for developer
names, is presentation only. ILCPL may carry supplied names but does not impose
LO6RS naming conventions, wire formats or translation policies. See
[LO6RS integration decisions](../../../docs/ilcpl-integration.md).
