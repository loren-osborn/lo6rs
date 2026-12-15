# Exception migration sprint 09 — December 14, 2026

Baseline: `c16afa719e2650c038cc1f0410c588e2d7ac8d72`, independently
cloned from the complete sprint 08 bundle, verified with `git bundle verify`,
`git fsck --full`, exact HEAD and sprint 07 ancestry. No remote push. This
increment targets the native Text and erased collection-framing interface.

## Implementation checkpoints

| Commit | Scope |
| --- | --- |
| `b9feb249` | Native Text and legacy counted Text result collection grammar, shared native sequence cursor and collection codec dispatch, golden bytes and failure tests. |
| `9ba6374c` | Complete erased collection-framing result table and dispatch; existing reflected framing callers use the native results through transitional adapters; custom legacy grammars remain intact. |

Two implementation commits, nine distinct files, +426/-89 lines before
this documentation checkpoint. No new test executables or full CI jobs.

## Behavior and migration boundaries

- `CNativeTextSequence<Counted>` is the default collection policy shared by
  native results and the existing Text format facades. Both default count-free
  Text and counted LegacyText retain their serialized representation; configured
  physical collection policies take precedence. Indentation and collection
  state update after successful writes. A failure can leave a consumed input
  or written output prefix; there is no external stream rollback guarantee.
- `CCodec` result-native array, non-bool vector and optional dispatch now
  supports all four built-ins with result-native element codecs. This includes
  nested containers, staged decoding and the existing PMR allocation policy.
  Custom or legacy-only element codecs and `vector<bool>` remain outside the
  result-native contract.
- `CFormat::m_pResultSequence` is an optional borrowed table of five required
  result callbacks: opening reader, writer opening, item start/end and writer
  closing. The reader carries its result cursor. `format<F>()` installs it only
  for the exact built-in formats. Explicit configured collection access wins
  even on a legacy-only descriptor. Result calls without either capability
  reject before invoking a legacy callback. The table's callbacks must all
  be valid and outlive the descriptor. Applications changing the grammar by
  manually copying a descriptor must also replace or clear its table.
- Existing erased throwing wrappers select this table or configured access
  when available; custom contextual-count and item-prefix callbacks still use
  the old path. This intentionally does not claim that custom legacy cursors
  are exception-independent, nor that reflection has been fully migrated.
  The underlying `CType` virtual validation, construction, read/write,
  assignment and restoration operations and their callers remain legacy.
  The noncollection erased field/tree/graph/generic hooks also remain legacy.
- New framing and cursor paths share active diagnostic context. Legacy
  wrappers still convert a terminal result to an old exception and must be
  removed when their callers migrate. No new public throwing API was added.

## Reflected CError bootstrap: concrete evidence

The experiment used a separate, nonproduction `error.hpp` overlay: change the
base to `CObject`, add an independent string for the message/`what()`, declare
`classInfo()`, and implement that method as an aborting test stub (a successful
run must never query it). The tiny client calls `tryReadBinaryScalar<int>` on
empty input and verifies a returned failure. With strict Clang 17 C++20,
`-fno-exceptions -fno-rtti`:

| Probe | Current production | Direct-inheritance experiment |
| --- | --- | --- |
| Failure creation without allocator provider | Links/runs | Link fails: `memory::allocate` and `memory::deallocate` |
| Failure creation with explicit default test provider | Existing supported contract | Links/runs before metadata query |
| Independent scalar header asserts incomplete `CObject` | Compiles | Compile fails on `!Complete<CObject>` |

These are separate constraints. The direct declaration cycle is already gone;
this experiment proves the remaining provider and completeness conflicts are
real, not just speculative metadata initialization issues. `CObject` inherits
`CAllocated` and owns provider-dependent opaque/dynamic state. A class must
have a complete direct base at definition. Therefore direct inheritance cannot
simultaneously preserve the exact incomplete-CObject assertion. Changing only
`CError` allocation would not remove all of the base's provider references.
The existing contract and probes in `cmake/lo6rs-provider-contracts.cmake`
remain unchanged. The independent provider-free CMake result-read suites were
also tested in production. No weak provider, multiple inheritance, conditional
layout or unqualified metadata stub was introduced into the repository.

