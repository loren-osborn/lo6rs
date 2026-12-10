# Maintainer assessment: composable codecs, derived metadata and retained representations

**Baseline:** `d1caf56d` (count-free collection checkpoint), with the subsequent
bounded transformation implementation in this development increment.
**Scope:** Engineering response to independent consumer requirements R01–R11.
The proposed priorities are consumer evidence, not an independent change to
owner-approved release gates. All public examples use distributable neutral
fixtures; no consumer-specific class, historical constant or private data is
needed by the implementation.

## Summary

All eleven requests have useful general applications. The first group fits the
existing byte framing and typed record interfaces particularly well. The second
requires a coherent retained-state, ownership and contextual transaction design.
Do not implement the latter by treating physical fragments as dynamic semantic
properties or adding a second compatibility resolver. The physical codecs do
not choose an application context or authorize recovery.

See [bounded transforms and computed framing](../byte-transforms.md) for the
complete new API guide and neutral typed composition. The existing [record
layouts](../record-layouts.md), [ordered line grammar](../ordered-line-grammar.md)
and [consumer worklist](consumer-format-feedback.md) remain relevant.

## Requirement-by-requirement disposition

### R01 — Bidirectional bounded transforms (P0)

**Before:** `record_framed()` accepted arbitrary bounded transforming fields;
Base64 already had an independent frame. Whole-buffer transforms had no common
composable stage contract. **Now:** `CByteTransform`, `CByteTransformStage`,
`CByteTransformPipeline` and `transformed_field()` extend that existing field
interface, not a new serializer. Stages declare explicit limits and report
consumption, run forward/inverse in opposite orders, and stage output before
publication. Base64 stays a transport frame rather than being duplicated.
The first supported scope is byte buffers; typed arrays can use ordinary
`record_framed()` value composition. No promise of streaming/stateful
composition or skipping without reconstruction. Small-to-medium extension,
implemented. Regression: independent delta/complement/Base64 golden bytes,
nonseekable sibling, every truncated prefix, intermediate limit, unconsumed
input, last-stage failure without output, invalid frame, and optional full
compression composition. Future: explicit streaming contracts and portable
registry/parameter declarations after practical consumers establish demand.

### R02 — Optional compression (P0)

**Before:** consumer-owned transforming frame. **Now:** optional
`deflate_transform(DeflateWrapper::ZLIB, 9, optional_exact_size)` from the
explicit `deflate_transform.hpp` header. Raw, zlib and gzip are different
approved wire encodings. No required core SDK, no automatic detection or
fallback. A consumer links its own zlib; optional project tests explicitly
require it when enabled. No unavailable-codec runtime registry is implied:
selecting an unavailable optional implementation is a build/configuration
error. Strict single-stream policy only. Golden streams independently generated
via Python's zlib, direct backend decoding of newly encoded output, empty,
incompressible and highly compressible payloads, wrong wrapper, truncation,
checksum corruption, extra/concatenated streams, decoded-size mismatch, limits
and semantic edit/re-encoding are tested. Small optional adapter implemented.
Next qualify application-approved dictionaries (including dictionary evidence),
explicit concatenation policy if demanded, other backend versions/platforms,
and runtime registry diagnostics when portable plans select unavailable codecs.
Do not promise exact recompressed bytes; preserve original fragments separately.

### R03 — Modular predictive transforms (P0)

**Before:** custom application code. **Now:** `modular_byte_delta()` and
`modular_byte_delta({4,8,12})` with explicit byte boundaries. Unsigned byte
arithmetic modulo 256, no unintended resets between rows. State is per call.
The independently specified eight-byte golden fixture is tested, along with
inverse, empty/single byte, wraparound, segment reset, duplicate/out-of-range
resets and stage limits. Small extension implemented. Other widths and
predictors require explicit arithmetic and representation contracts; do not
silently apply signed arithmetic or assume the same prediction algorithm.
An exact declared input length can already be enforced by the containing
value codec, shape transform or explicit exact frame; delta alone has no
length field and is valid on any length consistent with reset offsets.

### R04 — Array rearrangement and stride-aware data (P0)

