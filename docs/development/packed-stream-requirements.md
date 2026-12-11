# LO6RS consumer requirements — packed heterogeneous streams (R20–R25)

**Consolidated revision: December 11, 2026.** Supersedes the earlier R20–R25 document and the separate conditional-bit-encoding addendum. R01–R19 remain in force; no R26 or higher is requested by this revision. This is a consumer feasibility and acceptance specification, not a claim that the current LO6RS implementation satisfies all requirements.

Application-neutral follow-up to R01–R19. Treat this as a feasibility/worklist request, not a demand for new APIs where current public mechanisms suffice. The consumer has a historical presentation stream with a fixed numeric dispatch table, bit-packed fields, byte-aligned transfers, session-local first-use dictionaries, and field widths dependent on external resources. The format is file-backed; the same abstraction must work on memory/files/transport. Do not prescribe a game, protocol, framing magic, compulsory negotiation or public asset data. Implementation baseline: d3378057. A source-only review of newer development snapshot 877d1ad1 (context interface) is included below; it is not the compiled consumer dependency. Re-evaluate on the current owner-selected snapshot before implementing.

## Revision summary and priorities

| ID | Scope | Priority |
|---|---|---|
| R20 | Composable bit/byte records, including conditions within a partially decoded field | P0 |
| R21 | Frozen numeric discriminator tables and heterogeneous EOF-delimited streams | P0 |
| R22 | Lazy resource-index remapping, independent namespaces and resettable operation state | P0 |
| R23 | External facts that determine physical field layout | P0 |
| R24 | Bounded integer codecs: fixed and prefix-dependent widths (P0); general biased/quantized conversion (P1) | P0/P1 |
| R25 | Readable public composition, documentation, and integration qualification | Cross-cutting |

The substantive new requirement is the prefix-dependent bounded integer codec. Its policy is selected by the effective historical format description, not by a global compile-time switch. Both encoding policies must coexist in different serialization contexts. The format-specific consumer codec already demonstrates byte-exact decoding and writing of a packed presentation stream; this does not qualify the generic reflected LO6RS layout path, and no claim is made that the compact integer policy occurs in the verified consumer corpus.

## Existing facility review

| Existing public facility (877d1ad1 source review) | Consequence for this request |
|---|---|
| `CBitReader`, `CBitWriter`, `CStreamBitReader`, `CStreamBitWriter` | Already satisfy primitive bit packing and bounded explicit alignment. Do not add another bit cursor. |
| `CBitUnsignedCodec` and `read_aligned_payload` / `write_aligned_payload` | Reuse bit codecs and known-size byte bridges. Fixed-width codec still rejects zero width; cursor permits it. Need integration with dependent layouts and variable-length aligned byte fields rather than a competing scalar library. |
| `CStreamRecordLayout`, `CReflectedRecordLayout`, `record_named_slot`, recursive record values | Existing byte-oriented composition and optional named items are relevant. Assess how to extend them to mixed bit/byte streams and tag-selected alternatives without duplicating record descriptions. |
| `variant_type` in `reflection/variant.hpp` | Existing native semantic variant descriptor; R21 concerns physical tag/body selection and framing, not another variant type. |
| `CSerializationOptions::formatState()` and `CContext::formatState()` | Already carry consumer-owned state (shared handle when nested context copies must see it). Use these for immutable external facts and explicitly fresh operation state; do not introduce another general-purpose context or access private execution hooks. The consumer remains responsible for rollback of its own shared mutable state. |
| `CStreamDictionary` | Allocates encounter-ordered IDs. The requested historical dictionary uses sparse pre-existing indices, lazy names, and reset epochs, so the encounter allocator alone is not that policy. Reuse existing generic pieces where appropriate. |
| `CKnowledgePlan` | Static dependency analysis is useful for describing external prerequisites, but does not itself fetch a concrete value or drive a dynamic bit width. R23 asks for a runtime bridge to application-supplied facts, not replacement of the analysis. |

The first deliverable should be a small neutral public-API example using the new options/context separation. Establish whether a consumer callback can implement each policy cleanly before requesting new core abstractions.

