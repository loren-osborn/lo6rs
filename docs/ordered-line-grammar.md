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
permissions. This increment does not yet connect lexical occurrences to
reflected named-field traversal, conditional type selection, graph identity,
resource retention, contextual editors, or supplementary document carriers.
It does not infer boundaries for unknown unframed fields. Preserve original
representation evidence only within a qualified application contract.

`tests/ordered_lines.cpp` provides independent synthetic normal and error
cases, including exact replay, repeated/nullable fields, nested parent
indices, checked edits, alternate markers and separators, every incomplete
prefix of a nested fixture (excluding its complete header prefix),
nonseekable input, and aggregate limits. No named historical format is
claimed supported by these tests alone.
