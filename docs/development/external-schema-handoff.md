# External structural schema checkpoint — December 10, 2026

## Baseline and implementation

Continue from `2e2be33518fadb51c137f5ec9c0afd767ef5cd14` (ordered line binding).
The supplied previous complete bundle was verified to name that main revision.
All owner commits, including `f91ea0f2` formatting/reference generation, are
preserved. Do not replay earlier patches. No fresh external CI results have
been received for the owner's baseline or the new changes.

Implementation commit `62a0e52b3ed7f542a3d1c62a3a791a8ce05dac2a` adds
`include/lo6rs/serialization/external_record_schema.hpp`. An application-selected
scoped opaque selector is resolved once through a trusted provider supplying
actual schema description bytes and a reflected layout. Evidence, if required,
is checked with the existing digest interface. The provider supplies the
schema-to-layout association and is responsible for its own bounded I/O and
approved schema compilation; a digest alone supplies neither a schema nor
an authorization. The returned prepared plan snapshots the layout structure.
`CReflectedRecordLayout::requireEffectiveDefinition` factors the existing
contextual preflight into one reusable check, repeated during normal record
execution. Selected shims remain exclusive, including in permissive mode.
Default encodings are unchanged. See the record layout guide and consumer
worklist for usage, error cases and precise boundaries.

## Verification

Strict CMake Debug (`-O0 -g0`, `LO6RS_WARNINGS_AS_ERRORS=ON`), optional script,
UI and PhysicsFS SDKs off. Clang 17.0.0 and GCC 14.2.0.

- Clang: 8/8 selected tests (stream record, ordered line grammar, ordered
  line record, reflected record, contextual record, external record schema,
  reflected arrays, scene acceptance). The new test/header probe and affected
  targets were built; scene executable rebuilt. Unchanged stream/lexical
  targets were reused from the previous build directory.
- GCC: 2/2 selected tests (contextual record, external record schema), both
  built on the implementation revision. Independent header probe compiled.
- All 65 recorded fixture checksums passed, including all ALife geometry,
  legacy ALife and legacy geometry manifests. This is not a fresh ALife
  application reconstruction test.
- Public type naming audit, shared style configuration check, Git whitespace
  check passed. No compiler warning or assertion requirements were relaxed.
- New-capability TDD: test compilation initially rejected the missing API;
  subsequent test includes needed the explicit numeric codec header. This was
  not a preexisting behavioral defect demonstrated by a failing runtime test.
  One broader build and the initial GCC build were interrupted by tool timeouts
  and resumed to completion; the included logs retain these attempts.

Pinned clang-format/Doxygen unavailable locally. No full candidate CI,
MSVC/AppleClang, sanitizer, optional SDK, installed-consumer or authentic
ZaxReadTest acceptance result is claimed. Nothing pushed to GitHub.

## Continue the roadmap

Follow `consumer-format-feedback.md`, `../roadmap.md`, `../release-plan.md`
and `supplementary-metadata.md`. Prioritize new CI failures when available.
The external provider is an initial standalone selection mechanism, not a
portable schema compiler or automatically integrated document dispatch. Next
extend bounded nested ordered-field scopes and cardinality, including explicit
nullable/polymorphic selection without guessing unknown unframed boundaries.
Continue managed/synthetic contextual mapping transactions, retained original
representation and regeneration, portable schema compilation and authentic
consumer qualification. Then resume supplementary document metadata integration
and the remaining release gates. No change to agreed release scope or test
strictness is implied. Do not put historical game knowledge into public LO6RS.