## R20 — Unified composable bit/byte record descriptions (P0)
Existing `stream/bit_cursor.hpp`, `bit_stream.hpp`, `bit_components.hpp` provide bounded memory/stream cursors, independent bit orders, explicit alignment and aligned payload bridges. Reuse them. Gap to assess: expressing mixed bit/byte layouts as public reflected record descriptions without duplicate handwritten read/write procedures. Compose fixed unsigned widths including zero, contextual widths, conditions, explicitly aligned LE values and terminated strings. Explicit padding policy (validate zero, retain noncanonical padding if requested, or ignore only when loss is authorized). No implicit alignment between scalar fields. Keep bit position/limits and byte boundary distinct. Field/record error context; transactional publication; output cap. Test LSB/MSB orders, crossing bytes, 0/1/64 widths, nonzero padding, truncation, mixed byte codec, bounded nested record, semantic edit and exact independent golden output. Existing fixed `CBitUnsignedCodec` rejects width zero; cursor accepts zero. Confirm whether zero-width constant fields can be composed with record descriptions.

**Intra-field conditions (new):** A field description must permit a decoder to choose a subsequent physical segment based on a prefix of that same field, without already knowing the complete semantic value. The matching writer must use the same decision rule. A branch may consume zero bits. Express fixed and variable bit extents truthfully, including effects on skip operations and the following field; do not round variable-width fields up to a whole byte. R24 supplies an exact acceptance example. This requirement is satisfied by a composable public codec/record extension if it provides these semantics; a separate general-purpose conditional-language engine is not required.

## R21 — Frozen discriminator tables and heterogeneous EOF streams (P0)
Extend/reuse R12/R13/R16 and the existing `reflection/variant.hpp` / `variant_type` semantic alternative support. Map numeric tag to an explicitly ordered immutable application-selected layout table (including historical aliases and reserved IDs). No dependency on live class registration order, no compulsory name, count, magic or length prefix. Compose tag codec (e.g. four bits), selected body (possibly zero payload), byte alignment and EOF-terminated collection. EOF only at a valid record boundary; truncated body never interpreted as normal EOF. Reject unknown tags unless an independently known bounded extent permits explicit retention. Support semantic variant/reflected class binding, optional control/reset record, same grammar for both directions, per-record or atomic aggregate publication as selected. No silent fallback to a native description. Acceptance: neutral 12-opcode fixture, all tags, unused codes, empty payload, trailing valid controls, truncation, exact reconstruction and edited commands.

## R22 — Lazy context-scoped remapped resource dictionaries (P0; extends R09/R18)
Inspect existing `stream/dictionary.hpp`, `wire_dictionary.hpp`, knowledge/reconciliation/session machinery. Need opt-in *historical* representation, not LO6RS-native negotiation. First reference per namespace emits configurable size header; index uses `bit_width(size-1)` including singleton zero-width; first index use emits configured name, later use emits only index. Independent namespaces can share the same grammar, with explicit reset within a stream. Retain original source size/index/name and distinguish it from local resolved identity. Application chooses external resolver, unknown-name policy, duplicate/alias handling, limit, and reset/epoch boundary. No required preamble, checksum, registration or global list reorder. Writer derives first-use status from preceding records, rejects conflicting assignments. Support external fixed lists without a header too. Test two namespaces sharing numeric index, different local order, singleton, non-power-of-two unused indices, first and repeated use, reset, empty/oversized size, missing name, conflicting assignment and re-encoding edits. Stage context changes or discard failed stream; no hidden global state. A fresh `formatState()` shared handle may be adequate for consumer-local dictionaries; do not assume an options copy automatically rolls back shared consumer state.

## R23 — External semantic facts as layout dependencies (P0; extends R05/R09/R16)
A field's physical width may depend on an earlier resolved external resource's slot count, not a preceding serialized integer. Allow checked public context queries in expressions used by both reader and writer; the existing `formatState()` extension point may already supply the immutable facts, so focus on integrating dynamic physical widths into layout descriptions. Source/effective historical asset facts must be distinguishable from current native metadata and explicitly scoped; no implicit fallback. Missing, ambiguous, incompatible or stale facts fail with diagnostic path. Keep snapshots stable for an operation; configurable allowed value range distinct from representable codes. Acceptance: a referenced external collection has 1/3/21 elements -> 0/2/5 bits; same wire name can resolve to different local indices but historical count must stay consistent. Test missing facts, unused indices, changed external count, explicit context selection, semantic edit and exact golden bytes. No mandated serialization of those facts into the source stream; diagnostic representations may carry them to make reconstruction self-contained.

## R24 — Bounded biased and quantized numeric codecs (P0/P1; extends R14 and R20)

