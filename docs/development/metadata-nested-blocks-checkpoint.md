# LO6RS continuation: metadata CI repair and nested ordered blocks

## Starting revision and independently committed fixes

- Started at `c511d6f06e404f14a1029929c3cd8e44e9ee9df6`, preserving the actual
  tested CI revision `f91ea0f22d5bf8ae34f566e230e8ba5778880f68` in its ancestry.
- `2b0670893bd13cd5f42599b36bde3dbe712fb8c7`: fix metadata snapshot enumeration
  when lazily resolved descriptors register more classes/lists. Discover
  dependencies before freezing the registry inventory. Avoid live-vector
  iterators across registration. Test lazy polygon, point, map and list
  references and retain existing resource-lifetime checks. Single-threaded
  registry lifetime assumptions remain unchanged. The repair patch's affected
  files are identical between the tested revision and starting revision, so
  the repair can also be applied on the actual CI revision if desired.
- `d9ca6d191703553a63c3078a199bcf81ac186a67`: add bounded fixed-tag nested
  ordered-line block occurrences and explicit null children. Reuse typed
  record values; no new reflection, game semantics or implicit profile change.
- Full bundle main includes both; ci-repair ref identifies first commit only.
  Separate repair bundle includes preceding external schema work and repair,
  not the new nested block feature. Do not replay earlier patches.

## Qualification

See the verification ZIP. Seven build/test/coverage jobs failed on one ALife
acceptance test, both MSVC jobs passed, and the formatting/reference logs
contain no failure. ASan report gives registry reallocation during snapshot.
The new metadata regression failed before repair and passed afterward. Full
native ALife executable rebuilt under Clang 17 Debug strict CMake; both
`lo6rs_alife_acceptance` and `lo6rs_alife_tree_acceptance` passed. Focused
Clang ASan/UBSan metadata test passed. Clang and GCC focused grammar and typed
record tests passed, GCC metadata passed. Header probes, 65 checksums and
naming/style configuration audits passed. The new feature tests were executed
after implementation; a separate preimplementation red compilation was not
performed. No warning or assertion relaxation. No new external CI result,
full sanitizer ALife, optional SDK, installed-consumer, pinned formatting or
Doxygen qualification claimed. Nothing pushed.

## Continue in roadmap order

See `docs/development/consumer-format-feedback.md`, `docs/ordered-line-grammar.md`,
`docs/roadmap.md`, `docs/release-plan.md`. Complete polymorphic selection of
nested ordered blocks using application-approved class/context/schema lookup,
then explicit occurrence cardinality and semantic unknown-data retention.
Keep original lexical evidence distinct from canonical semantic encoding.
Current fixed-tag block API stages bounded child extents, not a zero-copy
cursor; physical limits apply within each complete block. No automatic
contextual compound/synthetic setter support. Finish managed/synthetic
transactions, retained original transformed representation, portable schema
compilation, authentic consumer acceptance and supplementary document
metadata integration. Prioritize any CI issues before expanding scope. All
agreed release gates remain in force.
