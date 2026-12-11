# Composable serialization and reader knowledge — agreed design, 2026-12-07

This design records the owner's clarifications of December 6–7, 2026. It
extends the [agreed design decisions](design-decisions-2026-11-25.md) and
[earlier composition research](research/composable-serialization-2026-12-06.md).
It supersedes their roadmap where inconsistent, not their existing usage
contracts. Examples here are requirements or illustrations, not claims of
implemented features or final wire specifications.

## Independent responsibilities

- Semantic types, native storage and reflection remain separate from physical
  representation and from ILCPL native invocation. The semantic source may be
  richer than any particular stored representation.
- **Encoding** represents a value (integer, UTF-8, palette indices, JPEG, etc.).
  **Framing** establishes extent, boundaries and organization (length/count,
  fixed extent, delimiters, escape rules, indentation/dedentation, alignment,
  containing frame, etc.). Intrinsically self-delimiting encodings may provide
  both; do not force artificial separation in their implementation. A length
  prefix is itself an encoded and possibly framed value. Escaping and byte
  transformations such as Base64 should compose with both.
- Text friendliness belongs to each *complete exposed representation*, including
  dictionary encodings and framing, not to the semantic type or an exclusive
  Text/Binary serializer family. A printable dictionary with a binary count is
  binary-only; a Base64 envelope may make a binary dictionary text-friendly.
  Text friendliness does not imply compatibility with a specific grammar.
- Bit and byte streams must be composable. Separate packing order within a byte,
  value significance order, byte order, alignment and padding. Track meaningful
  bit extent separately from physical byte extent. Preserve efficient aligned
  byte transfers. Lengths may count bits, bytes, code units, scalar values or
  elements; the unit must be explicit. A byte wrapper (Base64, for example)
  cannot recover a meaningful bit extent unless supplied or independently known.
- Character encoding is independent of string framing, escaping and length
  measurement. Preserve raw historical byte strings when required. UTF-8 can
  also be used as an integer encoding over its valid scalar domain; generalized
  UTF-8-like encodings are not necessarily Unicode. Other examples include
  fixed/variable-width integers, unary and prefix codes; implement as needed.
- A configurable enclosure/escaping strategy should support custom opening and
  closing delimiters, escape character, substitution rules and invalid-escape
  policy; indentation can be structural framing, not merely pretty printing.
  A stress test is a comma-escaped quoted string; another is a length-prefixed
  string whose count is a quoted Base64-encoded big-endian integer. Neither
  should require an application-specific string codec.
- Logical dictionary identity, entry encoding, reference encoding, dictionary
  framing, storage, scope and index stability are independently configurable.
  Discovery, read dependencies, finalization and physical ordering are distinct.
  Single traversal with multiple buffers is desirable. Sections may share a
  stream or go to separate files/resources using explicitly bound destinations.
  Different files can share an immutable dictionary snapshot; external retrieval
  and publication are application-controlled. Validate dependencies and limits.

## Frozen physical format and reflected declarations

A physical plan is established before a document operation. It remains fixed
through that operation; data, including a version signifier or a serialized
physical profile, must not silently change it. A nested payload may use a
separately and explicitly bound plan; its scope and boundaries are part of the
outer plan. A reflected physical profile is ordinary data when being serialized.
It can be saved with another known format, inspected, edited and validated into
an executable plan for a *subsequent* operation. Parameterized and recursively
composed component declarations should use approved typed registry entries;
never execute arbitrary factories/callbacks from untrusted declarations.

Plan preparation means resolving component references, validating contracts and
constructing ordinary reusable C++ component instances before an operation.
It does not imply JIT compilation, generated source, machine code or a virtual
machine. Document-level mixed bit/byte execution means sharing bit-aware
transport state among those ordinary components. Existing APIs may use the
word compile for preparation; runtime code generation is not a design goal.

Historical class versions are an application compatibility decision, not a
physical format switch. Application callbacks discover signifiers, select
translations and stage context changes transactionally before dependent class
resolution. Historical files need not embed schemas. Existing acceptance tests
cover two historical layouts using one fixed physical plan. Keep strict,
translated and permissive policies distinct; no guessing unframed unknown bytes.

## Information requirements and provenance

The central objective is to compute **what the reader needs to know to move
forward**, not merely whether a codec is lossy. Component contracts should
express typed requirements and what information they provide, derive, identify,
verify, approximate or omit, with scope, source, fidelity and dependencies.
Identification, validation and provision are distinct. A checksum may select or
validate a candidate dictionary but cannot supply its entries. A positional
ordered dictionary omits keys from the value stream; the keys may be supplied
elsewhere in the document, in an external resource, reconstructed, or assumed
known. Account for ordering and exactness constraints. Do not label every
contextual omission intrinsically lossy; evaluate completeness across all
participating sources. An optional fidelity enhancement is not a mandatory
prerequisite for a lower-fidelity read.

Compile statically knowable prerequisites before I/O; resolve concrete
instance/class/catalog dependencies during decoding. Availability is temporal:
a dictionary must be decodable from already available knowledge (or a known
bootstrap); a later section cannot satisfy an earlier prerequisite without an
explicit staging/seek strategy. Model alternative providers and dependency
cycles; report missing or inconsistent knowledge. Avoid claiming a general
solver can infer arbitrary application semantics. Unknown-class recovery can
supply definitions when the data provides sufficient evidence; inferred versus
authoritative definitions must remain distinguishable. Readers may be able to
skip, retain opaque framed bytes, recover values, reconstruct unknown classes,
or bind native classes at different levels of available knowledge. Preserve
provenance and unsupported information without unsafe native assignment.

Distinguish exact semantic, structural and byte-exact reconstruction. A
canonical representation may preserve values while changing original bytes.
Lossy conversions require explicit policy, not accidental truncation. Multiple
lossy observations may jointly constrain a richer source; a lower-fidelity
observation can add independent information. Preserve evidence and provenance
where possible; do not claim estimated values are original. Support optional
reconstruction components eventually, not a mandatory inverse algorithm.

## Schema supply, identity and verification

Schema includes class descriptions (inheritance, ordered properties, semantic
types and relevant definitions), and interpretive mappings needed by the
encoding. In particular, resource references by index need the identity and
index-to-entry mapping of their catalog, including reserved entries if relevant.
Name-based references do not require the original ordering or complete index
mapping, but still need catalog identity and name resolution. String/class
indices and enum/layout definitions have analogous requirements.

