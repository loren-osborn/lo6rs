# Bounded ordered line grammar (experimental)

`<lo6rs/stream/ordered_lines.hpp>` provides an opt-in lexical component for
application-selected line-oriented formats. It preserves occurrence order,
including repeated labels, rather than imposing map semantics. It is not a
replacement for the native Text serializer or a complete reflected object
reader. No default serialization bytes or compatibility policies change.

## Reading and editing a bounded document

```cpp
#include <lo6rs/stream/ordered_lines.hpp>
#include <sstream>

using namespace lo6rs::serialization;

void example() {
    COrderedLineOptions options;
    options.m_lineEnding = "\r\n";
    options.m_nullToken = "NULL";
    options.m_indentUnit = "  ";
    COrderedLineGrammar grammar(options);
    const std::string bytes = "Root=Example\r\n{\r\n  Item=\r\n  Item=NULL\r\n}\r\n";
    std::istringstream input(bytes);
    const auto document = grammar.read(input, bytes.size());
    // Records 2 and 3 are independent occurrences of the same label.
    const auto edited = grammar.withValue(document, 3, "new value");
    std::ostringstream output;
    grammar.write(output, edited);
}
```

`read` requires the exact byte extent, including all line terminators. It
never seeks or consumes bytes beyond that extent. The selected LF or CRLF
terminator is mandatory on every line. The field delimiter is matched at its
first occurrence; subsequent delimiters are part of the value. No trimming,
character conversion or escaping is performed. Leading spaces and tabs are
indentation; the rest of the label and value retain their original spelling.
The configured null token is an exact value match, distinct from an empty
value or an absent occurrence. Without a token, no field is classified as null.

An opening marker must be on a separate line immediately after a non-null
field at the same depth. Its parent index identifies that field. A closing
marker identifies the field whose block ends and has the depth of that field.
Nested fields and opaque/blank lines identify the nearest enclosing field as
parent, or have no parent at the root. The markers are not themselves semantic
object identities. By default indentation is retained without interpretation;
a nonempty indentation unit requires exactly one unit per depth on nonblank
lines. A document may contain multiple root occurrences or none.

Unknown non-field lines reject unless `m_bAllowOpaque` is explicitly enabled.
That option retains lexical lines only; it does not authorize unknown class
reconstruction or arbitrary changes to an effective contextual schema.

## Validation and limits

- `CSerializationLimits::m_maxGraphBytes` bounds the whole input/output extent, including
  terminators; `m_maxString` bounds each physical line excluding its terminator;
  `m_maxCollection` bounds all occurrences (including markers and blank lines);
  `m_maxDepth` bounds the number of levels, including the root.
- Invalid configurations, malformed structure, incorrect terminators, null
  bytes, incomplete input, and resource-limit violations raise `CError`.
- `withValue` returns a new validated document, preserving the original on
  failure. It rejects edits that turn a field owning a block into a null field,
  insert line boundaries, or exceed the selected limits. It does not invoke
  native property setters or perform semantic validation.
- `write` requires the same lexical options, checks all configured bounds
  before writing, and emits exact bytes, independent of stream formatting.
  An output stream failure may leave an incomplete external extent; no
  transactional external file replacement is implied.
- Returned string views refer to the document's owned strings. Keep the
  document alive while using those views. Parent indices are document-local.

## Integration boundary

The application must select the grammar, effective class definition,
occurrence rules, scalar interpretation, and applicable reconstruction
permissions. The lexical document API itself does not interpret reflected
classes. The direct typed binding adapter described below handles ordered
field occurrences, but not general named-field traversal, graph identity,
resource retention, contextual editors, or supplementary document carriers.
It does not infer boundaries for unknown unframed fields. Preserve original
representation evidence only within a qualified application contract.

`tests/ordered_lines.cpp` provides independent synthetic normal and error
cases, including exact replay, repeated/nullable fields, nested parent
indices, checked edits, alternate markers and separators, every incomplete
prefix of a nested fixture (excluding its complete header prefix),
nonseekable input, and aggregate limits. No named historical format is
claimed supported by these tests alone.

## Binding ordered occurrences to reflected properties (experimental)

`<lo6rs/stream/ordered_line_values.hpp>` composes the same lexical grammar
with the existing typed record value and reflected record machinery. A field
codec supplies its physical label independently of the binding name used by
`CReflectedRecordLayout`. Multiple successive fields can therefore share a
wire label while binding different semantic properties. For example, assume
`CAsset` has a selected compatibility profile exposing `Horizontal`,
`Vertical`, `Title` and `Comment` (an optional string):

