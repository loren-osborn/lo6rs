# Named serialization modes and class policy

Use a named mode when an application wants to ask an object to save or load
in an application-defined representation, rather than passing a physical
codec at every call site. The mode is a request; the selected compiled plan
is the representation used for that operation. Neither a mode number nor a
class policy is a file-format identifier or a version tag.

See [advanced programming workflows](advanced-workflows.md#4-select-the-physical-plan-and-effective-class-separately)
for a comparison of mode selection, physical component registries, compatibility
contexts and recursive grammar definitions.

## Choose the right interface

| Interface | When to use it |
|---|---|
| `CObject::serialize` / `deserialize` | The application knows the mode and already has a destination object when reading. An exact-class application override wins; otherwise the object's virtual policy chooses the plan. |
| `CPreparedSerializationPlan` | The application knows the physical plan: a complete document (object, tree, forest or graph), or an exact structural body (direct object only). |
| `format<CText>()`, `format<CBinary>()`, `format<CWire>()` | The application needs a native format contract, including legacy packed Binary. |

The named registry starts with the three **compiled document defaults**,
not the three native `format<F>()` objects. In particular, mode `BINARY`
uses dictionary Binary, whereas `CDocumentConfiguration::packed()` is a
separate positional representation. See [stream profiles](stream-formats.md#default-document-profiles).

## A complete application example

This program defines two application modes. The requested archive mode is
normally Text, but a record chooses a compact packed plan instead. It rejects
the standard Text request. The same override is called for reading and
writing, including through a `CObject` reference. The assertions cover
successful reconstruction, following bytes, invalid modes and rollback.

<!-- lo6rs-example: named_modes -->

```cpp
#include <lo6rs/lo6rs.hpp>
#include <cassert>
#include <cstdint>
#include <sstream>
#include <utility>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

using namespace lo6rs;
using namespace lo6rs::serialization;

enum AppMode : unsigned int { ARCHIVE = 100, COMPACT = 101 };

struct CRecord : CObject {
    std::int32_t m_value = 42;
    LO6RS_DECLARE_CLASS(CRecord, CObject);

    CSerializationRegistry::Plan
    selectSerialization(unsigned int mode, const CSerializationRegistry& registry,
                        CSerializationRegistry::Plan plan_ptr) const override {
        if (mode == DefaultSerializationTypes::TEXT)
            return {}; // Reject before I/O.
        if (mode == ARCHIVE)
            return registry.lookup(COMPACT);
        return CObject::selectSerialization(mode, registry, std::move(plan_ptr));
    }
};
LO6RS_BEGIN_CLASS_NAMED(CRecord, "Record", "Record")
    LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<std::int32_t>());
LO6RS_END_CLASS()

int main() {
    CSerializationRegistry registry;
    registry.registerMode(ARCHIVE, CDocumentConfiguration::text());
    registry.registerMode(COMPACT, CDocumentConfiguration::packed());

    CRecord source, destination;
    const CObject& object = source;
    const auto bytes = object.serialize(ARCHIVE, registry);
    assert(bytes == registry.lookup(COMPACT)->encodeObject(source));
    std::istringstream input(bytes + "!");
    destination.m_value = 0;
    destination.deserialize(input, bytes.size(), ARCHIVE, registry);
    assert(destination.m_value == source.m_value && input.get() == '!');

    // Invalid requests must not consume any bytes or replace the value.
    for (unsigned int mode : {static_cast<unsigned int>(DefaultSerializationTypes::TEXT), 999u}) {
        std::istringstream rejected(bytes);
        bool rejected_bool = false;
        try {
            destination.deserialize(rejected, bytes.size(), mode, registry);
        } catch (const CLegacyException&) {
            rejected_bool = true;
        }
        assert(rejected_bool && rejected.tellg() == 0 && destination.m_value == 42);
    }
    std::istringstream truncated(bytes.substr(0, bytes.size() - 1));
    destination.m_value = 7;
    bool rejected_bool = false;
    try {
        destination.deserialize(truncated, bytes.size(), ARCHIVE, registry);
    } catch (const CLegacyException&) {
        rejected_bool = true;
    }
    assert(rejected_bool && destination.m_value == 7);
}
```

Save the program as `named_modes.cpp` and build from the repository root:

```sh
c++ -std=c++20 -Iinclude -Iembedded/ilcpl/include named_modes.cpp -o named_modes
./named_modes
```

The [build guide](build.md) describes installed CMake targets and the current
MSVC requirements. As with the other standalone examples, the allocator and
metadata provider definitions belong in exactly one translation unit. The
example is also extracted and run by the repository's documentation tests.

## Registry lifetime and errors

The application owns each `CSerializationRegistry`. Every instance begins
with `TEXT = 0`, `BINARY = 1`, and `WIRE = 2` in one `unsigned int` ID space.
Choose additional nonconflicting IDs for your own enums; convert scoped
enums explicitly. `registerMode` rejects an existing ID, including a standard
mode. `replaceMode` deliberately replaces an existing mapping; it rejects an
unknown ID. Both operations prepare the configuration before installing it,
so failed preparation leaves a previous mapping intact. `lookup` returns an
owning `shared_ptr<const CPreparedSerializationPlan>` snapshot; an older snapshot
remains valid after replacement. Configure before sharing a registry;
concurrent mutation requires external synchronization. Calls without an
explicit registry use the read-only standard registry. Pass a `CContext` to
the overload that also takes the registry if you need operation limits,
compatibility settings or external bindings.

## Application overrides of class defaults

For a known mode, `CSerializationRegistry::select(object, mode)` first looks
for an exact-class application override. If one exists it wins, even over a
class's virtual rejection. Otherwise the existing `selectSerialization` hook
runs with the ordinary mode plan. No class metadata or global registry is
mutated. Use separate registries for different applications or historical
representations of the same class.

Choose the registration operation by what you want to install:

| Intent | Install | Replace an existing override |
|---|---|---|
| Use an independent compiled document configuration for one exact class | `registerClassDocument(mode, cls, configuration)` | `replaceClassDocument(mode, cls, configuration)` |
| Use a custom direct structural body | `registerClassLayout(mode, layout)` | `replaceClassLayout(mode, layout)` |
| Bypass the virtual policy and use the ordinary mode as it exists now | `registerOrdinaryClassMode(mode, cls)` | `replaceOrdinaryClassMode(mode, cls)` |

A structural layout already identifies its exact target class; no second
class argument is needed. Ordinary mode registration and replacement
(`registerMode`, `replaceMode`) affect the mode map, not the installed
class overrides. The ordinary class override retains a snapshot rather than
following future mode replacements. Use `replaceOrdinaryClassMode` to refresh
that snapshot explicitly, without an intermediate removal.

- A failed replacement leaves the old plan installed. `removeClassMode(mode, cls)`
  restores virtual selection. Duplicate registration and missing replacement
  or removal reject.
- `lookupClassOverride(mode, cls)` can resolve the application's fixed choice
  before constructing an object. A null result means no override; it does not
  indicate rejection or resolve the instance's virtual policy.

The previous overloaded entry points have been removed. Use the explicit
names above so the policy choice is visible at the call site. See the
[pre-alpha migration note](pre-alpha-migration.md) for mechanical replacements.
There is no change to precedence or on-disk representation.

Class definitions must be authoritative and published. Context-local definitions
are retained while an override or structural layout borrows their descriptors.
Same-named definitions in separate contexts do not match, and overrides do not
implicitly apply to derived classes. Normal context visibility checks still
apply during execution. Prepared plan snapshots remain valid after replacement
or removal. Direct/root selection is automatic for named direct operations.
For an explicitly prepared ordered parent body, `selectInlineLayout(prototype,
mode)` applies the same precedence and snapshots an exact-class structural
body. It rejects whole-document plans; selection must be independent of unread
instance fields. See [inline reflected bodies](record-layouts.md#embed-a-reflected-class-body-inside-another-layout).
Ordinary native Text documents may opt into [nested class selection](#opt-in-nested-text-document-bodies). Bare Binary and byte-oriented Wire direct documents may opt into [bounded embedded body selection](#opt-in-bounded-binary-and-wire-embedded-bodies). Other document profiles retain their existing traversal.

Query `registry.select(object, mode)->metadataCoverage()` to inspect the actual
body's metadata mechanisms, rather than assuming a mode can preserve all
properties. Fixed bodies reject dynamic and retained metadata they cannot
represent; ordinary reflected bodies and the optional native Text suffix use
the tagged dynamic vocabulary. No
implicit fallback occurs. See [object metadata preservation](record-layouts.md#object-metadata-preservation)
for the contract and its scope.

## Policy and physical boundaries

`selectSerialization` receives a known mode, the registry and its prepared
plan if no application class override applies. An unknown ID fails before the hook runs. A subclass can use the supplied
plan, return another prepared plan, return an empty pointer to reject, or
delegate to the inherited policy. An override can choose an independent
prepared plan that is not in the registry. The application must ensure that
the reader selects the same physical representation as the writer. A choice
based on unavailable object state is not a reliable way to decode a file.

The named read operation takes a caller-supplied byte extent and an existing
object. A rejected mode consumes no input. Malformed data can consume some
of the bounded input before failing; reflected value publication follows the
selected plan's transaction contract. This is not general rollback of stream
position or arbitrary callback side effects.

For new-root tree or graph reconstruction, the host must establish the plan
before reading (for example through trusted external metadata or an enclosing
format identifier). A writer can call `registry.select(root, mode)` and then
use that plan's `writeTree` or `writeGraph` if it supports document operations;
the reader uses the matching plan's strict read operation. Structural direct
plans report `directOnly()` and reject graph/tree operations. Do not expect a virtual call on a not-yet-created
root to discover its own format. Explicit compiled APIs bypass named selection
by design; this hook is not an authorization boundary. Nested independently
bounded payloads may select a different plan explicitly. Opt-in bounded Binary and Wire embedded selection is available below for direct objects, trees, forests and ordinary table graphs.
Non-native Text profiles, new-root document-plan discovery and general mixed bit/byte graph
integration remain open. See [document operations](serialization.md#choose-a-document-operation)
and [compatibility environments](asset-contexts.md).

For storing and preparing a data-only physical declaration before selecting a
plan, see [Preparing and storing physical profiles](physical-profile-guide.md).

For a concrete built-in class rather than an application-defined fixture, see
[reflected color and application-defined representations](semantic-types.md#reflected-color-and-application-defined-representations).
The example registers a BGRA representation of `CColor` without modifying its
semantic definition or its default modes.

## Opt-in nested Text document bodies

Use the ordinary native Text **document** plan (`registry.lookup(mode)`),
not a standalone structural plan, with `registry.textDocumentContext(mode)`.
The context captures an immutable registry snapshot. The same application
policy and compatible class definitions must be available when reading.
Application overrides take precedence over class defaults; a selection of the
ordinary mode plan retains ordinary reflection. A different document plan
cannot serve as an inline body. Selection must not depend on unread values.

<!-- lo6rs-example: nested_text_document -->

```cpp
#include <lo6rs/reflected_geometry.hpp>
#include <cassert>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

using namespace lo6rs;
using namespace lo6rs::serialization;
using Point = CPoint<std::int32_t>;

struct CBoundary : CObject {
    Point m_point;
    std::shared_ptr<CObject> m_pFirst, m_pAlias;
    LO6RS_DECLARE_CLASS(CBoundary, CObject);
};
LO6RS_BEGIN_CLASS(CBoundary, "Boundary")
LO6RS_PROPERTY(m_point, "Point", object_type<Point>());
LO6RS_PROPERTY(m_pFirst, "First", shared_object_type<CObject>());
LO6RS_PROPERTY(m_pAlias, "Alias", shared_object_type<CObject>());
LO6RS_END_CLASS()

int main() {
    configure_dynamic_properties({{"string", string_type()}});
    using Mode = DefaultSerializationTypes;
    CSerializationRegistry registry;
    CReflectedRecordLayout point(Point::GetStaticClassInfo());
    auto coordinate = record_scalar<std::int32_t, CText>();
    point.textDelimitedFields('(', ')', ',')
        .value("m_x", coordinate).value("m_y", coordinate)
        .textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL);
    registry.registerClassLayout(Mode::TEXT, point);
    const auto document_ptr = registry.lookup(Mode::TEXT);
    const auto context = registry.textDocumentContext(Mode::TEXT);

    CBoundary source;
    source.m_point = Point{-3, 4};
    source.m_point.addDynamicProperty("Label", "string", std::string("Start"));
    source.m_pFirst = source.m_pAlias = memory::make_shared<Point>(5, 6);
    std::ostringstream out;
    document_ptr->writeGraph(out, source, context);
    assert(out.str().find("(-3, 4) + {") != std::string::npos);
    std::istringstream in(out.str());
    auto graph = document_ptr->readGraph(in, context);
    const auto& restored = dynamic_cast<const CBoundary&>(graph.root());
    assert(restored.m_point == source.m_point);
    assert(restored.m_point.dynamicProperty("Label").m_value.get<std::string>() == "Start");
    assert(restored.m_pFirst == restored.m_pAlias);
    assert(graph.size() == 2);
}
```

Direct object operations, owning trees (including tree sections), and inline
Text graphs support this opt-in policy. Known embedded native object values
omit the redundant class name; the reader accepts an explicit matching
canonical name or native class label. Explicit structural child bindings keep
their own exact-name policy. Newly constructed indirect objects retain the
native document's class header and factory/authorization contract. Graph
identity references retain their existing meaning. The graph discovery pass
captures a balanced selected body and its optional metadata suffix before
construction. Embedded values remain non-addressable, and aliases to them
reject. Trees reject repeated object identities.

Selected structural bodies must be exact-class, self-delimiting Text bodies;
explicit child layouts are not automatically reselected. Collections using
ordinary object descriptors inherit the context, including fixed/variable
lists, optional values and map values. Consecutive stream reads preserve
outer separators; an exhausted byte budget that cannot establish the absence
of an optional suffix rejects instead of dropping metadata. Selected bodies
inherit outer indentation and remain within the enclosing operation budget.

This initial policy is restricted to strict native Text with no asset
context, external identity/traversal services, compatibility translation,
unknown recovery, retained generic data or custom lexical profile. Selected
structural dynamic extensions require value-only types without resource or
object identity references; ordinary nonselected bodies still use the
normal document reference services. Binary, Wire and other Text profiles
reject this context explicitly. Metadata coverage remains a per-body query,
not a promise of whole-graph fidelity. No default document representation has
changed. Portable policy declarations, broader Binary/Wire integration, compatibility
bridges, and release qualification remain separate work.


## Opt-in bounded Binary and Wire embedded bodies

`CSerializationRegistry::binaryInlineContext(mode)` captures an immutable
registry snapshot for automatic selection of exact native **embedded** object
values in a strict document. The reader and writer must agree on the
mode, the enclosing plan and the selected class layouts. The outer root uses
ordinary reflection; this policy does not change the existing root selection
API. For example, given an application-defined reflected `CEnvelope` with an
ordinary `object_type<CPoint<std::int32_t>>()` property:

```cpp
using namespace lo6rs::serialization;
CSerializationRegistry registry;
registry.replaceMode(DefaultSerializationTypes::BINARY,
                     CDocumentConfiguration::packed());
const auto plan = registry.lookup(DefaultSerializationTypes::BINARY);
const auto options = registry.binaryInlineContext(DefaultSerializationTypes::BINARY);
const std::string bytes = plan->encodeObject(source, options);
std::istringstream input(bytes);
plan->readObject(input, bytes.size(), destination, options);
```

For Wire, keep its existing document plan and use `DefaultSerializationTypes::WIRE`.
Application exact-class overrides take precedence over the virtual policy. An
explicit selection of the ordinary mode keeps the existing reflected body;
a selected structural record is checked against the exact class, staged and
prefixed by its byte count (native unsigned 32-bit little endian in bare
Binary, native canonical unsigned 32-bit varint in Wire). These initial
prefix choices are fixed for this opt-in protocol. They are not another
document envelope or a change to either historical default. The selected
record uses its own declared field codecs; ordinary sibling fields retain
all configured outer value and collection services. Explicit structural
children inside a selected body retain their own prepared layouts.

The length is bounded by both `m_maxGraphBytes` and `m_maxBlobBytes`; depth,
collection and native property checks still apply. The enclosing bounded
stream prevents a selected record from consuming past its declared extent;
truncated or extra record data rejects. No failed selected decode is retried
as ordinary reflection. Publication of the surrounding object uses the
existing staged read and rollback contract. Stream position is not rolled
back on malformed data. The same value-independent selection policy is
required on the reader and writer; the prefix is not a schema discriminator.

Dictionary Binary documents support the same opt-in policy when
using an embedded class dictionary and standard length-framed field codecs.
Keep the registry's original Binary mode instead of replacing it with packed
Binary. For example:

```cpp
CSerializationRegistry registry;
const auto plan = registry.lookup(DefaultSerializationTypes::BINARY);
const auto options = registry.binaryInlineContext(DefaultSerializationTypes::BINARY);
const auto bytes = plan->encodeObject(source, options);
std::istringstream input(bytes);
plan->readObject(input, bytes.size(), destination, options);
```

The class dictionary describes a selected definite object as a
`bounded-record` shape (class name, `uint32-le-byte-count` boundary, and the
complete selected standalone record shape). A record's shape includes the
ordered physical fields, native scalar encoding and width, nested record
shapes, and recognized counted sequence boundaries. The selected standalone
body has no independent document header or dictionary; ordinary surrounding
fields and schema strings still use the outer operation's services. Exact
shape comparison rejects a different selection even when the semantic class
names match. Inspection does not require constructing native classes or
installing the selection policy.

`CStreamRecordValue<T>::binaryDescription()` returns optional physical shape
evidence. Native Binary/Wire scalars, positional/sequence record framing,
explicit reflected child bodies and counted sequences with built-in fixed32,
varuint or network-order counts provide evidence automatically. Custom
trusted value callbacks may declare their exact physical shape via the third
constructor argument (`CBinaryTypeLayout`); the declaration is a contract,
not inferred verification of arbitrary executable callbacks. If any physical
step lacks evidence, the entire record is undescribed. Other record builders
remain executable in the existing standalone/packed contexts but cannot be
advertised as dictionary-selected bodies until they have qualified evidence.
Text framing, suffixes, arbitrary local-derived steps and unqualified codecs
are not automatically described. The fixed-body metadata refusal remains.

Dictionary schema generation resolves an exact application override first;
otherwise it uses the declared class's default factory as a prototype. The
operation caches the resulting physical description (including ordinary
reflection) by exact class identity, and checks each actual embedded
selection against that cached description. This applies even to declared
element types of empty collections and absent optionals. A class without a
public default factory must have an exact override. A selector must not depend
on values that have not been read yet; a mismatching writer is rejected.
Application factories and custom descriptions remain trusted host contracts.

The supported sectioned profile requires embedded schemas, length-prefixed
fields, no custom schema-description override, no external dictionaries or
custom components/extra sections. Bare packed Binary and byte-oriented Wire
retain their earlier behavior. Mixed bit/byte Wire, Text, compatibility
profiles, asset contexts, opaque recovery and external identities remain
unsupported and reject. Nonstandard graph envelopes remain outside this
qualification. A schema is evidence for a reader
that has the matching executable layout, not a general executable layout
or portable declaration. No supplementary metadata carrier is selected by this document context.
The regression suite `lo6rs_binary_inline_bodies_tests` covers both the
prior native formats and dictionary schema reconciliation, including all five
reflected geometry classes, malformed lengths and rollback, differing field
order, empty collections, metadata rejection, snapshot stability and
value-dependent policy refusal.


### Embedded selection in trees, forests and table graphs

The same context works with `writeTree` / `readTree`, `encodeTreeSection` /
`readTreeSection`, and `writeGraph` / `readGraph` on the matching compiled
plan. For example, for a reflected `source` that owns ordinary child objects
and embeds native geometry:

```cpp
CSerializationRegistry registry;
const auto plan = registry.lookup(DefaultSerializationTypes::BINARY);
const auto options = registry.binaryInlineContext(DefaultSerializationTypes::BINARY);
std::ostringstream out;
plan->writeGraph(out, source, options);
std::istringstream input(out.str());
auto graph = plan->readGraph(input, options);
const CObject& root = graph.root();
```

Only exact native embedded **value** bodies are replaced. Factory-created
root and indirect child definitions continue using ordinary reflected bodies
and retain their enclosing class/identity headers. A selected body has no
independent graph identity or class header; its declared native type and
agreed layout identify it. References remain in ordinary surrounding fields.
The traversal observes the outer selected object and all explicit structural
children without forwarding reference discovery/resolution into detached
record codecs. This preserves tree definition limits, graph identity and
shared ownership, class authorization, and rejection of references to
embedded values regardless of encounter order. Dictionary traversal also
checks the declared class before preparing its schema prototype.

The reader constructs ordinary graph nodes through the enclosing graph
session, and selected embedded records decode in private staging values.
Malformed selected extents reject the document; graph rollback restores
previous node snapshots and breaks already reconstructed owning cycles.
Tree and graph validation failures before emission do not publish staged
output. The stream itself is not rewound after malformed input. The byte
budget and count limits retain their existing meanings: graph node limits
count independently addressable nodes, and record collection/depth limits
apply to embedded values. Tree object limits count embedded definitions too.

Supported graph envelopes are the existing positional table and standard
streamed table component. No new graph envelope, dynamic reference-bearing
structural record, opaque recovery replay, custom graph component, or
selected root-definition representation is introduced. Packed/Wire peers
must still agree on a value-independent selection policy; dictionary Binary
additionally verifies physical schema evidence. A supplied observer or
identity callback is not an independent compiled document context.

The traversal tests cover direct/tree/forest and graph use on all three
profiles, ordinary child construction, shared ownership, graph replay,
class denial, global tree definition limits, truncated input, metadata
refusal, references into selected nested geometry in both encounter orders,
malformed final body after constructing an owning cycle, and complete
rollback of that cycle. Existing default serialization remains unchanged.

### Separate supplementary metadata for structural records (experimental)

The compact primary record can now be paired with a separately bounded
inventory of typed dynamic properties. This is an explicit standalone record
operation, not a new Binary/Wire document revision, and does not automatically
change a class's chosen mode. Select the exact structural plan first. For
example, after configuring the title's dynamic-property vocabulary with an
`"int"` tag:

```cpp
CSerializationRegistry registry;
using Mode = DefaultSerializationTypes;
CLine<int> source(CPoint<int>{1, 2}, CPoint<int>{3, 4});
source.m_start.addDynamicProperty("Score", "int", 7);
const auto layout = registry.selectInlineLayout(source, Mode::BINARY);
const auto buffers = layout->encodeSupplemented<CBinary>(source);
std::istringstream primary(buffers.m_primary);
std::istringstream metadata(buffers.m_supplementary);
CLine<int> result;
layout->readSupplemented<CBinary>(primary, buffers.m_primary.size(),
                                 metadata, buffers.m_supplementary.size(), result);
```

The carrier grammar (`CBinary` or `CWire`) is independently specified and
must match on read and write. The caller is responsible for associating the
correct two extents and agreeing on the executable layout and registered
vocabulary. No digest, authenticated pairing, version identifier or standalone
file envelope is specified by this API. It is experimental; portable carrier
configuration and document integration are still open.

* The primary extent retains the original physical field codecs, framing and
  bytes; for the qualified value-only layouts, adding or removing dynamic
  metadata does not change it. Plain `encodeObject` / `readObject` retain
  their refusal to discard metadata. `metadataCoverage()` still describes
  the primary body alone.
* A carrier record identifies an exact class and a sequence of selected
  programmatic field names, each with an optional positional element index.
  An empty path is the root. These are typed structural paths through bound
  fields, not concatenated property strings or native addresses. The initial
  implementation supports explicit inline objects, vectors and positional
  lists (including nested polygon vertices). Only scalar/numeric/enumeration
  and native string entries without reference or resource capabilities are
  admitted. Application-supplied codecs are trusted to describe their actual
  physical representation and preserve typed values.
* `encodeSupplemented` stages both buffers and returns them together without
  mutating the source. The reader resolves locations against privately decoded
  values, validates tags and native property collisions, then publishes.
  Unresolved/duplicate destinations, invalid indices, malformed values,
  truncated or trailing bytes, and managed setters that discard carried
  metadata fail. An empty complete inventory clears previous typed metadata.
  Registered native storage is restored directly on a supplemented read
  failure; arbitrary external side effects of a setter are not rolled back.
* Each extent is bounded without seeking. Their combined size is subject to
  `m_maxGraphBytes`, the carrier additionally to `m_maxBlobBytes`; aggregate
  record, value and path-step counts to `m_maxCollection`, path depth to
  `m_maxDepth`, and individual names, tags and strings to `m_maxString`.
  The separate inventory does not use document dictionaries or object IDs.

This slice requires described, non-Text, exact native structural layouts and
independent options. Selected compatibility profiles, asset contexts,
retained generic data, document/identity services and unsupported dynamic
value types reject. Primary field codecs and nested invariants must not
require supplementary metadata during the initial primary decode; arbitrary
metadata-dependent callbacks are outside the qualification. Optional/map/variant
object paths, dictionary sections, graph identities and contextual shim
applicability remain to be designed and qualified. No legacy codec is granted
supplementary coverage by this API.
