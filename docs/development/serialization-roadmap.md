# Serialization implementation checklist

This is the rolling implementation-status companion to the governing
[serialization design](../serialization-design-2026-12-07.md). Checked items
are completed within the scope stated, not claims of full external CI or
historical compatibility. Update this checklist at each bounded checkpoint. The
[owner-approved sequence of December 8](../roadmap.md#owner-approved-sequence-2026-12-08)
governs scheduling: shared bit/byte execution, a public-documentation scope
review (completed), named application modes, virtual
class dispatch, then documentation and source clarity. The owner subsequently
approved ordered structural layouts as the next concrete feature; continue
clarity work alongside them. The owner suspended the
GCC numerical coverage milestones and further coverage machinery on December 8;
retain meaningful regression testing and application acceptance. The
remaining technical checklist is not an alternative priority order.
The [historical object consumer assessment R12–R19](historical-object-consumer-feedback.md) adds
recursive body/edge, collection, scalar/string, dynamic grammar, editor, resource
and aggregate composition objectives; see its delivery order and acceptance cases.
The [mixed representation checkpoint](mixed-representation-handoff.md) adds:

- [x] R14 independent counted byte string with required trailing NUL excluded
  from length; embedded NUL policy; mixed scalar/string known-answer fixture
  and exclusive direct contextual rollback.
- [x] R06 bounded explicitly ordered selected-region evidence across available
  byte buffers, including disjoint, repeated and overlapping selections.
- [x] R12 binary class-name/null discriminator and exact unique factory body in
  native staging records; exclusive contextual direct child plans, bounded
  consecutive fields and counted null slots (see [handoff](binary-object-handoff.md)).
- [x] R16 immutable typed recursive record references for self/mutual declarations
  in native staging layouts, 50-level known-answer tree with reflected leaves,
  depth and byte limits, lifetime and contextual read rollback (see
  [recursive record handoff](recursive-record-handoff.md)). No recursive
  schema fingerprint or arbitrary reflected parent ownership is implied.
- [x] R13 ordered named nullable slots with independent codecs, duplicate
  policy, native local-dependent count and direct reflected parallel name/owning
  vectors, including exact and polymorphic contextual bodies. See the
  [named-slot handoff](named-record-slots-handoff.md). Further catalog/ownership
  integration and portable evidence remain open.
- [ ] R12 additional safe ownership-bearing reflected parents, independent class and graph
  reference descriptions and global object/allocation limits; R06 automatic
  record-range/schema evidence, R05 later dependencies and R07 coordinated cursors.

The owner has paused further feature increments for the
[documentation and comprehensibility review](documentation-review.md); this
checklist remains the technical worklist when feature work resumes.

The owner clarified on December 9 that the primary application is a multi-game
editor with shared native implementations and independently reused class shims.
See [the contextual class contract](../asset-contexts.md#owner-approved-contextual-class-definitions-2026-12-09).
Initial exclusive dictionary/named-field enforcement and direct mapped editing
are complete. Audit remaining reconstruction paths, transactional synthetic
and compound editing, and contextual controls alongside the existing preservation
work. Permissive mode grants only its declared recovery permissions; it never
substitutes the native definition for an installed shim. No release gate is
waived by these changes. Selected-base placeholder recovery/replay and
inherited standalone Text preflight are now enforced, and supplied Text
layout evidence cannot contradict an installed shim. The first standalone
typed metadata carrier is implemented for described native structural records
with separate packed Binary/Wire extents. The next bounded document integration
slice is detailed in [the carrier worklist](supplementary-metadata.md).

The later owner-approved [class representation and value-class migration](../roadmap.md#owner-approved-class-representation-and-value-class-migration-2026-12-08)
sets the next concrete order: compound reflected values, nested class policy,
geometry/color migration, then application-owned image/frame extraction.
Initial direct exact-class application overrides and native/runtime value-only
structural binding (scalars, strings, blobs, sequences, optionals) are implemented,
including record-local metadata and complete-record checks. Initial explicit exact-class inline bodies and vectors can now use a prepared
structural layout selected by the application registry. Opt-in strict native Text direct/tree/inline-graph traversal now selects
structural bodies. Other profiles, external services and additional compound
families remain open.
The image implementation has moved to `examples/alife/model/image.hpp`, with
explicit historical Binary schema evidence; no legacy geometry type has been removed.

The owner accelerated value-class migration on December 9. `CColor` now has
ordinary reflected channel properties, static sequence-framed compact default
bodies and application-selectable alternate layouts. `legacy_color_type()`
retains the earlier array schema for old fields while native `CRgba8` remains
available. Reflected `CPoint<T>`, `CLine<T>` and `CRectangle<T>` now retain
legacy direct bodies. Compound geometry resolves endpoint structural bodies
using the selected registry; ordinary native Text documents can now opt into
automatic nested class policy. ALife's optional waypoint uses
the legacy point property bridge. The unified `CVirtualList` hierarchy and `CVirtualMap`/`CMap` are implemented.
The initial ordered map wrapper delegates to native associative descriptors.
`CPolygon<T>` uses `CVariableList<CPoint<T>>`; a complete native Text list body
supports optional metadata. ALife now stores reflected polygons with a
transitional indexed descriptor retaining historical bytes and bounds.
The owner requested historical geometry acceptance as a compatibility test.
The [legacy geometry suite](../legacy-geometry.md) now reads 27 frozen
pre-migration fixtures: complete documents via explicit field projections,
and individual bodies via generic layouts. Preserve this gate while qualifying
actual consumer property constraints, remaining Binary/Wire selection and
bridge removal. The additional ALife model fixtures cover the actual storage
migration and explicit historical profiles; modern constraints and indexed
presentation must still be independent of legacy views. The replacement
check propagates legacy metadata refusal through initialized value collections.
Preserve all current identity and configured services.

The owner clarified the specialized Text syntax and class identification:
compose punctuation-delimited fields and optional `tag(value)` dynamic
suffixes; require class identifiers for new factory-dispatched definitions,
allow omission with exact validation for embedded values. Initial native Text
body framing, exact known-type envelopes, native-vector elements and canonical
standalone factory definitions are implemented without changing defaults. See
[structural Text example](../record-layouts.md#punctuation-delimited-text-bodies-and-object-identification).
Automatic tree/graph policy, shared identity, configured lexical profiles,
portable declarations, ordinary dynamic-section syntax and factory alias
vocabularies are not included in that initial scope.

The owner subsequently required preservation capability to follow the composed
representation, with rejection (not implicit fallback) if dynamic properties
cannot be retained. Initial object-body `metadataCoverage()` and common
fixed-field rejection are implemented; ordinary reflected traversal checks the
registered dynamic vocabulary. Test these contracts for every migrated value
class. Extend coverage analysis as portable structural declarations and
additional property-section mechanisms arrive; arbitrary callbacks and
whole-graph fidelity are not yet analyzable.

The owner approved an optional Text `+ { ... }` extension for compact objects
and a possible serialization-local supplementary carrier for Binary/Wire.
Native Text sequence bodies can now compose `textDynamicExtension()`;
coverage follows the installed component, not the mode. Default color,
point, line and rectangle Text bodies preserve typed dynamic properties,
including explicit nested endpoints, and omit the extension when empty.
Binary/Wire defaults retain their existing rejection policy. Opt-in native Text traversal supports the suffix. Legacy bridge retirement,
portable declaration/lexical qualification and a Binary/Wire carrier remain
outstanding. Follow the
[extension grammar and scope](../record-layouts.md#optional-text-dynamic-property-extension).
Keep development increments to roughly six cohesive green commits with a
complete bundle and compact continuation prompt.

## Completed foundations and building blocks

- [x] Consolidated serialization design (encoding/framing, reader knowledge,
  static formats, negotiated Wire and capture/replay).
- [x] Semantic CType capability system, canonical fallback value foundation,
  live self-reflection and initial portable runtime-class definitions.
- [x] Application-selected historical translations with a fixed physical
  plan; synthetic version-envelope and transactional context acceptance.
- [x] Initial composable physical component contracts and reflected profiles
  using registered preconfigured components.
- [x] General bounded Base64 payload adapter and nested Binary payload example.
- [x] Memory-backed bit cursors: both physical packing directions, independent
  integer significance, widths 0–64, alignment, padding, byte transfer, limits.
- [x] Fixed-width unsigned bit codec and bounded aligned bridge for existing
  byte codecs; explicit fixed-bit boundary contract.
- [x] Bit-length-prefixed sequential byte-stream envelope, configurable count,
  padding, both packing directions and independent bounded skipping.
- [x] Framed index/count composition, including the quoted Base64 big-endian
  string-length acceptance example.
- [x] Configurable single-byte enclosures/terminators, optional escape prefix,
  one-to-one escape table, asymmetric markers and independent skipping.
- [x] Strict UTF-8 and UTF-16 LE/BE scalar encodings; counted Unicode strings
  with byte, code-unit and scalar-value counts, separate from legacy raw bytes.

- [x] Signed two's-complement bit widths 1–64; fixed physical integer widths
  1–8 octets independent of native width, LE/BE, checked widening/narrowing.
- [x] Representative variable-length integer codecs: canonical base-128 in
  both group orders, signed ZigZag, 32-bit count/index variants, and direct
  Unicode scalar indices using strict UTF-8/UTF-16.

- [x] Initial reflected, typed component parameters: a separate versioned
  profile envelope with local fixed-width integer definitions, immutable
  prepared components, strict bootstrap graph round trips and validation.

- [x] Trusted typed definition-factory registration and iterative dependency
  resolution (local/host references, shared components, missing/cyclic/wrong-family
  rejection and depth limits); initial recursive Base64/framed-integer definitions
  and strict Text/Binary/Wire bootstrap round trips.

- [x] Reflected 32-bit index, single-byte delimiter/escape table, framed index
  and length-prefixed raw string definitions; fully profile-local quoted Base64
  big-endian length acceptance and Text/Binary/Wire bootstrap round trips.

- [x] Reflected byte-length fields and counted collections, sharing a local
  index codec with Binary revision-2 index/count bindings.

- [x] Initial scoped reader-knowledge contracts: exact/approximate facts,
  conditional provision, independent identification and verification evidence,
  mandatory/optional actions, monotonic closure and blocked prerequisites.
- [x] Structural reader-knowledge analysis for prepared Binary profiles,
  including embedded versus external class schemas and actual section
  dependencies (legacy Text/Wire are not modeled yet).
- [x] Pluggable byte-digest evidence with provisional CRC-32/ISO-HDLC;
  algorithm mismatch and content mismatch distinguished.
- [x] Canonical v1 fingerprint inputs for ordered class dictionaries,
  individual class descriptions with ancestry, and indexed resource mappings.
- [x] Opt-in actual embedded global class-dictionary and independent per-class
  ancestry digest verification; verified inspection metadata, unchanged legacy bytes.
- [x] Evidence-only external per-class table with context-selected candidate
  checks before object-body decoding, including embedded objects; inspection
  explicitly reports unverified evidence rather than supplying a schema.
- [x] Reflected digest bindings, CRC32 registry identity and optional sectioned
  external-schema base; strict bootstrap round trips for digest policies.
- [x] External ordered resource-mapping digest section and initial custom
  section knowledge contracts, with missing/mismatched candidate rejection.
  The evidence-only section remains supported; the new indexed section below
  also binds interpretation to its verified session-owned snapshot.

- [x] Bounded fixed ordered string snapshots; external string dictionary digest
  validation before dependent decoding, with no implicit insertion.
- [x] Independently counted embedded string dictionaries, including text-friendly
  entry/count composition and reflected binding round trips.
- [x] Fixed external indexed class dictionaries, mandatory whole-mapping digest,
  optional independent per-class evidence and writer layout checks; combined
  external class/string dictionary graph round trips and knowledge requirements.

- [x] Reflected host-registered external string/class dictionary providers and
  digest bindings; no callback invocation during profile preparation.
- [x] Independent embedded class metadata codecs for names, recursive type
  descriptions, counts and parent indices, including reflected bindings and
  combined independently encoded string/class dictionaries.
- [x] Independent canonical dynamic-property vocabulary fingerprint and opt-in
  verified evidence in revision-3-or-newer indexed Binary documents; inspected
  evidence and distinct structural knowledge scope.

- [x] Immutable scoped resource mappings and actual indexed native resource /
  ordinary named-list reconstruction, using the same verified session-owned
  mapping (sectioned Binary revision > 3; named fallback for other catalogs).
- [x] Standalone independently encoded string/class dictionary storage with
  explicit physical extents, trusted byte-source adapters, and a combined
  external dictionary Binary graph acceptance test.
- [x] Independently named graph section buffers, one-traversal staging,
  validated reassembly, and ordinary graph reconstruction; exact default and
  reordered physical byte comparisons.
- [x] Independent staging and reconstruction for Binary trees, forests
  (including empty forests), and direct native objects, preserving ordinary bytes.
- [x] Host-routed independent section sources with complete header/extent
  validation before callbacks; shared contiguous/independent directory validation.
- [x] Host-owned section publication transaction contract, private staging,
  commit and rollback; failure injection at every stage and commit.
- [x] Reflected indexed-resource section configuration with trusted provider
  and digest dependencies; bootstrap round trips and mismatch rejection.
- [x] Sequential borrowed-buffer reads for independent sections without an
  extra contiguous document copy (individual sections remain staged).

- [x] Explicit nested document contexts with inherited semantic knowledge or
  independently selected asset policy, independent physical/identity services,
  and parent resource ceilings. Inherited failures must propagate to the outer
  transaction; a caught failure is not a nested savepoint.
- [x] Opt-in self-describing Binary candidate (revision 5) with embedded
  dictionaries, global/per-class/vocabulary evidence, all four document modes,
  common facade and reflected `lo6rs.binary.v2` base. Revision 1 is unchanged.
- [x] Initial Text tree envelope supplying portable runtime-class declarations,
  inspection without installation, trusted installation and transactional
  dependent reconstruction. Not the final native-schema/merge-friendly default.
- [x] Initial typed Wire match-or-synchronize decision tree for ordered string
  dictionaries, explicit authority and receiver states, immutable snapshots,
  scope/digest checks and dependent mapping gates.
- [x] Negotiated string dictionary providers integrated with existing external
  Binary dictionary consumers; both branches reproduce equivalent graph bytes.

- [x] Bounded versioned Wire message encoding, explicit kind/direction, exact
  sequential framing and malformed/oversized/truncated message rejection.
- [x] Ordered class dictionary negotiation with ready-gated external provider;
  both matching and synchronization branches use canonical class fingerprints.
- [x] Fixed ordered multi-subject string/class negotiation with session-wide
  provider gates, scoped message validation and all four branch combinations.
- [x] Bounded static negotiation captures and deterministic receiver replay,
  including starting knowledge, recorded decisions and incomplete-path rejection.

- [x] Dependent framed Binary graph messages using complete negotiated string
  and class knowledge, sequential nonseekable reconstruction and graph replay
  using a separately saved negotiation capture.

## Outstanding implementation and integration

- [x] Bounded stream-backed bit/byte cursors, direct streaming bit-length
  frames, mixed aligned byte-codec bridges, memory-equivalent packing and
  terminal transport failure contracts.
- [x] Signed and configurable fixed-pattern Boolean bit codecs on both cursor
  families; no implicit alignment.
- [ ] Document-level mixed bit/byte execution and reflected native property
  bindings sharing transport state. No JIT/code generation.
- [ ] Additional floating-point representations and further variable-length
  encodings or byte permutations as concrete layouts require.
- [ ] Broader/pluggable character encodings, UTF-32 as needed,
  character/bit framing integration and final Unicode Text
  grammar. The initial UTF-8/UTF-16 counted string components are complete.
- [x] Bounded line-indented enclosure with explicit dedented terminator,
  exact LF preservation, independent skipping and nested frame composition.
- [ ] Additional framing: generalized grammar-level indentation/dedent,
  multi-byte delimiters and delimiter doubling or other escape grammars.
- [ ] Broader reflected coverage of component families, complete format
  configuration and generic interactive editing.
- [ ] Extend the initial knowledge model to actual read events, external versus
  internal source selection, explicit derivation/provenance, validation status,
  alternative providers, concrete class/catalog identities, and minimal external
  prerequisite reporting. Extend beyond initial application-owned section
  contracts to other component families and Text/Wire.
- [ ] Actual read-time evidence and contextual provenance, beyond inspected
  verification results and static knowledge analysis.
- [ ] Catalog installation, explicit reflected nested-plan binding, independently
  recoverable nested savepoints where required, and aggregate nested budgets.
- [x] Initial trusted typed ordered record layouts: native member/accessor
  bindings, fixed or dependent raw extents, fixed/derived-from-record counts,
  existing counted/marked collection boundary codecs, composable optional and
  nested values, immutable field-plan snapshots and shared bounded byte I/O.
  Golden bytes, malformed/truncated records, allocator-aware containers and
  depth/budget tests. See [ordered record layouts](../record-layouts.md).
- [x] Initial typed local/derived fields: explicit earlier dependency, unique
  key declarations, operation-private storage, checked narrowing in examples,
  golden lengths/counts and independent nested frames.
- [ ] Reflected property adapters (native then runtime, preserving managed
  validation/retention and transactional publication), multi-local dependency
  expressions and retained physical metadata, portable structural plan
  preparation. Follow the [bounded integration sequence](../roadmap.md#ordered-structural-layouts--active-feature-development).
- [ ] Generalized ordered/positional property layouts, additional schema and
  dictionary source strategies, explicit source selection and context-aware
  unknown-class reconstruction. Independent class/string codecs and dynamic
  vocabulary fingerprint scopes are implemented within the stated scope.
- [ ] Concrete host storage adapters/manifests with atomic cross-file publication
  where required and bounded multi-source streaming. All Binary document modes now have independent buffers,
  explicit routing and a host publication transaction contract.
- [ ] Finalize/qualify the versioned self-describing Binary candidate; extend
  Text beyond runtime declarations to complete native class layouts, graph and
  other modes and schema evidence where needed; inner class metadata
  hand-editability is not a priority. Promote new defaults
  only deliberately; qualify unchanged legacy/historical configurations.
- [x] Batched eight-way ordered key/value reconciliation, partial value
  transfer, surplus-key removal, canonical ordering, final independent
  verification, bounded physical frames and deterministic receiver replay.
  Stable native indices and historical index mappings remain unchanged.
- [x] Reconciled canonical string dictionaries and live resource-name mappings
  consumed by actual Binary object reconstruction; no native catalog mutation.
- [x] Class-entry reconciliation using stable parent names, deterministic
  remapping into parent-first layouts, and native class graph acceptance;
  validate staged semantic layouts before confirmation.
- [x] Mixed ordered Wire sessions combining explicit full-transfer and
  reconciliation string/class subjects, plus reconciled live resource names;
  role-specific providers gated on all prerequisites. Mixed LWN1/LWR1 physical
  frames and unified LWM1 negotiation/graph recordings with deterministic replay
  from supplied initial knowledge. Actual cyclic graph with a changed base layout.
- [x] Opt-in merge-friendly runtime-schema Text revision 2: two indented
  enclosures, editable values, exact schema inspection and rollback.
- [x] **Phase 1 fixture:** Prepared bit-framed direct objects using actual
  reflected Boolean and byte integer properties on one bounded cursor. Exact
  bytes, alternate packing/length codecs, alignment, extent, round trip and
  transactional failures. General property-level, nested and graph support
  and reflected declarations for the mixed configuration remain open.
- [x] **Phase 2:** Library default Text/Binary/Wire enum and application-defined
  enum-named serialization types; `unsigned int` registry keys, prepared plan
  ownership, explicit replacement, collision and unknown-ID rejection.
  Standard and application enum values share the ID space.
- [x] **Phase 3 initial contract:** Virtual root/direct mode selection, inherited
  redirection or rejection, existing-object reader symmetry and application-
  framed nested payloads.
- [ ] General class-policy selection for newly allocated objects and automatic
  nested dispatch at prepared framing boundaries. See
  [dispatch design](../serialization-design-2026-12-07.md#named-serialization-types-and-virtual-dispatch-2026-12-08).
- [ ] Reflectable protocol/authority and strategy configuration, adaptive
  full-transfer fallback, fragmented batches if needed, stronger digest choices,
  error/timeouts and live transport integration, additional payload modes,
  optional initial-knowledge provisioning in recordings, final specification.
  Existing Wire defaults are static; neither strategy is implicitly selected.
- [ ] Representative external asset interoperability, ALife acceptance,
  release qualification and complete external compiler/SDK CI.

## Deferred research (not initial-release gates)

- [ ] Joint inverse reconstruction of JPEG and independently dithered image representations.
- [ ] Approximate 3D reconstruction from multiple animated/rotated renderings.

The last owner-confirmed green external CI checkpoint is `684d0a2` (December 10),
including the metadata snapshot repair and the owner's formatting/reference
commit. Subsequent implementation through `f299f098` has focused qualification
only; regenerate pinned reference/formatting and qualify the newer exact revision.
See the [unified goals and current roadmap](current-goals-and-roadmap.md) and
[derived serialization assessment](derived-serialization-feedback.md).
See [verification history](../verification-history.md) for tested scope and
[continuation handoff](continuation-handoff.md) for the next bounded task.


### Selected Text schema follow-up

- [x] Explicit runtime-schema Text graph modes (counted and indented), cyclic
  runtime-class reconstruction and transactional declaration rollback.
- [x] Opt-in revision 3 parent-first native/runtime selected class shape
  inventory, embedded object coverage and exact host layout comparison.
- [x] Opt-in revision 4 extends recursive Text shapes with exact built-in
  numeric bounds/defaults and paired named-enum spellings/default. Explicit
  shape-only evidence for unrecognized numeric descriptors.
- [x] Opt-in revision 5 adds known Boolean/string defaults, C-string byte
  limits and null/empty defaults, recursive bitfield Text member names, and
  explicit shape-only evidence for unknown Boolean/string/C-string descriptors.
- [ ] Complete semantic/native Text descriptions beyond the existing shape
  vocabulary, including other defaults and constraints, dynamic vocabulary
  and contextual resource knowledge; final editable class
  metadata grammar and qualification. No implicit default change.
- [x] Explicit forest and direct-object Text envelope modes for all three
  revisions, class identity and exact bounded native restoration.
- [ ] Prepared reflected mixed bit/byte document transport and additional
  floating-point components; other Wire and historical acceptance items above.

### Standalone schema placement direction (December 7)

- [x] Opt-in Text revision 6: portable runtime declarations projected onto
  encountered object classes and their ancestors, with revision 5 native/runtime
  layout evidence and all four document modes.
- [ ] Qualify embedded document-specific class schema as the proposed standalone
  Text/Binary default. Preserve explicit external/assumed schema profiles.
  Complete semantic vocabulary, dynamic property evidence and editable grammar.
- [ ] Verify named resource identity using property target and payload name;
  no redundant compatibility manifest or mandatory content fingerprints.
  Preserve independent ordered catalog mappings for indexed representations.
  Optional content revision evidence is a separate provider/policy concern.
- [ ] Continue prepared mixed bit/byte transport and historical acceptance.
- [x] Selected Text named-resource integration coverage: reordered slots,
  changed payloads, unrelated entries, lazy residency, stable re-export,
  missing names and direct-object rollback.

### Configuration coverage follow-up

- [x] Reflected canonical base-128 integer and index, Unicode scalar index,
  independently selected Unicode string length units, indented field and
  framed string definitions. Existing typed dependency compiler and bootstrap
  round trips reused; old declaration schemas and defaults unchanged.

- [x] Reflected Text token grammar/indentation and Binary structural policy
  selection, including explicit external class-version maps, section inventory,
  magic, reference encoding and schema/field/evolution policy. The existing
  compiler validates the final combined plan. Host callbacks and new document
  grammar capabilities remain separate.

### Supplementary Text schema evidence

- [x] Explicit supplementary class layout coverage on revisions 3--6:
  missing and unused entries tolerated, present selected known entries
  checked, authorized unknown named classes recovered by the existing
  population machinery and re-exported without fabricating their layouts.
  Exact coverage remains available and unchanged by default.
- [ ] Selectively consult/install portable runtime declarations; avoid
  requiring unused declarations or replacing native bindings. Use historical
  declarations and explicit host policies before inference; preserve
  unresolved evidence when reconstruction is not possible.
- [ ] Optional tagged metadata sections, human-editable grammar and reflected
  configuration. Generalize conflict reporting beyond known Text layouts.
  Do not conflate omitted evidence with missing required decoding knowledge.

- [x] Opt-in on-demand portable runtime declaration selection for Text:
  missing named class and declared local ancestors only, exact ancestor
  reuse, unavailable prerequisites fall through to host recovery, existing
  eager default retained. With a layout inventory requires supplementary
  coverage. Unused unsupported declarations no longer force installation.
- [ ] Retain original unmaterializable declaration/layout evidence for
  historical re-export; derive safe base/type candidates from supplied
  metadata and observed values, with explicit provenance and policies.
  Automatic candidate inference from partial descriptions remains outstanding.

- [x] Known Text class layout mismatch events and independent mismatch policy:
  application selects a contextual shim and requests recheck, accepts a specific
  discrepancy, or rejects; explicit allow-mismatch bypass, transactional
  rollback and exact/supplementary coverage preserved. No physical revision.
- [ ] Extend compatibility events to other knowledge conflicts (including
  portable declarations and Binary/Wire evidence); reflect policy choices but
  keep executable callbacks host-supplied. Preserve unresolved original schema
  metadata and derive safe candidates with provenance.

- [x] Native `CEvent`/`CEventListener` contract inherited by all CObjects;
  Text layout mismatch is a typed native event forwardable through a trusted
  handler. No implicit broadcast, native schema changes or script dispatch.
- [x] Reflected Text schema envelope configuration (revision and independent
  coverage, runtime declaration timing and mismatch policy); strict bootstrap,
  host-approved preparation, callbacks/context remain outside the data record.
  Physical profile integration and other envelope families remain outstanding.

- [x] Opt-in Text revision 7 tagged independently removable schema and layout
  sections, mandatory payload, fixed order and reflected revision selection.
  Existing evidence, mismatch/authorization and transaction policies reused.
  Human-editable inner class metadata grammar and general knowledge providers
  remain outstanding; no existing default promotion.
- [x] Presence-aware inspection for all Text envelope modes and revisions,
  distinguishing omitted from empty metadata and validating the complete
  prelude within one budget, sharing its parser with full reads. The result
  does not claim native compatibility or required knowledge satisfaction.

- [x] Explicit read-only live descriptor metadata (`definitionReadOnly()`),
  checked dynamic-property edit rejection, unchanged ordinary instance and
  detached portable record editing. Native definitions remain code-defined.
  Owner clarification: manual editing of individual inner class schema records
  is not a prerequisite; prioritize optional evidence, recovery, compatibility
  and physical configuration.

- [x] Explicit writer-side Text revision 7 metadata emission selection: both,
  declarations only, layouts only or neither. Skip omitted evidence; select
  runtime ancestry without layout computation for declaration-only output.
  Read policies and existing bytes/defaults unchanged.
- [x] Reflect non-default emission in `CTextSchemaConfigurationV2`,
  preserving the original record and its bytes. Broader knowledge
  placement/provision integration remains outstanding.

- [x] Make `CEvent` a reflected `CObject` with ordinary native bridges;
  keep `CEventListener` lightweight. Explicit delivery after reconstruction,
  no automatic broadcast. Keep borrowed Text mismatch diagnostics
  inspection-only. Actual negotiated event transport and application routing
  remain host responsibilities; no new Wire protocol.

### Independent floating representation follow-up

- [x] Independent optional exact IEEE bit-pattern representation binding
  (`floating.bits`), using approved unsigned integer component instances for
  binary32/binary64 encodings, reflected preparation and ordinary reflected
  graph reconstruction. Native floating paths and integer bindings unchanged.
- [ ] General floating-point component families (e.g. explicit conversions,
  precision/rounding and approximate representations). Shared bit-cursor
  execution remains outstanding.
- [x] Exact IEEE floating codecs for both bit cursor families, independent
  significance and packing, fixed 32/64-bit extent and skipping, no implicit
  alignment; mixed floating/bit/aligned-byte sequence tests. This does not
  close the document-level shared-cursor integration item above.

- [x] Independent Boolean byte/text value binding, composing approved unsigned
  integer components with distinct false/true patterns and checked widths.
  Reflected local definitions, immutable preparation, representation/boundary
  checks and actual graph round trips. No default change or shared bit cursor.