```cpp
#include <lo6rs/serialization/record_layout.hpp>
#include <lo6rs/stream/ordered_line_values.hpp>
#include <sstream>

using namespace lo6rs::serialization;

void example(CAsset& asset, const CContext& selected_context) {
    COrderedLineOptions options;
    options.m_lineEnding = "\r\n";
    options.m_separator = "::";
    options.m_nullToken = "NULL";
    const COrderedLineGrammar grammar(options);
    CReflectedRecordLayout layout(CAsset::GetStaticClassInfo(), selected_context);
    auto point = record_ordered_line(grammar, "Point", record_scalar<int, CText>());
    layout.value("Vertical", point)
        .value("Horizontal", point)
        .value("Title", record_ordered_line(grammar, "Name", record_remaining_text()))
        .value("Comment", record_ordered_optional_line(grammar, "Note", record_remaining_text()));
    const auto plan_ptr = layout.prepare();
    const auto bytes = plan_ptr->encodeObject(asset, selected_context);
    std::istringstream in(bytes);
    plan_ptr->readObject(in, bytes.size(), asset, selected_context);
}
```

The physical plan for that example contains four consecutive lines. The
`Point` occurrences are resolved by their explicit positions, not a map lookup
or a guessed interpretation of repeated names. Both are checked against the
same selected class description; the profile's applicable properties must be
bound exactly once and properties omitted by the profile remain unchanged.
The native-layout constructor also supports these value codecs with its ordinary
programmatic property bindings. The original lexical document API is unchanged.

`record_ordered_line()` reads a required, non-null occurrence and runs its
chosen typed codec against just the lexical value bytes. The inner codec must
consume the complete value. `record_ordered_optional_line()` instead requires
an explicitly configured null token and maps that exact spelling to a disengaged
`std::optional<T>`. A present empty string is still a value; an absent occurrence
is a structural error. To encode a literal equal to the null token, choose an
inner codec with an appropriate escaping/quoting convention or a different
null token; the raw spelling is otherwise ambiguous and rejected.
`record_remaining_text()` reads/writes an unquoted string occupying a complete
bounded payload; it is not a consecutive self-delimiting string codec.

The physical label and separator cannot overlap ambiguously under the
first-separator rule. Line reading is nonseekable and bounded; the writer stages
the inner value within the remaining byte budget and line-length limit before
emitting a canonical field. LF/CRLF and label/value spelling are governed by the
selected grammar. No stable Binary schema evidence is inferred for these codecs.
Native semantic validators can report their usual exception types, including
`std::out_of_range`; malformed lexical or record input raises `CError`.

The direct field API is for explicitly ordered occurrences, not general
named-field or polymorphic block reconstruction. Required occurrences must
match the prepared order; extra occurrences inside the record extent reject.
It does not infer a context from repeated or byte-identical layouts, retain
opaque fields in a semantic object, or preserve noncanonical numeric spellings
or indentation during semantic re-encoding. The separate lexical document API
still supports exact unedited replay and checked occurrence edits. Connecting
that retained evidence to semantic edits, polymorphic class dispatch, variable
occurrence cardinality, managed/synthetic mappings and graph reconstruction
remains open. Do not advertise byte-exact semantic replay of arbitrary historical
formats on this evidence alone.

`tests/ordered_line_record.cpp` is a complete compilable example using two
selected profiles of one reflected class, independent wire and semantic names,
repeated labels, nullable raw strings, both local and permissive asset contexts,
nonseekable input, constraint failure, truncated/mismatched input and preservation
of omitted native state. The CMake target links the ordinary consumer-provided
allocation and metadata providers. The independent header probe checks that the
new lexical/typed-value adapter does not require a complete reflected object type.

## Bounded nested blocks and nullable child records (experimental)

`COrderedLineGrammar::readBlock()` reads exactly one complete block occurrence
(or one explicit null field) from a bounded, possibly nonseekable stream. A
non-null header requires its opening marker immediately afterward; the reader
stops at the matching closing marker, leaving the next sibling untouched.
`blockBody()` extracts a validated non-null child extent and removes one
configured indentation unit from each child line where present. With no
indentation rule, child lines retain their original bytes. The original
lexical document can still be replayed exactly. `encodeBlock()` validates the
standalone child document, inserts the selected markers and indentation, and
validates the combined occurrence before returning its bytes. The child
cannot terminate its enclosing block early. A null occurrence is encoded as
an ordinary field with the configured null token.

The typed `record_ordered_block()` and `record_ordered_optional_block()`
combinators accept an explicit wire label and tag, plus a child value codec
(e.g. a prepared native `CStreamRecordLayout<T>::asValue()`). They do not
interpret the tag as a native class name. The child codec reads an exactly
bounded, private, rebased extent; surplus child bytes, wrong labels/tags,
missing markers and null for a non-null block reject. Optional blocks require
a configured null token and do not treat absence as null.