A format may supply full or partial schemas internally or externally, identify
without supplying them, validate individual classes (e.g. version + checksum),
validate the entire schema with a global checksum, combine these approaches, or
provide no validation and assume knowledge. Hash scope, canonical representation,
ordering, algorithm and coverage must be explicit, including resource mappings
where required. A class-only checksum does not validate a separate catalog.
CRC32 is a provisional accidental-mismatch detector; support pluggable hashes
and do not equate a checksum with cryptographic authentication. Confirm actual
external-format binary per-class metadata against historical evidence before claiming
compatibility. No requirement to send all definitions if the reader already has
them; a hash match is evidence under the chosen algorithm, not delivery of data.

### Initial implementation scope (reader-knowledge checkpoint)

`stream/knowledge.hpp` describes typed subjects with a scope and exact or
approximate fidelity. A declared step becomes hypothetically executable when
all its requirements are available; its outputs and evidence are then added
monotonically. Identification and verification are distinct from provision.
Initial facts are supplied by the caller. Optional steps may remain blocked.
The report exposes direct unsatisfied prerequisites (not a minimal external
knowledge set); unseeded cycles stay blocked. The closure is a static analysis
of declared possibilities, not a decoder, trust verifier or proof of successful
I/O. It does not yet distinguish each output's origin, record actual evidence
provenance, infer complementary fidelity gains, or validate contradictory facts.

Prepared Binary plans expose this analysis via `readerKnowledge()`. Embedded
class dictionaries provide class layout and ordered keys, while packed external
schemas require that knowledge from the reader. Existing versioned external
schema comparisons validate only the version token. The analysis follows real
section dependencies and the reconstruction barrier after all sections; it
assumes an already selected physical format and access to its document bytes.
Exact means the stated serialized layout is available, not that a compatible
native class or the original source value is guaranteed. Custom sections may now supply a separate semantic knowledge contract via
`CStreamSectionComponent::readerKnowledge()`. Without that contract they remain
opaque. Actual scheduling still uses the section specification: consumers must
explicitly declare physical section dependencies when semantic facts depend on
other sections. The knowledge closure does not rearrange execution.
Legacy Text and Wire plans explicitly report that analysis is unsupported.

`stream/checksums.hpp` defines a trusted immutable digest interface; the
provisional CRC-32/ISO-HDLC uses four big-endian digest octets. `verify_digest`
checks the selected algorithm identity and candidate bytes; a match does not
supply the candidate or establish exactness or cryptographic authentication.
`binary/schema_fingerprints.hpp` provides independent canonical v1 fingerprint
inputs. Each scope starts with a length-prefixed domain identifier. Counts and
string byte lengths use eight big-endian octets, strings are exact bytes, and
type tags/settings/children and local property lists retain their order. An
ordered class dictionary preserves encounter order and parent names; a per-class
description preserves its root-first ancestry and is independent of unrelated
indices. A resource mapping includes catalog identity and all ordered slots;
absent and present-empty slots have distinct one-byte presence markers. These
inputs are bounded and are deliberately not a document grammar or a complete
schema fingerprint covering all possible context: separate dynamic type
dictionaries, native behavior, resource contents, and any additional mappings
are outside their scope. Existing revision-1 bytes remain unchanged.

Opt-in sectioned Binary revisions greater than 1 now support global embedded
class-dictionary and per-class ancestry digests, separately or together.
The explicit algorithm identifier and digest bytes have a small independent
bootstrap framing; profile selection fixes their scope and algorithm before
read. Embedded evidence is checked during inspection and before native
reconstruction. External and versioned-external profiles may instead include
a class evidence table (names and per-class digests, not layouts). Inspection
reports these as unverified; the reader checks its context-selected layout
before consuming each object body, including embedded statically typed
objects. This validates the stated layout only, not native behavior or the
separate dynamic type vocabulary. A fixed externally supplied indexed class
dictionary now also supports global digest validation (see below). Reflected
profile bindings select trusted digest
components; `lo6rs.external.v1` is an additional opt-in sectioned packed base,
not a replacement for any default.

An external resource-mapping digest section accepts an application provider
for the agreed catalog identity and ordered slots. It requires an available
candidate and verifies it before object reconstruction; custom-section
inspection currently also requires the candidate. Its semantic knowledge
contract requires an exact resource mapping and reports verification evidence
without supplying the mapping. This is not an index codec, resource provider,
or a catalog installer. The application must keep the verified candidate
consistent with the mapping used by its index interpretation. Actual read-time
knowledge accumulation and provenance remain future work.

### Independent dictionary sources and physical encodings

The ordered logical string mapping now has three opt-in/legacy physical
strategies: the original offset/blob section, an independently counted stream
of entries, and a fixed external mapping accompanied by digest evidence only.
Count and entry codecs for a counted section are independently selectable
and reflectable; an entry codec cannot require the dictionary it is building
or another section service. The count describes entries, not bytes. A
text-compatible entry and count combination can appear inside a Binary file.

The trusted host can supply a fixed ordered string mapping and/or a fixed
parent-first class dictionary per operation. Both are session-local snapshots;
missing entries, duplicate identities, invalid layouts and limits are errors.
Object class indices remain indices even when their layouts come from outside
this file. Writers cannot grow either fixed dictionary and must match the
selected native class layout before encoding its objects. Readers verify the
entire selected candidate before reconstructing any dependent object, with
optional per-class checks in addition to the required global class digest.
Inspection currently requires the external candidates as well. The structural
knowledge plan requires each external dictionary rather than claiming that its
digest provides it. Dynamic property vocabularies remain separately embedded
and outside these fingerprint scopes. The provider callback is host code,
not an instruction to fetch data or execute code obtained from a document.
Host-registered typed provider identities are now reflected source bindings.
Preparing a profile resolves the trusted provider but does not call it. Actual
external files, general source selection and read-time provenance remain
separate work.

Embedded class descriptions (including the dynamic vocabulary) now also admit
independent string and index codecs. These encode the class count, parent
indices, property counts, names and recursive type layouts without requiring
the object string pool. Object-level class indices are unchanged. The codecs
are reflected independently of the string dictionary's count and entries.
Class and string dictionary encodings can therefore be text-friendly within a
Binary document without altering the meaning of any index.

