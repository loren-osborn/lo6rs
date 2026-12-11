# Read-scoped unknown definitions and candidate inference

The recovery reader can preserve an unrecognized class or property even when
its application definition is unavailable. The recovered class is a soft error,
not an authoritative runtime implementation. No new class is published to the
permanent registry. Native pointer compatibility is still established by the
existing placeholder factory and structural base inference mechanisms.

Read this guide when implementing a recovery-aware editor, supplying trusted
candidate types, or inspecting read-scoped definitions. Graph and tree recovery use common
structural traversal, checked placeholder construction and native-base
constraints. Pointer codecs share the document relationship service while
document ownership and construction scheduling remain distinct. A custom
placeholder factory returning null or an incompatible object is rejected
before publication. See the [implementation map](serialization.md#graph-and-tree-implementation-map).
For ordinary strict loading, start with [serialization](serialization.md).
If the historical class layout is already known, prefer an explicitly
authorized [asset context](asset-contexts.md) or [runtime schema](schema-definitions.md)
over inferring it from recovered values. Choose the physical representation
independently; recovery is not a format detector.

## Contents

- [Decide what kind of historical information you have](#decide-what-kind-of-historical-information-you-have)
- [Explicit loading APIs](#explicit-loading-apis)
- [Inspecting the original population](#inspecting-the-original-population)
- [Recovery pipeline and failure boundaries](#recovery-pipeline-and-failure-boundaries)
- [Optional population-based type suggestions](#optional-population-based-type-suggestions)
- [Complete program](#complete-program)
- [Format capabilities](#format-capabilities)
- [Promoted values and typed editing](#promoted-values-and-typed-editing)
- [Instance-level typed reflection](#instance-level-typed-reflection)
- [Owning-tree recovery and whole-population narrowing](#owning-tree-recovery-and-whole-population-narrowing)

## Decide what kind of historical information you have

| Available knowledge | Recommended starting point |
|---|---|
| The native class and its current layout are known | Strict loading using the selected physical format. |
| A historical native layout and its migration rules are known | An authorized translated asset context; use a separate context for each selected layout. |
| Portable runtime class declarations and trusted native bridge factories are available | Parse the declaration with a known representation, then explicitly install it using the [schema guide](schema-definitions.md#basic-workflow). |
| Stored class or field layout evidence is available, but a native implementation is missing | Inspect and reconcile the stored evidence; request permissive recovery only for a format that supports the required retention. |
| Neither a compatible layout nor sufficient framing is available | Stop and obtain more information; unknown-data recovery does not guess an unframed byte layout. |

Recovered evidence, declared semantic types and executable native definitions
are distinct. A candidate inferred from a population is a hypothesis about
its values, not authorization to install a runtime class. Inspect, edit and
re-export recovered data only within the supported representation and ownership
contracts. See [format capabilities](#format-capabilities) for restrictions.

## Explicit loading APIs

Use the strict or permissive entry point for the desired operation. For example,
`read_tree_strict(in, format<CText>())` or
`read_tree_permissive<CCreature, CTerrain>(in, format<CText>())`. The latter
establishes the explicitly named recovery factory contracts before reading.
Ordinary reflected pointers do not impose these factory dependencies. The
Context-based APIs below are retained during migration; the underlying
implementation is still shared; complete recovery-code isolation and automatic
base enumeration remain pending. Automatic native derivative generation is implemented.

## Inspecting the original population

`read_graph` returns a `CObjectGraph` with two additional read-only views:

- `unknownClasses()` lists shared `CUnknownClass` descriptors for unresolved
  serialized class names, including classes with no extra properties. The
  descriptor exposes `name()`, `nativeBase()`, `m_pDefinitions`, and
  `m_missingRequiredMetadata`.
- `unknownPropertySets()` lists `CUnknownPropertySet` populations for both
  unresolved classes and recognized classes with retained unknown properties.
  A set has a `m_className`, originating `m_format`, `m_pNativeClass`,
  `m_bUnresolvedClass`, `m_instanceCount`, and `m_properties`. In the unresolved case `m_className` is
  the serialized key and `m_pNativeClass` is the inferred native base; in the
  recognized case the name is the programmatic class name and `m_pNativeClass`
  is the authoritative descriptor. `find(key)` returns a property descriptor
  or null. Each `CUnknownProperty` has `m_name`, `m_observedInstances`,
  `m_missingRequiredMetadata`, and `m_pSuggestedType` (possibly null).

The scopes are **one successful graph, tree or bounded forest read** and one
logical class within that document. Recognized classes are keyed by authoritative descriptor; unresolved
classes are keyed by their serialized names in the selected format/profile
context. They are separate key domains, not a global string dictionary.
Every instance of an unresolved class shares the same `CUnknownClass`, and
all instances with retained generic data for one population share the same
property set. Known instances with no opaque properties count in the
population denominator without acquiring a `CGenericData` allocation. Property
names are exact logical serialized keys returned by the codec. Absent values
are not samples. Order is first encounter in the allocated population and within the fields.

For each object, `genericData()->m_pUnknownClass` and `genericData()->m_pUnknownDefinitions`
provide access to the shared evidence. `genericProperties()` remains the
instance's independent preserved values. The descriptor owns no instances;
copying an object copies the opaque values but shares the read snapshot and
any immutable promoted value handles. Edits replace only the edited instance
value; shared handles cannot mutate the source or other copies.
A retained instance or shared descriptor can outlive the graph. Separate
reads never merge populations. Editing, erasing or adding opaque values does
not revise this historical snapshot or type suggestion; reread the updated
file to obtain fresh evidence. Re-serialization continues to use the instance
values, not the snapshot. Physically embedded values reached through selected ordinary reflected fields
(including arrays, sequences and optionals) are included after staged assignment
completes. Omitted profile fields, absent unresolved native fields, and custom
adapter destinations are excluded; opaque values are not treated as native
objects. Direct `read_object` now aggregates its root and ordinary embedded population within its assignment rollback boundary. The provisional descriptors are not `CClassInfo`/`CProperty` subclasses; present promoted values participate in ordinary instance-level reflection via `CReflectedPropertyView`.

Required consumer metadata missing from inferred definitions is reported as a
list of programmatic keys on each unresolved class and unknown property. Known
class/property contracts remain valid and are not reinterpreted. Optional keys
are not reported. The read-scoped `CSerializationPolicy::m_captureUnknownMetadata` hook can supply and validate consumer-parsed metadata evidence; absent or invalid required keys remain diagnostics. No default or authoritative value is invented. See [metadata contract](metadata-contract.md#metadata-evidence-from-an-independent-format).

## Recovery pipeline and failure boundaries

The reader first captures opaque values in their original physical grammar.
Class authorization and native-base narrowing happen during reconstruction;
finalization does not invent classes or execute scripts. The private
`CUnknownPopulationBuilder` in `serialization/population.hpp` then runs these
stages in order:

1. Discover final reflected native storage (including embedded values) after
   staged assignment, not addresses of temporary codec values.
2. Collect populations and count present samples, including authoritative
   instances with no unknown fields in the denominator.
3. Attach captured metadata and account for required keys with a shared byte
   budget for the document.
4. Validate each candidate list in full, then prove the candidates in ranked
   order against all present samples. Optional promotion retains the exact
   native values used in the proof; a failed candidate installs no sample.
5. Publish shared definitions to each instance, after all populations have
   been processed. Original per-instance evidence remains the serialization
   authority.

Finalization takes place inside the outer reconstruction transaction. A
candidate-list or metadata callback failure aborts the operation; graph
reconstruction attempts to restore its native snapshots to break owning
cycles, and direct-object reconstruction restores its destination. These
operations cannot reverse arbitrary side effects of trusted consumer code.
For native snapshot responsibilities, see [serialization](serialization.md#reflected-serialization-implementation-map).

## Optional population-based type suggestions

A trusted consumer can set `CSerializationPolicy::m_unknownPropertyCandidates` to a callback
returning a provider-backed `memory::Vector<TypePtr>` in preference order. It
receives the entire class population, one property descriptor, and the actual
originating `CFormat`. Only a format providing both `m_pCompleteGenericValue`
and `m_pCandidateValueEquivalent` participates. A candidate must successfully
decode **every present sample** through its normal `CType::readDefault`, pass
boxed validation and the format's complete-value check, then construct a
native value and establish equivalence with the observed sample. The first
matching candidate is stored as `m_pSuggestedType`. No candidates or no matches
leaves the field opaque. The callback is not called for ordinary known graphs
with no preserved unknown properties, or formats lacking either capability.
Candidates are not synthesized from values; the consumer supplies ranking.
No inferred type is chosen by library default yet.

Built-in Text and LegacyText compare structured lexical evidence: insignificant
whitespace, equivalent quoted escapes and decimal spellings (leading/trailing
zeros, decimal point and exponent) need not match byte-for-byte. Binary floating
candidates produce an **exact decimal witness** of the stored binary value,
not the usual shortest round-trip decimal. For example, `16777217` cannot be
represented by binary32, and `1000000000000000100` is not an exact binary64
integer even if a shortest decimal writer happens to reproduce the source.
`1.25` is exact; `0.1` is not exact in binary floating point and remains opaque
if no other lossless candidate is supplied. Negative zero is preserved as
separate evidence. The same rule applies inside nested collections; arbitrary
reordering or structural rewrites are not assumed equivalent. Ordinary known
property decoding and ordinary output spelling are unchanged. A typed edit may
use the normal rounded output spelling; a fresh recovery read of that file
may therefore no longer infer the same type without an authoritative schema.

Independent formats opt in with the static function
`bool candidateValueEquivalent(const CRuntimeValue&, std::string_view source,
std::string_view witness, const CContext&)`. It is invoked for every successfully
decoded, bounded candidate, even when the two byte strings match. The witness is
the ordinary value-only encoding for independent formats; a trusted consumer
may inspect the native value to establish a stronger proof. A format whose
encoding really is lossless may explicitly compare exact bytes; it may also
recognize equivalent alternate representations. Do not claim equivalence for
an encoding that hides rounding or other information loss. The probe does not
assume any external grammar. A complete-value capability alone no longer
enables inferred suggestions; opaque capture and ordinary loading are unaffected.

This is provisional representation evidence only. Observed values cannot
determine semantic bounds, defaults, enumerator vocabulary, intent, or original
native precision. Binary bytes may match multiple equally valid codecs; ranking
is still supplied by the consumer, not resolved by the proof. Promotion is
separately opt-in through `CSerializationPolicy::m_bPromoteUnknownProperties = true`.
Unmodified original bytes remain authoritative for recovery.

The callback, custom candidate codecs and equivalence proof are trusted host code. They must not
mutate the graph, retain references to unfinished population builders or have
external side effects. The probe context has the original resource limits
and identity encoding, but no graph objects, resolver, profiles or class loader.
Exposed object, pointer, reference, list-item and void descriptors (including
collection elements) are not valid candidates. The reader rejects null or
unsupported candidates and candidate lists exceeding `m_maxCollection`.
Candidates without an owned-value contract cannot be proved and are skipped.
The witness is bounded by the smaller of `m_maxString` and `m_maxGraphBytes`;
a witness exceeding that budget is a conservative nonmatch. Ordinary codec or
proof `CError`, `std::invalid_argument` and `std::out_of_range` indicate a
nonmatch; candidate-list callback exceptions, native lifetime failures,
allocation failures and unexpected exceptions propagate. Promotion retains the
same native values that were proved, publishing only after all samples match. This is not a sandbox for arbitrary custom
codecs. Candidate work scales with the number of present samples and candidates;
consumers should keep the ranked list small.

### Complete program

<!-- lo6rs-example: unknown_recovery -->

```cpp
#include <lo6rs/lo6rs.hpp>
#include <cassert>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

int main() {
    using namespace lo6rs;
    using namespace lo6rs::serialization;
    CSerializationOptions c;
    c.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
    auto integer_ptr = integer_type<int>();
    auto floating_ptr = float_type<double>();
    c.policy().m_unknownPropertyCandidates = [=](const CUnknownPropertySet&,
                                        const CUnknownProperty&, const CFormat&) {
        return memory::Vector<TypePtr>{integer_ptr, floating_ptr};
    };
    std::istringstream in(R"("Missing" 0x00000001 {
        "Weight" = 0012 ;
        "Next" = "Missing" 0x00000002 {
            "Weight" = 2.5;
        };
    })");
    auto graph = read_graph_permissive<CObject>(in, format<CText>(), c);
    assert(graph.unknownClasses().size() == 1);
    auto definition_ptr = graph.unknownClasses().front();
    assert(definition_ptr->m_pDefinitions->m_instanceCount == 2);
    auto property_ptr = definition_ptr->m_pDefinitions->find("Weight");
    assert(property_ptr && property_ptr->m_observedInstances == 2);
    assert(property_ptr->m_pSuggestedType == floating_ptr);
    assert(graph.at(0).genericData()->m_pUnknownClass == definition_ptr);
    assert(graph.at(0).genericProperties().front().m_value.render() == "0012 ");
    std::ostringstream out;
    write_graph(out, graph, format<CText>(), c);
    assert(out.str().find("0012 ") != std::string::npos);
}
```

Compile using `c++ -std=c++20 -Iinclude -Iembedded/ilcpl/include recovery.cpp -o recovery` from the
repository root (no additional provider source files for this standalone example).

## Format capabilities

Opaque capture and re-emission are separate from reference scanning and
candidate decoding. `CGenericValue::render()` is a byte string; a format may
use a `fragment` node containing arbitrary binary bytes, including NUL.
The format supplies `readGeneric`/`writeGeneric` and field discovery; it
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

## Promoted values and typed editing

With promotion enabled, the reader stages a native `CRuntimeValue` for each
present sample of the first matching candidate before attaching any to that
property population. If no candidate matches, the original value stays opaque.
Absence remains absence. A selected type must support the owned-value lifetime
contract; construction/allocation failures reject the read rather than silently
changing the selected type. A format that cannot decode complete generic values
still produces only opaque fields. See [runtime values](runtime-values.md) for
lifetime and storage details.

Each `CGenericProperty::m_pPromoted` is a nullable `shared_ptr<const CFallbackValue>`.
The native witness is transferred to the [canonical fallback holder](fallback-values.md)
only after successful proof; the original descriptor and wire evidence are retained.
The existing `value` is still the actual serialized representation; writing a
promoted but unmodified graph does not normalize it. The field's equality
operator compares the serialized key, value and header spelling as before, not
the identity of its optional typed interpretation.

Extend the program above by setting `c.policy().m_bPromoteUnknownProperties = true`
before the read. After the graph has been read:

```cpp
assert(graph.at(0).genericProperties().front().m_pPromoted->get<double>() == 12);
editor::CSession session;
session.select(graph.at(0));
session.editPromoted("Weight", 4.5);
assert(graph.at(0).genericProperties().front().m_pPromoted->get<double>() == 4.5);
assert(session.undo());
assert(graph.at(0).genericProperties().front().m_value.render() == "0012 ");
assert(session.redo());
```

`editPromoted` requires a present, promoted field on the selected writable
object. Unknown keys throw `out_of_range`; unpromoted values throw
`invalid_argument`. A wrong boxed native type or semantic constraint failure
is rejected. The edit constructs and encodes the requested value with the
originating format, captures that value with the generic codec, then decodes
and validates the captured value before committing. The newly encoded value
(excluding field framing) must fit the smaller of `m_maxString` and
`m_maxGraphBytes`, including quotes and escapes. A codec that reports an output
stream failure is rejected even if it emitted a complete-looking token. A lossy codec therefore
exposes its actual decoded representation, not a stale requested value. All
changes to the current bytes and typed interpretation commit together. The
session's existing history records a full field snapshot, so undo restores
both the exact prior bytes and typed value, and redo restores the new pair.
A failed edit changes neither state nor history. Explicit raw edits clear the
interpretation instead of making an unchecked typed value; editor undo of a
raw edit restores the previous interpretation. Direct raw edits have no undo
history. Erase/add and native copying retain the existing snapshot semantics.
The original read-wide `m_pSuggestedType` and observed counts are historical
and do not change after edits. Reread to infer a new population.

`serialization::edited_promoted_property` is the lower-level staging helper;
the caller must supply the originating configured format. Its returned full
field snapshot can be committed through `CObject::replaceGenericProperty`.
These are trusted APIs, not a mechanism for supplying arbitrary unchecked
native addresses. Candidate and edit codecs use a restricted value-only
context without graph resolution. `CFallbackValue::address()` is read-only;
its lifetime is bounded by the owning handle. No native member offset exists.

### Instance-level typed reflection

Include `<lo6rs/property_view.hpp>` (also included by `<lo6rs/lo6rs.hpp>`).
`reflected_properties(CObjectView(object))` enumerates the declared native
properties and the **present promoted** instance values. Use
`reflected_property(CObjectView(object), key)` for exact lookup. For native
properties this uses the programmatic name; for promoted properties the
original logical serialized key is both names. The view's `inferred()` and
`inferredDefinition()` distinguish provisional evidence from a declared
`CProperty`; `nativeProperty()` is null for inferred fields. The definition
is a historical shared read snapshot. `typeDescriptor()` retains the type;
`boxed()` copies the typed value and `address()` is a borrowed const address
valid until mutation or destruction. `assign(value)` performs normal native
assignment or stages the promoted value and bytes through the original
codec. The view checks the object lifetime, constness, class identity and
continued availability of the promoted field. It never publishes inferred
schema to the authoritative class registry.

```cpp
// recovered is a live CObject with a promoted property named Extra.
auto field = lo6rs::reflected_property(lo6rs::CObjectView(recovered), "Extra");
if (field.inferred() && field.type().nativeType() == typeid(double)) {
    auto before = lo6rs::memory::any_cast<double>(field.boxed());
    field.assign(before + 1.0);
}
```

`editor::CSession::fields`, `text`, `edit`, `editText` and collection path
operations and engine-neutral `scripting::CSession::describe/get/set` use
this typed view. Editor history retains the whole opaque/typed field so undo
restores original bytes. Raw edits remove the promoted interpretation;
ordinary lookup then fails until a typed value is restored (e.g. by undo).
Absent or unpromoted fields are not synthesized. Native descriptors and
registered native-property editors remain authoritative. The generic prompt
and ordinary serialized-value editor can edit inferred fields; reset and
default insertion reject inferred values rather than guessing defaults.
See [editor](editor-scripting.md) and [scripting](scripting.md).

Current limitations: this is an instance reflection overlay, not a new
native CProperty or globally registered class. Metadata registry snapshots,
resource-edge traversal, live schema evolution and cross-file reconciliation
are not implemented for inferred values. Direct `read_object` finalizes the
root and ordinary embedded population transactionally; it does not follow
external references or aggregate arbitrary independent raw codec reads. The separate [authoritative runtime class family](runtime-classes.md#authoritative-runtime-layouts)
is unchanged. Broader format support remains open; inferred metadata capture is available via a read-scoped consumer callback.

## Owning-tree recovery and whole-population narrowing

Ordinary named-field trees support explicit unresolved-class placeholders
and re-export through the originating compatible format. Text and compatible
named formats opting into structural scanning discover base constraints for all
roots and nested declared properties before constructing placeholders. The
worklist revisits members when a newly exposed native schema narrows the
class-wide base, rejecting incompatible constraints. Formats without this
capability retain single-pass recovery with consistent bases or trusted hints.
See [tree recovery](serialization.md#recovering-unresolved-tree-classes) for
strict defaults, authorization, stream boundaries and limits. Owning trees and
bounded forests share the graph's population finalizer. A read-scoped
`CUnknownClass` / `CUnknownPropertySet` snapshot groups owning and physically
embedded instances by unresolved serialized class name or known class descriptor.
Missing required metadata and opt-in ranked candidate inference/promotion apply
across this population. Absent fields contribute no sample; existing typed
editing and exact opaque-value undo work without a graph identity table.
Shared snapshots outlive the section through instance ownership. No change to
the ordinary class registry is made.

Instance-level typed reflection now includes present promoted properties. Direct
`read_object` population aggregation is implemented transactionally; broader format support remains open. Unknown embedded classes
and class-specific unknown construction/body codecs are rejected. Opaque nested
values are not guessed to be separate objects. The scanner is not a security
sandbox for trusted consumer codecs.

Captured descriptor metadata is independent of opaque instance fields. A
consumer may supply read-scoped metadata evidence through
`CSerializationPolicy::m_captureUnknownMetadata`; valid entries satisfy required-key
checks, while raw invalid/unknown/duplicate entries remain provisional evidence.
See [metadata contract](metadata-contract.md#metadata-evidence-from-an-independent-format).

Revised Text retains enclosing opaque field layout, including CRLF, indentation
and escaped names; ordinary known values may still be canonicalized. Staged
framed binary recovery can retain original external graph IDs, including
otherwise unreachable nodes, and a consumer-defined opaque context key.
Mismatched context rejects export and typed editing. Specialized unknown
construction or bodies still require trustworthy schema/codec evidence.
See release-plan R04 and design §7 for the owner-clarified requirement
that ordinary class-definition termination supplies both internal native
bridge families. Eligible ordinary classes now receive automatic internal factories at the class terminator. See [runtime classes](runtime-classes.md#generated-native-bridges) for the scoped method-list contract. The known-class allowlist no longer has to recognize an implementation placeholder: recovery authorization uses the unresolved logical name and inferred native base. Ordinary native definitions now enforce compatible automatic bridges at compilation; exceptional custom bridge promises require an out-of-line factory at linkage only when explicitly named as permissive targets, and non-final no-bridge native classes cannot be named in those packs. Strict pointer reflection is independent. Header-visible method contracts compose inherited native overrides automatically. Dynamically selected descriptors/root hints still require runtime factory validation. See the runtime-class guide.