The owner-approved destination remains reflected `CError : CObject` and
separate composed `CException`. This checkpoint did not implement it. A
specific explicit boundary decision is required: preserve narrow provider-free
readers using a genuinely independent diagnostic transport with a deliberate
reflection boundary (must still satisfy the approved error model), or revise
the incompatible completeness/provider-free guarantees with explicit owner
approval and a justified replacement contract. Neither is authorized here as
a silent change. The next experiment must validate genuine class metadata and
serializable error identity/causes; the stub proves only early construction.
Reproduction sources, overlay and logs are in the delivery verification ZIP.

## Qualification

- At each implementation checkpoint, six strict GCC 14.2 and Clang 17 C++20
  invocations of `tests/asset_context_results.cpp` with `tests/memory/default.cpp`
  passed: enabled optional API (`-DLO6RS_ENABLE_EXCEPTIONS=1`), passive
  (`-fno-rtti`), and actual `-fno-exceptions -fno-rtti`. All use
  `-O0 -Wall -Wextra -Wpedantic -Werror`. Total 12/12 final invocations, not
  12 distinct suites. Intermediate failed attempts were corrected before
  committing and are retained in the logs.
- Strict Clang Release CMake integration: contextual_sequence and
  stream_profiles both passed after each implementation (2/2 each). The final
  extra run passed formats, structural_lists, result_read (enabled and actual
  disabled) (4/4). Six distinct CTest entries, with two repeated checkpoint
  runs. The result-read targets also build their existing independent-header
  probes. The targeted suites do not qualify the whole matrix.
- Clang AddressSanitizer/UndefinedBehaviorSanitizer passed on the narrow final
  suite (`-O1 -g -fno-exceptions -fno-rtti`). Full umbrella Clang strict
  RTTI-disabled syntax probe passed. Full umbrella compiler-exceptions-disabled
  probe remains failing, first at legacy Text field operations in
  `formats/legacy_text.hpp`; it is not yet an exception-independent library.
- Standalone descriptor, sequence and text_sequence headers were independently
  checked in both GCC and Clang with compiler exceptions/RTTI disabled, an
  unavailable format config, and the incomplete-CObject assertion (six probes).
- Tests cover golden/native vs erased bytes, truncation, limits, nesting,
  cardinality, PMR, configured overrides, missing capability without I/O,
  preservation of marker boundaries and custom contextual callback regression.
  A test using a marked `+` separator with Text was corrected to use the
  compatible compact Text grammar; this is not a new scalar grammar guarantee.
- No full external CI, pinned clang-format/Doxygen, Apple/MSVC, optional SDK,
  private ZaxReadTest or complete exception-disabled core qualification. No new
  CI logs or measured full CI speedup. Existing no-known-red policy applies
  to qualified behavior; the already-known umbrella no-exceptions migration
  blocker remains explicitly recorded. `git diff --check` passed.

## Next actionable priorities

1. Move beyond collection framing: migrate remaining legacy Text field/header
   operations, the complete erased format field/generic/graph/tree hooks, and
   the reflected collection element operations. Migrate complete virtual CType
   contracts and their consumers, then delete legacy adapters. Do not count
   additional isolated wrappers as completed call chains.
2. Resolve the explicit CError bootstrap contract conflict above. Implement
   actual reflected identity and provider-safe lifecycle without registration
   needing to succeed before an error can be constructed. Keep the agreed
   single CObject inheritance and separate optional exception carrier.
3. Qualify each implementation with strict diagnostics, the relevant existing
   tests, and the full feature-disabled umbrella probe. Request fresh CI logs
   after the owner pushes, preserve CI/test runtime targets and investigate
   measured bottlenecks. No change to the existing coverage or acceptance gates.

The root/child compatibility mapper and named block dispatch remain agreed
roadmap requirements. No requirements or prior owner decisions are removed.
See the [continuation handoff](../development/exception-migration-continuation.md).