```cpp
#include <lo6rs/stream/ordered_line_values.hpp>
#include <lo6rs/stream/record_layout.hpp>

using namespace lo6rs::serialization;

struct CChildValue { int m_count{}; };
struct CParentValue {
    CChildValue m_first;
    std::optional<CChildValue> m_second;
};

void nested_example() {
    COrderedLineOptions options;
    options.m_indentUnit = "  ";
    options.m_nullToken = "NULL";
    COrderedLineGrammar grammar(options);
    CStreamRecordLayout<CChildValue> child;
    child.value("count", &CChildValue::m_count,
                record_ordered_line(grammar, "Count", record_scalar<int, CText>()));
    CStreamRecordLayout<CParentValue> parent;
    parent.value("first", &CParentValue::m_first,
                 record_ordered_block(grammar, "Child", "Value", child.asValue()))
        .value("second", &CParentValue::m_second,
               record_ordered_optional_block(grammar, "Child", "Value", child.asValue()));
    const auto bytes = parent.encode({{7}, std::nullopt});
    const auto restored = parent.decode(bytes);
    // Child=Value\n{\n  Count=7\n}\nChild=NULL\n
    (void)restored;
}
```

Every complete block is bounded by the outer transport budget, physical
line lengths, occurrence count and nesting depth. Child codecs retain their
own semantic validation and ordinary record depth rules. The current
implementation stages lexical bytes and rebased child bodies in bounded
buffers; it is not a zero-copy streaming tree cursor. Whole-document byte
budgets remain shared by the enclosing record. Aggregate occurrence limits
are checked within each complete lexical block, not across an arbitrary
sequence of independent typed root values. No stable Binary schema evidence
is inferred. Repeated child labels can bind distinct typed values, but
variable cardinality, automatic contextual class/factory selection, graph
identity, compound contextual mappings, and original lexical evidence
attached to semantic objects remain outstanding. The new API does not
authorize any compatibility transition or introduce a historical game format.

`tests/ordered_lines.cpp` and `tests/ordered_line_record.cpp` exercise complete
and truncated blocks, nested indentation, nonseekable sibling boundaries,
null versus non-null occurrences, mismatched tags, surplus child fields and
limits. The typed tests compose two levels of child layouts without an
application-owned parse loop.

## Explicit polymorphic child selection (experimental)

`<lo6rs/serialization/ordered_object_values.hpp>` provides
`record_ordered_object()`, an owning value codec for
`std::unique_ptr<CObject>`. The application prepares an explicit table of
`COrderedObjectAlternative` entries (wire tag, reflected record layout),
selects the allowed base descriptor, and chooses whether an explicit null
occurrence is legal. Wire labels and tags need not be native class names.
The table rejects empty or duplicate tags, duplicate target classes,
nonconstructible or unrelated classes and incomplete layouts. Each layout
is snapshotted; subsequent edits to its builder do not modify the table.
One concrete class has one canonical tag within a table. Applications can
prepare independent tables for independent target formats or contexts.

```cpp
#include <lo6rs/serialization/asset_context.hpp>
#include <lo6rs/serialization/ordered_object_values.hpp>

using namespace lo6rs;
using namespace lo6rs::serialization;

struct CChildren {
    std::vector<std::unique_ptr<CObject>> m_children;
};

// base and the prepared layouts come from the application's reflected classes.
CStreamRecordLayout<CChildren> children_layout(
    const CClassInfo& base,
    std::shared_ptr<const CReflectedRecordLayout> first,
    std::shared_ptr<const CReflectedRecordLayout> second) {
    COrderedLineOptions options;
    options.m_indentUnit = "  ";
    options.m_nullToken = "NULL";
    COrderedLineGrammar grammar(options);
    auto child = record_ordered_object(grammar, "Child", base,
                                       {{"a", first}, {"b", second}}, true);
    CStreamRecordLocal<std::size_t> count;
    CStreamRecordLayout<CChildren> layout;
    layout.local("count", count,
                 record_ordered_line(grammar, "Count", record_scalar<std::size_t, CText>()),
                 [](const CChildren& value) { return value.m_children.size(); })
        .valueFrom("children", &CChildren::m_children, count, [child](std::size_t size) {
            return record_sequence<std::vector<std::unique_ptr<CObject>>>(size, child);
        });
    return layout;
}

CChildren read_children(std::istream& input, const CContext& context,
                        const CStreamRecordLayout<CChildren>& layout) {
    return read_asset_document(input, context, [&](auto& bounded, const auto& active) {
        auto result = layout.readPrefix(bounded, active);
        if (bounded.rdbuf()->sgetc() != EOF)
            throw CError("extra document bytes");
        return result;
    });
}
```

