# Late-bound and authoritative runtime-defined classes (experimental)

Use this guide when an application needs to publish a trusted class definition
at runtime while retaining ordinary native access, semantic properties and
virtual extension points. No scripting engine is required. A serialized class
name identifies a logical definition; it is not permission to execute code.
Unknown recovery substitutes are a separate class family; see
[unknown recovery](unknown-recovery.md).

Start with authoritative runtime layouts and generated bridges. The explicit
compiled factory example later in this guide is an exceptional low-level path,
not the normal API.

Generated native virtual entry points verify ILCPL's exact member-pointer type
identity (including the declaring class, result, parameters and const
qualification) against the published method descriptor. This verification
happens before a runtime callback or optional fallback is selected. The
existing boxed callback and semantic validation contracts remain in use
until the rest of [the invocation migration](ilcpl-integration.md) is complete.

## Contents

- [Authoritative runtime layouts](#authoritative-runtime-layouts)
  - [Generated native bridges](#generated-native-bridges)
  - [Inherited native methods and exceptional definitions](#inherited-native-methods-and-exceptional-definitions)
  - [Layout and lifetime contracts](#layout-and-lifetime-contracts)
  - [Persistence and boundaries](#persistence-and-boundaries)
- [Runtime method dispatch](#runtime-method-dispatch)
- [Definitions versus instances: explicit factory path](#definitions-versus-instances)
  - [Registration contract](#registration-contract)
  - [Loading contract](#loading-contract)
- [Test-driven acceptance](#test-driven-acceptance)
- [Agreed architecture and recovery](#agreed-architecture-2026-11-27-partially-implemented)
- [Remaining runtime and recovery work](#remaining-runtime-and-recovery-work)

## Authoritative runtime layouts

`<lo6rs/runtime_class.hpp>` provides `CRuntimeDefinedClass`,
`CRuntimeDefined<Base>` and the convenience alias `CRuntimeDefinedObject`
(`CRuntimeDefined<CObject>`). The ordinary convenience header includes it.
These are authoritative definitions, not unknown-data recovery substitutes.
A simple data-only class needs no custom native bridge:

<!-- lo6rs-example: runtime_layout -->

```cpp
#include <lo6rs/lo6rs.hpp>
#include <cassert>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

int main() {
    using namespace lo6rs;
    using namespace lo6rs::serialization;
    auto builder_ptr = std::make_unique<CRuntimeDefinedClass>(
        CName{"hunter", "Hunter"}, &CObject::GetStaticClassInfo());
    builder_ptr->addRuntimeProperty(CName{"aggression", "Aggression"},
                                  integer_type<int>(1, 9, 4));
    const auto* cls_ptr = builder_ptr.get();
    register_runtime_class(std::move(builder_ptr));
    auto original_ptr = cls_ptr->create();
    const auto& prop = cls_ptr->property("aggression");
    assert(prop.isRuntime() && prop.get<int>(*original_ptr) == 4);
    editor::CSession edit;
    edit.select(*original_ptr);
    edit.edit("aggression", 7);
    assert(prop.get<int>(*original_ptr) == 7);
    assert(edit.undo());
    assert(prop.get<int>(*original_ptr) == 4);
    auto copy = dynamic_cast<const CRuntimeDefinedObject&>(*original_ptr);
    prop.set(copy, 6);
    assert(prop.get<int>(*original_ptr) == 4);
    std::stringstream stream;
    write_graph(stream, copy, format<CText>());
    auto graph = read_graph_strict(stream, format<CText>());
    assert(prop.get<int>(graph.root()) == 6);
}
```

Compile with `c++ -std=c++20 -Iinclude -Iembedded/ilcpl/include example.cpp -o example`.
Supply the application's own linked metadata and allocation providers instead
of the two macros if already configured. Add class/property metadata to the
builder before registration exactly as for native definitions.

### Generated native bridges

The normal `LO6RS_END_CLASS()` generates private unknown and authoritative runtime
bridge factories for eligible default-constructible, non-final native classes.
For virtual extension points, declare their signatures once after the ordinary
properties and non-extensible methods:

```cpp
struct CBehavior : lo6rs::CObject {
    virtual int score(int energy) const = 0;
    virtual int baseline() const { return 2; }
    LO6RS_DECLARE_CLASS(CBehavior, lo6rs::CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CBehavior, "Behavior", "Behavior")
#define DEFINE_EACH_METHOD_FOR_LO6RS(X) \
    X(required, int, score, "score", (int energy), const, (energy), "Score", \
      { (void)energy; throw std::runtime_error("unknown score"); }, \
      lo6rs::integer_type<int>(), lo6rs::integer_type<int>()) \
    X(fallback_allowed, int, baseline, "baseline", (), const, (), "Baseline", \
      { return Lo6rsSelf::baseline(); }, lo6rs::integer_type<int>())
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS
```

Each entry supplies: a bare policy token (`required` or `fallback_allowed`),
return type, native
method name, stable reflected key, parenthesized formal parameter declarations,
qualifier (`const` or empty), parenthesized argument expressions, human label,
fallback body, result type descriptor and parameter descriptors. The last
items follow the ordinary method reflection rules, including named parameters
and defaults. Distinct overloads require distinct stable keys. Use aliases for
comma-containing type expressions and protect commas within macro arguments.
The fallback body is always used for unknown objects, regardless of policy.
`RuntimeOverride::REQUIRED` requires a runtime binding before publication.
`RuntimeOverride::FALLBACK_ALLOWED` dispatches to a runtime binding when
present, otherwise executes the explicit fallback body (which can invoke a
native implementation or reject the operation). Qualify native calls with
`Lo6rsSelf::` to avoid recursively calling the generated override. Raw
Boolean arguments, unknown policy tokens and qualified enum expressions are
not accepted in the macro list. The registration expansion maps valid tokens
to the scoped enum and diagnoses unrecognized bare tokens with a static
assertion naming the invalid policy. The runtime expansion selects
policy-specific macros before emitting C++ (with an expansion layer for aliases):
required methods dispatch directly; fallback-allowed methods test for a binding
before executing their explicit fallback. The underlying C++ policy type remains
a scoped enum. Direct descriptor builders may now call
`builder->markRuntimeExtensible("score", lo6rs::RuntimeOverride::REQUIRED)`
or pass `RuntimeOverride::FALLBACK_ALLOWED`. An out-of-domain enum value is
rejected before altering the method descriptor; the older Boolean/defaulted
registration overload is retained as a compatibility wrapper. Reference
arguments/results, noexcept and ref-qualified signatures are not supported by
this generated contract. The compiler rejects final
method overrides and incomplete abstract bridge implementations.

### Inherited native methods and exceptional definitions

A scoped method list at the terminator is sufficient for a native type whose
contract does not need to be inherited by other native bridge generators.
For a base used by other extensible native classes, **even in the same
translation unit**, make the signature list header-visible **once**, after
the complete native class definition, at global namespace scope:

```cpp
#define LO6RS_BEHAVIOR_METHODS(X) \
    X(required, int, score, "score", (int energy), const, (energy), "Score", \
      { (void)energy; throw std::runtime_error("unknown score"); }, \
      lo6rs::integer_type<int>(), lo6rs::integer_type<int>()) \
    X(fallback_allowed, int, baseline, "baseline", (), const, (), "Baseline", \
      { return Lo6rsSelf::baseline(); }, lo6rs::integer_type<int>())
LO6RS_DECLARE_INHERITABLE_METHODS(CBehavior, LO6RS_BEHAVIOR_METHODS)
#undef LO6RS_BEHAVIOR_METHODS
```

This is an **alternative** to the scoped list for `CBehavior`, not a second
registration. Use the usual `LO6RS_BEGIN_CLASS`/`LO6RS_END_CLASS()` pair in its
implementation file, without repeating those methods. The specialization macro
must appear at global namespace scope, after the complete class (a qualified
class name is supported), and in every translation unit that generates a
native descendant bridge. The terminator registers the class's own header
contract and composes the ancestor layers automatically, base-first. Derived
classes with no new extension points need no list; a scoped list can add new
methods. An inherited descriptor is not re-registered on a descendant merely
because its bridge overrides the method. Native fallback resolves against the
actual native base, so a native derived override is honored without recursively
entering a generated method. Final classes cannot declare generated override
contracts. A reflected ordinary method cannot shadow a generated extension key.

A list confined to a different implementation file cannot provide named C++
overrides in C++20. For legacy scoped-only bases, share the signature macro
with descendants and explicitly compose the effective list, or migrate the
base contract to the header-visible declaration. An incomplete abstract
contract fails compilation; a missing reflected inherited signature is
rejected at native registration instead of silently losing virtual dispatch.

For an ordinary non-final class, the terminator requires constructible
compatible automatic unknown and runtime bridges. In exceptional cases use
`LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(Base, Parent)` and supply a compatible
concrete unknown factory with `LO6RS_REGISTER_UNKNOWN(Base, Placeholder)`;
a named permissive base pack references that factory's out-of-line symbol, so omission
fails linking for that entry point, not strict loading. An exceptional runtime factory can be
supplied with the existing explicit runtime registration API. For a native
class intentionally not usable as a permissive reconstruction target, use
`LO6RS_DECLARE_CLASS_NO_BRIDGES(Class, Parent)`. Such a class can still have
ordinary native reflection and strict reconstruction through raw/shared/weak pointers.
Naming a non-final opt-out class in a permissive base pack fails compilation.
Final types do not need any bridge factory. Explicit recovery-only native
placeholder definitions use the opt-out declaration and
`LO6RS_END_UNKNOWN_CLASS()`. A consumer-selected untyped root base or a manually
constructed descriptor still needs a compatible factory at runtime; compile-time
checks cannot validate arbitrary runtime descriptor selections.

Publish an authoritative definition with
`register_runtime_class(std::move(definition))` (or authorize its native base
with `CClassDeclarations::allowBase(base)`). The factory comes from the nearest
native ancestor. No application-level name, cast or registration of a generated
subclass is needed. Runtime registration and recovery authorization remain
independent. See `tests/generated_bridges.cpp`, `tests/runtime_dispatch.cpp`,
`tests/build_contracts/unknown_*` and ALife for executable examples.

### Layout and lifetime contracts

- A runtime property declares a `TypedType<T>`, dual names and optional ordinary
  presentation policy. It must satisfy the same configured-format pairing,
  copy/assignment and typed unknown-placeholder requirements as a native
  property, and additionally support independently owned native lifetime and a
  valid context-independent semantic default. Null/unsupported types, invalid
  defaults and inherited or local name collisions are rejected. This first
  slice has no separate constructor-argument or context-dependent default API.
- Register a fully built, noncopyable `CRuntimeDefinedClass` with the existing
  `register_runtime_class` API. Metadata enforcement, dual uniqueness and
  parent-first append-only publication remain unchanged. The bridge cannot be
  constructed with an unpublished definition. Runtime property descriptors are
  immutable after publication; do not modify a retained builder pointer.
- For exceptional custom construction or behavior, define e.g. `class Bridge : public
  CRuntimeDefined<Behavior>` and inherit its constructor. Implement the native
  pure virtual methods in that compiled subclass. The nearest non-runtime
  ancestor of the descriptor must exactly match `Behavior::GetStaticClassInfo()`;
  a derived runtime descriptor can inherit slots from a published runtime
  parent with the same native base. This does not synthesize a C++ vtable.
- A runtime class factory must return a runtime bridge with the correct
  descriptor and accessible slots, including for a class with no slots. Bad
  factory results fail on construction, not at registration (which does not
  execute arbitrary factory code). The default construction entry
  `CClassInfo::create()` checks both native and runtime factories for a non-null
  object with the exact requested descriptor and validates runtime slot storage.
  A consumer-defined parameterized format factory is checked at the document
  boundary against the same descriptor/bridge contract. Do not use a generic compiled-member bridge
  as the factory of a `CRuntimeDefinedClass`.
- Each object allocates one independent `CRuntimeValue` per inherited or declared
  runtime property through the provider; native base members retain their own
  C++ initialization. Property lookup is keyed by published descriptor identity,
  not a name or a fabricated offset. `CProperty::isRuntime()` distinguishes
  these properties; `address()`, `get`, `set`, `reset`, serialization and editor
  operations work normally. `offset()` throws `logic_error` for runtime slots;
  `typeDescriptor()` returns the owning type handle. A property from an
  unrelated runtime layout is rejected even when its name matches.
- Copying builds independent slots with the descriptor's copy semantics (shared
  native references still share their targets). Assignment rejects different
  logical class descriptors before modifying anything, stages all slot copies
  before native base assignment, then swaps the staged slots. Slot-copy/allocation
  failures leave the destination unchanged. A throwing native base assignment
  retains its native guarantees; arbitrary native side effects are not rolled
  back. Same-layout assignment preserves CObject identity, but invalidates
  borrowed runtime addresses. An rvalue uses copy semantics in this initial
  bridge. The native subclass is responsible for its own extra members.
- Ordinary mutable `CProperty::address` is a trusted borrowed native pointer,
  just as for native members; external writes can bypass validation. Ordinary
  editor and scripting access uses the checked reflected assignment path.
  Metadata snapshots label these fields `storage: runtime`.

### Persistence and boundaries

Normal graph and inline-object serialization use existing property traversal
and type codecs; inline reads still need a destination. Runtime schemas are not
embedded in the file. The class loader can publish a definition before graph
construction. Without it, a capable format uses the existing typed unknown
placeholder and soft-error metadata; rereading after registration constructs
ordinary authoritative objects with no unknown-class diagnostic. The compiled
native bridge may be supplied automatically and does not replace the independent unknown-placeholder
obligation. The core does not depend on JavaScript.

`tests/runtime_layouts.cpp` uses a separate required-metadata provider, the
tracking allocator, two fresh processes, distinct runtime layouts on one
native bridge, ordinary reflected property and script-session access,
inheritance, native pointer identity, semantic defaults, allocation failures,
invalid definitions, and default-format graph persistence. Test the new target
with the following commands:

```sh
cmake -S . -B build/runtime -DCMAKE_BUILD_TYPE=Debug
cmake --build build/runtime --target lo6rs_runtime_layouts_tests
ctest --test-dir build/runtime -R '^lo6rs_runtime_layouts_tests$' --output-on-failure
```

Script-defined schemas now use host-selected semantic type factories. Duktape, Node and Lua retained named-function snapshots and engine-expiry checks are implemented.
Broader function-value marshaling, richer engine lifetime contracts and
context-dependent initial values remain outstanding. Resource-bearing runtime slots and ordinary
instance-level reflection of promoted fields are implemented; see runtime values
and unknown recovery. No new physical format
assumptions are introduced by the runtime layout mechanism.


### Invocation-only generated rows

For generated value signatures that do not need a semantic descriptor, use
`NATIVE_METHOD_SIGNATURE` in place of the result descriptor, followed by
optional typed `native_parameter` rows. For example, inside the existing
`DEFINE_EACH_METHOD_FOR_LO6RS(X)` list, a method row can be written as:

```cpp
X(fallback_allowed, int, score, "score", (int energy), const, (energy), "Score",
  { return Lo6rsSelf::score(energy); }, NATIVE_METHOD_SIGNATURE,
  native_parameter<int>("energy"))
```

The existing ABI and fallback rules still apply: stable unique method keys,
copyable value parameters/results (or void), and no generated `noexcept` or
reference-signature overrides. The callback receives exact checked native boxes;
`CSession::invokeCallable(callable, method, arguments)` handles reverse calls
with or without semantic descriptors. The generated bridge retains an ILCPL
callable identity, not an engine-dependent C++ type or synthesized vtable.

## Runtime method dispatch

Use the generated method X-macro above for ordinary native virtual extension points. It registers the method and generates both compiled overrides from one declaration, preserving the reflected signature, semantic bounds and constness. For an exceptional manually supplied bridge, the lower-level descriptor API is `CClassInfo::markRuntimeExtensible(name, RuntimeOverride::REQUIRED)` (or `fallback_allowed`), after declaring the method and before publishing the native definition. Missing required implementations reject publication of an
authoritative runtime class, including derived layouts; native classes and
unknown recovery placeholders retain their own ordinary implementations.

Complete engine-independent example:

<!-- lo6rs-example: runtime_methods -->

```cpp
#include <lo6rs/lo6rs.hpp>
#include <cassert>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()
using namespace lo6rs;

struct CBehavior : CObject {
    virtual int decide(int energy) const = 0;
    LO6RS_DECLARE_CLASS(CBehavior, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CBehavior, "Behavior", "Behavior")
#define DEFINE_EACH_METHOD_FOR_LO6RS(X) \
    X(required, int, decide, "decide", (int energy), const, (energy), "Decide", \
      { (void)energy; throw std::runtime_error("unresolved behavior"); }, \
      integer_type<int>(0, 100), parameter("energy", integer_type<int>(0, 10)))
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS

int main() {
    auto cls_ptr = std::make_unique<CRuntimeDefinedClass>(
        CName{"hunter", "Hunter"}, &CBehavior::GetStaticClassInfo());
    cls_ptr->addRuntimeProperty(CName{"factor", "Factor"}, integer_type<int>(1, 10, 3));
    cls_ptr->implementMethod("decide", [](CObjectView self, const std::vector<lo6rs::memory::any>& args) {
        const auto& obj = self.read();
        return lo6rs::memory::any(obj.GetClassInfo().property("factor").get<int>(obj) *
                        lo6rs::memory::any_cast<int>(args.at(0)));
    });
    const auto* descriptor_ptr = cls_ptr.get();
    register_runtime_class(std::move(cls_ptr));
    auto object_ptr = descriptor_ptr->create();
    const auto& behavior = dynamic_cast<const CBehavior&>(*object_ptr);
    assert(behavior.decide(4) == 12);
}
```

`CRuntimeDefinedClass::implementMethod` installs an owned synchronous
`RuntimeMethod` (`std::function<lo6rs::memory::any(CObjectView, const std::vector<lo6rs::memory::any>&)>`)
for an explicitly marked inherited signature. Bindings are finalized before
publication and resolved by exact reflected method identity along the runtime
class's parent chain. Derived definitions may supply a new implementation; a
missing binding inherits the nearest ancestor's implementation. An override
cannot replace the reflected signature. Duplicate bindings, empty callables,
unknown or unmarked methods, unpublished parents, and signature shadowing are
rejected. Published method descriptors and implementation bindings cannot be
modified through their builder APIs. A required implementation must be provided
locally or inherited. Metadata snapshots identify required and optional native
runtime override contracts.

`dispatch_runtime_method` accepts a live `CObjectView`, a programmatic method
name and boxed value arguments. It checks argument count, fills omitted trailing
parameters with the native descriptor's independent defaults, validates and
copies each value using its optional `CType` or exact native-only transport,
invokes the retained ILCPL implementation, and validates
the result (a void implementation must return an empty `lo6rs::memory::any`). A const
method always receives a read-only view, even when the original view was mutable;
this is shallow C++ constness, not transitive immutability. Expired receivers,
nonconst calls through read-only views, wrong native types, out-of-range values
and unavailable implementations throw. The callback is not invoked if argument
validation fails. Callback exceptions propagate and a failed return validation
cannot undo arbitrary side effects. This initial contract accepts value
parameters and value/void results only, not C++ lvalue-reference signatures.

For an optional override with a native default, the bridge can explicitly check
`CRuntimeDefinedClass::hasRuntimeImplementation(name)` and use a qualified base
call if absent. Dispatch does not silently fall back when a callback fails.
Neither the core nor a scripting engine can infer which native abstract methods
must be marked required; that is the native consumer's responsibility.

Bindings live with the append-only runtime descriptor until static teardown.
Callbacks should own needed native state or check a weak lifetime handle before
using an external engine/session. Do not persist callable pointers, script code
or engine handles in the graph: a trusted definition loader installs the
implementation again in a fresh process. The existing separate producer/consumer
layout tests now verify class-specific virtual behavior across Text, Binary and
Wire and ordinary unknown fallback if a definition is unavailable.

See [scripting](scripting.md#runtime-methods-with-an-optional-engine) for the
optional Duktape example. [Engine-neutral script class declarations](scripting.md#engine-neutral-script-class-declarations) now expose the same authoritative definition builder, with explicit host-selected native bridges, type factories and callable resolution. Duktape retained function handles and generated native dispatch are exercised; arbitrary function-value marshaling, hot replacement, concurrent calls and general reentrancy remain outstanding.

## Definitions versus instances

A serialized class name identifies a definition, not an executable class or a
complete description of its semantics. Named fields alone cannot determine a
semantic type, allowed range, default, virtual behavior or resource dependencies.
The application chooses how to locate **trusted definitions**. LO6RS does not
execute code, load a library, or interpret a filename supplied by a save file.

The following **exceptional, low-level** example illustrates explicitly supplied compiled storage, not the normal generated bridge workflow. It assumes a reflected native `CBehavior` base and a compiled
concrete `Bridge : Behavior` that contains an `int weight` member, accepts a
`const CClassInfo&` in its constructor, and overrides `GetClassInfo()` to return
that exact descriptor. See `tests/runtime_classes.cpp` for complete compilable
producer and consumer code, including a typed abstract base and placeholder.

```cpp
using namespace lo6rs;
using namespace lo6rs::serialization;

const CClassInfo& define_weighted_behavior() {
    auto info_ptr = std::make_unique<CClassInfo>(
        CName{"weightedBehavior", "Weighted Behavior"},
        &CBehavior::GetStaticClassInfo());
    info_ptr->addProperty(CName{"weight", "Weight"}, &CBridge::m_weight,
                       integer_type<int>(1, 9, 4));
    return register_runtime_class(std::move(info_ptr), [](const CClassInfo& cls) {
        return std::make_unique<CBridge>(cls);
    });
}

CSerializationOptions options;
options.policy().m_loadGraphClass = [](std::string_view name, const CFormat& codec) {
    if (name == (codec.m_bHumanReadable ? "Weighted Behavior" : "weightedBehavior"))
        define_weighted_behavior();
    // Decline any other name, without registering anything.
};
auto graph = read_graph_strict(input, format<CText>(), options);
```

### Registration contract

- Build a `CClassInfo` with a registered parent, dual unique names, and the
  desired reflected members/methods before publishing it.
- `register_runtime_class(std::unique_ptr<CClassInfo>, RuntimeClassFactory)`
  transfers ownership to the registry and returns a stable const reference.
  The factory is a `std::function<std::unique_ptr<CObject>(const CClassInfo&)>`.
  The class appears in the existing permanently resident class resource list,
  appended after its parent; previously issued indices do not move.
- A null descriptor/factory, absent or unregistered parent, or duplicate name
  in either naming domain is rejected. The factory must return a non-null
  object whose `GetClassInfo()` reports exactly the published descriptor.
- This is trusted host code: the bridge must actually implement its declared
  native base, supply the property storage and initialize that storage. Native
  typed references and property access still use C++ type checks. Descriptor
  defaults do not automatically initialize arbitrary compiled members.
- Publication seals the definition. Every descriptor builder operation,
  including `setFactory()` and `addProfile()`, rejects further mutation
  with `std::logic_error`, even through a retained mutable builder alias.
  `CClassInfo` is non-copyable and non-movable: moving a `unique_ptr` transfers
  ownership without changing the descriptor's address. Do not copy or assign
  the descriptor itself. This restriction does not apply to native instances.
  Registrations are append-only, single-threaded and have program
  lifetime (until static teardown). No unloading, replacement, or concurrent
  registration is supported. Factories must own any captures that are needed
  after the caller returns, and not depend on an already destroyed engine.
- Native bridge copy/assignment behavior is the host's responsibility; a bridge
  with multiple logical classes must not silently change its logical class on
  assignment. The separate runtime-defined bridge described in [authoritative runtime layouts](#authoritative-runtime-layouts) supplies
  independent slots and checked same-layout copying and assignment.

### Loading contract

1. The reader stages class names, identities and bodies according to the format (the declared object-body count applies to counted graph envelopes, not ordinary inline Text).
2. If `CSerializationPolicy::m_loadGraphClass` is set, it requests each distinct unresolved
   serialized name at most once per read. Already-known names do not invoke the
   callback. The callback receives the selected `CFormat`, allowing it to distinguish
   human-readable from programmatic names. It can register classes, including
   required parent classes, or decline. It must not assume the input is trusted.
3. The reader resolves the staged classes again and checks constructibility and
   `m_allowGraphClass` for known classes before constructing any graph instance.
   The callback is not called during writing. `m_allowGraphClass` authorizes
   instance construction, **not** execution of the definition-loading callback;
   the application must independently restrict what the callback will load.
4. Still-unresolved names follow the existing strict rejection or compatible
   placeholder-preservation policy. The latter still requires a format capable
   of preserving opaque values. A thrown loader exception propagates; it is not
   silently treated as a missing definition.
5. After construction, normal identity binding, typed property deserialization,
   validation, and graph rollback apply. Successful class registrations are not
   rolled back when a graph is rejected or corrupt. A later load can reuse them.

The existing inline `read_object` API still requires a destination instance.
Late-bound class definitions in a graph are not embedded in its serialized data.
Compatibility profiles still use the preselected `CSerializationKnowledge::m_profiles` mapping;
there is not yet a separate profile-selection protocol for a newly loaded class.

## Test-driven acceptance

`lo6rs_runtime_classes_tests` runs one producer process and one fresh consumer
process. The producer registers six distinct logical classes using a single
compiled bridge, writes six graph files (Text/Binary/Wire × sequential/address32
identities), and exits. The consumer asserts each definition is absent from both
reflection and class-list lookup before opening its file. It tests strict
rejection, an unresolved loader, Text placeholder fallback, successful on-demand
registration, class authorization, two instances of the same dynamic class,
strong/weak alias identity, native virtual calls, semantic validation, editing,
undo, native copy construction and byte-identical graph re-export. A separate
hand-authored Text fixture tests an absent root class, malformed count before
callback execution, loader exceptions and invalid property data. A second hand-authored graph exercises a later callback registering both a
missing parent and its derived class. Registration
checks cover duplicate names, missing parents/factories, parent-first class
ordering, stable indices, and invalid factory return values.

```sh
cmake -S . -B build/runtime -DCMAKE_BUILD_TYPE=Debug
cmake --build build/runtime --target lo6rs_runtime_classes_tests
ctest --test-dir build/runtime -R '^lo6rs_runtime_classes_tests$' --output-on-failure
```

## Agreed architecture (2026-11-27; partially implemented)

The revised [design specification](design-decisions-2026-11-25.md) supersedes
any suggestion that inferred and authoritatively defined objects are two modes
of one public class family. `CUnknownClass`/`CUnknownObject` (including typed
native placeholders) are recovery substitutes with provisional descriptors and
soft-error diagnostics. `CRuntimeDefinedClass`/`CRuntimeDefinedObject` are
normal, explicitly defined runtime classes, potentially supplied by JavaScript
or another trusted source. Publishing a runtime definition is opt-in; generated factories normally supply the native
bridge. The unknown-placeholder factory obligation for polymorphic
serialized targets remains independent. Both can share storage and metadata
mechanisms without merging their responsibilities. The recovery descriptors are now implemented as read-scoped evidence (graph, owning tree/forest, or direct object); the
separate authoritative runtime family now has an initial implementation.

The current registration API remains a useful first slice. It publishes
trusted descriptors and compiled bridge factories. The separate authoritative
family now provides ordinary reflected runtime property schemas as described in [authoritative runtime layouts](#authoritative-runtime-layouts).
[Runtime-owned values](runtime-values.md) and opt-in population promotion
with typed editing now supply the low-level storage foundation. The [consumer metadata provider](metadata-contract.md) now
validates native and late-registered authoritative classes. Class-wide native
parent narrowing is implemented for structural-scan-capable formats. The
[unknown recovery guide](unknown-recovery.md) describes shared `CUnknownClass`
and `CUnknownProperty` snapshots, missing-required-key diagnostics and ranked
population-based type suggestions and promotion; these are not full `CClassInfo` or `CProperty`
implementations.

### Format-independent recovery boundary

Class and property definitions describe logical identity and native semantics,
not the physical file syntax. A consumer format can provide names, numeric
keys or schema/context-derived identities, and may discover definitions and
references in a different order than the default graph envelope. The core
should collect class-qualified samples and typed reference constraints through
format-provided capabilities; it must not assume a textual value or a binary
length prefix. Inferred property promotion tests all present samples using
the relevant format's complete decoder and candidate equivalence proof,
retains untouched original bytes where supported, and keeps uninterpretable
values opaque. A lack of safe boundaries prevents recovery, not ordinary
known-schema use of that format. See [design §7](design-decisions-2026-11-25.md#7-serialization-compatibility-and-unknown-data)
for the normative distinctions and future acceptance tests. This is a design
requirement, not a new runtime API.

## Remaining runtime and recovery work

Ordinary promoted-property reflection, direct/embedded population aggregation,
consumer-supplied typed metadata capture and coordinated promotion are implemented.
The outstanding work is broader recovery in independently framed formats, richer
context-dependent construction/defaults, complete strict/permissive dependency
isolation, and more general callable lifetime/error contracts. The optional Duktape, Node and Lua adapters support retained named-function
snapshots, closure state and checked engine expiry; see the [scripting guide](scripting.md).
Runtime resource retention and independent engine-free/optional-engine ALife
acceptance are exercised; do not infer support for arbitrary external schemas,
engine reentrancy, class unloading or sandboxing. See the [roadmap](roadmap.md)
and [release plan](release-plan.md).
