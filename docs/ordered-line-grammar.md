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

- `CContext::m_maxGraphBytes` bounds the whole input/output extent, including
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
    CReflectedRecordLayout layout(CAsset::staticClassInfo(), selected_context);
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

This increment is for explicitly ordered direct occurrences, not general
named-field or polymorphic block reconstruction. Required occurrences must
match the prepared order; extra occurrences inside the record extent reject.
It does not infer a context from repeated or byte-identical layouts, retain
opaque fields in a semantic object, or preserve noncanonical numeric spellings
or indentation during semantic re-encoding. The separate lexical document API
still supports exact unedited replay and checked occurrence edits. Connecting
that retained evidence to semantic edits, nested polymorphic blocks, variable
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
