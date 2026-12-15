# Asset contexts and compatibility environments

A `serialization::CAssetContext` is a reusable, independently owned environment
for loading assets from a particular source or version. It is distinct from
`serialization::CContext`, the synchronous codec-facing operation context.
Attach an asset environment to reusable `CSerializationOptions` with
`setAssetContext(asset_ptr)`. Without an asset environment, the standalone
policy remains strict by default. See [serialization options](serialization-options.md).

This implementation deliberately does not redesign `CType`, change the native
wire formats, or introduce new ILCPL dependencies.

For a step-by-step historical format workflow, see [advanced programming workflows](advanced-workflows.md#4-select-the-physical-plan-and-effective-class-separately).

## Owner-approved contextual class definitions (2026-12-09)

The primary use case is a **multi-game editor**: games sharing engine ancestry
can have different, non-monotonic class definitions. A game released later
need not use newer versions of every class. Maintain one native C++ class
where storage and behavior allow it, and compose each game's context from
independently reusable per-class compatibility shims. Chronological migration
within one game is a secondary use case, not the model for all compatibility.

A selected shim is the exclusive effective class description (class identity,
field list, mappings and presentation) for that class in the context. It is
not an extra candidate, a native-first fallback or a global class mutation.
A native-only representation inconsistent with the selected shim must fail,
even when permissive recovery is enabled. Distinguishable representations
must not be silently substituted; indistinguishable bytes cannot establish
provenance. A context can reuse the native definition for unshimmed classes;
base-class contributions are resolved independently. Only the application
may change the selection. A permissive mode or a narrower explicit policy is
already authorization for covered recovery; no redundant callback or automatic
mode escalation. Recovery must not replace an installed shim.

Property editors and contextual inspection must use the same effective
class definitions as persistence: enumerate only applicable fields in the
shim's order, use contextual names, labels, constraints and interaction views,
and support mapped/synthetic properties when accessors are available. Native
runtime reflection stays unchanged; an explicitly native editor is a separate
view. Nested navigation, validation, undo/redo and rollback must preserve the
context and unrelated native state. Physical codec changes alone must not
change the editor's semantic interface. Independently addressable objects keep
their native identity, even when the contextual class name changes.

These are requirements, not a claim that all existing profiles, recovery
paths or editor backends already implement them. See the release roadmap for
qualification and remaining work.


## Choose the right kind of context or declaration

Historical data often requires both its physical encoding and its historical
class layout. They are separate inputs to reconstruction.

| Question | Mechanism |
|---|---|
| How are bytes, strings, field boundaries and sections encoded? | [Prepared physical profile](physical-profile-guide.md) |
| Which application operation or class-specific representation is requested? | [Named serialization modes](named-serialization.md) |
| Which historical class names, field mappings and local class definitions apply? | `CAssetContext` and its authorized compatibility selections |
| How can an explicitly defined local class layout be stored and installed? | [Portable runtime-class declarations](schema-definitions.md) |
| What can be retained when a definition is unavailable? | [Unknown recovery](unknown-recovery.md), subject to the selected physical format |

For a new asset source, establish the physical plan from independent format
evidence, then supply or install the appropriate schema in its asset context.
A version signifier can help the application select a compatibility mapping,
but it supplies neither a physical plan nor a missing class definition. Do not
use permissive loading as an automatic retry for an arbitrary failed read.

## Three modes and an explicit permission ceiling

| Mode | Class definitions | Compatibility profiles | Discovery |
| --- | --- | --- | --- |
| `STRICT` | Published compiled native definitions | None | Reject |
| `TRANSLATED` | Native plus explicitly supplied local classes | Bidirectional field, class-name and whole-class mappings | Reject |
| `PERMISSIVE` | Native plus explicitly supplied local classes and recovered logical classes | As in translated | Retain unknown fields/classes and supported alternate values; reconcile missing/reordered known Binary fields where supported |

A context constructed with just a mode has that mode as its ceiling. To start
strict but permit relaxation, specify a separate ceiling. Transitions are
monotonic (`STRICT` to `TRANSLATED` to `PERMISSIVE`, or directly to
`PERMISSIVE`), and require application authorization. The application may explicitly authorize a transition in its registered
callback after receiving a version signifier; a format may expose the hook,
but LO6RS must not choose a transition from the version on its own. A parse
error does not by itself authorize a mode change. A permissive mode is already
authorization for its supported behavior; a callback is not required for each
individual occurrence. A permission ceiling is not an active mode. Bounds,
duplicate keys, depth and byte limits,
construction checks, graph identity checks, and safe native assignment remain
mandatory in every mode.

```cpp
#include <lo6rs/serialization.hpp>
#include <lo6rs/tree.hpp>

using namespace lo6rs::serialization;

CSerializationOptions options;
options.knowledge().m_pAssetContext = std::make_shared<CAssetContext>(
    CompatibilityMode::STRICT, CompatibilityMode::PERMISSIVE);

// Reuse options with the same environment for additional assets.
// Unlike the explicit read_tree_strict() wrapper, the ordinary read_tree()
// entry point allows an authorized transition in the associated environment.
```

The `read_object`, `read_tree`, `read_tree_section` and `read_graph` operations
accept attached environments. The compiled document facade also provides
`readObject`, `readTree`, `readTreeSection`, and `readGraph` without a fixed
strict/permissive suffix. Explicit `*Strict` entry points require a strict-only
context; `*Permissive` entry points require a permissive context if attached.
Legacy unattached options continue to behave as before. Do not combine an
attached context with the old `m_profiles`, explicit unknown-recovery flags or
the process-global `m_loadGraphClass` registration hook.

## Version discovery during a read

Use `read_asset_document` to include an application-specific document header
and its payload in the same compatibility transaction. For example, after
reading the version in the supplied reader, select the historical profile and
read the remaining tree:

```cpp
// The application has registered CCharacter's "v1" compatibility profile.
auto root = read_asset_document(input, options,
    [](std::istream& stream, const CContext& active) {
        unsigned version = 0;
        if (!(stream >> version))
            throw CError("missing document version");
        if (version == 1) {
            active.transitionCompatibility(CompatibilityMode::TRANSLATED);
            active.selectCompatibility(CCharacter::GetStaticClassInfo(), "v1");
        } else if (version != 2) {
            throw CError("unsupported document version");
        }
        return read_tree(stream, format<CText>(), active);
    });
```

An optional `m_prepareAssetRead` callback is invoked once at the beginning of
the outer transaction; it is not itself a notification of a parsed version.
Format-specific header hooks can notify the application with the version and
the active `const CContext&`. The application decides whether to request a
transition, select class profiles, or install a local class. The physical
serialization plan remains fixed throughout the read or write. There is no
mandatory embedded schema or built-in version-to-class mapping.
Choose the relevant profile before class-name resolution and field binding.
A profile is fixed once selected within an environment; use a separate context
for a different source schema. A transition affects subsequent processing; it
does not retroactively reinterpret bytes already consumed or class records
already authorized by a graph discovery pass.

For a compiled physical format, the application's envelope reader can decode
a version with a preselected index codec, invoke an optional application
callback with the decoded value and the active context, and call
`compiled.readTree(stream, active)` (or the appropriate graph reader).
Compile the format and choose the envelope codec before the operation. Neither
`read_asset_document` nor the compiled reader selects a compatibility profile
from that version. An absent or observing-only callback does not itself change
compatibility mode or profile selections; an application may reject an unknown
version, or accept it if the
remaining document is valid in the current context. The byte budget covers
the envelope and payload together. If a callback, the nested reader, or the
application's subsequent validation fails, the outer transaction does not
publish its staged context changes. It does not undo external callback side
effects or rewind the input stream.

The `configured_version_notification()` acceptance test in
`tests/asset_context.cpp` exercises these contracts using two synthetic
historical class aliases and distinct field layouts, one fixed compiled
Binary plan, independent contexts, and byte-exact writes through the selected
target contexts. It does not require embedded portable runtime schemas or
establish compatibility with a real historical asset format.

### Application authority over Binary mismatches

Mechanical compatibility is not permission to import data. The consuming
application is the final authority on whether a different schema or version
is acceptable, but an application-selected input policy is already permission
for the behaviors it allows. LO6RS neither promotes the mode automatically
nor asks for approval again when the active policy covers the discrepancy.
A ceiling is permission to request a transition, not permission to recover.

When a per-class shim is selected, its composed named physical schema must
match exactly; recovery and mismatch callbacks cannot substitute a native
schema for it. The current dictionary implementation conservatively requires
the entire flattened body to match if a shim is selected anywhere in its
inheritance chain. Named Text requires the selected fields (order is not
significant), rejecting undeclared and missing fields even in permissive mode.
An excluded native class spelling cannot be recovered as an unknown class
when no effective class matches it. Selected bodies currently reject retained
unknown or dynamic fields rather than silently discarding them. Positional
formats without schema evidence cannot distinguish different definitions
that produce identical bytes; the selected definition still controls reading.
Unknown-class placeholder construction and replay through a shimmed native
base now reject before unknown-class authorization or a custom placeholder
factory can run. A factory returning a more derived, shimmed class also
rejects before attaching the recovered identity. Standalone native structural
Text definitions reject selected shims anywhere in their inheritance chain
before construction. Supplied Text layout evidence for a selected shim must
match even under an advisory layout policy. Other custom and opaque
reconstruction paths still need qualification.

For classes without a selected shim, the ordinary embedded-class Binary
dictionary distinguishes three cases:

- An exact schema match, including an explicitly selected historical profile,
  needs no mismatch callback.
- Additional fields and supported alternate value types are governed by the
  existing unknown-field and typed-recovery policies. If those policies permit
  the operation, the schema callback is not invoked for that discrepancy.
- Missing or reordered known fields are permitted by an explicitly selected
  `PERMISSIVE` asset mode, the explicit permissive reconstruction entry point,
  or the narrower `CSerializationPolicy::m_bAllowBinaryKnownFieldMismatch` option. Otherwise
  a mechanically reconcilable known-field discrepancy requires one-shot
  `CSerializationPolicy::m_authorizeBinarySchemaMismatch` approval. An ignore-unknown-fields
  option alone does not authorize missing known fields.

```cpp
CSerializationOptions options;
options.policy().m_authorizeBinarySchemaMismatch = [](const CBinarySchemaMismatch& evidence) {
    // Example policy: approve exactly one historical layout of a known class.
    return evidence.m_className == "Character" &&
           evidence.m_stored.size() == 1 && evidence.m_expected.size() == 2 &&
           evidence.m_stored[0] == evidence.m_expected[0] &&
           evidence.m_expected[1].m_name == "Maximum Health";
};
```

A `CBinarySchemaMismatch` exposes the serialized class name and ordered
flattened stored and expected layouts, including inherited fields and physical
type descriptions. Approval permits only the mechanically available known-field
reconciliation. It does not change mode, install a decoder, waive EXACT schema
evolution, authorize otherwise prohibited unknown-field or type recovery, or
bypass class/identity checks, resource limits and value validation. To reject
an otherwise permitted discrepancy, choose a narrower input policy instead
of enabling broad permission and expecting this callback to veto it.
Rejection occurs before caching the class field plan or decoding its body;
native assignments and staged context state are not published. The decision
is cached only for that class in that read session, not across documents.
Evidence spans are borrowed for the synchronous call. Callbacks must not
mutate the selected schema or retain the borrowed evidence. Applications that
need to choose a different mode or physical plan can use the active-context
header hooks described above or explicitly retry with a different policy after
a failed operation; the library does not perform that retry on their behalf.

For `VERSIONED_EXTERNAL` Binary, `m_authorizeBinaryVersionMismatch` receives
the serialized name and the stored and expected unsigned 32-bit versions. No
callback means rejection, even in permissive mode: an external version number
does not establish the physical layout. A positive response attests that the already chosen
physical layout is appropriate for that version; it does not select a new
layout. Use the application envelope/version notification above when a version
needs a different profile or decoder. Other unsupported layouts and failed
digest evidence remain hard errors. These two hooks do not replace the existing
Text runtime-schema mismatch or application envelope policies, and do not
constitute a general compatibility callback for every format.

The Text runtime-schema envelope also supports a per-known-class layout
mismatch callback (`withClassLayoutMismatchHandler`). It supplies the
historical and effective current layout and the active context. The host may
select a contextual profile for the reported class and request revalidation,
explicitly accept the evidence discrepancy, or reject. This is not permission
to change an already resolved class identity or another class's selected
profile. Compatibility ceilings, immutable native bindings and transaction
rollback remain in force. The supplementary coverage policy calls this hook
lazily for encountered known classes before field binding; exact coverage
checks the inventory first. See [stream formats](stream-formats.md) for the
separate coverage, installation and mismatch policies.

Nested readers share the transaction. A successful outermost read commits its
mode, selections, classes and observations together. A failed read discards
all staged context changes, including a failed outer framing or extent check.
The ordinary object reader retains its native-property rollback contract.
`read_asset_document` bounds input by `m_maxGraphBytes`; its callback must not
publish a constructed graph or perform irrevocable external mutations before
success. It cannot roll back arbitrary application callback effects. The
context is single-threaded, and reentrant independent reads or external
mutations of the same environment while a read is active are rejected.

Text runtime-schema forest envelopes return owning roots only after the
entire framed section succeeds. Direct-object envelopes validate framing,
selected class identity, schema and exact body consumption before committing
registered fields. When a direct read participates in an already active outer
asset transaction, the caller must keep the destination private until outer
success; a later outer failure rolls back context state, not successful native
assignments made by an earlier nested read. No nested savepoint is implied.

## Translation and contextual class definitions

Use `CAssetContext::select(GetClassInfo, profileName)` for an existing compiled
profile, or `select(GetClassInfo, CCompatibilityProfile{...})` for a profile
owned by this environment. The latter can supply an alternate serialized class
name and `CSerializedField::adapt` pairs for reading and writing old fields.
`CContext::selectCompatibility` supplies the same functionality within a read
transaction. The profile's field mappings are validated before publication.
Application callbacks retain their existing staged assignment and validation
contracts. For fields that must be converted together, use
`CClassTranslation::between<Native, Source>(project, apply)` as the fourth
member of `CCompatibilityProfile`. Declare all fields in that profile as
`CSerializedField::adapt<Source, T>` entries. One private source object per
participating class profile is created before the body is read; all fields are
staged into it, and the converter runs once after the entire body is parsed.
The native object's registered properties are snapshotted before the converter
runs; a throwing converter or subsequent validation restores them. The writer
projects the native object to a private source object once per profile before
emitting fields. For example, two historical integer fields can populate one
bounded native integer without intermediate invalid native values.

The source object is scratch storage, not a graph node. Graph references in
its fields resolve through the actual document identity session; a converter
must retain or copy the intended native ownership/reference values, not clone
those graph targets. A write projection must refer to live native graph targets
whose lifetime extends through the entire document write, not allocate a new
short-lived graph node or point into its scratch object's embedded members.
Callback side effects outside registered object state cannot be rolled back.
A profile with missing callbacks or a mixture of source adapters and direct
native members is rejected; inherited profiles are independently staged.

`CAssetContext::addClass` publishes an owned `CClassInfo` or
`CRuntimeDefinedClass` with a compatible factory in this context only;
`CContext::addCompatibilityClass` stages the same operation inside a read.
The parent must be a published native class or another class owned by this
environment. Local classes are not appended to the global registry. Two
contexts may have distinct definitions under the same name; a deliberately
installed local name takes precedence over a native name only in its context.
Factory results must implement the declared descriptor and storage contract.
Local objects retain the descriptor, and local child descriptors retain their
parent, so destroying an environment does not invalidate retained instances.
Generated runtime bridges also retain their local descriptor when constructed
directly. Do not store borrowed metadata pointers past their owner lifetime.

## Independent resource catalogs

Bind catalog instances explicitly, rather than changing a process-global
accessor to point at a different asset set. For example (with the application's
existing `Images` catalog and `ImageRef` alias):

```cpp
auto left = std::make_shared<CAssetContext>();
auto right = std::make_shared<CAssetContext>();
// Images is a DynamicResourceList, with its own dependency tag.
auto leftImages = std::make_shared<Images>(
    CName{"images", "Images"}, Images::Edges{}, CAsciibetical{},
    ListRegistration::CONTEXT_LOCAL);
auto rightImages = std::make_shared<Images>(
    CName{"images", "Images"}, Images::Edges{}, CAsciibetical{},
    ListRegistration::CONTEXT_LOCAL);
// Populate names and loaders independently before constructing references.
left->bindCatalog(leftImages);
right->bindCatalog(rightImages);
CSerializationOptions readLeft;
readLeft.setAssetContext(left);
```

One concrete catalog type (including its tag) can be bound per context. Bind
before reading assets or stage the binding with `CContext::bindCatalog` in a
version-header transaction. Catalog bindings are permitted in strict mode:
they select asset identity, not a different class schema. `CONTEXT_LOCAL` lists
are not registered globally and may have the same name in different contexts.
Frozen snapshots share their original catalog instances; freezing schema does
not freeze asset payloads, residency, counts, or entries.

`CResourceIndex` now remembers its actual catalog, including shared ownership
for context-bound values. Its C++ representation is no longer a four-byte
integer, although persistent names and their wire encoding are unchanged.
Copying, moving, borrowing, assigning, editor navigation and typed scripting
property access use the retained catalog. Direct construction can specify the
catalog explicitly, for example `ImageRef(id, leftImages)`. Constructors
inside a synchronous read also see the selected catalogs. A nonnull reference
cannot be emitted into an attached environment that resolves its tag to a
different catalog. An unattached context retains legacy name-based behavior.
The reflected ordinary named-list descriptor
`contextual_list_item_type(&nativeAccessor)` uses `CContextListIndex<Tag>`
for analogous owned identity. `CListIndex<Tag>` remains a four-byte positional
value; legacy `list_item_type` refuses a contextual binding rather than lose
its identity.
Use the semantic named-list descriptor to serialize `CContextListIndex<Tag>`;
a bare `value_type<CContextListIndex<Tag>>()` rejects reads and writes rather
than interpreting the value as a positional number. A rejected bare read leaves
the stream position and retained catalog unchanged.

Context-owned lazy loaders should explicitly capture their dependency catalog
owners or deserialize with the appropriate context; native construction outside
such a scope does not magically select a bubble. Avoid callbacks that capture
their own catalog or owning context strongly. Catalog payloads with retaining
same-catalog references must be explicitly purged according to the existing
cycle-collection policy before dropping the last external owner; shared
catalog ownership does not collect ownership cycles. The transaction covers
catalog selection, not arbitrary changes to a catalog's contents or loaders.

## Permissive storage and contextual evidence

An ordinary, named, self-delimiting Text field is first decoded and checked
against its native scalar descriptor. If that fails, the reader can retain a
losslessly proved scalar alternate value. The initial built-in candidates are
signed 32-bit and 64-bit integers, unsigned 64-bit integers, double, Boolean
and string. Only types supported by the application's configured format
inventory are instantiated as candidates. No speculative native setter is
executed. Malformed or unrepresentable scalar inputs are rejected if no
lossless candidate exists.

For a byte property with a native default of 50 and an allowed range of 1–100:

| Input | Native member | Effective reflected property |
| --- | --- | --- |
| 75 | 75 | native byte 75 |
| 300 | 50 (or existing valid value) | supplemental int32 300 |
| `"unlimited"` | unchanged | supplemental string |

A valid subsequent load removes that object's supplemental override and uses
the native field again. No sentinel is required: supplemental storage is
present only on objects that need it. Native storage is deliberately left
unchanged when the native semantic descriptor rejects a value, even if its
machine representation has enough bits. Automatically bypassing native
range constraints could violate application invariants; a future relaxed
native-storage binding needs an explicit safe contract.

The supplemental value is immutable [CFallbackValue](fallback-values.md) storage
in the object's retained generic-property data. Its four canonical alternatives
retain the original descriptor and use an owned native box for compound values. It is associated with the original native
property descriptor, not a second public property name. The effective
`reflected_property` / `reflected_properties` interfaces expose the original
programmatic and display names, alternate type, value and presentation policy.
`CReflectedPropertyView::overridden()` distinguishes this storage. The native
`CProperty` APIs and compiled C++ members still expose actual native storage.
The editor and scripting session use the effective property view; typed
edits and editor undo/redo work without truncation. Raw generic replacement
or erasure of a known override is rejected. Editing an override does not yet
automatically collapse it into native storage; a valid reload does.

Unknown named scalar fields in supported Text are also promoted when lossless
inference succeeds. Other unknown values and classes retain the existing
opaque-token and compatible-placeholder mechanisms. Unknown classes still
require an appropriate native base and available placeholder factory. A
context retains immutable `CUnknownPropertySet` observations, including
class/format identity, optional per-instance fields, associated native property
when applicable, and alternate type/range evidence. Previously read objects
retain their own values and descriptors. This is a contextual overlay, not
mutation or cloning of the compiled `CClassInfo`/`CType` hierarchy. Observation
references returned by `observations()` are borrowed until context mutation;
copy the shared owners if they need to survive a later read. The constructor's
third argument caps retained population/field records (default 4096), in
addition to per-document parser limits.

The standard compiled Binary framed dictionary profile can now recover scalar
fields using their embedded source schema. Supported source layouts are Boolean,
string, signed/unsigned 8/16/32/64-bit integers, and IEEE float/double, when
available in the configured codec inventory. Both the physical source layout
and bounded payload are checked before promotion. An alternate storage value
retains its actual source width and signedness, even if it might also fit a
native member. Unknown primitive fields can likewise be promoted. No type is
inferred merely from a byte count. Editing a typed Binary field validates the
new value and retains document provenance; the typed value is authoritative
and its actual dictionary-dependent bytes are generated on write, with undo/redo
restoring the complete original field snapshot. A mismatched retained layout
without a typed override is rejected rather than emitting the wrong width.
The ordinary unframed positional Binary/Wire codecs do not support that
recovery. Non-scalar opaque recovery still requires its original provenance.

### Explicit compound overrides

A property can have additional context-local, value-only descriptors, including
points, rectangles, arrays, sequences, maps and discriminated variants, without
changing its declared native type. Register the alternatives explicitly in a
permissive context; no arbitrary compound type is guessed from raw bytes.
For example, if `CShape::position` is a reflected `CPoint2<int>` with native
coordinate constraints 0–10:

```cpp
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/serialization/property_overrides.hpp>

using namespace lo6rs;
using namespace lo6rs::serialization;

CSerializationOptions options;
options.knowledge().m_pAssetContext = memory::make_shared<CAssetContext>(
    CompatibilityMode::PERMISSIVE);
const auto& cls = CShape::GetStaticClassInfo();
options.knowledge().m_pAssetContext->allowPropertyOverride(
    cls, "position", point_type(integer_type<int>(-100, 100)));
options.knowledge().m_pAssetContext->allowPropertyOverride(
    cls, "position", variant_type(string_type(), integer_type<int>(100, 200)));
```

The key is the exact class descriptor and its programmatic property name,
including inherited properties selected for that class. Embedded Binary
schemas describe inherited fields on their declaring class; a changed
inherited physical layout also needs a compatible registration or migration
on that declaring class before it can be re-exported. Registrations are
ordered, immutable once added, and independent of other contexts. Duplicate
or native-equivalent descriptors, unknown properties, invisible classes,
null descriptors, non-owning layouts, and reference/resource-bearing types
are rejected. Built-in structured descriptors expose child types recursively;
custom value descriptors are trusted to be independently decodable, without
hidden references, context-dependent effects or loader side effects. No
untrusted file directly installs a decoder. A version-header callback can
stage the same registration using `active.allowPropertyOverride(...)` after an
authorized transition to permissive mode. Failed reads roll back these
registrations together with other context state. The borrowed
`propertyOverrideTypes(cls, property)` span is valid until context mutation.

The native reader retains first priority. For Text, a self-delimiting captured
field can be decoded against explicit alternatives, in order, after native
validation fails; each alternate must pass the existing independent
round-trip/equivalence proof. Automatic scalar inference remains a fallback
for ordinary scalar native properties. For the standard embedded-schema
framed Binary configuration, only registered alternatives with the exact
stored layout are tried. Each candidate must decode the entire bounded
payload and validate its semantics; an explicit descriptor with the same
physical layout but stricter constraints may be followed by a wider one.
The dictionary is retained, and edits use the selected alternate descriptor
when emitting the original field. Keep the relevant alternative registrations
in the writing environment for Binary replay. A variant override can change
its active alternative while retaining the ordered source layout. Other
physical configurations remain fail-closed.

The effective property view exposes the alternate descriptor and storage
without modifying the native member. A later valid native load removes the
override. Existing objects never acquire a storage allocation solely because
another object needed an alternate representation. The frozen snapshot retains
its explicit descriptor registrations and observed evidence. It rejects an
unobserved alternate descriptor, but a previously observed compound descriptor
continues to allow its declared constraints; this does not infer element-wise
minima, maxima or observed variant-arm restrictions. Scalar evidence continues
to enforce its exact observed ranges.

The writer preserves the original wire field, selecting the supplemental
representation instead of emitting the native fallback or an extra field.
The same source schema and compatible opaque representation are required.
Strict and ordinary translated environments reject recovered fields on write;
permissive and compatible frozen environments can preserve them. Unsupported
conversion to a different physical format fails rather than truncating data.

## Freeze a learned environment

```cpp
CSerializationOptions compatibility;
compatibility.knowledge().m_pAssetContext = options.knowledge().m_pAssetContext->freeze();
auto inspected = read_tree(otherInput, format<CText>(), compatibility);
```

`freeze()` creates an independent, non-learning translated context sharing the
immutable definitions, profiles and observations known at that point. The
frozen reader rejects previously unknown recovered classes, field names,
typed alternatives, and numeric values outside its observed alternate ranges.
It cannot add classes, select new profiles or transition to permissive mode.
For previously opaque values, only the existing field identity and structural
parser constraints are known; freezing cannot invent semantic constraints for
an uninterpreted value. Numeric evidence for the initial scalar candidates
uses exact native bounds rather than a potentially lossy long-double
conversion. Neither successful nor failed reads teach the original context.
Frozen writes are checked against the same observed class/field/type/range
contract. Application code must review learned schema evidence before trusting
it for a new data source; permissiveness is not authentication of input.

## Scope of this implementation and remaining work

The runtime asset environment is now usable independently of the semantic type
redesign. The remaining semantic and physical-representation boundaries are:

- The pre-existing title-wide dynamic-property tag schema remains global.
  Discovered overrides and unknown scalar properties use independent
  per-object supplemental storage instead of registering tags globally.
- Automatic incompatible-value recovery supports named Text scalar values and
  the standard compiled Binary framed dictionary's primitive source layouts.
  Explicit value-only compound alternatives are supported as described above.
  Automatic discovery of new compound/enum/bitfield schemas, positional fields,
  and custom physical codecs still needs format-specific capture/conversion or
  explicit translation profiles. Recovery cannot safely infer an unframed or
  undocumented layout.
- Unknown logical classes remain compatible native placeholders with retained
  contextual evidence, not automatically generated executable native classes.
  Class-wide semantic type replacement and independent
  durable serialization of context definitions belong to the upcoming CType
  and serialization-component work. Supported scalar objects already
  round-trip into a fresh permissive environment without the original
  process-local observations; `freeze()` provides an in-memory reusable
  non-learning profile.
- Native behavior directly accessing a member sees its native representation.
  Safe relaxation of native validation needs an explicit storage-binding
  contract; it is not inferred merely because the underlying integer fits.
- Scope is single-threaded. Caller-owned loader side effects and shared
  catalog/payload ownership cycles need the explicit lifetime contracts above.
  Toolkit adapters, native script engines and general compound recovery still
  need broader integration testing.

Explicit `variant_type` descriptors now support native `std::variant` fields,
but do not change the separate storage of contextual overrides. A recovered
property still exposes its effective concrete descriptor through the reflected
property view; a native member address is never reinterpreted as a variant.
Explicit compound overrides are now available, while automatic compound
schema inference and full independently persistent compatibility-environment
replacement remain separate work. [Portable runtime-class declarations](schema-definitions.md)
now cover explicit runtime classes and supported property descriptors. See [semantic types](semantic-types.md#discriminated-variants).

Use the existing context architecture as the basis of the remaining CType work;
expand format recovery according to real acceptance fixtures rather than
creating a new standalone schema wire format ahead of complete schema semantics.
The [live self-reflection foundation](self-reflection.md) now exposes the
actual context-owned descriptors while keeping them read-only to ordinary I/O.

## Verification

The strict-CI main (`fe01612`) and initial context commit (`f7d0c99`) are
both ancestors of the merged main. The prior context branch was based on
`ca74f64` because the later strict-CI bundle was not mounted in that session;
it was recovered from the file library for this pass. No user cherry-pick is
necessary. New regression cases were established before implementation for
catalog isolation, ordinary named lists, typed Binary scalar recovery and
editing, and whole-class translation. The focused suites cover successful and
failed operations, frozen-mode rejection, retained catalog and class lifetime,
whole-class conversion and rollback, shared graph identity, Binary scalar
byte-exact round trips and editor history. See [testing](testing.md) for
suite names. Full external CI and pinned formatting/reference generation
remain separate qualification steps.

Final verification for this pass: all 26 selected core CTest suites rebuilt
and passed with Clang Debug and `LO6RS_WARNINGS_AS_ERRORS=ON`. The focused
asset-context suite also compiled and passed with GCC, using
`-Wall -Wextra -Wpedantic -Werror`. Public type naming and style guards passed;
the Python CI helper inventory reported 81 passes and two skips. Optional SDK
adapters, native MSVC/Apple Clang, the complete external build matrix, pinned
formatting and generated reference updates have not been qualified here.