The dynamic-property vocabulary has its own canonical v1 domain and opt-in
verification record in an agreed sectioned Binary revision greater than 2.
Its fingerprint covers ordered tags and recursive types, not actual dynamic
values or native behavior. The structural knowledge plan recognizes this
vocabulary as supplied by indexed class sections and reports verification
when enabled. Native reconciliation and concrete read-time provenance remain
separate concerns. The independent class encoding and vocabulary evidence do
not change the previous default formats.

Actual resource-index interpretation now uses an immutable document-session
snapshot selected by a catalog-scoped indexed mapping section. The same
owned snapshot is fingerprinted and resolves codes; code zero is null and
slot plus one is a present identity. Native catalog IDs remain independent.
An agreed sectioned revision greater than 3 is required; the profile is not
inferred from the revision alone. Native retaining resources and ordinary
named list references use this service only for selected catalogs. The
provider and the mapping's name domain are host-selected. Automatic catalog
installation and payload retrieval remain separate, as do actual read-time
knowledge provenance. Reflected indexed-section definitions now select a
trusted registered mapping provider and digest, without invoking the provider
during preparation.

Standalone counted string/class dictionary codecs now accept independently
configured metadata codecs and explicit physical stream extents. Trusted
byte-source adapters supply decoded ordered mappings to the existing external
provider/digest contracts. A separate dictionary's physical representation
may be text-friendly even when its dependent document uses compact binary
indices. Class storage contains portable layout descriptions, not native
factories or the dynamic-property vocabulary. No implicit path selection.

All sectioned Binary document modes (graph, tree, forest, direct object)
can be staged in one traversal into exact header bytes and independently
owned named section buffers. Shared directory validation checks inventory,
individual offsets and total extent. Trusted section-source callbacks receive
exact declared extents only after header validation. The reader traverses the
validated buffers through a sequential borrowed view, avoiding a second
contiguous document copy; it still stages individual sections. The host
selects destinations and may publish through a single-publication transaction
contract: private stage, complete commit or unchanged previous snapshot,
nonthrowing rollback. LO6RS validates before staging and invokes rollback on
failure. This is not a concrete cross-file atomicity implementation or an
on-disk manifest format. True bounded external streaming, nested sessions and
native catalog installation remain open.

## Default formats and negotiated Wire protocol

Before production, provide documented, usable Text, Binary and Wire defaults.
Text and Binary are static document formats; prefer self-describing defaults.
Historical profiles remain separate. Exact default grammar/schema coverage and
migration/version policy are still design work; preserve existing bytes until
an explicit revised format is introduced and qualified.

**Wire is intended to be an interactive protocol, not merely a static byte
encoding.** A pre-established protocol decision tree (or equivalent explicit
state machine) specifies permissible messages, their fixed encodings/framing,
prerequisites and branches. Authority is selected explicitly. For example:

1. The authoritative peer sends a class-dictionary digest with agreed scope.
2. The receiver checks a candidate dictionary. On match it acknowledges and
   proceeds to the next informational prerequisite.
3. On mismatch or absence, the protocol branches to exchange the required
   definitions, verifies the resulting dictionary, and proceeds only when the
   prerequisite is satisfied (or rejects the session).
4. Repeat for other needed knowledge, e.g. resource index mappings, then send
   dependent objects using the agreed state.

The decision tree is fixed as protocol configuration, not an arbitrary
mid-message format switch. The branch and accumulated knowledge are dynamic.
A negotiated transfer can use explicitly predefined branch-specific message
plans; received declarations do not replace the plan currently decoding them.
Protocol state, roles, direction, message framing, authority, mismatch/error
paths, timeouts, limits and validation/transaction boundaries need explicit
contracts. Do not invent the default handshake, security guarantees, authority
policy or transport API in this documentation checkpoint. Negotiated knowledge
is separate from the physical plans and historical class compatibility policy.

A Wire transcript or snapshot may also be persisted as a static file. A
replay cannot negotiate with an absent peer. Its initial knowledge, direction
and branch evidence or checkpointed state must be supplied or reconstructible
as required by that protocol. A capture may need a starting schema/dictionary
snapshot, a record of synchronization exchanges, or externally supplied
knowledge; an arbitrary one-way fragment is not automatically self-contained.
Replay uses the same message encodings and protocol semantics, without implying
that every capture is independently decodable. Actual historical layout needs
fixture evidence. Current `CWire`/configured Wire are static codecs, not this
future negotiation implementation.

## Deferred reconstruction research

Inverse image reconstruction from complementary lossy encodings and approximate
3D reconstruction from multiple renderings are potential research directions.
Neither is a prerequisite for initial releases.

## Integrated format candidates and initial Wire negotiation checkpoint

Explicit nested document context helpers now clear inherited physical and
identity services. Semantic knowledge may be inherited in the enclosing asset
transaction or independently selected with bounded child options. Parent and
child dictionaries are independent unless explicitly supplied by a host. A
caught inherited failure does not create a savepoint; propagate failure to the
outer transaction. Bounds and exact frame consumption remain separate from the
context helper.

The opt-in Binary candidate uses revision 5 with embedded dictionaries,
global/per-class schema evidence and dynamic vocabulary verification, exposed
through `CBinaryConfiguration::selfDescribing()` and reflected base
`lo6rs.binary.v2`. Existing defaults are unchanged; verification does not supply
missing native implementations or authenticate content. A Text prototype uses
`CTextRuntimeSchemaEnvelope` to deliver portable runtime declarations before a
dependent tree with atomic contextual installation. It does not yet supply all
native class layouts. Revision 1 uses counted framing; the opt-in line-indented
revision 2 prototype is described below.

A typed string-dictionary exchange now implements the match-or-synchronize
branch with immutable authority/receiver snapshots and explicit pending token
checks. Both peers select the contract before exchange; messages cannot change
the algorithm or storage codec. The ready-gated provider adapts the agreed
mapping to ordinary external-dictionary Binary serialization, retaining the
session and independently validating dependent documents. This is an initial
single-subject protocol implementation, not yet a network message format or a
security handshake. Bounded message encoding, class/resource synchronization,
composed protocol steps, session authority/transport/error policy, and recorded
branch evidence with replay remain outstanding. Existing static Wire is unchanged.

