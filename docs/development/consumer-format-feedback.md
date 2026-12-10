# Independent consumer format feedback and extension worklist

The release acceptance objective is to express historical formats as prepared
LO6RS plans, not merely construct native objects using bespoke parsers and
serialize them with LO6RS defaults. Treat concrete consumer blockers as
engineering evidence. Core definitions must remain application-neutral; no
specific external game, class, archive, image format or compression library is
required by the public library.

## Initial qualified changes

| Need | Reusable mechanism | Evidence |
|---|---|---|
| Same source lines in a unity translation unit | `__COUNTER__` for public registration, link anchor, custom unknown factory identifiers; supported GCC, Clang and MSVC preprocessors | `tests/unity_registration.cpp` includes two same-line fragments and checks class identity, property registration and unknown factories |
| Physical field depends on multiple preceding values | `valueFrom(..., std::tuple{keys...}, factory)`, using typed per-operation locals | `tests/stream_record_layout.cpp`, `tests/reflected_record_layout.cpp` |
| Earlier semantic field is also an extent/discriminator | `valueAsLocal()` binds and encodes once, captures the value for later steps | Native and reflected dependency regressions |
| Interleaved arrays and length tables | `record_array<N>`, `arrayElement<T,N>`, `arrayElementFrom<T,N>`; enforce complete, nonoverlapping storage coverage; publish the whole property once | `tests/reflected_array_layout.cpp` |
| Nested independent physical payload | `record_framed(inner, frame, decoded_max)` reuses the existing `CStreamFieldCodec` contract | Bounded transformed-value regression in the stream record suite |

The new APIs are opt-in and preserve existing default formats. Prepared
instance-dependent layouts and arbitrary frame callbacks do not automatically
supply exact dictionary schema evidence. The initial split binding is limited
to fixed native value arrays; ownership-bearing arrays remain unsupported.

## Direct contextual structural record checkpoint

