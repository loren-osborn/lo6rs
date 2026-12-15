# Exception migration sprint 11 — December 14, 2026

Baseline: sprint 10 `d8c1821499d5c6bca66e099b7774be06adc2adaf`.
Owner priority: complete the reflected error inheritance before resuming the
remaining property/format migration; investigate first-query construction
with early descriptor publication. No remote push.

## Implementation checkpoints

| Commit | Scope |
| --- | --- |
| `23bff636` | Separate CError from std::runtime_error; migrate legacy throw/catch sites to a composed transitional CLegacyException and preserve diagnostic identity in result-to-legacy bridges. |
| `f86a5daa` | Direct CError : CObject, reflected captured context and invalid Boolean subtype; provider-free early failure construction; lazy recursive class descriptors; revised independent-header boundary and tests. |

The first change is broad but mechanically constrained to diagnostic exception
assumptions (257 files, +1740/-1666). The second changes 21 code/test/build
files (+468/-68). The new focused test executable isolates diagnostic
bootstrap before class registration. There are no new full CI jobs. Live
usage examples and migration guidance are updated separately.

## Implementation and explicit boundary choices

- CError directly inherits CObject, not an exception class. The optional
  CException and CSpecificException remain separate. Transitional
  CLegacyException owns shared const diagnostic and context, still catches
  as std::runtime_error; it is not the final optional interface. Legacy
  integer/index catch-to-result conversions still copy a base diagnostic.
  One residual direct throw in generic editing was found and corrected in
  the inheritance checkpoint, with a targeted regression test.
- CErrorContext is reflected; live CErrorFrame remains a lightweight
  non-reflected stack value. Context members replace m_frame, with frame()
  returning a snapshot value. CError and CInvalidBooleanError have native
  identity without querying metadata. The reflected properties carry the
  message, code, context, cause, stored byte and frame fields; managed
  context/cause links reject cycles. Reconstructible errors have defaults
  and reflection-populatable state, not intrinsic freezing.
- Full metadata requires explicit single-threaded installation via
  enable_error_reflection() (lazy), or initialize_error_reflection() (all
  built-ins registered before reconstruction). This follows the existing
  descriptor self-reflection pattern. Early construction/inspection does
  not require either. A premature metadata query is a logic error with
  compiler exceptions, termination otherwise. The first query builds the
  parent first, publishes the candidate address, configures properties,
  registers, and marks the guard complete. Real self-referential property
  class queries exercise the same provisional address. A recursive mutex
  and existing failure guard protect initialization. No automatic eager
  registration, no aborting metadata stub, no alternate class layout.
- Ordinary diagnostic new/delete deliberately use the standard heap, as
  before. Explicit provider-backed allocation utilities still use the
  provider. CAllocated now binds its actual matching deallocator at its
  provider-backed class allocation site, so an emitted abstract deleting
  destructor alone does not require strong provider symbols. Ordinary
  provider-backed class allocation still requires both symbols, without
  fallback. Retained generic payload copy/destruction is virtual; empty
  CObject construction and destruction do not instantiate provider-dependent
  payload lifetime. Its copy and move operations remain available.
- Exact incomplete-CObject probes for result-bearing headers are logically
  incompatible with complete CError inheritance. They now check complete
  lightweight CObject/CError and incomplete CClassInfo; poisoned format
  config and provider-free executable links remain. Declaration-only binary
  policies, editor backend and object_base (incomplete diagnostic) retain
  their previous narrow boundaries. This is an explicit necessary contract
  revision, not permission to import full reflection or require providers
  from narrow result headers.

## Qualification

Commands and outputs are included in the verification archive. All stated
passes are local, targeted qualification, not full external CI.

- Carrier checkpoint: GCC 14 and Clang 17, strict C++20 `-O0 -Wall -Wextra
  -Wpedantic -Werror`, both result_read and asset_context_results, enabled,
  passive (RTTI off) and actual compiler exceptions/RTTI off: 12/12. Clang
  Release CMake selected nine suites, including graph rollback and result
  misuse subprocess tests: 23/23 CTest invocations. RTTI-off umbrella
  syntax passes.
- Inheritance checkpoint: result_read provider-free executable under the
  same two compilers and three modes: 6/6. Additional final narrow GCC and
  Clang actual disabled reruns pass. Four strict full diagnostic reflection
  invocations (GCC/Clang, enabled and passive, both RTTI off) pass; final
  Clang test includes premature metadata-query rejection and later success.
  Default Text/Binary/Wire tree and graph round trips pass. A configured
  four-format test additionally exercises LegacyText graph round trips;
  LegacyText does not advertise self-describing tree headers. The initial
  optional configuration test assumed all formats had tree headers and
  failed; corrected test respects that existing capability and passes.
- Clang Release selected provider/result/metadata/reflection tests: 30/30,
  including expected missing/duplicate allocator link failures, default and
  custom providers, and aligned/array allocator mode checks. Separate memory
  contract suite: 17/17. Follow-up selected graph rollback, memory and
  metadata tests: 21/21 (overlapping invocations, not distinct suites).
  Final direct legacy opaque-edit failure regression passes.
- 48 generated independent-header syntax probes pass with strict Clang
  flags, including result disabled-mode probes and unchanged pure-header
  boundaries. Clang ASan/UBSan provider-free disabled result suite passes.
- Full umbrella Clang `-fno-rtti` strict syntax passes. Full umbrella
  `-fno-exceptions -fno-rtti` still fails first in remaining LegacyText
  adapters (`legacy_result_value` unavailable in disabled mode), as expected
  from outstanding consumer migration. Full metadata construction/serialization
  is not yet qualified under actual compiler-exceptions-disabled builds.
- No full Apple/MSVC, SDK, pinned formatter/Doxygen, full CI, LTO or private
  ZaxReadTest qualification. No measured CI speedup. Added atomic load and
  indirect call on class deletion, virtual opaque-payload lifetime and larger
  diagnostics/captured frames have unmeasured size/performance consequences.
  The standard diagnostic heap is deliberate, not a fallback provider.

## Next priorities

The direct-inheritance and early-construction bootstrap blocker is resolved
in tested configurations. Resume complete virtual CType/CProperty and erased
format/object-transaction call chains, including deleting transitional
CLegacyException adapters as their callers migrate. Retain provider and
header independence tests, diagnostic tree/graph round trips and RTTI-free
checks. Establish full compiler-exception-disabled compilation progressively,
then complete external qualification. All R01–R25 and private acceptance
requirements remain in force.