### General checked numeric conversion (P1)
Compose arbitrary-width unsigned/signed physical storage with explicit offset/scale and semantic conversion to integral or floating type. Specify rounding, exactness, overflow, NaN/infinity, unused code points, inverse mapping and saturation/rejection policy. Do not conflate intended application ranges with physically representable codes. Acceptance: 10-bit unsigned biased by -190 to integer-valued float, preserve physical upper codes if configured, reject nonrepresentable edits under exact mode, optional documented quantization. Test endpoints, negative values, fractional values, zero-width constant, mixed endian and field alignment. Use existing numeric codecs if they expose the necessary checked conversion.

### Fixed-width and prefix-dependent bounded integers (P0)

#### Exact encoding contract

Let `min` and `max` be inclusive integral bounds. If `min > max`, reject. For a singleton interval (`min == max`), the sole value consumes zero bits; a different value fails, including under the historical clamp policy. Otherwise select explicit reject or clamp on writing an out-of-range semantic value. Let `v = value - min`, `R = max - min`, `k = bit_width(R)`. Compute these with unsigned arithmetic of sufficient width, avoiding signed subtraction overflow, `R+1` overflow, and shifts by the full integer width.

- Fixed-width compatibility policy: transmit `v` in exactly `k` LSB-first value bits. Reader rejects unused codes above `R`.
- Compact low-prefix policy: for `k > 0`, let `H = 2^(k-1)`, `M = H-1`, `L = R-M`. Write the low `k-1` bits `p = v & M`. If `L <= p <= M`, no further bit is written. Otherwise append the high bit `v >= H`. Because every high-half valid value has low prefix at most `R-H = L-1`, the short prefix uniquely identifies the value. In a full range `R = 2^k-1`, the short interval is empty, so compact reduces to fixed-width LSB-first encoding. The singleton is a special zero-bit case.

Reader: consume `k-1` low bits in compact mode. If the prefix is at least `L`, it is the complete offset; otherwise consume exactly one more bit and incorporate it at position `k-1`. Add `min` with overflow-safe conversion. No extra presence flag, padding, bounds, length or policy tag. Do not substitute a differently mapped conventional truncated-binary codec. Physical octet bit order remains the cursor's independent setting. A generic codec may additionally allow other significance orders with a precisely specified prefix/suffix grammar; the proposed implementation intentionally implements the LSB-first contract only.

Golden neutral fixture: inclusive range 0–5, `k=3`, `M=3`, `L=2`. The following strings are in chronological transmission order, not ordinary most-significant-bit-first binary notation.

| Value | Fixed-width bits | Compact bits | Compact width |
|---:|---|---|---:|
| 0 | `000` | `000` | 3 |
| 1 | `100` | `100` | 3 |
| 2 | `010` | `01` | 2 |
| 3 | `110` | `11` | 2 |
| 4 | `001` | `001` | 3 |
| 5 | `101` | `101` | 3 |

Concatenate the six values with LSB-first octet packing: compact `88 B3`, exactly 16 bits; fixed `88 C6 02`, exactly 18 meaningful bits with zero final padding. For uniform values the compact form saves 2/18 = 11.11%; actual savings depend on the distribution. No format is claimed to use the compact branch merely because it exists in a reported historical implementation.

#### Public composition requirement (R20 extension)

Expose the codec as a normal reusable read/write field description, with range and encoding policy supplied either statically or through checked operation-context dependencies. Use existing `formatState()` or appropriate public dependency facilities. Bounds may depend on already decoded data or external resource facts. Conditional suffix presence must be decidable from previously consumed field bits, not from an unavailable complete value or from reading and rewinding the next field. Support adjoining fields at arbitrary bit offsets and both memory and nonseekable stream cursors. No implicit byte alignment.

Advertise a truthful variable-bit extent (zero for singleton, otherwise k or k-1/k), not a fixed byte extent or unconditional k bits. A skip operation must decode the prefix to determine extent. Reuse existing generic scalar, context and record composition mechanisms rather than another protocol engine. Define error/publication semantics: invalid bounds, out-of-range values, truncated prefix or suffix, unused codes, invalid context and transport failures fail explicitly. Preserve semantic destination on failed field reads. For bounded memory records, consider transaction or lookahead support to meet the surrounding record's rollback contract; for nonseekable streams, discard or roll back the semantic operation, without promising transport rewind.

#### Acceptance tests for the bounded integer codec

Independent golden bytes and per-value lengths for both policies; all offsets for inclusive ranges of sizes 1–256; full power-of-two cardinalities; negative minima; full signed/unsigned 64-bit ranges; both physical bit packing orders; following-field sentinel at a non-byte offset; missing conditional suffix and missing prefix; unused fixed code; invalid bounds, reject/clamp and singleton mismatch; nonseekable stream errors; no implicit padding; compatibility-mode selection and separate operation contexts. Further integration acceptance: a reflected record with a runtime-dependent bound, both policy variants selected by the effective historical schema, byte-exact reconstruction, transactional failure, no change to default LO6RS wire encoding. Tests must compile under C++20 with default no exceptions or RTTI. Keep public examples application-neutral.