## Serialized negotiation and capture checkpoint

The initial typed dictionary protocol now has independent bounded versioned
message bytes (`LWN1`) and supports ordered class-layout snapshots as well
as strings using the same decision implementation. Explicit roles and a fixed
ordered list of distinct knowledge scopes define the current prototype's
multi-subject decision tree. The application selects contracts before the
exchange. Both parties' session-wide providers gate dependent operations
until their own complete agreement. A scope/digest token identifies the
pending subject, not a security identity; CRC32 remains mismatch evidence.

A bounded chronological capture (`LWC1`) includes both directions of negotiation.
Replay of the receiver constructs fresh endpoints under the selected protocol
and starting knowledge, comparing emitted decisions against recorded replies.
If a dictionary was matched rather than transferred, the replay must obtain
that knowledge independently. A transcript is not automatically self-contained,
and no candidate can be reconstructed from a digest alone. The codec validates
physical framing separately from replay path validation. These are prototypes,
not an approved final Wire handshake or live network transport. External
policy for authority selection, I/O failures, retries, resource maps, dynamic
renegotiation, comprehensive knowledge manifests and static payload packaging
still needs design/integration. Existing static Wire remains unchanged.

A first dependent graph channel (`LWG1`) uses a fixed sectioned Binary plan
with both agreed session-wide dictionary providers. A complete session is
required before reading or writing any graph bytes. The bounded graph frame
has independent physical identities and ordinary Binary verification, and
the reader commits the enclosing asset transaction only after exact frame
consumption. A separately saved negotiation capture can restore the reader
state for interpreting recorded graph frames. A single integrated capture
container, other document modes and negotiated resource mappings remain
outstanding; the prototype is not the final default protocol.

## ASCIIbetical catalogs and batched Wire reconciliation

The owner clarified that ordinary resource lists already have two distinct
orders (see [catalogs](catalogs.md)): stable native slots, each with a canonical
name, retain count and optional unique resident payload; and an ASCIIbetically
ordered list of live slot indices. The default comparator is unsigned-byte
lexical order. The deleted-count sentinel is conceptually -1 (currently
`UINT32_MAX`); deletion hides the slot from live traversal without reassigning
its name or index. Reinstating that name restores the same slot. Inserting a
new name in traversal order does not move existing native slots. Residency
and retain counts are local state, not normally synchronized dictionary values.

Reconcile unique keys in canonical ASCIIbetical order, not native slot numbers
or local ordinal positions. A new negotiated mapping may assign wire indices
in this canonical order and each peer independently remaps to its native slots.
Preserve the chosen null/hole conventions. Existing historical or explicitly
ordered physical dictionaries must retain their prescribed index mappings;
never silently sort those formats. Tombstone history is local unless an
explicit format requires it; removing a surplus live key from the negotiated
mapping does not imply deleting a native resource or invalidating references.

The owner proposes three levels of bisection per exchange: a mismatching range
is partitioned by seven authoritative median key/value-digest pairs into eight
open subranges. Both peers use the same pivot keys, not their own numerical
midpoints; pivot entries are checked separately, including explicit absence.
For smaller ranges, fewer pivots suffice. Return the receiver's pivot status
and eight corresponding range fingerprints (including empty ranges). Batch
independent mismatching ranges into each logical request/response round,
subject to frame and work limits. Identical ranges need no further exchange.
Empty authoritative ranges identify surplus receiver keys even when the
receiver has no matching pivot. Repeat only on mismatching subranges. The
purpose of eight-way subdivision is to reduce latency, not merely bytes:
roughly seven refinement rounds for a million entries rather than twenty
binary levels in an ideal balanced sparse-difference case, excluding the
initial comparison and final transfer/confirmation. Actual costs vary.

After reconciliation, request/transfer only missing or changed values, and
stage removals from the agreed mapping. Verify the complete authoritative
mapping (including required ordering) before publishing it or unlocking
any dependent messages. Retain existing complete replacement as a fallback.
Use immutable snapshots, unambiguous canonical key and value framing,
versioned digest scopes, bounded ranges, entry counts, work, message and
transfer sizes. A matching digest is evidence, not data provision or proof of
identity. CRC32 remains provisional; use pluggable stronger digests where
appropriate. A capture of a matched range requires the corresponding initial
knowledge at replay unless the capture separately supplies it.

The initial eight-way strategy is now implemented in
`stream/wire_reconciliation*.hpp`. The snapshot sorts unique unsigned-byte
keys and caches value digests. Range fingerprints use counted keys and value
digests, and the final evidence separately hashes the actual canonical keys
and values, not merely the cached digests. The scope and algorithm are agreed
by the host. The default fanout is eight (configurable from 2 through 64);
small ranges send all remaining keys as pivots. Each refinement round includes
all currently unresolved nonempty authoritative ranges. Mismatching empty
ranges become removal intervals; missing or changed pivots become complete
value updates. The final patch is staged on a copy of the candidate and
verified against the original whole-snapshot offer. Confirmation gates the
authority's dependent operations. The message and capture codecs are
versioned LWR1 and LRC1; see [stream formats](stream-formats.md).

Canonical string and live-name resource mapping providers now connect these
endpoints to actual Binary document operations. Native catalog indices,
residency and tombstones remain local. The new strategy is explicitly selected;
existing full-transfer endpoints, arbitrary historical index mappings and
static defaults are unchanged. The host may start a fresh full-transfer exchange
if refinement is unsuitable or exceeds a ceiling; no implicit strategy switch
or adaptive fallback is implemented. Currently an oversized refinement batch
or patch is rejected rather than fragmented; the round and query ceilings
bound total comparisons, and the snapshot/frame ceilings bound byte extents.
Class-entry reconciliation now uses the stable class name as key and a
versioned local layout value containing the parent name, rather than a
transient parent index. A base layout change does not change its unchanged
child's local description. The reconciled set is visited in unsigned-byte
lexical order, emitting ancestors first and remapping parent indices into
this deterministic parent-first order. This is distinct from lexical name
traversal and does not preserve historical class indices; those remain
available through explicit full replacement. The typed class contract checks
missing parents, cycles, inheritance depth, duplicate inherited properties,
and layout/count/byte limits before confirming a staged snapshot, independently
of matching digest evidence. No native class installation occurs.

