# Source layout and subsystem boundaries

This guide explains where a contributor should start when changing LO6RS. Read
it before browsing implementation details; it describes the dependency
direction and the responsibility of each public header.

## Contents

- [Dependency direction](#dependency-direction)
- [Public headers](#public-headers)
- [Native format infrastructure](#native-format-infrastructure)
- [Stream components](#stream-components)
- [Composed Binary documents](#composed-binary-documents)
- [Native reflection](#native-reflection)
- [Reflected serialization](#reflected-serialization)
- [Graph and tree reconstruction](#graph-and-tree-reconstruction)
- [Lists and resource catalogs](#lists-and-resource-catalogs)
- [Native editing](#native-editing)
- [Engine-neutral scripting](#engine-neutral-scripting)
- [Optional adapters](#optional-adapters)
- [Tests and examples](#tests-and-examples)
- [Choosing a change location](#choosing-a-change-location)

## Dependency direction

The core is header-only. The usual direction is from foundational value and
allocation contracts toward reflection, codecs, and finally graph/tree,
catalog, editor, and scripting facilities:

```text
memory / metadata contract
          ↓
unknown definitions → formats → reflection → serialization
                                      ↓
                         graph / tree / catalogs / editor
                                      ↓
                                  scripting
```

This is a conceptual map, not a promise that every declaration follows one
linear include chain. In particular, unknown-data types are shared by format
and reflection code so recovery can preserve evidence without depending on a
specific application.

## Public headers

See the [current source cohesion inventory](source-cohesion-review-2026-12-08.md)
for the next review queue and the [earlier individual review](source-cohesion-review.md)
for historical dispositions. Length is a review heuristic, not a split mandate.

The authoritative header-to-responsibility map is maintained in
[`docs/index.md`](../index.md#public-header-map). Start there, then use the
narrow header rather than `lo6rs/lo6rs.hpp` when adding an independent consumer.
The umbrella header is intentionally a convenience include, not a subsystem
boundary.

Public headers contain both contracts and inline implementations because the
core must remain header-only. A long header is therefore not automatically a
single runtime responsibility: templates and mutually dependent inline
operations may need to remain together. Before splitting one, preserve
independent inclusion, include order, compile-time diagnostics, and the
installed-package consumer test.

## Native format infrastructure

`include/lo6rs/formats/` separates native format contracts, primitive I/O,
Text/Binary/Wire policies, retained evidence, collection and value codecs,
physical envelopes and registry dispatch. The [native format source map](../stream-formats.md#native-format-infrastructure)
identifies the owning header for each responsibility. `formats.hpp` remains
a convenience include. Neither native low-level codecs nor most composed
stream codecs need to select the document-wide `ConfiguredFormats` inventory.
The physical graph-table implementation is also independent of native object
construction; it is used by both the graph engine and the stream envelope.

## Stream components

The reusable encoding and framing components are organized by responsibility
under `include/lo6rs/stream/`. See the [component source map](../stream-formats.md#component-source-locations)
for individual headers. Graph record layout is a separate component family;
none of the component families requires the native graph reconstruction implementation.
`stream_components.hpp` is a convenience include for profiles that use several
families. Shared byte-budget stream buffers are in `detail/bounded_stream.hpp`.
The [ordered record layer](../record-layouts.md) separates reusable executable
value representations (`stream/record_values.hpp`) from typed ordered storage
bindings (`stream/record_layout.hpp`); both reuse these physical components.
`serialization/record_ownership.hpp` supplies conservative preflight for existing
owned subtrees; the shared-owning reflected bindings reuse native property
snapshots. `stream/recursive_record_values.hpp` supplies weak definition
references with prepared owning roots; these are separate from graph identity.
`serialization/binary_object_values.hpp` provides approved class-name selection
for unique staging and shared-owning tree bodies.
`stream/record_named_slots.hpp` composes ordered nullable slots, independent
name and payload codecs, and explicit name-duplicate policy. The paired
reflected binding is documented in [named record slots](../named-record-slots.md).
`serialization/record_layout.hpp` binds the same executable layout to reflected
value-only properties, explicit exact-class inline bodies and qualified direct
shared-owning fields, including the paired named-slot binding. It stages values
and publishes through the existing property snapshots. The public declaration
is grouped by task before staging and validation internals; out-of-class inline
implementations retain the header-only contract. Embedded vector bindings share
one semantic storage check irrespective of Text envelope choice, and direct and
supplemented primary reads share the exact-extent primitive. `record_binding.hpp`
checks the ordinary value binding eligibility: native and semantic storage
shapes must agree, recursively excluding object and resource references. The
explicit owning and inline APIs have separate eligibility checks.
`serialization/text_dynamic_extension.hpp` provides the native Text optional
suffix component, composed outside primary sequence or punctuation framing by
reflected layouts. `formats/text_names.hpp` supplies bare/quoted name tokens;
`serialization/text_class_name.hpp` is the exact-type optional envelope, and
`serialization/text_object.hpp` supplies bounded direct exact and factory
definition operations. These are separate from the primary class body.
`serialization/metadata_coverage.hpp` describes the dynamic-property and
retained-data mechanisms of a selected object body and shares the fixed-body
preservation guard with the legacy component descriptors.
`stream/record_blob.hpp` composes independently bounded generic byte buffers
with the existing index codecs, without adding image-specific semantics.
`stream/record_locals.hpp` holds typed dependency identities and private
per-record metadata storage, not a second physical codec family.
Explicit inline bodies are selected through `serialization/modes.hpp` (named
`registerClassLayout`, `registerClassDocument`, `registerOrdinaryClassMode` and
matching replacements; old overloads removed) and
share the enclosing structural layout's bounded operation. Opt-in native Text document traversal resolves
selected bodies through `serialization/text_body_dispatch.hpp`, with native
identity/class handling in the existing tree and graph traversals. The bounded
Binary/Wire embedded counterpart is `serialization/binary_inline_dispatch.hpp`.
`serialization/external_record_schema.hpp` verifies scoped external description
evidence and prepares an explicitly supplied body; `supplementary_metadata.hpp`
implements the independently bounded inventory for qualified exact native
structural paths. `serialization/asset_context.hpp` provides the outer asset
read transaction for an application-defined header and owning staging result.
See the [advanced workflow guide](../advanced-workflows.md) for their usage.

The historical image implementation belongs to the ALife application in
`examples/alife/model/image.hpp`; the former core image headers are removed.
Generic bulk storage remains in `byte_buffer.hpp`, and explicit descriptor
layout evidence is resolved by `binary/type_description.hpp`.

The actual reflected RGBA class lives in `color.hpp`, with default bodies built
from generic structural values and sequence framing. `geometry.hpp` retains
the legacy lightweight native geometry and array descriptors. Reflected points
are in `point.hpp`; reflected lines and rectangles compose them in
`reflected_geometry.hpp`, and reflected vertex lists in `polygon.hpp`.
`examples/support/lo6rs_example/legacy_geometry.hpp` (outside the installed
header tree) supplies example-specific historical field projections through
ordinary compatibility profiles and an indexed polygon view.
`reflection/type.hpp` defines the replacement guard composed by concrete
value collection descriptors; see [legacy geometry](../legacy-geometry.md). See [reflected geometry](../semantic-types.md#reflected-points-lines-and-rectangles) and the
[reflected color guide](../semantic-types.md#reflected-color-and-application-defined-representations).

## Composed Binary documents

The [Binary implementation map](../configured-binary.md#implementation-map)
locates profile compilation, semantic layouts, string and class dictionaries,
recovery, physical section transport, static reader knowledge and document
operations in `binary/`.
`configured_binary.hpp` is a convenience include. Class-name lookup and
serialization profiles are shared with graph/tree reconstruction, not owned
by graph traversal.

## Native reflection

The [reflection implementation map](../architecture.md#reflection-implementation-map)
locates semantic descriptors, native storage/codec dispatch, value families,
object lifetime, properties and invocation, class metadata, registration and
bridges in `reflection/`. `reflection.hpp` is the full convenience entry point.
`runtime_value.hpp` now owns the actual lifetime implementation instead of
importing the entire reflection system. Pure value descriptors and built-in
value extensions do not complete native class definitions or register classes;
the class metadata provider remains required when using class registration.
Value-only recovery evidence uses the configured codec registry and owned
storage, not native class publication. The class registry publishes stable,
non-copyable/non-movable definitions; all builder mutators require the
unpublished state. `tests/class_publication.cpp` exercises this through a
retained mutable alias to a published runtime definition. Default native and
runtime construction now validates the exact descriptor and runtime storage
through `CClassInfo::create()`; a misconfigured native descriptor cannot
return a different class.

`fallback_value.hpp` owns the canonical four-alternative recovered-value
holder. It preserves native boxes for compound/custom values, retains the
original descriptor, and leaves raw wire evidence to the serialization layer.

## Reflected serialization

The [reflected serialization implementation map](../serialization.md#reflected-serialization-implementation-map)
locates profile selection, object reading/writing, native inline objects,
dynamic fields, opaque edits, candidate proofs, metadata and population-wide
recovery in `serialization/`. The umbrella `serialization.hpp` is still the
common entry point. Binary class-schema construction uses the narrower
`serialization/field_selection.hpp` rather than depending on reconstruction.
Named application modes are implemented by `serialization/modes.hpp`; it owns
the registry, not a physical grammar. The native subobject cast hook and
public [casting operations](../native-object-casts.md) live in the lightweight
`reflection/object_base.hpp`; ordinary declaration macros implement the query.
The virtual selection hook is declared
in the lightweight `reflection/object_base.hpp`, and the direct-object entry
points are defined alongside the registry. `configured_stream.hpp` owns the
common compiled document facade; `stream/document.hpp` owns the prepared
Text/Wire configuration, operation session and execution. The old include
continues to expose both interfaces and the composed Binary types. See the
[named-mode guide](../named-serialization.md) for the public selection contract.
The population builder owns its privileged traversal of final native storage;
metadata validation and value-only inference do not need that access.
The builder now exposes named internal stages for population collection,
metadata attachment, proof and publication. `detail/property_snapshot.hpp`
shares actual native property capture/restoration between document transactions
and value capture in the editor; each owner retains its own rollback order and
failure policy.

## Graph and tree reconstruction

The [graph and tree implementation map](../serialization.md#graph-and-tree-implementation-map)
locates graph ownership, physical records, class discovery, graph export,
transactional reconstruction, and single-root/forest operations under
`graph/` and `tree/`. The two public umbrellas are independent. Both use
shared write encounter tracking (`detail/object_traversal.hpp`), structural
recovery traversal, native-base constraints and the same independent-context
guard. Native pointer and embedded codecs report relationships through the
read/write services in `formats/context.hpp`; representation-specific code
selects framing and construction scheduling. `reflection/reference_codecs.hpp`
assigns borrowed, strong and weak handles without topology-specific branches.
`detail/object_construction.hpp` owns common parameter-factory validation and
placeholder construction with opaque identity evidence. Invalid null or
incompatible recovery factories fail before dereference or publication.

`tree/read_session.hpp` owns the scoped tree reader, including limits,
class-wide base constraints and retained recovery instances. Its Context
callbacks borrow the session, so copies of Context must not outlive it.
`graph/read.hpp` is the public entry and validated-plan dispatch boundary.
`graph/read_session.hpp` owns the single-use `CGraphReadSession`: its private
Context, record directory, logical identity index, unpublished population,
unknown-base constraints and native rollback snapshots. Its callbacks capture
that session rather than a collection of unrelated local variables. Its
`read()` path makes the order explicit: acquire records, index identities,
install inline services, authorize all known classes, construct and bind them,
install relationship services, populate streamed or staged bodies, and finish
recovery before returning the owning graph. Existing Context bindings remain
available to custom hooks and opaque recovery. Tree reconstruction
does not import graph ownership. Physical record acquisition and validation
use only format contracts, not native reflection.

When extending reconstruction, distinguish topology (repeat policy), physical
representation (IDs and framing), lifetime (who owns the population) and
recovery (when class constraints must be discovered). Do not create a separate
pointer implementation merely because an object's first encounter is weak or
borrowed. See the user guide's [lifetime contract](../serialization.md#object-lifetime-after-reconstruction)
and [read-side service](../serialization.md#shared-read-side-relationships).
The [reconstruction policy study](reconstruction-policy-study.md) documents
why a streaming graph reader must be an explicit capability, and demonstrates
ID-bearing trees without changing the topology rules.

### Context lifetimes and graph representation selection

`formats/options.hpp` holds reusable caller inputs (`CSerializationOptions`),
organized into limits, policy, semantic knowledge, external identity bindings
and explicit extension/identity options. `formats/context.hpp` constructs a
codec-facing `CContext` from these values, with private active execution
state. Internal traversal and physical service access is confined to
`detail::context_execution`, not ordinary application configuration. Active
asset, supplementary and structural tree scopes remain private and controlled
by their owning operations. Independent nested contexts construct new state
from selected semantic options instead of clearing a list of parent members.
`detail/reconstruction_context.hpp` creates a private read copy for population
finalization; `atField`, `nested` and `sequenceElement` scope location/depth.
Named predicates distinguish external bindings, traversal services, borrowed
physical representation services, and the request for recovery. In particular,
opaque read provenance uses `hasReadIdentityContext()`, not the broader
independent-document guard. A write-side binding alone does not mark opaque
read evidence as graph-dependent.

`graph/options.hpp` resolves a `CGraphOperationPlan` exactly once before graph
envelope I/O or class construction. Configured Binary resolves it before
reading the outer transport and passes the same plan to `read_graph_with_plan`;
no component mode is queried again after section parsing. The plan owns only a
resolved enum and the identity encoding; it borrows no native objects or engine
state. Session construction (including custom section-state creation) can still
precede this validation; the guarantee concerns transport I/O and reflected
native reconstruction. Selection and budget
rules are:

| Envelope | Selector | Read bodies | Explicit table-ID staging budget |
|---|---|---|---|
| Inline definitions | `CFormat::m_pInlineGraph` | Staged | Separate inline-header budget, not table-ID budget |
| Positional table | Ordinary count-bearing grammar | Streamed | Existing positional encoding |
| Format records | Paired `graphEnvelopeRead/graphEnvelopeWrite` | Staged | Yes |
| Component records | `m_pStreamGraphEnvelope`, staged mode | Staged | Yes |
| Component streamed | `m_pStreamGraphEnvelope`, streamed mode | Streamed | Existing streamed encoding |

A compiled envelope component conflicts with an inline or format-defined
record envelope; reject it rather than silently choose a winner. A count-free
grammar without a compatible envelope is rejected. A format-defined identity
allocator selects `FORMAT_DEFINED`; selecting it without an allocator is
invalid. The plan does not choose pointer ownership, change class preflight,
or remove the existing staged reader's forward-reference support. Record
acquisition and staged byte validation stay in `graph/records.hpp`; physical
serialization remains in the original hooks and components. This is a narrow
normalization of the existing graph execution path, not a new general-purpose
format hierarchy.

The compiled stream and Binary format classes each have a private, non-movable
`COperation` that owns the physical session and its borrowing `CContext` copy.
The copy is destroyed before its services. Binary inspection intentionally
uses a separate unbound context because it does not reconstruct native objects.
Native `CGraphReadSession` owns its traversal state; the tree reader already has
its own scoped session. Context maps remain value members for consumers and
nested copies: do not replace them by shared mutable maps merely to reduce
allocations. No allocation improvement is claimed. Continue the bounded
[completion plan](understandability-completion.md) without redesigning CType. See the [Context user contract](../serialization.md#context-options-document-services-and-location)
and the [checkpoint 18 review](design-review-checkpoint-18.md) for the remaining
format, recovery and ownership decisions.

## Lists and resource catalogs

[Common list contract](../../include/lo6rs/lists/virtual_list.hpp), [positional storage](../../include/lo6rs/lists/positional_list.hpp) and [positional descriptors](../../include/lo6rs/lists/positional_type.hpp) separate list access, storage and native array/vector codec reuse. The [collection guide](../collections.md) describes their different index and editing capabilities.

The separate [map interface](../../include/lo6rs/maps/virtual_map.hpp),
[ordered storage](../../include/lo6rs/maps/map.hpp) and
[map descriptor](../../include/lo6rs/maps/map_type.hpp) reuse the existing
native associative semantics and codecs. See [native LO6RS maps](../collections.md#native-lo6rs-maps).

The [catalog implementation map](../catalogs.md#implementation-map) locates
ordinary lists and registry views in `lists/`, and retaining resources in
`resources/`. The abstract list contract, dependency policies, positional and
retaining index values, and checked operation scopes are independent of native
class registration. The concrete resource list coordinates the name directory,
entry lifetime and collector; the directory owns canonical tombstones and live
aliases, and the sparse collector computes reachability without constructing or
destroying payloads. Non-reflected payloads do not need a metadata provider.
The original umbrellas still expose the built-in registry views.

## Native editing

The [editor implementation map](../editor-scripting.md#editor-implementation-map)
locates UI contracts, overrides, session operations, transactional history,
collection paths, command parsing and the stream backend. `editor.hpp` is the
convenience entry point. A backend interface can be included without native
reflection; a typed session does not import the command UI. Session
implementation headers in `editor/detail/` are not standalone public APIs.
`editor/detail/change.hpp` encapsulates the reflected change target and
transactional value application. `history.hpp` manages grouping, rollback
and optional retained snapshots, not target-specific reflection or UI state.
`HistoryRetention::discard` avoids retaining successful edits while still
using the same temporary rollback machinery.

## Engine-neutral scripting

The [scripting implementation map](../scripting.md#engine-neutral-implementation-map)
locates the independent value vocabulary and Session. The latter coordinates
borrowed object bindings, semantic conversions and reflected operations;
structural conversion and the numeric type inventory are separate internal
components. The value header and numeric helper compile without native class
publication or a selected format inventory. There is no SDK requirement.
`CSession` owns its registries; copying it does not leave conversions bound to
the original session's object table. Adapters borrow or own a Session without
transferring native object ownership. `script_class_declarations.hpp`
interprets positional protocol records in one place and separately assembles
properties and methods before publication.

## Optional adapters

`src/` contains translation units for adapters that need an external SDK:
Duktape, Lua, Node/V8, Qt, ncurses, and ImGui. Their declarations live under
`include/lo6rs/`. Scripting and PhysicsFS SDKs are discovered automatically in
standalone development builds; normal embedded consumers opt in. Do not introduce an adapter dependency into
the core headers; update the corresponding CMake discovery and optional test
when changing one.

### JavaScript adapters

Duktape and Node/V8 share the wrapper script in `src/script_bootstrap.hpp`
and the native side of that protocol in `src/script/javascript_bridge.hpp`.
The private `CJavaScriptBridge` owns or borrows a `CSession`, assigns list wrapper
IDs, validates names and numeric tokens, and dispatches
reflected operations with common arity checks. It receives SDK-specific argument
readers and returns either a `CValue` or a `CDescription`; no JavaScript engine
handle crosses the shared bridge. `src/script/host_callables.hpp` owns the
append-only registration and lazy argument decoding/invocation contract for
all three adapters. Registered callables are invoked in place; references
remain valid across insertions. The host must not destroy an adapter from
inside a callback.

- `src/duktape.cpp`: heap/adapter lifetime, callbacks, stack-based value encoding
  and decoding, and retained script roots. `src/script/duktape_api.hpp` isolates
  the optional Debian ABI declarations, provider-backed heap callbacks and
  protected-call/stack primitives.
- `src/node.cpp`: realm ownership, Node callback publication/finalization,
  handle-based value conversion and retained script roots.
  `src/script/node_api.hpp` owns Node-API error conversion, handle scopes and
  reference RAII.
- `src/lua.cpp`: Lua userdata marshaling, dispatch and retained roots.
  `src/script/lua_api.hpp` owns Lua stack/protected-call and raw-global
  primitives; `lua_bootstrap.hpp` contains the Lua wrapper script. The
  language-neutral `CSession` remains the common semantic interface; the
  JavaScript wire protocol is not imposed on Lua.

The bridge is source-private, not part of the installed core API. Use
`lo6rs_javascript_bridge_tests` for the SDK-free contract and both
`lo6rs_duktape_tests` and `lo6rs_node_tests` for real-engine conformance when
available. Keep SDK-specific stack/error and lifetime mechanics in their
respective adapters; avoid assuming their underlying error semantics match.

## Tests and examples

`tests/` is organized primarily by behavior: serialization and recovery,
catalogs, graph/tree reconstruction, editor behavior, memory contracts, and
consumer/build contracts. `tests/contracts/` contains compact contract suites;
`tests/documentation/examples.cmake` extracts executable examples directly
from Markdown guides into the build tree and registers their tests.

The five larger suites use separate behavior-focused implementation files in
`tests/configured_binary/`, `tests/stream_components/`, `tests/merge_text/`,
`tests/sectioned_graph/`, and `tests/javascript_conformance/`. Their original
runners and CTest names remain; each shared reflected fixture defines metadata
once, and both JavaScript engines use the same case inventory. Consult the
[multi-file suite map](../testing.md#multi-file-behavioral-suites) to locate a
specific contract or add a case.

`examples/` shows integrated use, while `examples/alife/` is an acceptance application rather
than a core implementation subsystem. See the [ALife developer source map](../../examples/alife/DEVELOPMENT.md)
for the persistent model, class registration, level operations, document I/O,
terminal presentation, native simulation, runtime hosts and document policy,
scenario factories, and command-invoked acceptance tests. The application
entry point now coordinates these components; none of its C++ files exceeds
500 physical lines.
The model and simulation contracts link their respective components independently
of the application entry point; the native kernel does not import the runtime
engine hosts, document I/O or terminal UI.

## Choosing a change location

1. Update the narrow public header that owns the contract.
2. Add a focused behavior or compile-contract test next to related tests.
3. Update the guide that explains the workflow, and add a Doxygen comment when
   the declaration has a non-obvious contract.
4. Run the affected test, `make format`, and then the complete suite before
   committing.

Files over the preferred 200-line target require individual review, not automatic
fragmentation. The normal upper-size limit is now met throughout the C/C++ tree. Find coherent dependency boundaries, move reusable
mechanisms to their owning components, and verify the resulting headers
independently. The [individual cohesion review](source-cohesion-review.md)
records the disposition of every source above 200 lines. See the
[continuation ledger](understandability-progress.md).

### Packed record composition (R20–R25)

`stream/bounded_bits.hpp` is independent of reflection/format registration;
`stream/bit_record_values.hpp` adapts it and existing byte values to one
shared cursor, with native member/dependency and frozen variant bindings.
`serialization/record_layout.hpp::bitFields` binds the group through the
ordinary private record storage. `stream/record_stream.hpp` stages independent
byte-ended records until physical EOF. The [consumer-local lazy session test](../../tests/lazy_bit_references.cpp)
uses public options only; it is not a second installed dictionary framework.
See [packed records](../packed-records.md).