**Before:** split fixed-array bindings and typed compound codecs, but no
common physical data-reordering transform. **Now:** `planar_byte_transform`
with `CPlanarArrayShape` supports fixed-width elements, permutations and padded
interleaved rows. Padding bytes are preserved separately after the planes;
this convention is explicitly selected, not an interpretation of samples.
Independent dense and strided four-channel golden fixtures, multi-byte
samples, zero rows, invalid dimensions/permutation/stride, multiplication
overflow, buffer mismatch and plane-specific delta resets are tested.
Small-to-medium copying transform implemented. A shape can be selected by
an earlier typed dependency using `valueFrom()` and constructing the appropriate
value codec. General strided views, alternate physical padding placement,
non-byte-aligned elements and in-place rearrangement remain additional scoped
extensions. No native image type belongs in the core.

### R05 — Inclusive lengths and physical-only metadata (P0)

**Before:** `local()`, `valueAsLocal()`, `valueFrom()` and `checkValues()`
already express typed earlier dependencies, derived values and record checks;
`length_framed_field()` counts payload only. **Now:**
`inclusive_length_framed_field(little_endian_index32())` includes its own
fixed-width prefix, with checked prefix extent, underflow, overflow and
operation budget. Ordinary framing remains unchanged. A frame can encompass
other physical header/trailer fields if the declared coverage is contiguous.
The golden seven-byte `abc` case, exclusive case, empty payload, insufficient
budget, unsupported variable width and following sibling are tested.
Small extension implemented. For redundant lengths already available in
semantic state, use write-derived typed locals and `valueFrom()` for dependent
extent, then validate the independently reconstructed values with existing
record checks. Later/self-dependent locals and arbitrary padding retention
are not implemented by this change. Next: explicit bounded staged derived
values with acyclic dependency order, and a separately retained padding
fragment; test mismatching repeated lengths, generation defaults, original
nonzero padding, underflow/narrowing and cyclic dependencies. Only implement
variable-width inclusive lengths with a specified canonical solution.

### R06 — Computed checksums and schema evidence (P0)

**Before:** `CStreamDigest`, `crc32_digest()`, `make_digest_evidence()` and
`verify_digest()` plus scoped external schema selection provide identification
and verification, not encoded computed fields. **Now:** `adler32_digest()` and
`checksummed_field(frame, crc32_digest(), 4, DigestPlacement::TRAILER)` (or
prefix, with explicit canonical/reversed byte order). The contiguous covered
body is independently bounded; both reading and skipping verify first.
Composition relative to a transform determines encoded versus decoded
coverage. Independent CRC/Adler known answers, both CRC wire orders, covered
byte corruption, wrong algorithm/order, truncation, different transform
stages, and semantic edit/recomputed checksum are tested. Small extension
implemented. The later [mixed representation checkpoint](mixed-representation-handoff.md)
adds `make_region_digest_evidence()` and `verify_region_digest()` for ordered,
bounded disjoint or repeated checked ranges across already available buffers.
Automatic record-range capture, external provider acquisition, streaming
accumulation and variable/custom numeric digest wire codecs remain open. A consumer-derived schema stamp should be a trusted callback over
the effective description; it remains selector/evidence, not a definition.
Existing `external_record_schema.hpp` can select and verify supplied scoped
schema descriptions. Next qualify collision ambiguity, explicitly selected
coverage and parent/property-count derivation with no automatic context
transition or inferred proof of identity.

### R07 — Offset regions and coupled streams (P0/P1)

**Before:** section dependency plans, explicit bounded fields, count-dependent
records and exact-extent sequences already exist. **Now:**
`checked_byte_region(bytes, {offset, extent, offset_unit_bytes,
extent_unit_bytes, base_bytes, alignment_bytes})` provides exact borrowed
subregions, with checked conversion before indexing. Shared, repeated,
nonmonotonic and empty slices are valid; no order or adjacent-offset boundary
inference. Regression verifies four independent selections, byte/element
units, base/alignment, range and arithmetic errors. Small foundation
implemented. Substantial next increment: prepared coordinated cursor plan
with explicit logical count and independently bounded sources, no publication
until exact per-source consumption and complete logical coverage are validated.
Test zero/one/N associated samples, repeated offsets, truncated control/sample
streams, unused bytes and late failure; preserve permitted aliases without
claiming arbitrary overlapping writes or graph ownership. Bit offsets and
signed relative offsets require separately specified checked arithmetic.

### R08 — Representation variants and contextual reflection (P0)