Mixed Wire sessions select each subject's role, strategy, scope, digest,
limits and order in trusted host configuration. Full string/class transfers
and canonical string/class/live-resource reconciliation may be interleaved
as successive prerequisites; dependent providers are unavailable until every
subject agrees. Typed name-only and class endpoints validate the corresponding
semantic inventory before publishing agreement. The graph adapter accepts
both the original full-transfer session and the mixed session. Existing
LWN1 and LWR1 physical frames are combined by a host-registered per-scope
codec; received messages cannot install contracts or alter strategy. LWM1
unifies a completed negotiation prefix and subsequent LWG1 graph frames,
with exact response replay from externally supplied starting knowledge.
Graph payloads remain opaque to the recording codec and must be validated
by the ordinary graph reader. No renegotiation or bidirectional payloads
are included yet; replay does not constitute an independent transaction
across every graph. See [stream formats](stream-formats.md).

Adaptive latency/bandwidth policy, fragmented batches, stronger digest
selection, reflectable decision/authority configuration, native resource
payloads and installation, and live transport/recovery remain outstanding.
CRC32 is the provisional tested digest, not authentication or collision-proof
equality. Arbitrary sequences without stable keys remain a distinct problem.

## Bounded implementation order

1. Record this design and package it before changing C++.
2. Introduce bounded bit-aware transport primitives, then integrate into the
   existing stream component seams incrementally; preserve byte-oriented paths.
3. Generalize index/integer and framing composition and escaping; exercise the
   odd prefix/enclosure examples; add Boolean/float and character codecs as
   required. Avoid a new parallel serializer.
4. Extend reflected profiles with approved component parameters and children;
   introduce information requirements/provision contracts incrementally.
5. Compose positional layouts, schema/dictionary provision/validation, catalog
   mappings and multiple destinations; prove independent contexts and rollback.
6. Qualify self-describing defaults and design Wire decision-tree negotiation
   with deterministic captured/replayed streams, including missing knowledge.
7. Use representative authorized consumer fixtures to drive remaining specializations
   and release qualification; maintain ALife integrated acceptance. No synthetic
   compatibility claims, indefinite architectural expansion or weakened CI.

Order within these slices is an implementation recommendation, not additional
owner requirements. Commit and verify each small slice; report local versus
external results accurately. See [current handoff](development/continuation-handoff.md).


## Stream transport and editable Text framing (implementation checkpoint)

Bounded stream-backed cursors hold a single pending/cached octet and allow
aligned bulk byte transfer without seeking. Their physical packing and integer
significance policies are independent. Transport failures are terminal and
cannot provide memory-cursor atomicity. The existing bit-length frame can use
staged or streaming execution with identical physical bytes. Streaming
callbacks must stage semantic effects until exact extent and final padding
are checked; aligned byte-codec bridges stage individual fields. Fixed-pattern
Boolean and signed integer codecs share either cursor. The full prepared
reflected document operation still needs a shared bit/byte transport binding;
these components do not implicitly change the existing byte-only plans.

An initial line-indented enclosure uses a `|` opening line, configured
space/tab prefix on every payload line and an explicit dedented `.` closing
line. LF separators and empty final lines preserve payload bytes; decoded
limits and complete validation precede the read continuation. It is not an
implicit whitespace-normalizing grammar or a binary-to-text transformation.
The markers and prefix are provisional implementation choices. Further
native-schema Text work should use actual integrated document requirements,
not assume this enclosure already supplies native layouts or defines the
final text grammar. Preserve the legacy representations.

The opt-in `CTextRuntimeSchemaEnvelope::mergeFriendly()` prototype selects
revision 2 with two consecutive indented enclosures (runtime schema and
tree). A successful length-changing scalar edit needs no count correction;
out-of-range and malformed edits roll back contextual schema installation.
Revision 1 remains the default. No full native schema or graph support.


### Text graph and selected class shape checkpoint

Explicit graph modes now accompany the counted and indented runtime-schema
prototypes. Revision 3 adds a third indented class-layout section, composed
from decimal count and quoted string components. The ordinary object traversal
observes encountered class bodies, including embedded values; the stored
inventory contains their parent-first ancestry and ordered selected fields.
The reader verifies the supplied layout against the already selected native or
transactionally installed runtime class, and requires coverage for each decoded
object. Exact shape comparison is possible because the section supplies the
actual shapes, rather than only identifying them through a checksum. It does
not install native bindings or choose a translation. The shared type-shape
vocabulary is narrower than a full semantic CType declaration; unsupported
shapes are rejected and omitted constraints/dynamic/catalog information are
not verified. The class metadata remains counted, rather than the final
merge-friendly editing grammar. Preserve these distinctions in future work.

### Complete Text envelope document modes

All three runtime-schema envelope revisions now explicitly support forests
and direct objects, in addition to trees and graphs. Forests reuse the
ordinary bounded tree-section codec, preserving root order and shared traversal
limits. Direct objects include a selected Text class identity before the body,
check the authoritative caller-owned destination, and validate exact frame
consumption before native publication. Runtime declarations, selected layout
verification, and all dependent bodies share the asset transaction. No native
installation or physical plan switch occurs. Inherited direct reads require
private destinations until outer success; the context cannot undo arbitrary
native effects of successful nested calls. Full semantic class evidence and
final editable class metadata grammar remain outstanding.

### Extended selected Text type evidence

Revision 4 is an opt-in extension of revision 3, not a default change. It
adds native integer/float bounds and initial values for the known built-in
numeric descriptors, using exact decimal integers and unsigned IEEE bit
patterns rather than a potentially narrowing long-double intermediate.
Unrecognized numeric descriptors explicitly remain shape-only. Named enums
supply the default programmatic name and canonical pairs of programmatic and
human-readable names, independent of native ordinal values. Recursive shapes
are extended for contained types. This supplies and compares additional
actual information, not a digest of omitted knowledge. The existing Binary
shape codec and revision 3 bytes remain unchanged. Complete arbitrary CType
constraints, all other defaults, bitfield human names, dynamic vocabulary,
catalog requirements and editable class metadata grammar remain outstanding.

### Text scalar and bitfield evidence checkpoint

