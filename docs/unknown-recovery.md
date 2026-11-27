# Graph-scoped unknown definitions and candidate inference

The recovery reader can preserve an unrecognized class or property even when
its application definition is unavailable. The recovered class is a soft error,
not an authoritative runtime implementation. No new class is published to the
permanent registry. Native pointer compatibility is still established by the
existing placeholder factory and structural base inference mechanisms.

## Inspecting the original population

`read_graph` returns an `ObjectGraph` with two additional read-only views:

- `unknown_classes()` lists shared `CUnknownClass` descriptors for unresolved
  serialized class names, including classes with no extra properties. The
  descriptor exposes `name()`, `native_base()`, `definitions`, and
  `missing_required_metadata`.
- `unknown_property_sets()` lists `CUnknownPropertySet` populations for both
  unresolved classes and recognized classes with retained unknown properties.
  A set has a `class_name`, originating `format`, `native_class`,
  `unresolved_class`, `instance_count`, and `properties`. In the unresolved case `class_name` is
  the serialized key and `native_class` is the inferred native base; in the
  recognized case the name is the programmatic class name and `native_class`
  is the authoritative descriptor. `find(key)` returns a property descriptor
  or null. Each `CUnknownProperty` has `name`, `observed_instances`,
  `missing_required_metadata`, and `suggested_type` (possibly null).

The scopes are **one successful graph read** and one logical class within
that graph. Recognized classes are keyed by authoritative descriptor; unresolved
classes are keyed by their serialized names in the selected format/profile
context. They are separate key domains, not a global string dictionary.
Every instance of an unresolved class shares the same `CUnknownClass`, and
all instances with retained generic data for one population share the same
property set. Known instances with no opaque properties count in the
population denominator without acquiring a `GenericData` allocation. Property
names are exact logical serialized keys returned by the codec. Absent values
are not samples. Order is first encounter in the graph and within the fields.

For each object, `generic_data()->unknown_class` and `unknown_definitions`
provide access to the shared evidence. `generic_properties()` remains the
instance's independent preserved values. The descriptor owns no instances;
copying an object copies the opaque values but shares the read snapshot.
A retained instance or shared descriptor can outlive the graph. Separate
reads never merge populations. Editing, erasing or adding opaque values does
not revise this historical snapshot or type suggestion; reread the updated
file to obtain fresh evidence. Re-serialization continues to use the instance
values, not the snapshot. Direct `read_object` and embedded inline objects are
not yet included in population collection; their existing opaque value behavior
is unchanged. The new descriptors are not `CClassInfo`/`CProperty` subclasses
and do not yet appear as ordinary reflected native properties.

Required consumer metadata missing from inferred definitions is reported as a
list of programmatic keys on each unresolved class and unknown property. Known
class/property contracts remain valid and are not reinterpreted. Optional keys
are not reported. This checkpoint does not parse serialized metadata on
inferred descriptors, so these lists describe absent authoritative metadata;
no defaults or valid values are invented.

## Optional population-based type suggestions

A trusted consumer can set `Context::unknown_property_candidates` to a callback
returning a provider-backed `memory::Vector<TypePtr>` in preference order. It
receives the entire class population, one property descriptor, and the actual
originating `Format`. Only a format opting into `complete_generic_value`
participates. A candidate must successfully decode **every present sample**
through its normal `CType::read_default` and pass boxed validation and the
format's complete-value check. The first matching candidate is stored as
`suggested_type`. No candidates or no matches leaves the field opaque. The
callback is not called for ordinary known graphs with no preserved unknown
properties, or formats without the capability. Candidates are not synthesized
from values; the consumer supplies ranking. No inferred type is chosen by
library default yet.

This is representation evidence only. Observed values cannot determine
semantic bounds, defaults, enumerator vocabulary, intent, or exact original
native precision. Binary bytes may match multiple equally valid codecs. A
candidate's decoder may round values; the original bytes remain authoritative
for lossless recovery. There is no automatic promotion or typed edit yet.

