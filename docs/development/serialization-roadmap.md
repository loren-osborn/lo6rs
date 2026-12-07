# Serialization implementation checklist

This is the rolling implementation-status companion to the governing
[serialization design](../serialization-design-2026-12-07.md). Checked items
are completed within the scope stated, not claims of full external CI or
historical compatibility. Update this checklist at each bounded checkpoint.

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

## Outstanding implementation and integration

- [ ] General stream-backed bit transport and document-level mixed bit/byte
  execution through ordinary C++ components sharing transport state. Existing
  buffered bit building blocks are not this integration. No JIT/code generation.
- [ ] Generalized Boolean and floating-point representations, and further
  variable-length encodings or byte permutations as concrete layouts require.
- [ ] Broader/pluggable character encodings, UTF-32 as needed,
  character/bit framing integration and final Unicode Text
  grammar. The initial UTF-8/UTF-16 counted string components are complete.
- [ ] Additional framing: indentation, multi-byte delimiters and delimiter
  doubling or other escape grammars where concrete formats need them.
- [ ] **Next:** Extend typed definitions to length-framed fields and counted
  collections, then test a reflected Binary count/index/field composition.
  Broader coverage of component families, complete format configuration and
  generic interactive editing remain outstanding.
- [ ] Composable information-dependency analysis: requires/provides/derives,
  identifies/verifies, missing knowledge, optional/fidelity and provenance.
- [ ] Independently configurable dictionary encodings, ordered property layouts,
  schema provision and per-class/global validation, indexed resource mappings,
  and correct contextual/unknown-class reconstruction for available knowledge.
- [ ] Independent buffers, multiple files/destinations, external dictionaries,
  nested sessions and transactional publication/rollback.
- [ ] Final self-describing default Text and Binary profiles; qualify unchanged
  legacy behavior and additional historical configurations separately.
- [ ] Default Wire decision-tree protocol, authority, conditional knowledge
  exchange, mismatch and rejection, deterministic captures and replay.
- [ ] Real Zax/Velocity/Ricochet asset interoperability, ALife acceptance,
  release qualification and complete external compiler/SDK CI.

## Deferred research (not initial-release gates)

- [ ] Joint inverse reconstruction of JPEG and independently dithered CFrames.
- [ ] Approximate 3D reconstruction from multiple animated/rotated renderings.

The last owner-confirmed complete external CI checkpoint is `7d9ebdc`.
The owner supplied `c1bad77` with pinned formatting and Doxygen regeneration
for the variable-integer checkpoint. Subsequent header edits need regeneration;
full matrix qualification after `7d9ebdc` remains unconfirmed.
See [verification history](../verification-history.md) for tested scope and
[continuation handoff](continuation-handoff.md) for the next bounded task.
