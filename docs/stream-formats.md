# Stream format composition (incremental migration)

LO6RS's intended stream architecture separates reflected traversal, semantic
values, representation components, per-document state and physical layout.
This checkpoint extracts the common **value, index, generalized payload-framing, property-collection, dictionary
identity and section-dependency** components. It does not replace the entire
Text grammar or the legacy compile-time `Format`/`ConfiguredFormats` contract.
The latter remain supported, and no existing public `format<Text>()`,
`format<Binary>()` or `format<Wire>()` call is redirected.

## Component vocabulary

Public interfaces are in `<lo6rs/stream_components.hpp>`. Bind immutable,
shared component instances into a configuration; a consumer can implement
these interfaces without modifying LO6RS or adding an enum case.

| Interface | Responsibility | Examples |
| --- | --- | --- |
| `StreamStringCodec` | Paired semantic string reader/writer | `quoted_string`, `terminated_string`, `length_prefixed_string`, `dictionary_string`, `hex_text_string` |
| `StreamIntegerCodec` | Integral storage of explicit width and signedness | `decimal_integer`, `delimited_decimal_integer`, `little_endian_integer`, `zigzag_integer` |
| `StreamIndexCodec` | Self-delimiting nonnegative index or count | `little_endian_index32`, `network_index32`, `varuint_index`, `decimal_index` (semicolon terminated) |
| `StreamFieldCodec` | Reusable payload boundary, exactly-once continuation and optional skipping | `positional_field`, `length_framed_field`, `fixed_byte_field`, `terminator_field`, `escaped_terminator_field`, `quoted_field` |
| `StreamCollectionCodec` | Opening, cardinality or end-marker probe, item boundaries, closing | `counted_collection`, `marked_collection` |
| `StreamSectionComponent` | Immutable section configuration and session-state factory | Consumer-defined sections, e.g. a separate dictionary |
| `StreamSectionState` | Per-document section data, bounded read/write | Custom dictionary entries, other auxiliary metadata |
| `StreamDictionary<Key, Hash, Equal>` | Encounter-ordered key-to-index assignment independent of storage | Built-in string and class indices, consumer-defined indices |
| `StreamSectionPlan` | Physical order plus checked read dependency ordering and reverse finalization | Built-in and consumer-defined Binary sections |

`StreamRepresentation::text_compatible` and `binary_only` describe the exposed
representation, not the semantic value. A binary document may use either.
A textual document rejects a binary-only component at its boundary. A
`hex_text_string` adapter exposes quoted text even when its child writes bytes;
it carries the child's dictionary dependencies through and requires complete
consumption of the decoded payload. Representation capability is not a proof of
arbitrary consumer code's behavior, nor a complete Unicode/lexical validator.
The existing Text grammar still requires syntactically valid values; the
legacy quoted codec preserves historical byte spellings (including non-UTF-8
high bytes). A future strict Unicode profile is separate from byte compatibility.

## Boundary contracts and payload composition

All value/index/framing/collection components expose `boundary_contract()`.
`StreamBoundary` describes how the encoded extent is determined, independently
of `StreamRepresentation` and the semantic type.

| `StreamBoundaryKind` | Contract | Implemented example |
| --- | --- | --- |
| `fixed_bytes` | Nonzero constant byte extent in `fixed_bytes` | `network_index32`, `fixed_byte_field` |
| `schema_extent` | Extent known from semantic shape/context | native-width little-endian integer |
| `byte_length_prefix` | Independent byte count before payload | length-prefixed strings and fields |
| `terminator` | End marker, with collision rejection or escaping | terminated strings, escaped field, delimited decimal |
| `enclosure` | Opening/closing grammar or markers | quoted field, marked collection |
| `intrinsic` | Encoding supplies its own completion rule | varuint, dictionary reference with validated index service |
| `grammar_separator` | Caller must supply the separator | decimal integer token |
| `remaining_extent` | Caller must establish a bounded remaining region | custom payload codec inside an explicit frame |
| `element_count` | Number of items, not number of bytes | counted collection |
| `delegated` | Wrapper contributes no independent extent | positional field |

The compiler checks contracts against the enclosing grammar. Consecutive
value/index slots cannot depend on a grammar separator or consume an unbounded
remainder. Index codecs cannot depend on semantic schema extent or collection
cardinality. `remaining_extent` is rejected as a global value binding even in
Text: a specific final field may be safe, but that context is not modeled yet.
`StreamTokenBoundary` remains a compatibility hook for integer extensions;
new codecs should override `boundary_contract()`. Existing custom codecs that
did not declare boundaries retain the historical self-delimiting assumption.
These declarations are trusted contracts, not proof of arbitrary code's behavior.

