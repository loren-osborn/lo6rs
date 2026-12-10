# Ordered line contextual value binding checkpoint — December 10, 2026

## Starting point

Owner-provided bundle `lo6rs-dump-2026-12-10-07-21.gitbundle`, main
`f91ea0f22d5bf8ae34f566e230e8ba5778880f68`. This is the owner's formatting and generated-reference
commit following the previous ordered-line grammar checkpoint. All its history
is preserved. Do not replay the earlier patches over it. The owner reported that
this exact baseline was pushed for external CI; no result was obtained here.

## Implemented

Commit `71f3b646281187a08515f38549a7f11475663dad` composes the existing lexical grammar with
`CStreamRecordValue<T>` and the existing reflected-record transaction. New
`record_ordered_line`, `record_ordered_optional_line` and
`record_remaining_text` adapters are in
`include/lo6rs/stream/ordered_line_values.hpp`. Shared lexical scanning now
supports single-field prefix reads with exact byte budgets, canonical field
encoding, delimiter overlap validation and explicit null tokens. Physical
labels may repeat, while applicable reflected properties retain unique binding
identities. Native field validation, exclusive profile resolution and publication
stay in the original record plan. No default Text/Binary/Wire encoding changes.

## Verification

Clang 17.0.0 and GCC 14.2.0, CMake Debug `-O0 -g0`, strict warnings enabled
(`LO6RS_WARNINGS_AS_ERRORS=ON`), optional Duktape/Node/Lua/PhysicsFS disabled.
The new tests were written before the header existed; the initial compile
failed on the missing API. This was a new-capability compile-red, not an
isolated preexisting runtime regression. Initial runtime tests caught an
expected range exception that the new test's exception helper did not accept;
the helper now recognizes the existing native range-validation exception.
No production warning, assertion or semantic validation was relaxed.

- Clang 7/7: ordered line grammar, ordered line record, stream record layout,
  reflected record layout, contextual record layout, reflected array layout,
  and scene acceptance. The scene application itself was rebuilt.
- GCC 2/2: ordered line grammar and ordered line record.
- Independent header probes included in CMake targets; the new adapter does
  not require a complete reflected-object type.
- All 65 recorded fixture checksums across alife-geometry, alife-legacy and
  legacy-geometry passed. No fresh full ALife run was performed.
- Public type-name audit, shared style-policy synchronization and Git diff
  whitespace checks passed. The pinned clang-format and Doxygen executables
  were not available here; regenerate for the new sources before relying on
  the corresponding external jobs.

The final build/run logs, initial failed attempts and checksum results are
provided separately. The selected tests do not establish full candidate CI,
MSVC/AppleClang, sanitizer, SDK, installed-consumer or authentic downstream
qualification. No new test or feature deferral is authorized by this checkpoint.

## Next work

Follow [consumer-format-feedback.md](consumer-format-feedback.md), the
[roadmap](../roadmap.md), and [release plan](../release-plan.md). Prioritize any
failures from the owner's current CI baseline. The next independent consumer
increments are explicit ordered schema selection/evidence validation and
bounded nested ordered-line scopes. Direct contextual fields are supported;
managed, synthetic and ownership-bearing contextual mappings require a qualified
transactional contract. Ordered line semantic output is canonical, not exact
preservation of arbitrary noncanonical numeric spellings or indentation; the
lexical document still retains those bytes. Variable repeated occurrence rules,
polymorphic object and graph traversal, opaque provenance, retained compressed
representation/regeneration and authentic consumer acceptance remain open.
Do not introduce an alternative reflection system, automatically switch shims,
or infer unknown unframed boundaries. Continue supplementary document carrier
work and remaining release gates after consumer qualification.
