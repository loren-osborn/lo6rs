# Late-bound reflected classes (experimental)

This is the first native C++ slice of the runtime-class roadmap. A class may be
absent from the permanent class catalog when a graph is opened and be registered
by the application before its instances are constructed. No JavaScript engine
is involved. The persisted graph envelope and existing codecs are unchanged.

## Definitions versus instances

A serialized class name identifies a definition, not an executable class or a
complete description of its semantics. Named fields alone cannot determine a
semantic type, allowed range, default, virtual behavior or resource dependencies.
The application chooses how to locate **trusted definitions**. LO6RS does not
execute code, load a library, or interpret a filename supplied by a save file.

The example below assumes a reflected native `Behavior` base and a compiled
concrete `Bridge : Behavior` that contains an `int weight` member, accepts a
`const CClassInfo&` in its constructor, and overrides `class_info()` to return
that exact descriptor. See `tests/runtime_classes.cpp` for complete compilable
producer and consumer code, including a typed abstract base and placeholder.

```cpp
using namespace lo6rs;
using namespace lo6rs::serialization;

const CClassInfo& define_weighted_behavior() {
    auto info = std::make_unique<CClassInfo>(
        Name{"weightedBehavior", "Weighted Behavior"},
        &Behavior::static_class_info());
    info->add_property(Name{"weight", "Weight"}, &Bridge::weight,
                       integer_type<int>(1, 9, 4));
    return register_runtime_class(std::move(info), [](const CClassInfo& cls) {
        return std::make_unique<Bridge>(cls);
    });
}

Context options;
options.load_graph_class = [](std::string_view name, const Format& codec) {
    if (name == (codec.human_readable ? "Weighted Behavior" : "weightedBehavior"))
        define_weighted_behavior();
    // Decline any other name, without registering anything.
};
auto graph = read_graph(input, format<Text>(), options);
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
  object whose `class_info()` reports exactly the published descriptor.
- This is trusted host code: the bridge must actually implement its declared
  native base, supply the property storage and initialize that storage. Native
  typed references and property access still use C++ type checks. Descriptor
  defaults do not automatically initialize arbitrary compiled members.
- Once published, do not mutate the descriptor through a retained builder
  pointer. Registrations are append-only, single-threaded and have program
  lifetime (until static teardown). No unloading, replacement, or concurrent
  registration is supported. Factories must own any captures that are needed
  after the caller returns, and not depend on an already destroyed engine.
- Native bridge copy/assignment behavior is the host's responsibility; a bridge
  with multiple logical classes must not silently change its logical class on
  assignment. Runtime-owned typed slots and generic copying are future work.

### Loading contract

1. The reader parses class names, identities and the declared object-body count.
2. If `Context::load_graph_class` is set, it requests each distinct unresolved
   serialized name at most once per read. Already-known names do not invoke the
   callback. The callback receives the selected `Format`, allowing it to distinguish
   human-readable from programmatic names. It can register classes, including
   required parent classes, or decline. It must not assume the input is trusted.
3. The reader resolves the class table again and checks constructibility and
   `allow_graph_class` for known classes before constructing any graph instance.
   The callback is not called during writing. `allow_graph_class` authorizes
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
Compatibility profiles still use the preselected `Context::profiles` mapping;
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
or another trusted source. A runtime-defined bridge is opt-in for a native
base; the existing unknown-placeholder factory obligation for polymorphic
serialized targets remains independent. Both can share storage and metadata
mechanisms without merging their responsibilities. The recovery descriptors are now implemented as graph-scoped evidence; the
separate authoritative runtime family remains a design requirement.

The current registration API remains a useful first slice. It publishes
trusted descriptors and compiled bridge factories, but it does not yet provide
the separate runtime family, arbitrary typed slots or promoted
property schemas. The [consumer metadata provider](metadata-contract.md) now
validates native and late-registered authoritative classes. Class-wide native
parent narrowing is implemented for structural-scan-capable formats. The
[unknown recovery guide](unknown-recovery.md) describes shared `CUnknownClass`
and `CUnknownProperty` snapshots, missing-required-key diagnostics and ranked
population-based type suggestions; these are not full `CClassInfo` or `CProperty`
implementations.

### Format-independent recovery boundary

Class and property definitions describe logical identity and native semantics,
not the physical file syntax. A consumer format can provide names, numeric
keys or schema/context-derived identities, and may discover definitions and
references in a different order than the default graph envelope. The core
should collect class-qualified samples and typed reference constraints through
format-provided capabilities; it must not assume a textual value or a binary
length prefix. Inferred property promotion tests all present samples using
the relevant format's decoder (or its supplied lossless interpretation),
retains untouched original bytes where supported, and keeps uninterpretable
values opaque. A lack of safe boundaries prevents recovery, not ordinary
known-schema use of that format. See [design §7](design-decisions-2026-11-25.md#7-serialization-compatibility-and-unknown-data)
for the normative distinctions and future acceptance tests. This is a design
requirement, not a new runtime API.

## Next slices

1. Extend the existing recovery snapshots to ordinary reflection, typed metadata
   capture and direct/embedded inline objects where meaningful (design §7, §15).
   Missing consumer-required keys are already reported without losing recoverable
   graph data.
2. Implement coordinated promotion of candidate-matched unknown values. Shared
   class-qualified graph property definitions, candidate selection, missing-field
   counts and text/framed binary replay have initial acceptance tests. Preserve
   original representations across typed edits and undo/redo and keep inferred
   definitions out of the authoritative registry (design §7).
3. Define shared typed runtime-owned property slots independently of compiled
   member offsets; test semantic initialization, alignment, addressing,
   validation, retention, copying, assignment and destruction. Reuse the
   independent-process test with two different explicit schemas sharing one
   native bridge, no native members for their additional fields, and test
   editing, rollback and persistence (design §9).
4. Connect trusted script class definitions and explicitly extensible native
   virtual methods to the authoritative runtime family. Missing definitions
   follow the ordinary unknown-class recovery path. Script function ownership,
   reentrancy, unloading and sandboxing still need explicit contracts.

See the [roadmap](roadmap.md) for implementation sequencing and the
[acceptance obligations](design-decisions-2026-11-25.md#acceptance-obligations-for-the-revised-design)
for the red-test inventory. These stages can overlap where the shared slot
implementation is needed for property promotion.
