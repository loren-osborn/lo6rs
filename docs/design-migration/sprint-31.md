# Exception migration sprint 31

Baseline `329dc825d0a50cdc7a6fed64a89d307b0a73a7b9` (complete sprint 30
bundle), independently cloned, checked with Git, and verified as a descendant
of sprint 29 `d83226a15335b3092c7ec5a4c7d3ce43a1c44dd7`. No remote operations.
Three implementation commits (13 files, +460/-86 lines):

- `032446df`: migrate the existing configured graph envelope read virtual
  contract to `readImpl`, `finishBodyImpl`, `finishImpl`, receiving the active
  debug context. Ordinary table components share native positional grammar;
  the framed Binary/Wire component validates its index and payload framing
  contracts before construction, acquires class references and envelope
  identities with result codecs, and enforces aggregate staging limits. The
  native read branch is selected by the actual graph reader, and applies the
  same record preflight before factory dispatch. Envelope identities retain
  their raw physical representation rather than using ordinary property
  reference codecs. Legacy custom grammar and identity overrides retain
  capable-build fallback. Component writing is still legacy (guarded by
  compiler exception capability); no disabled graph write qualification.
- `2d4a6f40`: native `preparePopulationImpl` carries one diagnostic context
  through acquisition, extension boundary, identity indexing, class
  authorization, known factory construction, parameter boundary checks,
  property snapshot capture and binding. A candidate's snapshots are staged
  and capacity is reserved geometrically before checked identity binding and
  entry into the unpublished population. No serialized body runs before this
  preflight. Native property capture is used for migrated descriptors;
  legacy custom snapshot paths remain explicit. Historical factory and
  property-storage exception categories are preserved at the legacy public
  boundary. Malformed inline graph tests assert the outer and acquisition
  context and the absence of loader/factory side effects.
- `ba7dba4a`: rollback restores native property snapshots with
  `restoreImpl` and an active rollback context in return-error mode.
  Independent restoration continues after a result failure or a legacy
  setter exception. The first native failure is retained rather than flattened
  into a string; at the current legacy boundary the new rollback error owns
  that diagnostic as its cause and nests the original reconstruction
  exception. A legacy setter failure is still supported. Regression tests
  exercise success, legacy failure, result failure and simultaneous failure
  across two owning cyclic nodes, checking restoration attempts, diagnostic
  identity/category/context, original nested error, and node destruction.
  This does not make the whole graph transaction result-native: reflected
  body mutation and the outer catch remain legacy.

## Foundational linkage and scope

The request to continue did not explicitly approve the proposed mandatory
linked foundation/memory-provider dependency for narrow result users. Q11.06
remains open, and the sprint 30 static allocation change and diagnostic hooks
remain unchanged. No new foundation implementation, fallible identity, or
termination substitute was introduced. The outstanding metadata allocation,
startup and virtual capability boundary is still the first critical blocker.
The present sprint advances the actual graph reconstruction path, rather than
settling that architecture through an unrelated change or another speculative
scratch experiment.

The full compiler-disabled core still fails at `reflection/type.hpp:30`.
The read graph API, legacy custom format hooks, runtime unknown placeholder
construction/relationship traversal, reflected body reconstruction,
configured document setup and final graph publication are not fully migrated.
The graph envelope write path remains legacy. A result-bearing preparatory
chain is not a complete result-only graph transaction. Continue separating
fundamental ABI from variable metadata within the existing linkage contract,
or obtain explicit approval for the linked foundation, and migrate remaining
virtual contracts and their consumers. No roadmap/acceptance scope removed.

## Qualification

Linux Clang 17 and GCC 14. Exact invocations and output in delivery
verification archive. Strict direct builds use `-std=c++20 -O0 -g0 -Wall
-Wextra -Wpedantic -Werror -Iinclude -Iembedded/ilcpl/include`; full reflection
regressions use the appropriate configured-format inventory, memory provider
and empty metadata schema provider. No full CI claim.

- `tests/graph_record_results.cpp` and `tests/graph_plan_results.cpp` passed
  on both compilers in enabled (`-DLO6RS_ENABLE_EXCEPTIONS=1`), passive
  (`-fno-rtti`) and actual disabled (`-fno-exceptions -fno-rtti`) modes:
  12 executable runs. Record coverage includes Binary/Wire framed raw
  sequential and address identities, arbitrary body bytes, every truncated
  prefix of the tested records, invalid count/name/identity, exact and
  exceeded staging limits, factory contract rejection, legacy identity
  override rejection, table component and suffix behavior.
- Clang enabled stream profiles, compiled operation and context contract
  regressions passed. Configured stream-profile tests exercise actual
  Binary/Wire framed graph round trips and truncation.
- Clang enabled graph preflight, sectioned graph (multi-TU configured
  dictionary/envelope/parameterized tests) and reconstruction factory
  contracts passed. A geometric reserve improvement followed the first
  population test invocation; the final graph preflight rebuild passed.
- Clang enabled graph rollback with the repository's Merge Text inventory
  passed all four restoration cases. The initial direct invocation omitted
  the required configuration and failed with `format not configured`;
  corrected invocation passed. This was a test setup error, not hidden.
- CMake named presets `ninja-clang-debug-err_as_val_only-nortti` and
  `ninja-gcc-debug-noexcept-nortti`: configure, build target
  `lo6rs_graph_record_result_disabled_tests --parallel 1`, run exact CTest
  selection; 1/1 passed each. These are distinct managed build trees.
- Clang actual-disabled graph record acquisition passed ASan and UBSan.
  Full Clang umbrella syntax passes with RTTI disabled and compiler
  exceptions available, fails at the existing `reflection/type.hpp:30`
  legacy throw with actual exceptions/RTTI disabled. Gate not weakened.

Not qualified: full CTest, independent source/installed consumers across the
matrix, native MSVC/Apple, Release, pinned clang-format/Doxygen, optional SDKs,
ALife, ZaxReadTest. No new full green or comparable build performance result;
last owner-confirmed full green remains `c00835f1`. Request CI logs when owner
pushes. No changes to ILCPL, private research or release scope.