## R25 — Readability and integration qualification (cross-cutting)
Prefer small independently testable codecs, one authoritative layout description used in both directions, explicit context/ownership, structured error paths, stable public names, neutral examples and documentation. Show compile-tested end-to-end mixed bit/byte example using existing APIs before adding overlapping abstractions. Evaluate reflection and contextual editor integration (R17), not a separate opaque protocol engine. Test independent golden writer/reader, resource limits, malformed streams, no partial publication on failed record, repeated operations and simultaneous contexts. Preserve C++20, default no RTTI/exceptions and optional dependencies, existing format semantics, CI budget and no red commits. Public examples must not include private game data or names. Distinguish transport errors and physical EOF from semantic validation. A real consumer adapter may remain appropriate for protocol-specific state, but it should compose ordinary public facilities rather than reinvent the low-level bit codec.

## Requested assessment and priority
First R20–R23: inventory existing APIs and show minimal composition for frozen variant dispatch, lazy references and externally dependent widths. R24 fixed/compact bounded integers are also P0; qualify their dynamic reflected layout integration alongside R20. General quantization/conversion is P1. R25 applies throughout. Identify exactly which additions are core, optional or consumer-only. No requirement to implement a second dictionary framework if existing abstractions can express the historical policy. No requirement to change default LO6RS Wire protocol. Include tests and docs, especially failure behavior and distinction between semantic and physical state.


## Qualification evidence and implementation handoff

The consumer's packed-stream codec uses public bit cursors and one shared command description per alternative. It has been qualified against 20 recordings, 1,785,794 bytes and 379,368 commands with exact reconstruction. The integrated consumer checkpoint `1fffb8e` passed its 32-test suite against `d3378057`. A focused codec test also used the newer context-interface headers. These are consumer-side results; they are not full LO6RS integration tests. Some optional consumer record branches have only synthetic coverage. No private fixtures or application-specific identifiers are required in public LO6RS tests.

A proposed standalone bounded-integer codec was tested against `877d1ad1` (`877d1ad166c96b859201c91a96ce152e2b55f454`). Its focused tests covered 131,584 exhaustive memory-cursor combinations, plus golden bytes, signed and unsigned extrema, streams and failures, using GCC 14.2 and Clang 17, strict conversion warnings, disabled exceptions/RTTI and Clang ASan/UBSan. The full build, CTest, formatting and documentation gates, and cross-platform CI were not qualified. A failed compound read may consume a prefix but does not publish the destination value; the enclosing layout must honor its transaction contract. The prototype does not yet bind to reflection or describe the record's physical boundary.

**Prototype integration caution:** two overlapping experimental bounded-bit patches exist. The later `LO6RS-conditional-bit-codec.patch` also contains build/umbrella-header references to `bounded_bits.hpp` and `tests/bounded_bits.cpp` without supplying those files in that patch. Do not merge both codecs blindly or assume the patch is independently build-qualified. Select one coherent API and implementation on the current owner-selected baseline, remove stale prototype references, and run the complete suite. Public naming in a prototype is not a requirement. This document is the authoritative behavioral request; neither prototype is a prerequisite for implementing it.

### Completion checklist

- [ ] Review the current public API and identify which requirements already work, with compiling examples rather than API-name matches alone.
- [ ] Qualify fixed-width and compact bounded integers, including singleton ranges, full-width arithmetic, arbitrary offsets and independently verified golden bytes.
- [ ] Compose the codecs with a reflected mixed bit/byte record, contextual bounds, frozen dispatch and EOF-delimited heterogeneous collections.
- [ ] Demonstrate lazy index remapping and external width lookup through operation-local public context, including resets, two independent contexts and explicit failure/rollback behavior.
- [ ] Verify exact output and intentional semantic edits without changing the default formats; retain only explicitly authorized fidelity metadata.
- [ ] Document public usage, lifetimes, extent and failure contracts, and include neutral reproducible acceptance fixtures. Keep existing public identifiers stable unless a justified change is agreed.
- [ ] Run the project's full required CI gates before marking requirements complete or creating a green checkpoint.

No additional numbered requirements are identified in the newer conditional-encoding work. If implementation reveals another independent gap, document its reproducer and assess whether it extends an existing requirement before allocating a new ID.