Revision 5 adds known Boolean and allocator-independent string defaults,
C-string byte limits and distinct null/empty defaults, and human-readable
bitfield member names recursively, without changing revision 4 or Binary.
Known descriptors are selected explicitly; other Boolean/string/C-string
shapes carry a shape-only marker. This is actual selected information,
not a claim of complete semantic equivalence. The host still supplies native
implementations and all layout comparison occurs before dependent native
publication within the existing asset transaction. The physical metadata
remains counted; dynamic vocabulary, contextual resource knowledge, other
constraints/defaults, and the final editable grammar remain outstanding.

### Embedded document-specific schemas and resource identity (December 7)

For the proposed default standalone Text and Binary profiles, prefer embedding
actual serialization-relevant class declarations for the document's used
classes and their ancestor closure, rather than a mutable shared schema or
hash of the entire application schema. This is a direction for qualification,
not promotion of a default. Preserve external and assumed knowledge as explicit
options (e.g. many small records in one controlled container). An embedded
schema preserves the historical knowledge needed for translation; a checksum
can verify a candidate but cannot reconstruct missing declarations. A digest
of an entire external schema needlessly rejects unrelated class changes. If
optional projection digests are used, identify the selected classes and
ancestors independently and hash their canonical semantic definitions, not
file whitespace or unrelated entries. Per-class evidence is optional for
localizing mismatches. Do not introduce subset probabilistic hashes as a
requirement for correctness.

For named resource references, the class property types identify the target
lists and payload values identify the resource names. Verify these through
ordinary contextual resolution; do not duplicate a resource manifest merely
for compatibility. Changing a resource's contents is valid during development.
Content fingerprints, if supplied by a host/provider, are optional revision
observations, distinct from identity, order, structural compatibility and
resource existence. Do not require loading resources to compute them. Indexed
references still require an authoritative ordered mapping. A schema can be
self-contained while the referenced assets and native implementations remain
external prerequisites. Exact historical asset reconstruction may select a
separate stronger content-validation policy.

The selected-schema Text prototype (revision 6) closes one concrete gap:
its portable runtime declarations are limited to encountered object classes
and their ancestry, using the existing layout traversal and staged payload.
It retains revision 5 semantic layout evidence and explicit host authorization.
Unrelated context classes, even unsupported portable descriptors, are omitted.
This is not complete arbitrary type-dependency discovery: custom codec
prerequisites and native bindings remain host knowledge. No new resource
manifest or content digest, no automatic translation or format selection.

An integration regression exercises the named-resource policy through the
selected Text envelope: reordered catalog slots, an extra unrelated name,
and changed contents do not affect the document bytes. The ordinary reader
resolves actual names without loading payloads; missing names fail and
transactional direct restoration preserves the previous destination. This
is evidence for the existing named reference path, not a new manifest,
content-validation policy, or general native catalog installation mechanism.

### Reflected component coverage follow-up

The parameterized physical profile now exposes base-128 group order, Unicode
scalar index encoding, Unicode string encoding and length units, explicit
line indentation and raw-string frame composition through typed, allowlisted
local definitions. They delegate to the established codecs; preparation does
not alter a previously compiled plan or bootstrap format. This closes a
configuration gap, not the outstanding document-level bit transport or full
schema-policy configuration requirements.

Structural Text syntax and Binary layout choices are also selectable via typed
profile-local definitions (`text.syntax`, `binary.layout`). Binary layout
application precedes all individual component bindings; profile order is not
an implicit execution order. Retain the base's other choices and validate the
final combined plan. External versions identify expected host layout knowledge,
not definitions. The legacy declaration schema and format defaults remain
unchanged; this is not a full reflected replacement for all host policies.

### Supplementary Text layout evidence (December 8)

Owner direction: a human-editable document may omit class descriptions for
classes the reader already understands, or retain descriptions for classes
no longer used. Keep the writer's selected ancestry closure as useful
historical knowledge, not a required exact inventory on ordinary reading.
Keep completeness, mismatch handling, reconstruction authorization and
physical framing distinct. Extra-strict profiles may require completeness.
Permissive readers should try to reconstruct unfamiliar named classes,
using authorized definitions, existing base/field inference and retained
opaque values as applicable. Do not guess unframed bytes or change native
bindings. Preserve unknown evidence and avoid claiming inferred shapes are
authoritative declarations.

Revisions 3--6 now permit an explicit supplementary layout coverage policy
without changing physical bytes or the existing exact default. Verify only
present, selected known-class entries (including ancestry); a conflict still
fails, and the counted, structurally valid inventory frame is still required
(an empty inventory is valid). Unused layouts need not resolve to a host
class. Host-approved named-class recovery is no longer blocked by the
inventory, and a recovered object's known base can be described without
pretending to know its missing logical class layout. This does not yet use
an unresolved layout as an inference source, relax portable runtime
schema installation, report advisory conflicts, or permit omission of
physical section frames. Those are separate follow-up capabilities.

### On-demand portable Text declarations

Independent of layout coverage, a host can select on-demand portable
runtime declaration installation. If a layout inventory is present it must
use supplementary coverage: the legacy exact policy prevalidates all
entries. In the on-demand mode the native/contextual lookup and existing
host loader have priority; only a missing named class triggers selection of
its declaration and parent-first local ancestor closure. No unreferenced
classes are installed. A previously installed ancestor may be reused only
when its runtime own-property names, presentation, semantic descriptors
and authoritative parent match. No native descriptor is replaced. The
selected closure uses the existing class-only savepoint and enclosing asset
transaction. The declaration inventory is still parsed under strict syntax,
with aggregate class/property/argument bounds and unique names.

Unavailable codecs, omitted local parents, unavailable authorized native
bridges, or contexts not authorized for installation leave the class
unresolved. The host's ordinary strict/translated policy then rejects it,
while permissive named-class recovery may discover its native base from
reference constraints or trusted hints and retain/infer generic values.
Selected materializable declarations with invalid arguments, conflicting
existing ancestors or invalid inheritance ordering are not silently
accepted. A present native/runtime class still follows host lookup and
supplementary layout validation rather than being replaced by file data.
Unusable portable declarations are not yet attached to recovered instances
for lossless metadata re-export, and we do not yet derive type candidates
from them or from the supplementary layout inventory. Host-supplied
candidate inference remains available and tested. Physical format,
legacy eager defaults and host authorization remain unchanged.