`StreamFieldCodec` is a general payload-framing interface, despite its name.
`framed_string(frame)` carries arbitrary raw string bytes; its output is
conservatively binary-only. `framed_integer(codec, frame, limit)` wraps an
integer encoding in a bounded region, allowing a grammar-delimited decimal
number to terminate at that region's EOF. Its default encoded-payload limit is
4096 bytes (independent of the outer document byte limit). The adapter requires
an independent, skippable frame and invokes its payload exactly once.
Fixed-width frames require exactly their specified byte size. An unescaped
terminator rejects collisions; escaped terminators quote only the terminator
and escape byte. Unknown escapes and truncation fail. `quoted_field` uses the
existing Text quotation rules, not a new escape grammar. Nested brace parsing
and strict UTF-8 validation are not implemented by these frames. Context limits
decoded payload bytes; document bounds additionally limit physical bytes.

This executable documentation example uses one frame for strings, integers,
and skipping a value without knowing its semantic type.

<!-- lo6rs-example: stream_boundaries -->

```cpp
#include <lo6rs/stream_components.hpp>
#include <cassert>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

int main() {
    using namespace lo6rs::serialization;
    const auto frame = escaped_terminator_field(';', '\\');
    const auto text = framed_string(frame);
    const auto number = framed_integer(decimal_integer(), frame);
    const StreamIntegerShape shape{4, StreamSignedness::unsigned_value};
    Context context;
    std::stringstream stream;
    const std::string value("a;\\b\0", 5);
    text->write(stream, value, context, {});
    number->write(stream, 12, shape);
    number->write(stream, 34, shape);
    assert(text->read(stream, context, {}) == value);
    frame->skip(stream, context); // skip 12 without knowing it is an integer
    assert(number->read(stream, shape) == 34);
    assert(stream.rdbuf()->sgetc() == EOF);

    std::istringstream malformed("bad\\q;");
    bool rejected = false;
    try { frame->skip(malformed, context); }
    catch (const Error&) { rejected = true; }
    assert(rejected);
}
```

`CompiledStreamValues` resolves semantic string roles and checks capability
and built-in dictionary availability once. `StreamValueSession` borrows the
compiled plan and its document services synchronously; it must not outlive
them. The existing built-in `Codec` dispatch passes native integral bits and
semantic strings through this session. Bool, floating-point and remaining
structural grammar codecs still use their existing format-specific paths.
Low-level calls without a session retain their old behavior.

## Existing Text and Wire grammars

```cpp
#include <lo6rs/configured_stream.hpp>
using namespace lo6rs::serialization;

CompiledStreamFormat text(StreamConfiguration::native(StreamGrammar::text));
text.write_graph(output, root, context);
auto result = text.read_graph_strict(input, context);

// A binary string representation wrapped in textual hexadecimal.
auto c = StreamConfiguration::native(StreamGrammar::text);
c.values.strings = hex_text_string(length_prefixed_string(network_index32()));
CompiledStreamFormat adapted(c);
adapted.write_tree(output, root, context);
```

The default value configurations reproduce the existing Text/Wire grammar
and value encodings for known objects. Configured Wire now uses the shared counted property-collection component by default. This is a migration bridge, not a
claim that the tokenizer, delimiters, whitespace, Text collection layout and
inline graph framing are already freely composable. Existing Text/Wire
entry points are unchanged. The bridge currently rejects opaque preservation
and role-specific structural overrides: their interaction with lexical
recovery and native graph scanning must be designed before it is safe.
Custom string encodings must be valid within the retained grammar. The
configured wrapper's `read_*_strict` entry points support known objects only;
use existing Text APIs for permissive recovery.

## Composed Binary

```cpp
#include <lo6rs/configured_binary.hpp>
using namespace lo6rs::serialization;

auto c = BinaryConfiguration::dictionary();
c.revision = 2; // a consumer-owned format identity, agreed with the reader
c.value_components = StreamValueConfiguration::packed();
c.value_components->strings = quoted_string();
c.value_components->integers = delimited_decimal_integer();
c.value_components->bind_string(StreamStringRole::class_name, dictionary_string());
c.value_components->bind_string(StreamStringRole::schema, dictionary_string());
c.index_component = network_index32();
c.count_component = varuint_index();
c.field_component = length_framed_field(network_index32());
CompiledBinaryFormat hybrid(c);
hybrid.write_graph(output, root, context);
auto result = hybrid.read_graph_strict(input, context);
```

