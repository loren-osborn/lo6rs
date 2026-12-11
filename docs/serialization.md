# Serialization and backward compatibility

Start with [choosing a persistence strategy](persistence-guide.md) if you are
not sure which API to use. For application-specified record layouts without an
implicit document envelope, see [ordered positional record layouts](record-layouts.md).
`CStreamRecordLayout` binds native storage and `CReflectedRecordLayout` binds
explicit reflected properties, including supported inline and shared-owning
shapes. These opt-in structural plans are not automatic general graph formats.

> **Current API guide.** See [status](status.md) for limitations and [development direction](roadmap.md) for future requirements.

> **Intentional incompatible revision:** `CText` now selects the count-free, indented grammar formerly called `MergeText`. The latter is a source alias, not a separately configured format. Configure `CLegacyText` (`legacy-text`) explicitly to load the old counted grammar; there is no automatic detection. Binary/Wire retain counted graph envelopes and semantic named enumeration encoding. See [merge-friendly serialization](text-format-revision.md) for migration and verification status.

This guide explains how to serialize native objects, select format and class
profiles, reconstruct trees and graphs, retain unknown data, and implement
custom formats and value codecs. Start with the default profiles for ordinary
I/O, or the extension sections when implementing a consumer codec. For the
physical format implementation map, see [native format infrastructure](stream-formats.md#native-format-infrastructure).

## Reading paths

- **Save or load ordinary objects:** choose a document operation below, then
  read [the default profiles](#configured-default-document-profiles) and
  [object lifetime](#object-lifetime-after-reconstruction).
- **Read an older or partly unknown schema:** start with
  [compatibility profiles](#compatibility-profiles) and the separate
  [recovery guide](unknown-recovery.md). Strict loading is the normal path.
- **Implement a format:** begin with [advanced programming workflows](advanced-workflows.md),
  then [stream composition](stream-formats.md) or [adding a format](#adding-a-format)
  and the relevant structural hooks.
  The [implementation maps](#reflected-serialization-implementation-map)
  identify where the native traversal and format contracts meet.

## Contents

- [Choose a document operation](#choose-a-document-operation)
- [Named modes and class policy](named-serialization.md)
- [Context options, document services and location](#context-options-document-services-and-location)
- [Configured default document profiles](#configured-default-document-profiles) and [Binary candidate](#configurable-binary-document-candidate)
- [Self-describing trees and inline graphs](#self-describing-tree-and-inline-graph-apis)
  - [Definition order and identity presence](#definition-order-and-identity-presence)
- [Usage and format contract](#usage-and-format-contract)
- [Automatic graph serialization](#automatic-graph-serialization) and [object lifetime](#object-lifetime-after-reconstruction), [class loading](#on-demand-class-definitions) and [identity modes](#optional-32-bit-object-identities)
- [Unknown fields and classes](#unknown-fields-and-classes) and [compatibility profiles](#compatibility-profiles)
- [Adding a value type](#adding-a-value-type) and [adding a format](#adding-a-format)
- [Context-dependent sequence prefixes](#context-dependent-collection-item-prefixes), [counts](#context-dependent-collection-opening-and-count-labels) and [tree class headers](#contextual-and-implied-tree-class-headers)
- [Parameterized construction](#parameterized-tree-construction), [body framing](#specialized-tree-body-framing) and [staged graph envelopes](#independent-staged-graph-envelopes)
- [Limits and authorization](#symmetric-field-limits-and-unknown-class-authorization)
- [Bulk bytes and images](#bulk-bytes-and-images), [geometry and C strings](#geometry-and-c-string-values), [dynamic properties](#intentional-dynamic-property-sections)
- [Explicit loading entry points](#explicit-loading-entry-points)
- [Reflected serialization implementation map](#reflected-serialization-implementation-map)
- [Graph and tree implementation map](#graph-and-tree-implementation-map): [write traversal](#shared-write-traversal), [read relationships](#shared-read-side-relationships)

## Choose a document operation

First choose what the reader must reconstruct. The format is a separate choice.

| Operation | Use it when | Ownership after a successful read |
|---|---|---|
| `write_object` / `read_object_strict` | You already have the destination instance; the stream contains reflected fields. | The caller owns the instance. |
| `write_tree` / `read_tree_strict` | The document describes a root and an owning hierarchy, with no aliases or cycles. | The returned shared pointer owns the root and its owning descendants. |
| `write_graph` / `read_graph_strict` | Multiple fields can point to one object, or the graph can contain cycles. | Keep the returned `CObjectGraph` alive for the reconstructed population, especially raw and weak-only targets. |
| Bounded object or tree section | Several records or differently formatted payloads share an enclosing stream. | The supplied destination or returned owning roots retain their values; a section read is bounded by its declared length. |

Use the strict entry points for normal loading. Choose permissive recovery
explicitly only when the application intends to inspect or edit unresolved
classes or opaque fields, and when the format supports it. Ordinary native
reads should not silently fall back to a different format or class. See
[unknown recovery](unknown-recovery.md#explicit-loading-apis).

For format selection, use these names deliberately:

| API | Representation |
|---|---|
| `CObject::serialize` / `deserialize` with a named mode | Application-owned mode registry, exact-class overrides and virtual root/direct-object plan selection; see [named modes](named-serialization.md). |
| `format<CText>()` | Native readable, count-free tree grammar; graph definitions include IDs. |
| `format<CBinary>()` | Existing packed native Binary representation. |
| `format<CWire>()` | Existing compact native Wire representation, not a synchronization protocol. |
| `default_stream_text()` / `default_stream_binary()` / `default_stream_wire()` | Compiled document profiles; notably the Binary profile has string and schema dictionaries and independent field framing. |
| `format<CLegacyText>()` | Explicit migration path for the previous counted grammar. |

These are not authenticated external formats. No automatic detection of a
historical grammar is implied. For an executable introduction use the
[Quick Start](quickstart.md#start-with-a-native-object); for composed profiles
use the [stream format example](stream-formats.md#default-document-profiles).

## Context options, document services and location

For a reusable compatibility environment that outlives an individual document,
attach `CAssetContext` to the operation's `CContext`. See
[Asset contexts and compatibility environments](asset-contexts.md) for the
three modes, contextual profiles/classes, transactional transitions, learned
supplemental storage and frozen snapshots. Existing unattached options remain
supported.

An ordinary caller creates a `CContext`, selects the required profiles and
limits, and passes it to a read or write operation. A format extension may
inspect the current reflected field or supply a physical encoding service.
These are different responsibilities, even though the compatibility API
exposes them on one aggregate.

| Responsibility | Typical members | Lifetime |
|---|---|---|
| Caller options | `m_maxString`, `m_maxCollection`, `m_maxGraphBytes`, `m_profiles`, `m_unknownFields`, `m_unknownClasses`, `m_objectIdentity`, authorization/definition hooks | Configured before a call; copied into document-local contexts. |
| External identity bindings | `m_objectIds`, `m_objects`, `m_constObjects`, `bind()` | Borrow live objects for direct-object operations; copied by value. |
| Internal traversal | `m_discoverObject`, `m_resolveObject`, object-edge callbacks, opaque-reference callbacks, `m_bDeferUnknownPopulation` | Installed for an active graph/tree or population transaction; callbacks borrow operation-local owners. |
| Physical representation | `m_pBinaryDocument`, `m_pStreamValues`, `m_pStreamCollections`, `m_pStreamGraphEnvelope`, `m_pStreamTextSyntax` | Borrow synchronous compiled-format services; do not start another compiled-format session with these installed. |
| Current location | `m_field`, remaining `m_maxDepth` | Scoped to the current recursive value. |
| Consumer state | `format_state` | `lo6rs::memory::any` is copied normally; use a shared handle only when deliberate shared state is required. |

`CContext::atField(location)` copies the current context and replaces only its
field location; it does not consume structural depth. `nested()` copies and
consumes one depth level, and `sequenceElement()` additionally increments
`field.m_sequenceDepth`. A format can use these operations when writing a
recursive value codec. Exhausted depth throws `serialization::CError`.
Ordinary native codecs avoid per-field copies unless contextual format hooks
require them; existing nested copies may still copy identity maps. No
copy-on-write or implicit shared-mutable semantics are introduced.

Document entry points do not install traversal callbacks into the supplied
caller context. Starting an independent graph, tree or forest with external
identity bindings or active traversal callbacks is rejected before I/O.
Independent compiled stream and Binary operations also reject borrowed
representation services from another active operation. A configured Binary graph
read validates its graph envelope/identity plan before consuming the outer
transport. An unsupported custom-identity request or invalid envelope body
mode does not consume the next document. Malformed document bytes or an error
in application callbacks may still fail after reading has begun. A nested reflected
object body may legitimately use those services as part of the **same**
operation. Do not retain a borrowed callback, format service, field name view,
or active Context beyond the synchronous invocation. See the
[developer context boundaries](development/source-layout.md#context-lifetimes-and-graph-representation-selection).

## Configured default document profiles

Use `default_stream_text()`, `default_stream_binary()` and `default_stream_wire()`
from `<lo6rs/configured_stream.hpp>` for a common tree/graph API. These are
compiled from public `CDocumentConfiguration` factories. For profile composition,
Text syntax, graph envelopes and recovery limitations see [stream formats](stream-formats.md). The default framed
dictionary Binary profile also supports opaque known-class direct-object, tree,
forest and graph recovery with retained dictionary mappings; see [Binary recovery](configured-binary.md#recovery-contract-and-remaining-work).

## Configurable Binary document candidate

The [`CCompiledBinaryFormat`](configured-binary.md) composes string,
class-schema and object sections, representation strategies and schema
providers using the ordinary reflected Binary codecs. `default_binary_format()`
selects the dictionary-based default document profile. The existing
`format<CBinary>()` remains the separate packed representation; qualification
of the dictionary profile does not silently change the packed codec.
See [stream format composition](stream-formats.md) for reusable boundary
contracts, framing adapters and counted/count-free property collections.

## Self-describing tree and inline graph APIs

With the default format configuration, use `write_tree(stream, root, format<CText>())` and `read_tree_strict(stream, format<CText>())` for heterogeneous owning trees. These also work with Binary and Wire. The class registry and optional trusted definition loader resolve the actual object class. Repeated identities and cycles are rejected by the tree topology. The existing root-owned tree API additionally rejects non-null raw and weak references: it has no independent owner for such children. See [object lifetime after reconstruction](#object-lifetime-after-reconstruction). Explicit recovery of unknown owning tree classes is available for ordinary named-field formats; see below.

`write_graph` and `read_graph` with `CText` emit and reconstruct first-encounter inline class/hex-ID definitions and typed references. The same `CObjectGraph` and class inference machinery is used. Tree documents are the merge target. Normal root-only graph writes derive new tokens using the selected encoding, with no retained read-time history. The owning graph overload explicitly re-exports the original identity context for opaque references. Exact whole-file whitespace is not promised. See `tests/merge_text/`, `tests/merge_graph.cpp` and ALife for examples. The `CFormat` contract adds optional count-free sequence iteration, class headers and inline graph framing; a consumer need not implement these capabilities to support ordinary counted object I/O.

### Definition order and identity presence

Topology describes whether the same native object may occur more than once,
not whether its definition contains an ID. The default tree formats do not
write object identities. A custom tree header may write an explicit ID for
each definition while still rejecting repeated native objects. For example,
`tests/identified_tree.cpp` demonstrates a Binary-derived format that writes
and validates sequential definition IDs, including across forest roots, using
contextual class-header hooks and a fresh shared `CContext::m_formatState`
counter per document. Arbitrary tree identity allocation is not yet a common
format component. This is a synthetic example, not an authenticated historical
format.

The normal inline Text graph writer emits the definition on first encounter;
later encounters emit references. The current Text reader is more permissive
about ordering: it first discovers definitions and checks the class/identity
directory, so it can accept forward references even in strict mode. A strict
read means that unknown classes/fields are rejected, not that the reader
constructs objects immediately at the first header. Ordinary strict trees
already reconstruct on encounter. A direct graph reader with no forward
references would be a distinct construction strategy, with different class
preflight guarantees. See the [developer policy study](development/reconstruction-policy-study.md)
for the design and evidence. Existing formats and reader behavior are unchanged.

### Recovering unresolved tree classes

Strict class resolution is the default. For a capable named-field tree format
such as Text, `read_tree_permissive<Bases...>` permits
reconstructing an unresolved root or owning child with the registered native
placeholder factory for the expected base. The same `CGenericData` as in graph
recovery retains the serialized class name, original format, known native
properties, opaque unknown fields and field order. Missing base properties
retain their defaults; unknown fields are preserved even when the ordinary
unknown-field policy is strict. Known but denied or incompatible classes never
fall back to a placeholder. A class loader is tried before recovery; with an
allowlist, explicitly authorize the missing name and inferred native base via
`m_allowUnknownGraphClass`. Use recovery objects only for inspection/editing and
re-export, not as authoritative runtime objects.

```cpp
CContext recovery;
recovery.m_unknownClasses = UnknownClassPolicy::PRESERVE;
// Optional trusted native-base hint for all occurrences of a missing class:
recovery.m_unknownBaseFor = [](std::string_view name) -> const CClassInfo* {
    return name == "Future type" ? &CNativeBase::staticClassInfo() : nullptr;
};
auto recovered_ptr = read_tree_permissive<CNativeBase>(input, format<CText>(), recovery);
write_tree(output, *recovered_ptr, format<CText>(), recovery);
```

For Text and ordinary named-field formats opting into `GENERIC_REFERENCE_SCAN`,
the reader performs a bounded structural discovery pass before constructing any
tree objects. It captures one root (or all roots of a bounded section) without
seeking or reading past its framing, then examines only declared structural
properties. Constraints from all occurrences of an unresolved class name are
combined monotonically; newly exposed inherited fields are scanned until the
most specific compatible base stabilizes. Incompatible sibling constraints or
conflicting explicit `m_unknownBaseFor` hints fail before construction. The
root's expected native class and optional `m_pUnknownRootBase` are constraints;
`m_unknownBaseFor` is an explicit base selection. Authorization and normal
native factory/field validation still occur during replay. Trusted class loaders
are tried before fallback; the scanner does not invoke native setters or
constructors. Generic capture uses the document byte, depth and opaque-node
limits, including while scanning otherwise known fields. It retains bounded
root bytes until replay. For named formats without this scan contract (including
contextual class headers/counts/item prefixes), fallback is still single-pass:
provide a trusted base hint if later occurrences require a narrower base.

After a successful tree/section read, the same population finalizer as graph
recovery attaches shared `CUnknownClass` and `CUnknownPropertySet` evidence to
the retained instances, including missing required metadata diagnostics. It
also collects physically embedded objects through selected ordinary reflected
properties, arrays, sequences and optionals at their final native locations.
Known instances without opaque fields contribute to their class denominator
without gaining empty generic storage. Omitted profile fields and absent fields
on unresolved placeholders are not instances in the serialized population;
custom migration adapters do not automatically expose their native destinations.
`m_unknownPropertyCandidates` and `m_bPromoteUnknownProperties` have the same
opt-in behavior as in graph reads; the original bytes remain authoritative.
Unknown embedded values cannot change their fixed native class. Opaque nested
values are not scanned as separate native objects. Specialized construction/body
hooks and positional formats are not supported for unknown-class fallback;
reject rather than guess the framing. Present promoted fields participate in ordinary instance-level reflection.
Direct `read_object` also finalizes the root and ordinary embedded population
inside its assignment rollback boundary.
The original class name and compatible originating format/schema are required
for re-export, with explicit preserve policy and symmetric authorization. As
with ordinary tree writes, validation failures leave the destination untouched.
The class name can later resolve to an authoritative definition or a selected
historical class profile on reread. No new class is registered during fallback.
See `tests/merge_text/` and ALife's recovery-only level acceptance fixture.

### Bounded multi-root tree sections

A mixed-format asset can contain an ordered forest of reflected roots inside a
length-delimited section, followed by independently encoded data. Use
`encode_tree_section(std::span<const CObject* const>, format, context)` to stage
just the forest bytes and `read_tree_section_strict(stream, byte_count, format,
context, expected_base)` to reconstruct the entire forest. The optional
expected base defaults to `CObject`. Both operations reuse ordinary tree
traversal and a single object-count/byte budget across all roots; repeated
identity across roots is rejected just as within a root. The returned provider-backed
`memory::Vector` owns the reconstructed roots. An empty section is valid; null roots
are not. The caller can enforce a particular number/order of root types
before publishing the section.

```cpp
using namespace lo6rs;
using namespace lo6rs::serialization;
const CObject* roots[] = {&first, &second};
auto bytes = encode_tree_section(roots, format<CText>());
if (bytes.size() > UINT32_MAX)
    throw CError("metadata size exceeds envelope length field");
CCodec<std::uint32_t, CBinary>::write(out, static_cast<std::uint32_t>(bytes.size()), {});
out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
// On input, the envelope owns its length field and trailing payload:
auto count = CCodec<std::uint32_t, CBinary>::read(in, {});
auto restored = read_tree_section_strict(in, count, format<CText>());
// in now points at the next physical section.
```

The reader consumes exactly the declared section length, without seeking or
reading into the following section, and rejects truncation, unrecognized
trailing data, incompatible classes, limits or lack of parser progress. On
failure it does not return a partial forest, but input consumption and
external factory/loader side effects are not rolled back. Binary and Wire
have no inter-root padding by default; Text accepts inter-root and trailing
whitespace through the optional format hook `tree_section_separator_read`.
A custom format may consume its own separators (or omit the hook) and use
`tree_finish_write` after each root. A format whose roots cannot be delimited
by parsing or that needs zero-byte roots is not suitable for this API.
Single-root `read_tree` remains a stream operation, not a trailing-data check.
The envelope controls compression, length-field encoding and subsequent
payloads. No image format or external grammar is implied by this example.
See `tests/tree_sections.cpp` and ALife's integrated metadata fixture.

## Usage and format contract

Use `serialization::write_object(std::ostream&, const CObject&, const CFormat&, const CContext&)` and `read_object` with a mutable object. `format<CText>()`, `format<CBinary>()`, `format<CWire>()` and `formats()` supply descriptors. The caller chooses the format and profile, constructs the destination class, and manages framing. Standard streams are not assumed seekable. Open physical binary files in binary mode. Errors throw `serialization::CError` or a native validation exception. Do not reuse a partially written stream as though the write were atomic.

The built-in formats are ready-to-use defaults, not recovered historical encodings or mandatory physical layouts for consumer formats:

- Text: braces, quoted human-readable names, equals signs, semicolons, escaped strings, indented fields and count-free sequences (`[value;...]`). It is intentionally **not JSON**. Named fields can be read in any order, with duplicate/missing-field validation. Configurable unknown-field preservation retains structured lexical values, relative field order, and the named object layout where supported.
- Binary: fixed-width little-endian scalar values, bit representations for supported floating-point values, explicit lengths and schema order. No raw native struct dumps or padding.
- Wire: compact unsigned varints and signed ZigZag varints, binary floating-point values and length-prefixed strings; field order from the schema. No packet framing, session negotiation, replication/delta encoding or compression.

Exact byte fixtures, malformed input and numerical boundary tests are in `tests/formats.cpp`. The `CContext` bounds string lengths, collection counts and nesting depth; this is not a fully hardened parser for arbitrary adversarial input. The caller should bound the enclosing message and check trailing bytes when required. Resource and named list references serialize names in all three built-in formats (including Wire), not process-local indices. Consumer network codecs may explicitly choose numeric indices with compatible mappings; the built-in Wire is not a delta or synchronization protocol. Object references use opaque session-local identities, optionally derived from addresses as described below. For individual object operations, the caller prebinds live object identities with `CContext::bind`; cycles among prebound references work without recursively serializing pointers. `CContext::bind(id, const CObject&)` supports writing const objects and resolving const, but not mutable, pointer references. Binding borrows the object; the caller must keep it alive. Empty or duplicate identities (including duplicates across mutable and const bindings) are rejected. If allocation fails, neither direction of the logical identity mapping is changed, and a later retry is valid. Automatic graph allocation is provided separately below.

## Automatic graph serialization

Include `lo6rs/graph.hpp` (also in the umbrella header). `write_graph(stream, root, format, context)` traverses the **serialized** references encountered in codec writes, including pointers inside collections and compatibility adapters. By default it assigns local IDs in first-discovery order (`1` is the root), preserving shared references, cycles and actual registered derived classes. Counted graph formats stage the class table; ordinary Text stages inline records; consumer envelopes may stage records in a different physical order. Reconstruction resolves and authorizes classes, creates objects with applicable native or format-specific factories, binds identities, then reads the bodies. The returned movable `CObjectGraph` holds one shared owner per reconstructed node. `root()`, `at(i)` and `size()` expose the result; `sharedRoot()` and `sharedAt(i)` expose the existing shared control blocks. Raw pointers remain borrowed; reflected shared and weak pointers use ordinary C++ ownership semantics and preserve identity. Strong shared-pointer cycles in application objects must be broken by the application; the resource cycle collector does not collect arbitrary CObjects. A normal root-only write discovers reachable objects and assigns fresh traversal tokens. The explicit original-CObjectGraph export retains input bindings; counted formats also retain all original nodes and their identity order. Inline formats traverse reachable nodes, including opaque references. Borrowed references require their target to remain alive; native destructors must not assume other graph nodes survive destruction.

```cpp
std::stringstream bytes;
const auto& format = lo6rs::serialization::format<lo6rs::serialization::CText>();
lo6rs::serialization::write_graph(bytes, root, format);
auto owned = lo6rs::serialization::read_graph_strict(bytes, format);
// owned.root() has the original dynamic class and reconstructed references.
```

### Object lifetime after reconstruction

The first reference to a node in graph mode may be raw, weak or shared. The
returned graph owns the node independently of that first relationship, so a
later shared property can acquire exactly the same control block. Neither
raw nor weak properties need a special graph construction algorithm.

| Destination relationship | What the reconstructed property retains |
|---|---|
| `T*` / `const T*` | A borrowed address; another owner must keep the target alive. |
| `std::shared_ptr<T>` | A strong reference to the existing control block. |
| `std::weak_ptr<T>` | A weak reference to the existing control block. |
| Embedded `T` | Its own native storage, not a separate graph node. |

Keep the returned `CObjectGraph` alive whenever you rely on its ownership.
A node reachable only through raw or weak pointers is legal in the current
graph API: the returned graph owns it. If the graph is destroyed, weak
observers expire and raw addresses can dangle unless some other strong owner
survives. Holding just `sharedRoot()` does not retain the entire population.
In contrast, a node reached weakly first and owned by a later shared field
survives as long as that field (or another application owner) remains alive.
A successful graph read is not a garbage collector for application-owned
strong cycles.

The existing tree API returns only the root (or a vector of roots). It rejects
non-null non-owning edges because the result would otherwise need an additional
lifetime owner, not because weak references intrinsically require graph mode.
An expired weak pointer is written and read as null. Tree topology forbids
repeated object encounters irrespective of pointer kind. An independently
owned tree population or a validation rule requiring strong reachability
would be different ownership policies; neither has been introduced here.
Likewise, whether a physical format includes object IDs in tree documents is
an independent representation decision. Current tree encodings omit them.

See `tests/object_traversal.cpp` for round trips with weak-first and raw-first
relationships, graph-only ownership, and direct-object const/borrowed bindings.

The Binary, Wire and explicit LegacyText graph envelope contains `Classes` (ordered class names) and `Objects` (the matching sequence of ordinary object bodies). LegacyText uses human-readable class and field names and exposes body values directly, not escaped nested documents. Binary/wire use programmatic class names and their own sequence encodings. It is not a historical external format. No external identity bindings are accepted for automatic graphs. All pointer targets must be live at write time. Embedded reflected values do not have independently reconstructible graph identities: Text and table-based graph writers reject references to an embedded value encountered through ordinary reflected serialization, regardless of whether the reference or the value is discovered first. Use a separately owned graph object if it needs an addressable persistent identity. Custom codecs must preserve this distinction; manually written bodies that bypass the ordinary object-value codec do not automatically participate in this check. Class factories and migration functions may have external side effects that cannot be rolled back. `CContext::m_allowGraphClass` can restrict permitted classes, especially when loading files, and `m_maxGraphBytes` (default 64 MiB), `m_maxCollection`, `m_maxString` and `m_maxDepth` constrain I/O. The graph reader does not require seeking; inline Text stages bounded record bodies; applications should still check framing/trailing data as appropriate. Write buffers encoded bodies to discover references before emitting the class table, with a byte budget, and an output failure can leave a partial stream. These controls do not make arbitrary codecs or native constructors safe for adversarial inputs. Both raw standard collection codecs and reflected array/sequence/optional descriptors now consume the nesting budget when recursing and enforce cardinality (including a populated optional when `m_maxCollection == 0`). For custom recursively composed codecs, `CContext::nested()` supplies a child with a decremented depth limit; custom code is responsible for honoring it.

See `examples/graph.cpp` and `tests/graph.cpp` for complete runnable examples, round trips in all formats, legacy class names, class policy, malformed data, size limits and consecutive graphs on a stream.

## On-demand class definitions

Graphs and trees can optionally call `CContext::m_loadGraphClass` for a serialized class
name absent from the registry. The trusted application can register a fully
built descriptor with `register_runtime_class` and a native bridge factory.
Lookup and authorization then run normally; unresolved names follow the
existing unknown-class policy. This does not infer schemas or execute code
from save data. See [late-bound reflected classes](runtime-classes.md) for the
precise callback, registration and lifetime contracts and independent-process
acceptance test.

## Optional 32-bit object identities

An operation can explicitly select address-derived object identities, without changing how resources are identified:

```cpp
using namespace lo6rs::serialization;
CContext options;
options.m_objectIdentity = ObjectIdentityEncoding::ADDRESS32;
std::stringstream bytes;
write_graph(bytes, root, format<CBinary>(), options);
auto restored = read_graph_strict(bytes, format<CBinary>(), options);
```

The writer uses the canonical `CObject` address, folds the high and low 32-bit halves with XOR, and assigns a nonzero unused token by probing upward on collisions (wrapping past zero). On a 32-bit platform the candidate is the native address. Repeated references reuse the same token. These are opaque identities, not addresses to dereference, and zero denotes null. `CBinary` encodes a token in four little-endian bytes, `CLegacyText` uses unsigned decimal numbers, and `CWire` uses unsigned varints. Default Text graph references use typed eight-digit hexadecimal tokens. The counted graph envelope includes a matching `Identities` sequence between `Classes` and `Objects`; the reader validates count, nonzero values and uniqueness before binding all known nodes. Unknown-class inference and typed placeholders use the same ID map. The caller must select the same mode on read and write; the format is not automatically detected. This is an illustrative encoding, not verified historical external grammar.

`CObjectGraph::identity(i)` exposes the original token as a canonical decimal string and `identityEncoding()` identifies the mode. The normal root overload generates tokens from the selected write-time encoding, regardless of the IDs in a previous input. Writing the original `CObjectGraph` explicitly requests preservation of the input identity context (important for opaque fields), and allocates unused tokens for newly discovered objects. A different encoding is rejected by that overload. This is a recovery/archive operation, not ordinary graph persistence. In individual object operations, `CContext::bind` takes the canonical decimal token as a string; address mode rejects zero, overflow and malformed non-null token strings on write. No actual pointer is reconstructed from an address token. Address-derived IDs disclose bits of process addresses and are not deterministic across independent runs. Prefer the default sequential mode for reproducible files, untrusted recipients and ordinary networking.

Resource references continue to serialize by the format's canonical name, regardless of object identity encoding. Reordering discovery across executions changes local indices but not the meaning of a saved resource name. Missing names fail resolution without loading the payload. A file-local name table may be implemented by another format; raw process-local indices are not persistent resource identities. Negotiated network mappings remain deferred. See `tests/address_identity.cpp` and `tests/resource_identity.cpp`.

## Unknown fields and classes

### Unknown-field policies

Choose `CContext::m_unknownFields` according to what the caller can safely do
with unfamiliar data:

| Policy | Behavior |
|---|---|
| `reject` (default) | Reject unknown serialized fields. |
| `ignore` | Consume an unfamiliar field without retaining it. |
| `preserve` | Keep the unknown field as opaque evidence for later re-export. |
| `delegate` | Call `CObject::handleUnknownProperty(key, CGenericValue)`; if it returns false, apply `m_unknownFallback`. |

These policies depend on the format's capabilities. Named-field codecs can
capture generic values; packed positional Binary/Wire cannot invent a way to
skip or recover an unknown field. The [composed dictionary Binary profile](configured-binary.md#recovery-contract-and-remaining-work)
has its own bounded opaque field recovery using retained document mappings.

`CGenericData` is allocated on demand. It retains the unknown properties, the
originating format, and source order, separately from intentional title-wide
dynamic properties. `genericProperties()` exposes a read-only structured
view (`memory::Vector<CGenericProperty>`). Opaque field names, spellings, layout
and order use the linked allocation provider. Generic names cannot shadow
declared properties, even when a selected historical profile omits them.

For named-field formats, `editGenericProperty` and the generic editor support
explicit edits. The token tree keeps original quoted/fragment spellings and
balanced nesting but does not infer arbitrary native type identities. A
failing parse leaves prior generic data intact. External side effects of a
native handler outside registered properties cannot be rolled back. Values must
be written with their originating compatible representation and context.

### Preserving lexical evidence and layout

Text and LegacyText preserve escaped field-name spelling and whitespace around
`=` via optional `next_field_header` and `write_preserved_header` hooks. The
writer revalidates the header against its logical key, preventing injection
through manually created generic metadata. The original opaque value spelling,
including trailing whitespace, is retained.

Both formats also provide the optional `CNamedFieldLayoutCodec` capability:

- Capture whitespace before each field and before the closing brace, including
  indentation and CRLF, and the original known-field headers.
- Retain layout only with opaque data and a matching format/schema.
- Encode known native values normally; their original lexical spellings and
  spacing before terminating semicolons are not generally retained.
- Use canonical spacing for new fields. Erasing a generic field drops its saved
  layout; undo restores it. LegacyText uses its ordinary trailing newline.

The reader bounds layout metadata with `m_maxGraphBytes`; the writer validates
preserved spacing and headers. Other named formats can implement their own
layout hooks or use their ordinary field writer. Changing the framing of a
codec does not silently inherit LegacyText's layout implementation.

This preserves opaque evidence and applicable layout, not guaranteed
byte-identical reproduction of all known values or the entire document.

### Recovering unknown classes

`CContext::m_unknownClasses=UnknownClassPolicy::PRESERVE` permits unknown graph class names in formats providing `readGeneric` / `writeGeneric`; strict mode remains the default. A typed placeholder retains the original class name and fields. Existing base fields are decoded when present; absent base fields retain their default values and are not invented in the re-export. Unrecognized fields are preserved on placeholders even when the ordinary unknown-field policy is strict. Native code must not treat placeholders as genuine implementations of unknown behaviors.

Every non-final polymorphic class explicitly used as a permissive deserialization target needs a compatible unknown factory. `LO6RS_END_CLASS()` generates one for eligible concrete bases and for abstract bases with a complete scoped method list (see [runtime classes](runtime-classes.md#generated-native-bridges)). The internal subclass uses the native descriptor; unresolved logical identity lives in recovery evidence, not a registered generated class name. Exceptional construction and behavior use `LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(Base, Parent)` together with `LO6RS_REGISTER_UNKNOWN(Base, Placeholder)` and a compatible concrete type; the missing factory is a link error when explicitly named in a permissive base pack. The legacy convenience macro still supplies an explicit placeholder for eligible bases. Use `LO6RS_DECLARE_CLASS_NO_BRIDGES` and `LO6RS_END_UNKNOWN_CLASS()` for an explicitly recovery-only descriptor, which is exempt from required consumer metadata and not ordinarily constructible through reflection. CObject has a built-in recovery-only placeholder. Final classes cannot have unknown subclasses. The split-TU and archive-anchor tests cover generated factories. The normal terminator rejects unconstructible automatic bridges at compilation. Non-final native opt-outs cannot be named as explicit permissive targets, and missing explicitly required exceptional factories fail linkage. Strict-only pointer reflection does not impose either requirement. Inherited signatures available in a native header compose automatically; hidden scoped-only signatures require explicit composition or a header-visible contract. Dynamically selected root bases and arbitrary manually constructed descriptors still require runtime checks (R04).

The graph reader allocates known classes first. For Text graphs containing unknown classes it then scans the declared structural schemas for incoming reference constraints, before constructing placeholders. It now narrows all unknown instances sharing a serialized class name in the current graph to the most specific compatible base, including constraints found in inherited fields of other unknown objects, and in arrays, sequences, optional values and inline objects. Incompatible sibling requirements, even on different instances of one unknown class, are rejected before placeholder construction. A root without typed incoming references defaults to `CUnknownObject`; `m_pUnknownRootBase` supplies a lower bound, and `m_unknownBaseFor(original_name)` supplies an explicit base when application knowledge is needed. The scanner does not execute native getters, setters, migration functions or arbitrary custom codecs, and never guesses that an opaque field is a reference. Custom named formats can opt into this scan with `GENERIC_REFERENCE_SCAN=true` if their generic reader delimits both field and sequence values using the configured format grammar; derived formats that change that contract should explicitly disable it. Formats without this capability use the earlier lazy, expected-base factory selection and may need explicit hints. `m_allowGraphClass` restricts known factories; when present, unknown factories also require explicit permission through `m_allowUnknownGraphClass`. These restrictions do not constitute a security sandbox.

Use `write_graph(stream, original_graph, format, context)` for graphs containing opaque data. It preserves the original record order and local IDs, including records reachable only through opaque fields. A root-only write rejects opaque data, including in inline objects and contained objects reached through the serialized properties, because it cannot reliably discover/rewrite hidden reference identities. The constraint is propagated through the serialization context; custom recursive codecs must forward that context. Do not interpret opaque identifiers as ordinary native pointers. Opaque data cannot automatically change encoding or schema. Unknown named values and classes round-trip with Text and the consumer test-only framed binary codec; no claim is made about external historical formats.

### Shared recovered definitions and type candidates

The graph reader now collects immutable class-qualified definitions for retained
opaque values; a class's observed instance population includes instances with
absent fields. `CObjectGraph::unknownClasses()` and `unknownPropertySets()`
expose the read-scoped evidence and missing required metadata keys, and instances
share these descriptors through `CGenericData`. An optional ranked
`CContext::m_unknownPropertyCandidates` policy tests all present values using the
originating format's `CType` decoder, complete-value capability and explicit
`candidateValueEquivalent` proof. Text and LegacyText use exact decimal
floating witnesses and lexical equivalence; independent formats must opt in
to their own equivalence contract.
See [unknown recovery](unknown-recovery.md) for the current API, working example,
trusted-code requirements, snapshot scope and limitations. Opt-in promotion stages all matching samples into [runtime-owned values](runtime-values.md)
and supports typed edits with exact undo through the originating format.
The same population includes physically embedded objects through selected ordinary
reflected fields and collection elements, counted at their final native addresses.
Instance-level reflection and transactional direct `read_object` aggregation
are implemented. Consumer-supplied typed metadata capture and read-only projection are implemented; physical envelope parsing/re-export remains the consumer’s responsibility. Independent raw
collection codec reads are not treated as one object population.

The revised [design §7](design-decisions-2026-11-25.md#7-serialization-compatibility-and-unknown-data)
requires coordinated promotion preserving original bytes when untouched. The
consumer test-only framed binary format proves that recovery is not tied to Text's
syntax; its opaque-only variant demonstrates independent capabilities for capture,
reference scanning and candidate inference. Packed `format<CBinary>()` and `format<CWire>()` retain their original framing.
The separately composed dictionary Binary profile supports bounded opaque
known-class recovery, not inferred typed promotion. Format boundaries still
determine which bytes can be preserved; actual external compatibility and arbitrary alternate graph envelopes
are not established.

## Compatibility profiles

Each class can describe an alternative ordered schema with `LO6RS_PROFILE(programmatic, human, fields)`. An ordinary field is a pair of current programmatic member name and historical serialized name. A profile may omit or reorder fields. `LO6RS_PROFILE_NAMED(profile_id, profile_label, historical_class_id, historical_class_label, fields)` also provides a historical class name for automatic graph serialization. The selected profiles must resolve class names unambiguously. `CContext::select(classInfo, "profile")` selects it independently of other classes, including nested and base classes. No global version integer is required. The default reads/writes the current human names in text. Binary and wire use the selected schema's order.

The more powerful `CSerializedField::adapt<C,T>` binds a legacy field to typed getter/setter functions. In `tests/compatibility.cpp`, old integer hit points are generated from modern floating health, and reading them also initializes a second member. A lossy write is explicitly rejected. Similar adapters can split or combine fields. The migration functions themselves decide conversion policy. An omitted field stays at its destination value unless an adapter or caller supplies a default; initialize the destination accordingly. Inherited profiles are composed base-first, so arbitrary historical flattening across class boundaries is not implemented.

The reader stages and validates incoming values, snapshots registered copyable members for rollback, applies staged changes, then validates every registered property again. Custom migration functions should only modify registered members and should not have irreversible external side effects. Throwing native restoration or side effects cannot be made transactional by this generic system. Profiles do not retain old native layouts. Renaming a human name breaks default textual compatibility unless a profile accounts for it.

## Adding a value type

Use a `CCodec<T,F>` specialization in `lo6rs::serialization` with these paired operations:

```cpp
static void write(std::ostream&, const T&, const CContext&);
static T read(std::istream&, const CContext&);
```

The complete `demo::CPoint` codec in `examples/demo.cpp` shows a generic implementation for format tags using scalar codecs and format aggregate hooks. Alternatively use full specializations per format, with declarations visible in headers and definitions in separate source files. See `tests/build_contracts/custom.hpp` and `custom.cpp`. The property descriptor is `lo6rs::value_type<T>()`.

## Adding a format

A format tag provides its identifier, label, human-readable flag, aggregate and sequence read/write hooks, and the scalar codec operations appropriate for that tag. A simple demonstration fourth format is in `tests/build_contracts/config.hpp` (extends Text). Supply a common configuration header defining `lo6rs::serialization::ConfiguredFormats`, e.g. `std::tuple<CText,CBinary,CWire,Additional>`, and compile **all** relevant TUs and adapters with `LO6RS_FORMAT_CONFIG` naming that header. Inconsistent settings violate the C++ ODR. This is program-level configuration, not a runtime plugin ABI.

Property descriptor construction instantiates both read and write bindings for all configured formats. Incorrect or missing declarations fail the compile-time checks; missing out-of-line definitions fail linking when the dispatch table is retained. The executable's format list can be inspected at runtime; calls can choose any configured format. No runtime enable/disable state is necessary. See the positive and intentionally failing build contracts. A format added only to a separately loaded binary after program compilation cannot satisfy this closed-set completeness contract.

### Tested granular consumer overrides

The independent `tests/source_consumer/consumer_formats.hpp` configuration uses
Binary plus three consumer-side derivatives: a signed 32-bit big-endian scalar
override, a NUL-terminated string mixin, and their combination. It verifies
hand-authored bytes, unchanged sequence count and Boolean encoding, nested scalar
sequences, decoding, truncation, limits and invalid embedded NULs. Neither Text
nor Wire is required in that consumer. Static tag inheritance is not virtual
composition: overriding `scalarWrite` does not automatically change Binary's
inherited `sequence_begin_write` or `stringWrite`, which call their own
base implementation. Override those operations explicitly when their framing
also differs. The test is an intentionally limited known-schema format, not a
new built-in format or proof of arbitrary graph envelopes.

### Context-dependent collection item prefixes

A configured format may supply these optional static hooks (paired for
round-trip use):

```cpp
static void sequenceItemPrefixWrite(std::ostream&, const CContext&, std::size_t index);
static void sequenceItemPrefixRead(std::istream&, const CContext&, std::size_t index);
```

They run once per element, after ordinary opening/indentation on write and
before the element value codec on both read and write. The ordinary count or
terminator, element suffix, and closing hooks still apply. The index is zero
based within the immediate collection. `CContext::field` supplies borrowed
`owner` (actual containing class), `property` (native descriptor, nullable for
custom profile adapters), `type` (selected field type), `name` (physical field
name after profile selection), and `m_sequenceDepth` (zero for the outermost
collection in that field). Nested collections increment this depth; fields in a
nested reflected object start a new field scope. Do not store the borrowed
context, descriptors or name view past the synchronous codec call. Direct
`CCodec<std::vector<...>, F>`, array and optional use has no reflected field
unless a calling codec supplies one. A format may choose its own unscoped
behavior. An item prefix should reject malformed input with `CError`; it is
not called to probe a terminator or for an empty collection.

The core scopes context only for formats that supply contextual hooks;
normal default formats do not copy graph maps for each field. Existing
sequence framing and graph envelope tables do not change. The ordinary
reflected and raw collection paths both participate. The reference scanner
passes the same context to prefixes when the format opts in to structural
scanning; a generic reader and inline graph grammar must themselves understand
any newly introduced syntax. Do not inherit a generic scan/inline graph
capability uncritically from a parent format. No automatic generic inference
of field-dependent prefixes is provided.

See `tests/build_contracts/contextual_sequence_config.hpp` and
`tests/contextual_sequence.cpp` for independently configured, synthetic binary
and count-free text fixtures: two fields of the same vector type use different
prefixes; nesting, aliases, child scopes, ordinal, malformed prefix, truncated
input, limit and rollback checks exercise the general hooks. The binary graph
fixture uses known classes; the text fixture deliberately disables generic
capture and graph capabilities. These are not external-format fixtures. Contextual
counts and implied tree class headers are now available as described below;
parameterized tree reconstruction is described below. Arbitrary sectioned
graph framing remains open; bounded multi-root tree sections are available
as documented above.

### Context-dependent collection opening and count labels

Formats may optionally replace the ordinary collection opening (including its
count, where applicable) with paired static hooks:

```cpp
static void sequenceBeginContextWrite(std::ostream&, std::size_t count, const CContext&);
static std::size_t sequenceBeginContextRead(std::istream&, const CContext&);
```

The hooks receive the same borrowed field scope as item-prefix hooks, even if
no item-prefix hooks are configured. They replace, rather than precede, the
ordinary `sequence_begin_write/read` calls for reflected and raw vectors,
arrays and optionals. They can delegate to those ordinary calls for the
physical count encoding. The ordinary limits, item and closing hooks remain
in effect. For terminator-framed formats the returned count is ignored, as
with the original opening hook. Graph envelope table framing and string
length encoding are deliberately unaffected. Both hooks must be supplied
when registering a format. A custom generic scanner must understand any
additional syntax before it can claim unknown-data recovery support.

The independent `CContextualCount` test format adds a field tag and nesting
depth to a binary count, without any item-prefix hooks. It tests exact bytes,
truncation, excessive counts, profile aliases and rollback, and known-schema
graph reconstruction. It is a synthetic fixture, not an external-format codec.

### Contextual and implied tree class headers

A tree-capable configured format can supply paired optional hooks:

```cpp
static void treeClassContextWrite(std::ostream&, std::string_view actual_name,
                                    const CClassInfo* declared_ptr, const CContext&);
static std::string treeClassContextRead(std::istream&, const CClassInfo* declared_ptr,
                                           const CContext&);
```

These replace the ordinary tree class-name codec only for tree traversal,
including bounded multi-root sections. `declared` is null at each root
(regardless of the reader's expected root constraint), and is the declared
native type for a nested shared pointer, embedded object or nullable borrowed
reference. The writer receives the resolved physical class name selected by
its profile, or an empty name for null. The reader must return a corresponding
physical name, including any applicable compatibility profile alias, or an
empty name for null. The format is responsible for unambiguous null/class
encoding; for example it may omit a redundant name for the declared class but
must encode the actual subtype where needed. `CContext::field` is also scoped
for these hooks, even in a format with no contextual collection hooks. A
custom format must not retain this borrowed context after the call.

The usual tree traversal checks class resolution, authorization, compatible
subtypes, constructibility, exact embedded class, ownership and budgets. A
header codec does not replace these checks or select an arbitrary factory.
Non-null borrowed references remain forbidden, as do null embedded values.
The ordinary class-name callbacks and built-in bytes are unchanged; the new
hooks are not used by graph framing, including embedded graph objects. The
internal tree traversal function signatures in `CContext` changed to carry the
declared type/root distinction; consumers should use public tree entry points
and format hooks rather than install the internal traversal callbacks.

The synthetic `CImpliedClass` fixture uses a marker for an exact declared
class, null, or an explicit subtype. It exercises nested shared, embedded and
borrowed values, profile aliases, malformed headers, truncation, incompatible
classes and authorization. It is not a verified external grammar. Construction parameters can be added independently of the class-name codec
as described below, with independent body framing.

### Parameterized tree construction

A configured tree format can add a construction header after its non-null
class name and before its ordinary reflected body. Supply all three hooks:

```cpp
static void treeParametersWrite(std::ostream&, const CObject&, const CContext&);
static std::unique_ptr<CObject> treeConstructRead(std::istream&, const CClassInfo&,
                                                    const CContext&);
static void treeEmbeddedParametersRead(std::istream&, CObject&, const CContext&);
```

The write hook sees the actual object. The owned read hook sees the resolved,
authorized, constructible class descriptor (not merely a file-supplied name).
It reads the parameters and returns a fresh object of exactly that class.
Use `cls.create()` for classes without parameters. The ordinary native
constructor and runtime factory requirements are unchanged: this extension
is not a general registration system for non-default-constructible native
classes, nor a reflected constructor-signature API. The core rejects null
or wrong-class factory results and checks the runtime bridge contract before
sharing the object with the ordinary tree reconstruction path.

For embedded objects the same write hook emits the parameters. The embedded
read hook operates on the staged, default-constructed native value; it can
initialize mutable state or validate immutable/default constructor state.
It must not try to replace the native value or its class. If a format cannot
represent an embedded value faithfully, its hooks must reject it. Neither
write nor read construction hooks run for null references. All hooks can
use the borrowed `CContext::field` scope. The hooks are synchronous, trusted
consumer code; do not retain the context, publish partial objects, or bypass
normal class authorization. Validate header-specific constraints (including
sizes and products before allocating) and use the supplied limits and stream.
The core enforces the enclosing tree byte/object/depth budget and still
reconstructs and validates the ordinary reflected body. Exceptions destroy
fresh/staged objects. External side effects by a consumer hook are not
transactional. Graph and direct object codecs do not invoke these hooks.

The independent `CParameterizedTree` fixture adds a width to a class header,
including an owned child and an embedded value. It tests exact bytes, all
truncated prefixes, invalid parameters, wrong/null factory results, denied
classes, semantic field validation, liveness, and bounded multi-root streams.
ALife additionally relocates non-default level dimensions to an illustrative
asset header using a compatibility profile that omits them from the ordinary
reflected body. The default Text/Binary/Wire formats and ordinary level files
are unchanged. These are independent synthetic formats, not external-format
compatibility claims. Image descriptors and staged graph construction headers were implemented in subsequent checkpoints (see the semantic-types guide and graph hooks below).

### Specialized tree body framing

A configured format can supply paired hooks:

```cpp
static void treeBodyWrite(std::ostream&, const CObject&, const CContext&,
                            const std::function<void()>& reflected);
static void treeBodyRead(std::istream&, CObject&, const CContext&,
                           const std::function<void()>& reflected);
```

These run after class resolution/construction parameters for non-null owned
and staged embedded tree values. Call `reflected()` synchronously exactly
once: it performs the ordinary selected reflected body on the same bounded
stream. A hook can put binary/text payloads or delimiters before and/or after
that call. The core rejects omitted, repeated, or failed continuations even
if the hook catches an exception. Default formats, direct object codecs and
graph envelopes are unchanged. Null references have no body. Hooks receive
the borrowed containing-field context, like construction headers.

The callback, stream, object and context must not escape the hook. The hook
is trusted consumer code; validate custom payload size, arithmetic and
semantics before allocation or mutation. The byte budget covers custom and
reflected bytes together, and a failed read discards its fresh/staged tree;
external side effects are not transactional. The hook must not bypass or
undo validation of the reflected fields. This is a framing extension, not an
arbitrary replacement for the reflected body: select an explicit compatibility
profile for members encoded elsewhere; a format needing zero ordinary body
bytes must configure compatible ordinary framing and an empty selected schema.
Arbitrary interleaving of individual fields and graph bodies remains open.

The synthetic SpecializedTree fixture places raw pixel bytes between a width
header and reflected fields, with a checked trailer. ALife's independent
asset format now emits a byte-per-cell occupancy preview derived from its
actual terrain before the ordinary level body, verifies it against the
reconstructed terrain, and rejects corrupted previews. The ordinary save
format and authoritative terrain representation are unchanged. These examples
are not authenticated external-format grammars or an image property implementation.

### Independent staged graph envelopes

A configured format can replace the default graph envelope by declaring paired
`graphEnvelopeWrite(std::ostream&, std::span<const CInlineGraphRecord>, const CContext&)`
and `graphEnvelopeRead(std::istream&, const CContext&)`. The latter returns a
`memory::Vector<CInlineGraphRecord>` in logical root-first order. Each record
contains a serialized class name, a nonempty logical identity and an ordinary
encoded reflected body. Physical order, section markers, class tags and
length/offset tables are entirely the consumer's responsibility. No default
codec or class layout changes. The writer discovers nodes and stages bodies
before invoking the envelope; the reader validates the staged records and
class authorization before binding nodes and reconstructing bodies with the
existing graph machinery. Byte, string and node limits apply to staged records
and physical I/O; trusted consumer callbacks must enforce limits during their
own allocation and parsing, and cannot rely on post-return validation alone.

An optional `graphAllocateIdentity(const CObject&, std::size_t, const CContext&)`
assigns nonempty unique logical identities, enabling `format_defined` identity
mode. The paired `graphReferenceWrite/read` hooks map identities to their
physical representation (empty logical identity means null). Without an
allocator, normal sequential/address32 identities apply. Original-document
export of custom identities requires the same registered format ID; a normal
root write creates fresh traversal identities. Named resource references retain their semantic identity; independent codecs may customize their physical representation as described below. Binary bodies require exact consumption, including trailing
whitespace-valued bytes. Recovery of unknown classes still requires a generic
value parser and a compatible reference scan; an unframed positional codec
must reject them. Staged envelopes can opt into parameterized graph factories and body hooks, and independent formats can opt into per-field framing. Automatic relocation of opaque references remains unsupported.

The synthetic `CSectionedGraph` fixture encodes bodies before reverse-order
class/identity tables, uses one-byte class tags and one-byte reference slots,
and checks exact bytes, cyclic ownership, aliases, custom identity export,
truncations, duplicates, invalid slots, denied classes and byte/node limits.
It is not a historical external fixture.

### Agreed extensibility target (not fully implemented)

The [governing design §7](design-decisions-2026-11-25.md#7-serialization-compatibility-and-unknown-data)
requires a continuum: use a default as-is, override one encoding, combine
compatible overrides, customize structure or supply a substantially different
file organization. A consumer should not have to rewrite unchanged scalar
codecs or generic graph construction to alter integer endianness, string
framing, field order, names/tags or reference representations. A custom
format may use implicit classes, numeric field identifiers, external schemas,
offset references or separate tables. Persistent resource identity still maps
to the named catalog entry; the physical encoding need not contain a literal
name string. Consumer metadata and compatibility profiles may inform the format
without imposing a particular metadata/version field on every document.

The current format tags, `CCodec<T,F>`, profiles and optional named-field hooks
are existing extension points. The independent staged graph envelope demonstrates alternate section order and
reference identities with common reconstruction; arbitrary individual-field
interleaving and scan capabilities for other grammars remain open. The existing default formats and compile-time paired-codec
completeness contract are retained.

Unknown recovery is a format/schema capability, not a requirement for every
usable format. Discovery of a logical key, safe skipping, raw-span capture,
re-emission, candidate decoding and reference scanning may require different
capabilities. A format with capture but no inference can retain opaque bytes;
a format that cannot delimit an unknown value must reject rather than guess,
even when ignore/preserve was requested. Use the originating codec or its
provided lossless interpretation to test all samples of a class-qualified
property. Complete decoding is necessary but not sufficient: the staged native
value must satisfy the format's bounded equivalence proof. Unchanged promoted values retain their original bytes where supported;
modified values use the applicable encoding. Keep the inferred schema provisional
and separate from authoritative runtime classes. Unsupported relocation or
cross-format conversion must be reported rather than silently corrupting data.

Synthetic consumer-format tests establish granular overrides and substantially
different structural layouts independently of external-format integration, which
is a consumer-side acceptance exercise rather than a required built-in encoding. See [design acceptance tests](design-decisions-2026-11-25.md#format-extensibility-acceptance-obligations-7)
and the [roadmap](roadmap.md).

## Symmetric field limits and unknown-class authorization

`CContext::m_maxCollection` bounds the number of emitted/read object fields,
including opaque fields; positional formats also enforce the known schema size.
Unknown placeholders emit only fields represented in their source schema/order
plus retained generic properties. Named-field writers additionally enforce
`m_maxString` on canonical field names. Duplicate generic keys and field-count
violations are rejected before emitting an object header. These are per-object
limits, not an aggregate memory budget or a guarantee of all-or-nothing I/O.

`m_allowUnknownGraphClass` applies on its own as well as alongside
`m_allowGraphClass`, in both graph directions. A reconstructed unknown object
retains the inferred native base descriptor in its `CGenericData` (an in-process
metadata pointer, not a serialized address), so authorization receives the
same base on subsequent writes, rather than the placeholder's concrete class.
The known-class allowlist applies to authoritative classes; recovery instead uses the unresolved logical name and inferred native base, not an internal implementation descriptor.
For manually manufactured generic data without an inferred base, the writer
uses the placeholder's parent, or its class if it has no parent.
Regression coverage is in `tests/serialization_limits.cpp` and
`tests/unknown_classes.cpp`.

### Graph construction preflight

The reader first checks the returned physical record directory, including inline
and staged-envelope class-name, node and aggregate staging limits, plus stream
status. The staged budget counts decoded class names, logical identity spellings
and body bytes separately from the physical stream budget. Table envelopes
budget these bytes together; inline envelopes bound the aggregate headers
and aggregate bodies independently, since a child definition's label is
already present in its parent's body. This avoids double-charging a valid
inline document at its physical byte limit. Native inline identities remain
numeric tokens, not ordinary string values subject to `m_maxString`. A custom codec must still bound its own allocations while parsing;
post-return validation cannot undo an excessive allocation.

The reader verifies the entire known-class table (existence, constructibility and application allowlist), identity table and body-count header before calling any native class factory. This prevents earlier approved classes from being constructed merely because a later known class is forbidden, or because the body count is already invalid. Unknown-class placeholders are still authorized after structural inference. This is not a sandbox: arbitrary user constructors and codecs remain trusted code, and malformed object bodies can still be discovered after native factories have run. The existing byte, collection, and depth budgets continue to apply. `tests/graph.cpp` checks constructor side effects on rejected class tables and body counts. `tests/graph_preflight.cpp` exercises a custom inline reader returning oversized records or a failed stream, requiring rejection before native authorization or construction.

### Layout and nested opaque graph regressions

`tests/unknown.cpp` checks irregular CRLF/tab indentation, escaped field names, value spelling, closing whitespace, editing known values without disturbing opaque layout, membership undo, invalid layout injection and layout read limits. `tests/graph.cpp` includes a known graph class containing an inline object whose opaque reference is the only reference to another record. Root-only writing must fail before emitting the graph; exporting the original `CObjectGraph` must preserve the otherwise unreachable record.

On failed graph reconstruction, restoration is attempted for every captured native property in reverse order, even if one restoration throws. This permits independent owning references to be released despite an unrelated failing setter. If any restoration fails, `read_graph` throws `serialization::CError` with the original reconstruction exception nested; otherwise the original exception propagates unchanged. This is best-effort cleanup, not a guarantee against leaks if the failing setter itself prevents an owning edge from being removed, or if application side effects escape the reconstructed graph.

### Bulk bytes and images

`CCodec<CByteBuffer,F>` uses a length-prefixed raw byte block in built-in Binary
and Wire (their ordinary `uint32_t` count encoding), or a lowercase hex string
in Text, LegacyText and generic custom-format fallback. The reader also accepts
uppercase hex. Hex must be even-length and contain only hex digits. Independent
formats may specialize this codec (or `CCodec<alife::CImage,F>`) to supply a different
encoding; a custom NUL-terminated string codec never receives arbitrary raw
pixel bytes by default. The default image value is a fixed five-element
sequence: width, height, pixel-format name, packed pixels, inline palette.
Image dimensions and palette semantics are described in [semantic types](semantic-types.md).
`m_maxBlobBytes` caps decoded bytes, `m_maxString` caps hex spelling, and the
existing enclosing tree/graph byte budget remains independent. The reader
uses the declared image size as a tighter pixel budget and limits palette
bytes before allocation. Direct unframed blob reads do not imply a whole-file
budget. This is a new LO6RS value encoding, not a historical specialized image format.

### Geometry and C-string values

Points and RGBA values delegate to fixed-array framing; polygons delegate to
sequence framing. Owned `CString` uses optional string framing, retaining the
null/empty distinction. Existing property encodings are unaffected; these
new semantic values do not assert any historical external ABI or grammar.

### Intentional dynamic property sections

When the title vocabulary is enabled, named formats emit a reserved `Dynamic
Properties` field only if nonempty; positional formats append a section even
if empty. It is a collection of three-element entries (name, registered type
 tag, typed value), sorted by name. The existing collection hooks, scalar
codecs, reference traversal, type validation and per-read budgets apply. An
unknown type tag, duplicate, missing triple item or name collision fails the
read, including in unknown-field recovery mode. A disabled title keeps the old
encoding; a named dynamic section is rejected unless explicitly preserved as
opaque unknown data (a declared ordinary field is still treated normally).
Enabled positional files require matching title mode; there is no automatic
mode detection or change of existing default encodings for disabled titles.
The section is a new LO6RS convention, not authenticated external syntax.

### Contextual staged graph and field framing

Independent staged graph formats can provide paired `graphParametersWrite` /
`graphConstructRead` hooks and paired `graphBodyWrite` / `graphBodyRead`
hooks. The factory receives the resolved, authorized class and consumes the
construction prefix of its bounded record before reference binding. The body
hooks wrap ordinary reflection, whose continuation must complete exactly once.
Unresolved classes with custom construction/body hooks are rejected rather
than guessing a constructor or body layout. Paired `fieldPayloadWrite` /
`fieldPayloadRead` hooks similarly wrap a selected reflected value; a format
using these hooks must not claim the built-in generic structural scan without
a compatible discovery grammar. These hooks are trusted synchronous code.

`CContext::m_formatState` allows a consumer to pass shared document-specific
state through nested contexts. Paired codec methods `resourceNameWrite` /
`resourceNameRead` receive the target catalog and canonical asset name (programmatic name for class descriptors in custom hooks)
(empty for null); a format can encode file-local dictionary slots and decode
them to names before normal catalog resolution. They do not serialize native
execution-local indices. Normal Text/Binary/Wire asset references use canonical names. The explicit `m_bLegacyResourceNameDomain` migration flag selects the earlier format-specific domain; class and enum naming are unaffected.

A format may provide `opaque_context_key(CContext)` to identify the schema or
dictionary context required to interpret preserved opaque bytes. Export and
explicit typed edits require that context to match. This is not automatic
relocation or verification of arbitrary opaque bytes; the consumer must
supply a reliable key. The staged framed-binary recovery fixture tests hidden
references, original identities, and context mismatch rejection.

### Explicit loading entry points

Use `read_object_strict`, `read_tree_strict`, `read_tree_section_strict`, or `read_graph_strict` for authoritative reconstruction. Each rejects recovery options before reading. Direct strict reconstruction also rejects recovery-only descriptors and unresolved destination objects, even when no opaque fields have yet been captured. Their `*_permissive<Bases...>` counterparts select preservation and verify the explicitly named native factory contracts before I/O. Ordinary generated bridges remain automatic; custom exceptions are required at link time only when explicitly named. Dynamically inferred targets are validated at use. Both modes can use trusted authoritative class loaders. The legacy Context-based entry points remain; the implementation is shared, not a separate strict-only binary.

## Reflected serialization implementation map

Use `<lo6rs/serialization.hpp>` when working with ordinary reflected objects,
including embedded objects and recovery edits. It includes the narrower
headers below. For the byte-level representation of a document, see the
[format infrastructure](stream-formats.md#native-format-infrastructure).
For native class construction and identity traversal, see `graph.hpp` and
`tree.hpp` instead.

All paths below are relative to `include/lo6rs/serialization/`.

| Header | Responsibility |
|---|---|
| `field_selection.hpp` | Select class profiles, resolve inherited fields and reserve declared property names. |
| `object_write.hpp` | Emit an object body in schema or retained field order. |
| `object_read.hpp` | Stage field decoding, validate bounds and publish or roll back native state. |
| `read_options.hpp` | Shared strict/permissive policy checks for object, tree and graph readers. |
| `inline_objects.hpp` | Exact native inline-object `CCodec` and `CObjectType`; use this when declaring embedded reflected members. |
| `dynamic_fields.hpp` | Encode, validate and read the title-wide dynamic-property section. |
| `generic_values.hpp` | Originating-format checks, opaque-value parsing, bounded value evidence and typed edit staging. |
| `generic_edits.hpp` | Detached opaque-field snapshots for structural edits and undo. |
| `recovery_candidates.hpp` | Check value-only type eligibility and prove equivalence for a candidate. |
| `recovered_metadata.hpp` | Validate independently captured metadata against the consumer schema. |
| `population.hpp` | Discover final native storage, collect class populations, attach metadata, prove candidate types and publish shared definitions. |

Profile selection and bound-field descriptors are also used by the Binary
class dictionary. They do not need to import object reading, writing or the
population builder. The configured format inventory and format validation live
in `formats/registry.hpp`.

The object reader stages field values and callbacks before applying them. A
population is finalized only after staged assignments reach their final native
locations. Graph and tree readers defer this aggregation to their outer
transaction so recovery definitions describe the complete document rather than
individual temporary values.

`detail/property_snapshot.hpp` captures a registered property's actual value
using its descriptor's copy contract and restores it through `CProperty::restore`.
The snapshot owns the copied value, including retaining handles, and borrows
only its descriptor. The direct-object reader supplies the destination object
and restores in registered order; the graph session associates each snapshot
with its own unpublished node and attempts all restorations in reverse order
to release owning cycles. The editor uses the same value capture operation
but maintains its own edit/history and failure policy. These are distinct
transactions, not interchangeable uses of one generic transaction engine.

## Graph and tree implementation map

Use `<lo6rs/graph.hpp>` for graph I/O and `<lo6rs/tree.hpp>` for tree and
forest I/O. These are independent entry points: the tree header no longer
transitively imports graph reconstruction. Include both when using both APIs.
They share object encounter tracking on write, relationship dispatch on read
and write, reflected object codecs, factory validation, structural recovery
scanning and native-base constraints. Ownership and physical reconstruction
scheduling remain separate decisions. Physical graph record validation
precedes native class loading.

### Shared write traversal

Native object addresses are the document-local keys for discovering and
claiming definitions. Two objects with equal values are not the same object.
The shared `detail/object_traversal.hpp` remembers the encountered objects;
the topology policy rejects repeated tree identities and permits graph
references to an already claimed definition. Trees do not emit wire IDs.
Graph representations assign their own physical identity tokens, and an
original graph export can seed its retained tokens before traversal.

A reflected pointer or embedded-value codec reports its relationship through
`CContext::m_writeObjectEdge` (an internal, synchronous service). The codec
reports borrowed, shared, weak or embedded storage and does not choose the
traversal topology. A tree representation permits owning/embedded edges,
rejects non-null borrowed/weak edges, and writes inline definitions. Inline
graph formats write a reference followed by a definition only on its first
encounter. Table graph formats stage each discovered body once in encounter
order and return an identity to the existing native reference codec. The
representation therefore controls ordering, class framing, null spelling,
identity encoding and depth accounting; the traversal owns encounter state.
Embedded graph values remain non-addressable (aliases to them are rejected).
The historical table behavior of emitting repeated embedded *value* bodies
is retained; inline graphs continue to reject repeated embedded values.
Direct-object I/O without traversal still uses the external identity bindings
in `CContext`.

The write-side service replaces the three previous internal callbacks for
tree objects, inline graph references and embedded graph values. Format
extension hooks and public document functions are unchanged.

### Shared read-side relationships

`CContext::m_readObjectEdge` is the corresponding internal read service.
The native codec supplies its declared target class, relationship kind and
identity decoder. A document reader returns the existing shared ownership
handle, or an empty handle for null. Raw, shared and weak destinations then
use that handle as a borrowed address, strong owner or weak observer. The
embedded-value codec uses `CContext::m_readObjectValue` instead: an embedded
object has its own storage and is never allocated as an independent node.

The graph reader resolves IDs against the owning `CObjectGraph` population.
The tree reader's `CTreeReadSession` owns its counters, inferred base map and
recovery population and reconstructs inline owning definitions. Both use
`detail/object_construction.hpp` for checked construction parameters and
unknown placeholders. No pointer codec chooses between tree and graph.
The existing external bindings for direct-object reads remain a separate
contract: a stack object can be borrowed but cannot be read into a shared or
weak pointer without a shared ownership control block.

Do not install these document callbacks yourself in a public `read_graph`
or `read_tree` operation. They borrow document-local state and may not escape
the operation. The earlier internal `read_tree_object`, `read_tree_value` and
`read_graph_value` callbacks have been replaced; the inline graph identity
parser remains separately available internally to structural recovery.
The public `CFormat` extension hooks, document entry points and physical
encodings have not changed.

The remaining differences are construction schedules. Today's inline Text
reader stages records before native reconstruction, and table formats may
preconstruct objects from headers. An ordinary first-encounter format could
instead construct and register each object immediately before populating it,
with subsequent identities referring only to previously constructed objects.
That single-pass reader is a future representation choice, not an implemented
new mode. Lossless recovery may require a structural discovery pass to infer
one compatible native base for a population. These concerns are independent
of whether repeated encounters are allowed.

### Graph reconstruction

Paths are relative to `include/lo6rs/graph/`.

| Header | Responsibility |
|---|---|
| `object_graph.hpp` | Owning reconstructed nodes, identities and retained recovery definitions. |
| `identity.hpp` | Allocate 32-bit identity tokens and look up logical identities. |
| `options.hpp` | Validate and normalize the envelope, body scheduling and identity policy in `CGraphOperationPlan`. |
| `records.hpp` | Obtain physical records and validate their names, identities and staging limits. |
| `recovery.hpp` | Scan typed reference constraints and infer one native base per unresolved class. |
| `inline_write.hpp` | Emit first-encounter definitions and original opaque references. |
| `write.hpp` | Stage table bodies and dispatch to the physical envelope; public graph export. |
| `read_session.hpp` | Single-use graph reader: owns directory, population, Context bindings, authorization, construction, body scheduling, recovery and rollback. |
| `read.hpp` | Resolve the plan, dispatch into the scoped reader and expose strict/permissive entry points. |

### Tree and forest reconstruction

Paths are relative to `include/lo6rs/tree/`.

| Header | Responsibility |
|---|---|
| `framing.hpp` | Ordinary/custom body hooks and unknown-class framing eligibility. |
| `capture.hpp` | Retain exactly the consumed root bytes for nonseekable recovery. |
| `discovery.hpp` | Capture structural evidence and narrow unresolved class populations before placeholder construction. |
| `read_session.hpp` | Install construction callbacks and retain owning instances through finalization. |
| `read.hpp` | Read one root or a bounded forest; strict/permissive entry points. |
| `write.hpp` | Stage a complete tree/forest, rejecting repeated identities across all roots. |

### Shared reconstruction internals

`detail/reconstruction_context.hpp` rejects existing traversal state and prepares
the operation-local read context for outer population finalization;
`detail/unknown_class_policy.hpp` owns native-base narrowing and unknown-class
allowlist rules; `detail/recovery_scan.hpp` traverses recognized collection
children and dynamic-property entries without decoding native values. The
pointer and embedded-object grammar remains specific to graphs or trees.
`detail/bounded_stream.hpp` enforces physical byte budgets, and
`formats/graph_table.hpp` implements the physical positional table. None of
these common mechanisms requires the graph ownership engine.