### Host-driven layout mismatch events (December 8)

Owner direction: a leading class manifest is compatibility evidence, not
an unconditional failure mechanism. Conflicts with known definitions should
notify trusted application code, which may select contextual historical
shims before reconstruction. A mode explicitly allowing the discrepancy
need not notify. Preserve the separation between coverage, mismatch handling,
class/field recovery, and the frozen physical plan. Unknown classes still
need authorized reconstruction/inference, not invented native bindings.

Text revisions 3--6 implement this as an opt-in synchronous mismatch handler.
Compare the stored local class/parent and ordered semantic properties against
the effective selected profile. If already matching, do not notify. In
`REQUIRE_MATCH` a handler may stage a contextual shim and return `RECHECK`
(the exact effective comparison must now pass), explicitly `ACCEPT` the
layout discrepancy for this effective layout in this operation, or `REJECT`.
The separate `ALLOW_MISMATCH` policy bypasses mismatch events. Neither waiver
changes field/class authorization or satisfies missing decoding knowledge.
Exact coverage preflights all entries; supplementary checks only used known
classes/ancestors before their fields are bound. Changes use the existing
asset transaction and respect the compatibility ceiling; no native mutation
or automatic mode transition. A callback must not change unrelated classes
or reenter the read. Identity is rechecked after notification. Unknown names,
unsupported descriptor descriptions and portable declaration installation
conflicts are not yet handled by this event. Broader reader knowledge events,
reflected mismatch policy selection (not executable callbacks), and Binary/Wire
integration remain future work. Legacy defaults and physical bytes unchanged.

### General native event contract (owner clarification, December 8)

All CObjects should be event listeners. The minimal native contract is a
polymorphic CEvent and CEventListener with a default no-op receiveEvent;
application classes may override it. This capability is orthogonal to the
reflected schema hierarchy and physical encoding. Do not mandate a global
bus, unsolicited broadcast, event serialization or a scripting bridge.
Trusted reconstruction decisions remain explicit and transactional.

Text envelope revision and independent coverage/declaration/mismatch choices
are ordinary reflected configuration data (`CTextSchemaConfiguration`). The
host explicitly approves and prepares them for a subsequent operation. It
must supply executable event callbacks, context policy and authorization
separately. The record does not negotiate or authorize its own decoding.

### Optional metadata sections (December 8)

Text schema evidence is physically optional independently of coverage and
reconstruction policies. Revision 7 is an opt-in fixed grammar: `schema`,
`layouts`, `payload` tags on separate LF lines, each followed by the same
bounded indented frame as earlier revisions. The first two sections may be
omitted independently, but order is fixed and payload mandatory. Writers
retain document-selected declarations and layouts. Missing metadata does not
supply knowledge: exact coverage still requires used class layouts,
supplementary coverage tolerates omitted layouts, and unknown-class recovery
remains host-authorized. Present conflicts still go through the existing
mismatch policy/handler. Inspection does not validate the whole document.
The reflected configuration selects revision 7 without altering its own
record schema, the old envelope bytes or the default formats. This is an
editable framing increment, not yet a final human-oriented class grammar.

Presence-aware Text metadata inspection exposes absent versus explicitly
empty sections as independent optional values, under one prelude byte budget.
This is a first read-time provenance distinction (evidence supplied versus
omitted), not proof of native compatibility or a full knowledge solver. It
shares the prelude parser with deserialization, never installs classes or
invokes mismatch handlers, and leaves the payload unread. Older inspections
retain their signatures and behavior; no physical revision is necessary.

### Native definition immutability (owner clarification, December 8)

Compiled-in class/property definitions are read-only metadata; change native
definitions in C++ and rebuild. The live descriptor views already enforce
read-only access. Expose this explicitly as `definitionReadOnly()` on the
base metaclasses, including inherited concrete metaclasses; reject checked
dynamic-property mutation of definition objects. This does not make ordinary
instance properties read-only. Keep portable declarations and historical
layout evidence separate from native bindings. No requirement to make the
inner class metadata grammar manually editable; prioritize correct, optional
evidence, programmatic inspection, reconstruction and compatibility instead.
Unpublished trusted builder APIs and independently editable configuration
records remain legitimate. The existing exact/supplementary policies and
application-controlled contextual translations remain in force.

### Independent Text metadata emission

Revision 7 can explicitly emit both selected metadata sections (default),
portable declarations only, class layouts only or neither. Avoid computing
omitted evidence; declaration-only selection traverses identities/ancestors
without describing layouts. This supports application-known or externally
supplied knowledge without forcing a portable codec for every selected
runtime descriptor. It does not prove that such knowledge exists, relax
reader policies, or change the current physical revision. The existing
reflected configuration record remains byte-compatible; exposing non-default
emission in a future versioned configuration declaration is outstanding.

### Reflected events (owner clarification, December 8)

`CEvent` is a reflected `CObject` so application-defined events with owned
payloads can participate in the same serialization/graph machinery, including
Wire. It has no reflected fields of its own. `CEventListener` remains an
independent native interface with a forward declaration of `CEvent`; this
avoids a header cycle. Do not conflate event reconstruction with delivery,
trust, authorization, or automatic invocation. Borrowed diagnostic events
(e.g. `CTextClassLayoutMismatch`) use distinct inspection-only descriptors;
never silently serialize them as empty base events or transmit context
references. If needed, applications define separate owned diagnostic records.

The separate `CTextSchemaConfigurationV2` record embeds version 1 settings
and adds writer emission. Keep the old class identity and positional
layout unchanged; prepare using the existing reader policy validation.
Only physical revision 7 can omit metadata sections; ALL retains earlier
revision behavior. No automatic selection from a serialized record.

### Independent IEEE floating representation

A prepared value plan may bind `floating.bits` to an existing approved
unsigned-bit integer representation component. The binding is independent of
ordinary integers: it transports the native IEEE binary32/binary64 pattern,
not an integer conversion of the floating value. Width is supplied by the
semantic storage type. Missing bindings retain the grammar's native floating
encoding; custom bindings require a compatible representation and boundary
contract, and an explicitly agreed Binary revision where applicable. This
allows endian, variable-length and text-enclosed exact bit encodings without
new arithmetic conversions. Existing CType validation is still authoritative
(e.g. bounds and nonfinite values); the codec does not relax it. No implicit
width reduction or approximate floating format. Non-native Text encoding
cannot share native opaque provenance. Actual shared bit-cursor execution,
and other floating representations remain separate outstanding tasks.

