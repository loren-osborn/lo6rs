# Binary class-name object values — December 10, 2026

## Baseline and scope

The owner-supplied main bundle `d337805793a88a8ce6e344ade69ec6f31a81d97d`
contains `da97924d` (owner formatting/reference regeneration), the owner's
adaptive logo update, and `c5fc1e2f` (mixed string representations and selected
region digest evidence). All history is retained. The last explicitly
owner-confirmed externally green revision remains `684d0a2`. This increment
adds one opt-in R12 composition, not a new release gate.

## Delivered

- `CReflectedRecordLayout::asUniqueValue()` prepares an exact consecutive
  factory body in unique private storage, with no discriminator or identity
  implied. It accepts the already supported exclusive contextual direct-field
  subset, checks the effective definition before factory invocation, and
  publishes into the staging slot only after successful validation. A nonnull
  child consumes a depth level; the enclosing operation owns publication and
  the asset transaction.
- `CBinaryObjectAlternative` and `record_binary_object()` bind an explicitly
  approved class-name string to an exact prepared reflected body. The string
  encoding is independently configurable. Empty name means null only when
  enabled; duplicate names/classes, missing layouts, nonconstructible or
  incompatible classes, framed Text plans, unknown names and mismatched
  selected definitions reject. No global class lookup or fallback is attempted.
  Existing native formats are untouched.
- `tests/binary_object_values.cpp` exercises a neutral exact settings body,
  two polymorphic variants, independently expected mandatory-NUL alias bytes,
  null, a sentinel, semantic edits, immutable builder snapshots, nonseekable
  boundaries, every truncated prefix, invalid tags and terminators, limits,
  duplicate/incompatible alternatives, private owner replacement and late
  failure cleanup. It exercises inherited exclusive profiles and late staged
  context rollback under permissive policy. A nested native staging collection
  uses count-dependent slots with nulls and depth/count limits. The consumer
  example is in `docs/record-layouts.md`.

## Qualification

The first test compilation failed because the new header was absent. Strict
Clang 17 no-zlib Debug: seven selected CTest suites passed (new binary object,
ordered object, binary inline bodies, reflected record, contextual record,
stream record and mixed strings). Strict GCC 14.2 and Clang ASan/UBSan with
leak detection: the new suite passed on the final source. Separate strict
Clang zlib-linked DEFLATE test passed. All 65 frozen fixture hashes matched;
staged naming/style-sync and whitespace checks passed. The new header has a
standalone compilation probe in the CMake test target. Separate consumer main
`b300c83c4f6664f7c0e0726ff602379129d76ec2`:
`src/legacy_record_formats.cpp` passed strict syntax-only compilation with
this repository's headers and ILCPL include directory. It has not adopted
this codec or demonstrated authentic asset acceptance.

Pinned clang-format and Doxygen are not installed here; their checks and
reference regeneration are unqualified. The complete external CI matrix,
application acceptance and 45-second serial test-runtime budget are not
qualified. No tests, warnings, fixture checksums or release obligations were
relaxed.

## Remaining work

The staging owner is `std::unique_ptr<CObject>`, not an eligible ownership-
bearing reflected parent field. The existing property guard is unchanged.
Continue typed owning reflected bindings with explicit alias/cycle policy,
resource retention, exact replacement and late-failure/context rollback.
R12 still needs independent class-reference and graph-reference codecs and
acceptance, whole-operation object-count/allocation accounting, and recursive
contextual owning fields. One configured alias per exact class is supported;
multiple accepted input aliases, portable descriptions, mapped/synthetic
fields and authentic integration remain open. Unknown unframed bodies must
not be skipped. Continue R13/R16 with R06 schema evidence, and R05/R07
independent staged metadata and bounded cursors when ownership design blocks
progress; retain the full R01–R19 roadmap and all original release gates.