The reader obtains one complete lexical occurrence and selects only an
entry explicitly present in the table. It checks visibility and the exact
prepared effective class description against the active context before
invoking the registered class factory. The existing `CClassInfo::create()`
contract validates the new object; the reflected plan reads the privately
rebased body, checks all fields and the complete extent, and only then
returns the owned object. The writer selects the same table by exact class
identity. Unknown tags/classes, wrong bases/profiles and unsupported
metadata are not recovered automatically. No native fallback, context
transition or global class-name search is performed. Omitted native fields
of a newly constructed object retain their factory-initialized values;
this is not a merge into an existing child object.

The example derives an explicit count on write and uses it as a typed local
on read. The existing sequence machinery bounds the count and does not
reserve unverified storage. Null slots count as occurrences. The declared
count is authoritative; a mismatch with distinguishable following fields
rejects. A format with indistinguishable occurrence boundaries still needs
adequate external framing or other evidence. This supports count-dependent
sequences without adding an independent
collection grammar. Count-free repetition within a complete block is supported
by the following extension; optional occurrence lookahead and unordered
matching still require separate boundary rules.

When an asset context is used, call `read_asset_document()` around the
**whole** enclosing record, including final boundary checks. Alternatively,
a surrounding reflected read already owning the asset transaction may
supply its active context. The polymorphic codec rejects an asset context
without an active read instead of committing one independent transaction
per child. `CContext::hasActiveAssetRead()` reports whether a live read
transaction exists. Propagate exceptions and never publish children early;
a late failure destroys privately owned children and rolls back staged
asset knowledge. Arbitrary factory side effects and consumed stream bytes
are outside this guarantee. Without an asset context, an ordinary native
record read can use the codec directly.

The initial API binds unique ownership in `CStreamRecordLayout` native
records. It does not make ownership-bearing reflected properties eligible
for `CReflectedRecordLayout`'s value-only bindings, reconstruct shared
identity, resolve references, support parameterized factories or unknown
classes, retain original lexical evidence, or automatically compile schema
providers into tables. Layouts and their base descriptor must remain valid
under the existing lifetime contracts. The grammar stages bounded child
bytes; it is not a zero-copy cursor. Every complete block observes physical
byte, line, depth and occurrence limits; collection counts are bounded
independently. No stable Binary schema evidence is inferred.

`tests/ordered_object_values.cpp` is a complete executable example with two
real reflected subclasses, inherited compatibility mappings, repeated
labels, nulls, counted collections, canonical replay, nonseekable input,
malformed input, incorrect profiles, builder snapshot isolation and
late-child failure cleanup. It verifies both local contexts and permissive
asset contexts, including rollback of an application-installed profile.

## Count-free bounded block collections (experimental)

`record_ordered_block_sequence<Container>(grammar, name, tag, element,
minimum, maximum)` composes an exact block boundary with repeated typed
values. The block header and delimiters are selected by the application.
There is no implicit count field, no trial parsing until failure and no
search for a label in the following sibling scope. Each element must consume
and emit at least one byte; malformed, unknown or incomplete elements fail
rather than terminate the sequence. Null elements count as occurrences when
the selected element codec permits them. The block itself must be present
and non-null; an empty block represents zero elements. The optional
cardinality bounds and the operation's collection limit apply independently
of physical byte, depth, line and occurrence budgets.

For example, with the approved polymorphic `child` codec from the preceding
section and a native record containing a
`std::vector<std::unique_ptr<CObject>> m_children`, bind:

```cpp
layout.value("children", &CParentRecord::m_children,
    record_ordered_block_sequence<std::vector<std::unique_ptr<CObject>>>(
        grammar, "Children", "Array", child, 0, 100));
```

This emits a `Children=Array` block with zero to 100 repeated child
occurrences, subject to the configured resource limits. Subsequent fields
remain independently ordered. As for counted polymorphic collections, an
asset-context operation must keep the entire enclosing record and boundary
checks in one transaction. The new sequence does not introduce shared-object
identity, ownership-bearing reflected property bindings, optional occurrence
lookahead, or retained lexical evidence for semantic edits. The grammar still
stages the bounded block before semantic execution. See
`tests/ordered_object_values.cpp` for complete local and asset-context examples,
including late malformed children, excessive cardinality, null elements,
nonseekable input and staged-profile rollback. For exact byte-sized sequences
without a named block, use `record_extent_sequence` from
`<lo6rs/stream/record_values.hpp>`.