The experimental `CReflectedRecordLayout(cls, context)` overload prepares a
standalone direct-value plan against the shared effective field resolver.
It accepts renamed and reordered applicable fields, including inherited
shims, rejects omitted names and wrong profile identities, and preserves
omitted native fields. No native fallback occurs, even in permissive mode.
The first increment deliberately rejects managed setters, synthetic/translated
fields, compound inline bodies, dynamic metadata and automatic document
integration. It does not advertise exact dictionary schema evidence. See the
[record layout guide](../record-layouts.md#direct-structural-layouts-for-selected-class-shims-experimental).
The complete consumer request is still open; qualify the remaining mapping,
identity and composition cases before downstream migration claims.

## Ordered line grammar checkpoint

The independent `COrderedLineGrammar` component now preserves ordered field
occurrences, exact spellings, explicit null versus empty values, nested field
ownership and application-authorized opaque lines within a bounded extent.
LF/CRLF, delimiter, standalone block markers and indentation are configurable.
Checked value replacement and replay preserve unrelated lexical bytes.
See [ordered line grammar](../ordered-line-grammar.md). The initial direct
semantic binding now composes `record_ordered_line()` and
`record_ordered_optional_line()` with ordinary typed record values and
`CReflectedRecordLayout`, including an explicitly selected contextual profile.
Physical labels are independent of binding names, so repeated labels can
identify distinct ordered occurrences. Null and present empty values remain
distinct, absence rejects, and whole-record publication preserves omitted
native state. Fixed-tag typed nested blocks and explicit nullable child blocks now compose
through `record_ordered_block()` and `record_ordered_optional_block()` with
prepared record values, bounded lexical child extents and configured
indentation. They do not implement polymorphic class dispatch, variable
occurrence rules or retained lexical evidence for semantic replay.

## Explicit external structural schema checkpoint

The experimental `prepare_external_record_schema()` resolves an explicitly
selected scoped byte selector through one trusted provider. The provider
supplies both actual external description bytes and a corresponding prepared
reflected record; optional required digest evidence uses the existing
`CStreamDigest` interface. Exact key, expected class, effective profile,
completeness and limits are checked before body I/O. A selector-only format
must explicitly omit verification; it must still supply the schema. The
normal record execution rechecks the context, including staged asset changes.
The initial regression covers two inherited game profiles with identical
selector bytes in separate scopes and a nonseekable bounded body. See
[external ordered schemas](../record-layouts.md#external-ordered-schema-selection-experimental).
The provider remains responsible for schema-to-plan correspondence and its own
bounded I/O. Portable schema compilation, contextual physical layout evidence,
polymorphic nested dispatch, document integration and authentic consumer
acceptance remain open.

## Binary polymorphic object checkpoint

`record_binary_object()` composes approved class-name aliases, an independent
string codec, an optional empty-name null sentinel and prepared exact reflected
bodies. `asUniqueValue()` constructs a private uniquely owned object, including
an exclusive contextual direct-field layout. Native staging records and counted
collections can use the codec without a document wrapper or extra identity.
See [record layouts](../record-layouts.md#class-name-discriminated-binary-object-values-experimental)
and the [handoff](binary-object-handoff.md). Ownership-bearing reflected parent
bindings and class/graph reference wire selection remain open.

## Explicit polymorphic ordered-object checkpoint

`record_ordered_object()` selects a bounded uniquely owned child definition
from a prepared application-approved tag/class/layout table. The selected
class must be constructible, derived from the declared base and match the
active effective definition before factory invocation. Nulls are explicit;
unknown tags and native-only alternatives reject even in permissive mode.
The table reuses `CReflectedRecordLayout` rather than adding another
reconstruction engine. Its codec composes with preceding typed count locals
and the existing `record_sequence()` mechanism, including zero children and
null slots. The enclosing native record owns the children until successful
return; asset-context reads require a surrounding active transaction so late
failures roll back staged knowledge. See the [ordered grammar guide](../ordered-line-grammar.md#explicit-polymorphic-child-selection-experimental).
Ownership-bearing reflected parent fields, reference/graph semantics,
optional lookahead, retained lexical evidence, parameterized or
unknown factories and portable declaration compilation remain open. No
consumer-specific format or release deferral is introduced.

## Count-free bounded collections checkpoint

`record_extent_sequence()` repeats a typed element within an independently
specified exact byte extent. `record_ordered_block_sequence()` uses the
existing lexical block to establish that extent, then repeats the same
semantic codec. Both enforce explicit minimum/maximum cardinality, the
operation's collection limit and positive byte progress; a malformed final
child is not an end marker. No extra count is serialized. Mixed approved
polymorphic children and explicit null slots compose in native record plans
with the existing asset transaction. Arbitrary unframed occurrence lookahead
and reflected ownership-bearing properties remain open. See the record and
ordered-line guides and their corresponding executable regressions.

## Derived serialization consumer feedback

The separate [R01–R11 assessment](derived-serialization-feedback.md) records
new practical requirements, their feasibility, implemented primitives and
remaining acceptance. The initial bounded byte-transform pipeline, modular
delta, optional zlib adapter, planar rearrangement, inclusive lengths, bounded
checksum fields and indexed regions are available through the existing stream
interfaces. The [programming guide](../byte-transforms.md) explains their
composition. Coordinate original-wire retention, cross-buffer traversal,
external knowledge and derived metadata with the existing roadmap; do not
introduce consumer-specific types or speculative portable callbacks.

## Historical object consumer addendum

See the [historical object consumer assessment R12–R19](historical-object-consumer-feedback.md) for the next
recursive object, collection, dynamic grammar, resource and editor objectives.
Coordinate with R01–R11; do not duplicate abstractions or change release scope.

## Next work and acceptance

1. **Contextual structural plans:** use the same effective field resolver as
   named serializers and contextual editors. Prepare a plan against an explicit
   effective class description, not all native storage. Bind applicable direct
   fields, reject missing/duplicate applicable fields and preserve omitted
   native state; qualify inherited and mapped fields, then synthetic/translated
   mappings with explicit transactional state. Pin the selected shim throughout
   execution. An incompatible selected description rejects rather than invoking
   the native plan. Application-only transitions and already-authorized policy
   apply. The native standalone constructor continues to reject selected shims; the
   new contextual direct constructor is the first explicitly selected path.
2. **Schema selection and dependent polymorphism:** use independent approved
   schema providers and application-selected contexts for ordered inherited
   class definitions. Distinguish a selector/hash from the schema itself;
   validate evidence before using it. Bound polymorphic/nullable definitions
   and references using existing reconstruction and identity machinery. No
   guessing boundaries of unknown unframed bodies. Add tests with two different
   layouts of one native class, renamed/reordered fields and omitted state.
3. **Ordered named grammars:** integrate the implemented independent line-oriented lexical
   component (configurable line endings, first-delimiter handling, block
   markers, indentation rules) feeding ordered named-field traversal. Direct
   explicitly ordered scalar/value bindings and fixed-tag bounded nested scopes
   are implemented, including explicitly approved uniquely owned polymorphic
   children, count-dependent sequences and explicitly bounded count-free
   sequences in native record plans. Next qualify ownership-bearing reflected
   parent bindings and optional/unframed occurrence rules.
   Preserve duplicates as distinct occurrences rather than collapsing into a map;
   distinguish explicit null, empty and absent values. Select occurrence rules
   and class definitions through the application. Preserve opaque text and
   exact spelling/terminators only when provenance permits; reject unframed
   unknown boundaries. Test alternate syntax and independent synthetic formats,
   not an embedded copy of a consumer reader.
4. **Transforms and preservation:** reuse existing payload framing and typed
   value composition. A compression implementation belongs in a consumer or
   optional adapter. Qualify compressed and decoded budgets, truncation,
   trailing input, partial transform failure, independently bounded streams,
   and whole-value publication. Provide separate retained original evidence
   and explicit regeneration/invalidation policy for edited semantic data;
   byte-exact unchanged replay is stronger than lossless recompression.
   Preserve coupled payloads with a common layout/dependency contract rather
   than specialized image storage. Integrate with supplementary carrier work;
   do not conflate auxiliary original bytes with semantic properties.
5. **Portable plans and independent acceptance:** introduce declarative typed
   references to earlier fields/locals, checked expression nodes and approved
   transform registries only after the executable contracts are stable. Use
   neutral independently compiled read/edit/write examples. Consumer must
   validate against authentic files and independent reference readers, not
   simply round-trip through a private copy of the LO6RS grammar.

Keep the existing standalone supplementary carrier roadmap active; this
worklist complements, rather than replaces, the 0.1.0 release plan. No new
release deferrals are implied. Continue TDD, frozen historical fixtures,
strict compiler warnings, and exact-candidate qualification.