The three original section types and revision-1 header remain byte-compatible.
Without override components, legacy `BinaryConfiguration` enums are translated
into the same public component instances used by consumers. The role binding
API can replace strings, class names, schema strings, enum names and resource
names independently within composed Binary. For custom component profiles,
`sections` declares which built-in sections are available; dependencies on
absent dictionaries are rejected. Custom index, count, field and property-collection codecs are
independent. Framing declares whether a complete field can be skipped; the
engine still enforces the existing schema reconciliation policy and invokes a
field's read/write continuation exactly once on successful execution.

Custom sectioned configurations require a distinct revision greater than 1.
The file header advertises the presence of custom components, but does not
serialize their executable definitions or uniquely fingerprint arbitrary
consumer code. A writer and reader must agree on a magic/revision and the
complete immutable profile. Reusing the same identity for incompatible
profiles is an application error. Bare externally identified positional
profiles can select custom components without a header; they cannot contain
additional file sections. This is useful for legacy compatibility where the
actual physical representation must not be changed.

## Counted versus count-free property collections

A count does not say how many bytes to skip. `StreamCollectionCodec` models
collection structure separately from `StreamFieldCodec`, and the same cursor
applies to raw codecs and descriptor-directed arrays, sequences, optionals,
map pairs, images and dynamic property triples. A `counted_collection(index)`
returns its cardinality before decoding elements. `marked_collection('[',
'+', ']')` instead writes an opening byte, an explicit item marker before
each element, then a closing byte. The item marker differs from the closing
marker; bytes inside a correctly bounded element cannot end the collection.
Nested collections use the same component with their child Context. The
reader enforces cardinality and nesting limits, including count-free collections.

```cpp
// Configured Binary: a distinct externally agreed revision is required.
auto config = BinaryConfiguration::dictionary();
config.revision = 2;
config.collection_component = marked_collection('[', '+', ']');
config.field_component = escaped_terminator_field(';', '\\');
CompiledBinaryFormat custom(config);
custom.write_graph(output, root, context);
auto graph = custom.read_graph_strict(input, context);

// Same collection component in the retained Wire grammar.
auto wire = StreamConfiguration::native(StreamGrammar::wire);
wire.collections = config.collection_component;
CompiledStreamFormat customWire(wire);
```

Graph class/identity/body tables are not property collections: `count_component`
still controls their cardinalities in configured Binary. Without an override,
property counts retain the previous encoding. Text's existing count-free
collection grammar is not redirected yet: its lexical discovery and opaque
capture depend on the original grammar. Configured Text rejects a collection
override instead of silently using it only in some paths. Marked collections
are conservatively binary-only; textual markers do not transform child bytes
into text. A collection boundary does not guarantee independent skipping when
element encodings are unknown.

## Consumer-defined dictionary sections

The executable `tests/stream_components.cpp` contains `ExtraDictionary`,
`ExtraDictionaryState` and `ExtraDictionaryCodec`, a complete independent
example with a second string dictionary and network-order entry lengths and
indices. The application defines the piece outside the library and binds it:

```cpp
auto c = BinaryConfiguration::dictionary();
c.revision = 2;
c.value_components = StreamValueConfiguration::packed();
c.value_components->strings = std::make_shared<ExtraDictionaryCodec>();
c.value_components->bind_string(StreamStringRole::class_name, dictionary_string());
c.value_components->bind_string(StreamStringRole::schema, dictionary_string());
c.extra_sections.push_back(std::make_shared<ExtraDictionary>());
c.section_order = {"objects", "extra", "classes", "strings"};
CompiledBinaryFormat custom(c);
```

`ExtraDictionaryCodec::section_dependencies()` returns `{"extra"}`. The
section's immutable component declares its own dependencies and constructs a
fresh state for every operation, including `inspect`. Its state is accessible
through `StreamStringServices::section`. The section is staged during the
same reflected traversal: the custom codec interns entries and emits IDs;
finalization writes the accumulated dictionary. On read, the dependency
planner prepares the dictionary before object reconstruction even if the
object bytes appear earlier in the file. `inspect` exposes custom section
offsets without constructing application objects.

The dependency plan rejects duplicate names, missing dependencies, cycles,
reserved built-in names and incomplete or duplicate physical ordering. Custom
sections must not depend on reconstructed objects (object reconstruction is
not a section-state service). Currently finalization is the reverse of the
read dependency order, which fits discovery-driven dictionaries. Independent
finalization dependencies, seek-based sections and arbitrary header grammars
are not implemented yet. Custom codecs are trusted native code: they must
report all section dependencies, respect supplied limits, implement symmetric
read/write contracts, and never mutate a dependency after it is finalized.