**Existing partial support:** the direct contextual constructor of
`CReflectedRecordLayout` accepts a class and an application-selected context;
physical binding names and `valueFrom()` selectors are independent of native
storage. Approved ordered-object tags and external schema selectors use the
existing exclusive compatibility policy. The `CStreamRecordLocal`/record
value machinery can hold physical flags and select codecs. Do not encode
mutually exclusive masks as independent Boolean bits. A consumer can use
`record_integer` for the raw flags and a checked selector for approved choices;
unknown-bit retention and zero-valued choices still need an explicit grouped
mask/evidence contract, not an invented universal flag policy. Editors must
use the same effective contextual fields, never native fallback. Substantial
existing roadmap work: qualify managed/synthetic edits, reflected ownership,
contextual physical schema evidence and retained unknown bits. Test identical
flag bits under divergent title profiles, valid zero choice, illegal grouped
choice, unknown bits and hidden-state-preserving rollback. Keep these
requirements in the existing compatibility workstream rather than duplicate it.

### R09 — External knowledge and retained representations (P1)

**Existing partial support:** `CKnowledgePlan` distinguishes supplied facts,
requirements, identifiers and verification. Asset contexts, section services,
external schemas, opaque recovery and the standalone supplementary carrier
supply portions of the contract. None is a general retained-physical-fragment
system. Substantial integration: first design typed fragment identity, scoped
provenance and explicit dependencies on effective properties, resources,
context and codec settings. Separate original bytes from semantic dynamic
properties. Use a neutral two-field record with independently encoded payload
and placement: unchanged replays exact bytes, placement edit keeps original
payload, sample edit explicitly regenerates or rejects, failed regeneration
preserves original evidence, dependent lengths and checksums recomputed.
Then connect to external dictionaries/lookup resources and optional fidelity
sources with distinct missing and mismatched diagnostics. A digest cannot
supply missing data or authenticate an arbitrary source. Do not infer
losslessness for an approximate representation, or call replay a valid edit
if semantic dependencies changed. This is higher priority than a generic
lossy codec API. Preserve existing supplementary document roadmap.

### R10 — Ordered named text and multi-artifact export (P1)

**Existing partial support:** `COrderedLineGrammar`, direct ordered semantic
bindings, `record_ordered_block`, `record_ordered_optional_block`,
`record_ordered_object`, counted collections and count-free explicit extents.
These cover repeated labels, first delimiter, configurable LF/CRLF, nested
blocks, explicit null, empty values and bounded lexical replay. Do not confuse
lexical retention with automatic semantic replay. `CStreamSectionPlan`
validates physical/dependency order but is not an atomic multi-file publisher.
Moderate-to-substantial next work: explicit logical destination identifiers,
per-artifact representation and dependencies, bounded private staging and an
application-supplied publication policy; distinguish filesystem cleanup from
transaction guarantees. Test independently specified CRLF fixture with
repetition, embedded delimiters and null/empty, separate binary payload,
missing/mismatched dependency, failed second artifact, no partial in-memory
publication. Preserve original lexical fragments via R09 where needed.
A PNG export projection is application/optional adapter code, not a native
semantic image type or a necessarily lossless historical representation.

### R11 — Candidate selection and fidelity policies (P2)

**Existing partial support:** application-selected class and codec plans,
knowledge/fidelity declarations and checked staging. There is no generic
bounded multi-candidate generation strategy; a consumer can explicitly stage
candidate representations and choose one but must currently enforce its own
aggregate budget and error/fidelity rules. Moderate follow-on after R09:
trusted candidate descriptors with availability, fidelity and maximum staging
cost, explicit application selection callback, chosen identity and deterministic
tie handling. Test equality/one-byte threshold, forced lossless, explicit
unavailable-candidate handling, aggregate staging cap and independent
reconstruction. No automatic fallback, hidden global choice, or promise of
exact recovery from lossy data. No JPEG/PNG-specific heuristics in core.

## Recommended next increments

The initial A group (R01–R03) and important pieces of B/C (R04–R07) are delivered
as experimental building blocks. The most useful follow-up is to qualify an
actual downstream consumer against them, then address retained evidence and
coordinated extents, with contextual ownership/synthetic editing still on the
existing critical path. A neutral independent PNG example is a good optional
future acceptance test, not a new prerequisite or a reason to implement PNG
or JPEG in core. Existing release requirements and supplementary document
integration are not displaced. No authentic downstream or full release
qualification is claimed here.