### Exact floating values on bit cursors

`CBitFloatingCodec<T>` uses the same fixed-width IEEE bit patterns on memory
and stream-backed bit cursors, with independent cursor packing and codec
significance order, and no implicit alignment. Binary32 and binary64 are
supported; there is no numeric conversion or semantic range relaxation.
The existing fixed-bit extent, skip and failure contracts apply. Mixed
float/bit/aligned-byte sequences can use one cursor, but the ordinary
reflected document traversal does not yet share that cursor. This is a
transport building block, not a new default format or arbitrary precision
floating encoder.

### Independent Boolean value representation

Boolean byte/text representation is a separate optional prepared component,
not an ordinary integer binding. The initial `boolean` family composes an
unsigned integer codec with two distinct checked semantic patterns. Only
those patterns decode to false/true; all others reject. Child representation
and framing contracts propagate to preparation. No hidden coercion, native
default change or change of plan during an operation. A reflected definition
is ordinary data with a typed dependency and immutable prepared parameters.
Custom Text encoding cannot claim native opaque provenance. Bit Boolean
components remain separate until shared cursor execution is integrated.

## Named serialization types and virtual dispatch (2026-12-08)

Owner-approved roadmap direction, with the initial registry and root/direct
selection implemented. The first shared bit/byte fixture and the public
documentation scope review precede this work. The [governing roadmap](roadmap.md#owner-approved-sequence-2026-12-08)
sets the subsequent coverage and clarity milestones.

- Expose a built-in enum on the serialization base abstraction, provisionally
  `DefaultSerializationTypes`, with Text, Binary and Wire values. A CObject
  serialize entry point should look up the requested type in a configuration
  registry/map and execute the selected prepared configuration. The application
  can register its own pantheon of named types and request them by enum value.
  Preserve existing explicitly configured operations and distinguish the mode
  identifier from a physical format/version, document mode (tree/graph/forest/
  direct object), or compatibility mode.
- The dispatcher accepts `unsigned int`, and the registry is keyed by that
  numeric mode ID. The usual call site supplies a built-in or application enum;
  no application extends the built-in enum. Ordinary enums can convert implicitly;
  scoped enums can use an explicit conversion or checked convenience overload.
  All enum types share the same numeric ID space within a registry: applications
  allocate nonconflicting values, and accidental duplicate registrations reject.
  Reserve the three standard values; unknown IDs reject before I/O. Define
  registration/replacement, ownership, scope, and lifetime contracts in TDD.
  Do not serialize arbitrary application enum ordinals as durable wire identifiers.
  This mode ID is a request for a configured serialization policy, not a document
  header, grammar revision or negotiated protocol identifier.
- The selection/dispatch path must be virtual on CObject (or use an equivalent
  overridable selection seam reached by the public operation). A subclass may
  delegate to its base, substitute any valid configured plan for a requested
  mode, or reject that mode. Inheritance makes the policy available to descendants
  unless they override it. For example, an image asset may refuse Text or select a
  specialized representation. A compile-time helper can declare supported modes
  or generate overrides but cannot by itself replace runtime polymorphism for
  base references, runtime-defined and unknown classes.
- Resolve selection, authorization and validation before starting I/O. Keep the
  prepared plan immutable for the duration of the operation; do not silently
  reinterpret bytes mid-stream. Nested class overrides require a specifically
  prepared, discoverable framing/placement boundary, with a corresponding reader
  plan. Do not change the parent's physical plan simply because a child chooses
  a different representation. An unknown class cannot run an instance virtual
  before it exists: for initial reads, the host-selected plan and authorized
  class/descriptor resolution must provide enough information to construct or
  recover it, or reject. Plan selection for direct restoration may use an existing
  instance. Keep reader authorization and historical translation independent.
- Acceptance: default and user enum requests; shared numeric IDs and collision rejection;
  missing/duplicate registrations and invalid plan rejection; base-reference
  virtual selection; inherited and further-overridden policies; deliberate Text
  refusal with no partial publication; alternate physical plan round trip;
  explicitly bounded nested override; stable existing format bytes; transaction
  rollback, class authorization and runtime/unknown bridge behavior. Exercise
  strict GCC and Clang and preserve existing API consumers. No implementation or
  default format promotion is implied by this design note.

### Implemented named-mode contract

`CPreparedSerializationPlan::DefaultSerializationTypes` reserves numeric IDs
0–2, with a namespace alias. `CSerializationRegistry` starts with the existing
compiled defaults; applications own independent registries and may explicitly
replace a mapping. Lookup returns a shared immutable prepared plan snapshot.
`CObject::selectSerialization` defaults to the requested plan, may return any
prepared plan or null (rejection), and is called by the registry before I/O.
The named direct-object `serialize` / bounded `deserialize` pair uses that
same selection for existing instances. Existing explicit APIs are unchanged.
Root tree/graph operations can select once and invoke the compiled plan;
new-root reconstruction remains host-selected. Explicitly framed nested
payloads can select independently, but automatic per-child plan switches and
class-policy resolution for newly allocated roots remain open. A mode request
is neither a serialized tag nor a security authorization. Registry mutation
requires external synchronization. The new virtual function requires consumers
of the CObject ABI to rebuild.

### First integrated shared bit/byte execution (2026-12-08)

The phase-1 acceptance fixture uses actual registered Boolean and integer
properties and the ordinary object writer and staged object reader. An opt-in
`CStreamBitObjectConfiguration` selects fixed-bit Boolean patterns, packing
order, internal alignment, final padding and the bit-count index codec.
`CCompiledStreamFormat` prepares that choice for known-layout direct objects
using the positional Wire grammar. An operation-local byte stream bridge and
value session share the same cursor; no second reflected traversal or native
layout mutation is involved. The frame is staged with a known meaningful bit
extent before output; read extent and final padding are checked before native
publication. Legacy profile bytes are unchanged. Unsupported document shapes
and simultaneous byte Boolean selection fail explicitly. The configuration is
currently C++ data, not yet a registered portable profile component. This
meets the first fixture criterion without claiming universal mixed document
execution; broader per-property, nested and graph integration remains open.