When additional sections are present, the revision-1 header's three offsets
and total size are followed by a 32-bit extra-section count and one 64-bit
offset per registered extra section, in registration order. All header
integers use the existing fixed little-endian convention. Section names are
in the externally agreed profile, not repeated in the file. Sections must be
nonempty, and their offsets are validated against physical order, header
bounds and the total byte budget. Each custom section is written through a
bounded stream and read from its own bounded buffer with complete-consumption
checking. No untrusted count determines the number of registered components.

## Migration status and non-goals

- The new shared value layer is used by composed packed/dictionary Binary and
  configured Text/Wire, not just an illustrative API.
- Arbitrary application-defined string/index/integer/framing/collection components and
  Binary auxiliary sections are possible without changes to core dispatch.
- Physical section placement is independent of dependency order. Default
  Binary still writes one object traversal and preserves its existing format.
- Full Text grammar construction, collection byte-extent/implicit-length strategies, class schema
  providers and graph envelope components, and a single unified public
  document-profile facade remain to be extracted from existing format hooks.
- Unknown binary class/property recovery needs dictionary and graph provenance;
  no opaque data is silently re-emitted using changed component assignments.
- No historical Velocity bytes have been verified. External versioned schema
  and bare stream options are starting points, not a compatibility claim.
- No configuration-file language or automatic component identity negotiation
  is proposed at this stage. Existing compile-time custom formats remain a
  supported escape hatch until their migration can be tested.

This deliberately advances the architecture in verified steps instead of
freezing a new generalized grammar API before Text and Velocity use cases
have exercised it.

## Verification of the preceding stream-component checkpoint (`d33389a`)

- TDD: the new component, custom section, and framing tests each failed to
  compile against the preceding implementation, then passed after the relevant
  API and behavior were added. No failing intermediate changes were committed.
- Clang 17 Debug: 14 targeted CTest suites passed, including configured Binary,
  component composition, codecs, graph/tree, custom format and unknown data
  regressions; 13/13 engine-free ALife acceptance suites passed (20.42 s).
- Clang AddressSanitizer + UndefinedBehaviorSanitizer with leak detection:
  standalone `stream_components.cpp` passed. GCC C++20 `-O1`, warnings enabled:
  the same test passed.
- Independently compiled the same cyclic graph fixture at the previous
  checkpoint (`4242fd7`) and the new source: 313-byte revision-1 dictionary
  documents were identical (SHA-256
  `d92536cf462fd926b5d68818e33546d2954cef891173f7269f458dd68506b7bc`).
  This is one compatibility witness, not an exhaustive byte-equivalence proof.
- Full regression, optional scripting adapters, performance and cross-platform
  qualification were not repeated; clang-format was not installed.

## Verification of generalized boundaries and collection components

- TDD: initial shared boundary/frame tests and later collection tests failed
  against the preceding implementation (missing APIs). Additional negative
  tests compiled and failed before independent index validation and the
  exactly-once framing-adapter checks were added. All pass now; no red commit.
- Focused Clang Debug regression: 15/15 suites, including the executable
  `stream_boundaries` documentation example and previous configured Binary,
  graph/tree, custom format, image and unknown-field tests. Tests cover all
  256 byte values in escaped framing, independent skipping of a removed field,
  nested marked collections, every truncated prefix of a nested collection,
  malformed markers, fixed-array/optional cardinality and read limits.
- Fresh engine-free ALife: 13/13 suites (23.73 s). Revision-1 dictionary
  Binary (8010 bytes) and a marked-collection/escaped-field profile (8234
  bytes) reconstruct the same reproductive world, weak aliases and level tree
  and match the packed control after another 40 generations (6546-byte initial
  packed checkpoint). No gameplay changes were introduced.
- Existing Text and Wire graph output is compared byte-for-byte in the focused
  component tests; existing packed Binary graph/tree compatibility remains
  covered. Configured Text rejects replacement collection framing until its
  discovery parser has migrated. No promotion of the new Binary to the
  legacy `format<Binary>()` entry point.
- Full regression, optional engine configurations, other platforms and
  performance qualification remain outstanding; clang-format was unavailable.
- Focused Clang AddressSanitizer/UndefinedBehaviorSanitizer with leak
  detection: stream component tests passed. Independent compilation of the
  cyclic-graph golden fixture reproduced the preceding 313-byte revision-1
  Binary document byte-for-byte (SHA-256
  `d92536cf462fd926b5d68818e33546d2954cef891173f7269f458dd68506b7bc`).
  This is a compatibility witness, not exhaustive format qualification.
