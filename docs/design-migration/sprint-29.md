# Exception migration sprint 29

Baseline: `8be3f33f213906f8b19eaa7f8dfa71e0f0cf8279` (Sprint 28 with the
`err_as_val_only` preset rename). No remote operations or compiler-mode
changes. Four implementation commits:

- `d4939353`: recovered property populations retain `CClassReference` instead
  of separate raw native class and context-owner fields. `hasBinding()` tests
  presence without resolving the accessor in a narrow metadata consumer.
- `a2fe9f70`: strict/permissive read policy checks and explicit recovery-base
  validation report native diagnostics, preserve caller options, and reject
  invalid factory registrations before invoking a factory.
- `d5e4eec9`: graph planning, independent identity-context validation,
  specialized Text/Binary body selection, embedded Text class names and
  optional extension boundaries use shared checked implementations. Native
  planning recognizes result-only inline descriptors regardless of compiler
  capability; the legacy adapter retains the old writer capability selection.
- `1523269f`: native Text inline graph scanning and record validation form one
  checked acquisition operation. Existing graph reader uses that operation for
  result-native inline codecs; legacy custom envelopes and positional tables
  retain their existing implementation. No partial record vector is returned;
  input consumption is not rolled back.

21 implementation/test/build files, +653/-188 lines before documentation.
No serialized layout changes intended. The public reflected graph/tree reader
and writer still have legacy error adapters; this is not complete graph
reconstruction. Format-defined identity allocation, stream components and
custom callback contracts still require their existing legacy capabilities.

## Foundational metadata linkage experiment

A concrete, non-production experiment is retained in
[experiments/metadata-foundation](experiments/metadata-foundation/README.md).
It removes three diagnostic accessor hooks from a scratch copy, while
preserving incomplete `CClassInfo` in a narrow consumer. Clang with RTTI off
successfully linked/ran the two consumer/foundation TUs with the existing
memory provider but without the application metadata-schema provider. Real
class identity, parent, publication, recursive cause type and a 19-entry
registry were checked. Removing either foundation or allocator causes linker
failure. This demonstrates the viability of a linked implementation for
these three classes, but does NOT meet the current standalone linkage contract.
Descriptor template hooks, allocation separation and compiler-disabled
foundation compilation are not solved. The experiment was not applied to
production headers. Obtain an explicit owner decision before changing the
public header-only/provider-free linkage requirement. Do not replace fallible
metadata access with termination or nullable accessors.

## Qualification

Direct strict Clang 17 tests: recovered property populations (RTTI enabled,
configured Merge Text), document factory results (RTTI off, native propagation
on), graph/context contract (RTTI enabled), graph envelope preflight (RTTI
enabled, custom configured grammar). All passed. New narrow read policy, graph
plan and record acquisition suites pass both with native propagation enabled
and with compiler exceptions and RTTI disabled. Initial test compile failures
from immutable temporary access/shared service ownership were corrected before
commit; broader unknown-definition and context test code uses dynamic_cast,
so the RTTI-disabled test invocations failed and RTTI-enabled retries passed.
The first unknown-definitions direct retry also had an incorrect source path;
corrected invocation passed. Logs preserve failed attempts.

Selected CTest targets run through renamed Sprint 28 presets: Clang
`ninja-clang-debug-err_as_val_only-nortti`, 8/8; GCC
`ninja-gcc-debug-noexcept-nortti`, 4/4. Metadata, read policy, graph plan and
graph record tests all pass in the actual disabled mode on both compilers.
Baseline and final Clang umbrella syntax probes agree: `-fno-rtti` passes;
`-fno-exceptions` and both disabled fail at `reflection/type.hpp:30` followed
by further legacy throws. No complete disabled-core qualification, full CTest,
external CI, sanitizers, Release, formatting/Doxygen, native Windows/macOS,
optional integrations or private acceptance consumer qualification this sprint.

## Next work

Decide and implement the foundational linkage/allocation contract rather than
repeat superficial hook adjustments. Continue through complete consuming
chains: positional table and component graph acquisition, reflection and
resource capabilities, class resolution, staging/restoration/rollback,
configured document boundaries, editing and scripting. Retire legacy adapters
only when their consumers migrate; enforce real compiler-disabled presets once
the core is ready. Preserve the existing owner decisions and no-known-red
commit discipline. No release gate is waived.
