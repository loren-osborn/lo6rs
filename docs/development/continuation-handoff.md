# LO6RS continuation prompt — 2026-12-07

Continue LO6RS (The List Oriented Rich Resource Reflection Retention Revision
and Reconstruction System for C++). Use the newest owner-supplied Git bundle
as authoritative; otherwise use `lo6rs-bit-cursor-main.gitbundle`. Verify the
complete bundle, clone `main`, establish exact HEAD and preserve `old_main`
and all owner commits. Do not replace the bundle with a GitHub snapshot. If
new CI logs are supplied, restore the strict baseline before implementing
features. The last available starting repair checkpoint was `7d9ebdc`; the
owner reports CI success apart from an Apple ARM runner capacity cancellation
being rerun. That rerun and any newer owner formatting commits are unverified
in this checkpoint. Do not confuse local testing with external qualification.

## Working procedure

Keep each increment small and independently green. Read targeted files only;
write failing tests, implement the smallest coherent change, test errors and
normal behavior, update handwritten/Doxygen documentation, commit on `main`
with `ChatGPT <chatgpt@openai.com>`, and verify a complete Git bundle by clone.
No red commits, warning suppression, disabled tests, gratuitous renames or
rewriting user history. Package completed work before starting another major
slice. Return the bundle plus a concise updated continuation prompt as a
linked file (this file can serve as its source). Preserve a safe checkpoint
if a build or context limit interrupts progress. The owner normally runs
pinned clang-format 23.1.1 and Doxygen 1.18.0 when unavailable locally; explicitly
stage new generated pages (`git add -A`). Keep normal test runtime around 45s.

## Authoritative architecture and scope

Read `docs/serialization-design-2026-12-07.md` first, plus targeted sections of
`docs/stream-formats.md`, `docs/asset-contexts.md`, `docs/schema-definitions.md`
and `docs/development/coding-style.md`. The new design supersedes earlier
serialization roadmap ordering, not existing public behavior. It records the
owner-approved requirements in detail; don't infer that they are implemented.

- Encoding, framing (including indentation), transformations, semantic types,
  schema, reader knowledge, logical placement and physical transport are
  independent concerns. Text-friendly vs binary-only applies to whole exposed
  components, including dictionary framing. Bit/byte operations and character
  encodings/length units must compose.
- A reflected physical profile is ordinary data, never an instruction to
  change the current operation's plan. The plan is fixed before operation;
  application-selected historical class translations change context, not
  physical encoding. Preserve strict/translated/permissive distinctions and
  rollback. Never guess unknown unframed bytes or mutate native bindings.
- Compute what knowledge the reader needs, receives, derives, identifies or
  verifies. A digest cannot supply missing information. Schema includes class
  descriptions and ordered properties; indexed resources need catalog mapping,
  whereas named references need identity/name semantics but not original
  order. Schema may be embedded/external/assumed, validated per class or
  globally, or unvalidated. CRC32 is a provisional mismatch detector, not
  authentication. Explicitly distinguish exact/approximate/complementary data.
- Text/Binary are static and should become more self-describing than original
  Velocity defaults. Wire is intended as a fixed decision-tree/state-machine
  protocol with dynamic negotiated knowledge (match digest or synchronize
  and verify, then proceed). Static captures/replay may require starting state
  and synchronization/branch evidence. Do not silently change physical plans
  mid-operation or invent final handshake mechanics yet. Current Wire is static.
- External dictionaries, multiple buffers/files, scoped nested encodings and
  transactional contextual knowledge are important. Deferred research: joint
  inverse reconstruction of JPEG and dithered CFrame data, and approximate 3D
  models from rotated animated renderings. Do not implement inverse algorithms
  now. Actual Zax/Velocity/Ricochet fixtures drive historical acceptance;
  synthetic tests alone are not compatibility. Keep ALife integrated and aim
  for credible 0.1.x rather than indefinite architectural expansion.
- Preserve C++20, minimal dependencies, engine-neutral optional integrations,
  and separation of semantic CType from ILCPL native invocation. The latter
  lives under `embedded/ilcpl/`; do not reopen it unnecessarily. Keep compile-time
  capabilities/fixed-slot erasure, canonical fallback variant plus semantic
  metadata/provenance, live read-only descriptors separate from portable schema
  declarations. Structured errors primary; optional exceptions/RTTI-free
  support long-term, not yet qualified library-wide. The temporary MSVC
  Boost.Any workaround for microsoft/STL #6590 stays until qualified removal.

## Delivered checkpoint and next bounded task

`79ccbb2` adds the design document. The following commit adds
`include/lo6rs/stream/bit_cursor.hpp`, `tests/bit_cursor.cpp`, umbrella include,
CMake test/header probe and supporting guides. Memory-backed `CBitReader` and
`CBitWriter` handle unsigned widths 0–64, independent packing/significance
orders, bounded extent, aligned byte copying, explicit alignment/final padding,
skipping and structured validation. Existing serializers are unchanged.
Focused Clang 17 CMake/CTest (bit cursor, Base64, field continuation) passed;
GCC 14.2 and Clang ASan/UBSan standalone cursor with exceptions/RTTI disabled
passed, all strict. No full matrix/pinned formatting/fresh Doxygen/MSVC/Apple
Clang qualification. Public headers require reference regeneration.

Next: inspect only `stream/boundaries.hpp`, `stream/fields.hpp`,
`stream/indices.hpp`, `stream/framed_values.hpp`, the new cursor and focused
tests. Choose one bounded slice: expose bit-aware boundary/extent contracts
and demonstrate a shared cursor across two consecutive codecs, or establish
an explicitly bounded stream-backed adapter if required by that integration.
Avoid migrating every std::istream/std::ostream signature at once. Preserve
existing default bytes and efficient byte operations. Prove mixed bit/byte
composition, error/rollback behavior and independent skipping where supported.
Then package before beginning another slice. Subsequent slices: general framed
index/count and escaping (quoted Base64 big-endian length stress test),
recursive reflected parameters, information dependency contracts, dictionaries,
resource maps, multi-destination I/O, default schemas and negotiated/replayable
Wire. See governing design for the detailed sequence.