The callback and custom candidate codecs are trusted host code. They must not
mutate the graph, retain references to unfinished population builders or have
external side effects. The probe context has the original resource limits
and identity encoding, but no graph objects, resolver, profiles or class loader.
Exposed object, pointer, reference, list-item and void descriptors (including
collection elements) are not valid candidates. The reader rejects null or
unsupported candidates and candidate lists exceeding `max_collection`.
Ordinary codec `Error`, `std::invalid_argument` and `std::out_of_range` during
decoding indicate a nonmatch; callback exceptions, allocation failures and
unexpected exceptions propagate. This is not a sandbox for arbitrary custom
codecs. Candidate work scales with the number of present samples and candidates;
consumers should keep the ranked list small.

### Complete program

```cpp
#include <lo6rs/lo6rs.hpp>
#include <cassert>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

int main() {
    using namespace lo6rs;
    using namespace lo6rs::serialization;
    Context c;
    c.unknown_classes = UnknownClassPolicy::preserve;
    auto integer = integer_type<int>();
    auto floating = float_type<double>();
    c.unknown_property_candidates = [=](const CUnknownPropertySet&,
                                        const CUnknownProperty&, const Format&) {
        return memory::Vector<TypePtr>{integer, floating};
    };
    std::istringstream in(R"({
        "Classes" = [2;"Missing";"Missing";];
        "Objects" = [2;{"Weight" = 0012 ;};{"Weight" = 2.5;};];
    })");
    auto graph = read_graph(in, format<Text>(), c);
    assert(graph.unknown_classes().size() == 1);
    auto definition = graph.unknown_classes().front();
    assert(definition->definitions->instance_count == 2);
    auto property = definition->definitions->find("Weight");
    assert(property && property->observed_instances == 2);
    assert(property->suggested_type == floating);
    assert(graph.at(0).generic_data()->unknown_class == definition);
    assert(graph.at(0).generic_properties().front().value.render() == "0012 ");
    std::ostringstream out;
    write_graph(out, graph, format<Text>(), c);
    assert(out.str().find("0012 ") != std::string::npos);
}
```

Compile using `c++ -std=c++20 -Iinclude recovery.cpp -o recovery` from the
repository root (no additional provider source files for this standalone example).

## Format capabilities

Opaque capture and re-emission are separate from reference scanning and
candidate decoding. `GenericValue::render()` is a byte string; a format may
use a `fragment` node containing arbitrary binary bytes, including NUL.
The format supplies `read_generic`/`write_generic` and field discovery; it
need not use Text's token tree or syntax. For candidate decoding, a format
may expose `static bool complete_generic_value(std::istream&)` to judge whether
the decoder consumed the entire captured value. Text permits trailing
whitespace; a framed binary format can require an exact byte boundary. A
format whose capture does not produce independently decodable values need
not provide this hook. Text's completion hook is not automatically selected
when a derived format replaces its generic reader. The graph reader also uses
the hook to validate the buffered object body when provided; legacy formats
without it retain the earlier body-completion behavior.

`tests/build_contracts/framed_config.hpp` is a consumer-side test format, not a
new production format: tagged objects and sequences, named fields, and
length-prefixed leaf payloads. Hand-authored bytes exercise shared unknown
class definitions, class-wide native narrowing, candidate
decoding and exact opaque replay, even with embedded NUL, newline and
structural tag bytes. Its opaque-only variant disables structural scanning
and the candidate capability; preservation still works with explicit base
hints. If lazy construction in a format without structural scanning yields
different native bases for a single unresolved class, the reader now rejects
rather than publishing contradictory shared definitions. A common compatible
base hint can prevent that problem. Unframed Binary/Wire remain known-schema
formats and reject unsupported opaque values. No existing format encoding
has changed. Arbitrary sectioned file envelopes and numeric/implicit field
identities still require further extension tests.

## Next step: actual promotion

Add runtime-owned typed slots shared by authoritative and inferred definitions
at the implementation level, while keeping their public responsibilities
separate. Promotion must stage all values before committing, preserve absence
and original bytes, and track typed edits, undo/redo, copy/assignment and
reconstruction without stale serialized values. Live definition evolution,
inline recovery aggregation and cross-file reconciliation remain open.
