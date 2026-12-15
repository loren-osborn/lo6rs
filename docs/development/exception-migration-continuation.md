# Continuation prompt — LO6RS exception migration after sprint 36

I am Loren Osborn, owner of LO6RS (C++20) and its independent embedded ILCPL
library. Continue actual development, not just planning. My objective is to
stabilize LO6RS and its private ZaxReadTest acceptance consumer and move on to
other projects. Avoid reopening settled design questions or spending multiple
sprints on unrelated small primitive APIs.

## Starting point and source of truth

Use the attached `lo6rs-exception-sprint-36-main.gitbundle` (or a newer
owner-supplied descendant if I provide one). Independently clone/verify the
bundle, determine actual main HEAD with Git, and check the expected HEAD supplied in the delivery prompt and ancestry from sprint 35
`2b64c284fea07cc6f174f713cab0890a1cb38685`, sprint 34
`e7b11a0cc311f125612c7fa40db678f7bb960f61`, sprint 33
`d343b9747bd0ebda8de68c29c5c963f1085d4ea2`, sprint 32
`9baece4770709fc96bbbc682fef07a2ca715eefd`, sprint 31
`7bac758dffd7e4f51e72c903d4468ee823d17b65`, sprint 30
`329dc825d0a50cdc7a6fed64a89d307b0a73a7b9`, sprint 29
`d83226a15335b3092c7ec5a4c7d3ce43a1c44dd7` and renamed sprint 28
`8be3f33f213906f8b19eaa7f8dfa71e0f0cf8279`. The sprint 36 report identifies
the implementation commits and qualification. Do not reset to GitHub, replay earlier commits, use a stale
bundle, or push remotely. No newer external green result is implied by a
local checkpoint.

Read these committed documents first:

- `docs/development/current-goals-and-roadmap.md` and `docs/roadmap.md`.
- `docs/design-migration/decisions.md`, `questions.md`, `README.md` and
  `sprint-36.md` (earlier sprint reports remain authoritative history).
- `docs/development/exception-migration-blockers.md` (source-based inventory).
- `docs/error-handling.md`, `docs/pre-alpha-migration.md`, and
  `docs/development/portability-restoration.md`.
- `docs/development/build-efficiency.md` and the original
  `docs/development/continuation-prompt.md` for the historical CI and consumer
  requirements. Latest owner direction supersedes older sequencing.

Keep the full R01–R25 roadmap, original reflection/serialization/editor/script
and ALife acceptance requirements, and private ZaxReadTest byte-faithful format
reconstruction requirements. ILCPL must remain independently usable; do not
introduce a LO6RS dependency into it. Keep game-specific data and internal
consumer research out of the public repository.

## Shared development build conventions (Sprint 28)

Read `docs/build.md` and `docs/ide-setup.md`. CMake 3.20/schema-2 presets
are authoritative. Separate managed build trees by configure preset; never
replace caches to switch modes. Compiler exceptions, optional LO6RS propagation
and RTTI are independently expressed by `LO6RS_COMPILER_EXCEPTIONS`,
`LO6RS_NATIVE_EXCEPTION_PROPAGATION` and `LO6RS_COMPILER_RTTI`. Use a named
CMakeUserPresets.json preset or explicit `-B` for custom toolchains/options.
Examples (Linux; use equivalent AppleClang, MSVC or clang-cl presets on
macOS/Windows; native platform qualification still outstanding):

```sh
cmake --list-presets
cmake --preset ninja-clang-debug-err_as_val_only-nortti
cmake --build --preset ninja-clang-debug-err_as_val_only-nortti --target lo6rs_development_core_probe --parallel 1
ctest --preset ninja-clang-debug-err_as_val_only-nortti --output-on-failure
cmake --preset ninja-gcc-debug-noexcept-nortti
cmake --build --preset ninja-gcc-debug-noexcept-nortti --target lo6rs_development_core_probe --parallel 1
cmake --preset ninja-clang-debug-exceptions-rtti
make test PRESET=ninja-clang-debug-exceptions-rtti
```

The full disabled probe is still expected to fail. Build selected existing
result test targets before running their CTest selection; avoid excessive
parallelism (source/installed consumers were killed during compilation).
For example, `lo6rs_graph_identity_result_tests` and
`lo6rs_graph_identity_result_disabled_tests` compile in distinct actual modes.
Do not weaken the gate to get a pass. When the complete core and all
operational tests migrate, enable continuously enforced real disabled builds
in existing CI lanes, maintaining a native exception/RTTI wrapper lane.
IDE-native CMake and generated VS/Xcode projects use the same presets; the
optional deprecated supplementary generators are not dependencies. Keep
compilation databases in their own trees. Public library consumers must not
inherit standalone development flags. No independent IDE project files.

## Immediate engineering priorities

**Owner correction (sprint 23), superseding older bootstrap decisions:** native
static class access is `GetStaticClassInfo()`; virtual object identity is
`GetClassInfo()`. All normal class metadata must be established during static
initialization. `CNormalClassInfo` receives its accessor's pointer-to-pointer
first and publishes `this` before resolving and storing its direct parent
pointer. Other persistent normal-class references retain accessors. Ordinary
class identity retrieval must not fail. The constructor/publication and registry
corrections are implemented in part, but the special descriptor/error hooks and
narrow-header linkage/provider boundary remain unresolved. Finish this correction
and the persistent pointer audit before further capability migration; do not
introduce a fallible class-identity API or replace missing metadata with
termination. See [sprint 23](../design-migration/sprint-23.md) and the
[sprint 24 checkpoint](../design-migration/sprint-24.md). The latter converts
editor/layout/profile bindings and concrete descriptor construction, plus graph
preflight; it does not remove the bootstrap hooks. Prioritize the actual
metadata construction/linkage boundary, then convert complete consuming chains.
[Sprint 25](../design-migration/sprint-25.md) adds startup registration in opt-in
headers, accessor-backed serialization caches and declaration policies, and
result-native canonical fingerprints and configured Binary string sections.
It retains the special hooks and does not qualify complete normal-class startup.
Prioritize separating the narrow object ABI from provider-backed metadata
construction; do not mistake opt-in startup registration for hook removal.
[Sprint 26](../design-migration/sprint-26.md) migrates stored dictionary codecs,
Wire negotiation, value plans/sessions and embedded class records. It does
not resolve the metadata hooks. Concentrate next on the actual linkage and
provider boundary; do not merely add another independent result API.
[Sprint 27](../design-migration/sprint-27.md) separates publication of fundamental
metadata from application vocabulary lookup; a focused executable links the
memory provider only and inspects built-in metadata. This removes one real
bootstrap dependency, not the remaining memory-provider or virtual-method
linkage dependency. Runtime slot lookup, default factory validation and
shared document factory validation now use native results. Prioritize a
concrete metadata linkage/allocation restructuring; narrow headers must still
remain independent. If a linked implementation is needed, identify the
standalone-linkage source-contract change explicitly for owner approval.
Neither nullable identity hooks nor termination are acceptable as the final
architecture. The outer tree and graph readers still adapt factory results.
[Sprint 28](../design-migration/sprint-28.md) adds the separate build isolation
commit plus checked graph identity allocation/resolution, unknown placeholder
factory/base validation, shared property capture/restore, and accessor-backed
retained unknown-base identity. The full disabled compiler gate is unchanged.
Three result-chain commits and one architecture-related implementation commit
are qualified by focused tests; do not treat them as complete graph migration.
Resume the actual foundational metadata allocation/linkage correction first,
then complete consuming transaction chains and retire legacy adapters. Do not
spend another series of sprints adding only peripheral convenience APIs.

[Sprint 29](../design-migration/sprint-29.md) advances accessor-backed recovered
population metadata, strict/permissive policy checks, graph plan and body
preflight, and native inline record acquisition. Three new narrow suites
qualify both compiler modes. The reproducible diagnostic foundation experiment
removes three hooks in a scratch copy and proves narrow-header linkage with a
separate foundation and allocator, but fails without either. This is NOT an
approved production linkage change or a disabled-mode foundation. Resolve the
competing standalone linkage requirement explicitly before adopting it. The
full disabled gate remains red; positional/custom/component graph acquisition,
body reconstruction and final publication remain transitional.


[Sprint 30](../design-migration/sprint-30.md) removes separate allocation of
fixed fundamental and concrete metaclass class-info objects, but not dynamic
metadata/registry allocation or the diagnostic and descriptor hooks. Native
graph class resolution and authorization, configured Binary class-reference
reads, and positional table header and suffix acquisition now share result
paths. Both compilers qualify raw physical record acquisition in all three
modes; full reflection remains disabled-mode red at `reflection/type.hpp:30`.
Do not claim complete graph or document reconstruction. The Q11.06 source/link
contract requires owner approval: may narrow diagnostic consumers link a small
foundation and memory provider, while retaining incomplete `CClassInfo` and
no application schema provider? If not, continue separating fundamental ABI
from provider-backed variable metadata within the current header-only contract.
Do not adopt the scratch linked foundation without approval. Next consuming
work: reflected bodies and publication/rollback, custom/component envelopes,
resource and capability contracts, configured sections and tree transactions.

[Sprint 31](../design-migration/sprint-31.md) migrates configured component
read acquisition (ordinary tables and framed Binary/Wire records), preflight,
known population creation, property snapshots and identity binding through a
shared diagnostic context. Rollback now restores migrated snapshots through
results, continues independent cleanup, and preserves its first failure as a
causal diagnostic while retaining the original nested legacy exception. The
legacy graph entry point still adapts results;
legacy custom formats, unknown placeholders, relationship services, reflected
body and final publication are not completely migrated. Component write
contracts are still transitional. The full disabled umbrella fails at
`reflection/type.hpp:30`; narrow result suites are not full reflection.
The owner asked to continue, not to change the source/linkage contract. Q11.06
remains open; no mandatory foundation library/provider dependency introduced.
Prioritize the actual metadata/virtual contract blocker (without changing the
approved linkage contract) and complete graph body acquisition, restoration,
unknown recovery and publication chains. Do not add redundant convenience APIs.

[Sprint 32](../design-migration/sprint-32.md) connects ordinary reflected body
results and graph body scheduling/completion to population rollback. Direct
object restoration attempts all independent snapshots even after a setter
failure. Outer graph/tree entry, relationship callbacks, custom/translated
body grammar, dynamic and unknown population, configured document and asset
publication remain mixed-contract. The full disabled scan still fails first
at `reflection/type.hpp:30`; see the [remaining blocker inventory](exception-migration-blockers.md) for actual compiler evidence and the ordered
worklist. Q11.06 is unresolved; preserve standalone linkage unless explicitly
approved. Prioritize foundational metadata and virtual contracts and complete
actual transaction chains, not peripheral APIs.

[Sprint 33](../design-migration/sprint-33.md) implements the owner's recommendation
of starting with the highest concentration of active throw/try diagnostics.
Structural record publication now uses supported native property operations and
independent rollback. Ordered-line lexical grammar, Binary plans and the default
header codec compile and run in actual disabled narrow suites; physical class
dictionary section and external schema validation use native results, while
reflected reconciliation, custom callbacks and outer document sessions remain
transitional. The full scan shows 982 throw/49 try sites versus 1,079/49; the first
failure is still `reflection/type.hpp:30`. Continue with the highest-density
remaining headers, especially structural record layout, class info, record
values, native type/type capability and object write, and complete their
consumers. Use the inventory for triage, not a percentage or a mandate to hide
legacy code. Preserve existing linkage pending Q11.06 approval.

[Sprint 34](../design-migration/sprint-34.md) follows the owner's latest advice:
prioritize active `try`/`catch` concentrations first. Eight structural builder
cleanup handlers and two resource ownership handlers are eliminated by scope
cleanup. Three object-read candidate catches are replaced by native results;
legacy custom decode shares one explicitly compiler-enabled adapter. The
remaining generic evidence witness and outer reflection transactions are
transitional. The comparable scan shows 972 throw and 35 try locations (was
982/49). The full disabled first failure is unchanged. Next prioritize editor
history and object read (4 try sites each), editor command model and graph read
session (3 each). Preserve independent rollback and diagnostic identity, and
keep metadata and consuming virtual contracts on the critical path. Do not
hide operational features. Q11.06 remains unresolved.

[Sprint 35](../design-migration/sprint-35.md) continues try/catch-first migration:
editor change snapshots and managed assignment, replay and group rollback, and
shared reflected publication/snapshot restoration use native failure outcomes.
Legacy callbacks and source-site exceptions retain explicit guarded adapters.
The comparable scan shows 960 throw and 22 try locations (was 972/35).
Prioritize editor command model, graph read session, stream record layout and
bit record values next, then single-site headers. Keep complete consuming
contracts and actual disabled core qualification on the critical path. The
full disabled gate and Q11.06 remain unresolved.

[Sprint 36](../design-migration/sprint-36.md) removes the three command-model
and two graph read session try locations. Native graph population/completion
shares rollback with direct/structural readers; the legacy nested exception
adapter is guarded and the result path retains primary error identity.
Native command operand grammar is tested with actual compiler exceptions and
RTTI disabled, and command rows consume native rendering outcomes. Legacy
session actions, reflected lookup, bindings and codecs still require migration.
The GCC 14.2 umbrella scan remains red; it is not comparable to the earlier
Clang diagnostic counts. Next tackle the connected stream record layout and
bit-record value contracts (two prior diagnosed try sites each), then the
single-site headers and high-density throws. Q11.06 remains open.

1. Remove mandatory C++ exceptions throughout complete call chains, including
   virtual contracts. Preserve actual no-RTTI support (known unconditional
   native RTTI checks removed; local umbrella no-RTTI probes pass). The full
   core still does **not** compile with compiler exceptions disabled. Native
   collection and ordinary field framing, and initial semantic CType
   operations, now share result implementations. Sprint 15 clears the format-only
   umbrella for tested raw native values and moves the first full-core failures
   to `reflection/type.hpp` capability/metadata contracts. Sprint 16 connects
   native variant/map framing to supported semantic descriptors, adds packed/named
   bitfield result codecs, and migrates erased bitfield and associative edit
   operations. Sprint 17 adds result-native runtime value lifetime and defaults,
   dynamic section framing and staged bag publication, and erased variant and
   collection operations with nested edit-path helpers. Sprint 18 migrates the
   configured frame continuation, built-in positional/fixed/length/delimited/quoted
   and Base64 frames, framed strings/integers/indices, checked codec factories,
   section dependency planning and reader-knowledge analysis. Sprint 19 migrates byte transforms, modular delta, planar rearrangement,
   optional DEFLATE, checksum and indented field framing. Sprint 20 migrates checked
   object views, aligned bit payloads and staged/streaming bit-length framing,
   and profile validation/selection/effective field lookup. Sprint 21 replaces erased
   enum conversion and runtime definition validation contracts and connects
   allocator-aware metadata staging to global and asset-local runtime class
   publication. Sprint 22 connects native Binary resource mapping, ordinary named list
   descriptors, checked retention and retained-index replacement and built-in
   resource name codecs. Retained descriptor storage, managed setter consumers,
   collection ownership, loading/purge and section I/O remain. Native static registration and the descriptor-class accessor
   still require migration, as do legacy capability consumers. Legacy section I/O
   and document dispatch still need conversion. The first full-core
   compilation failures remain in that header
   while legacy interfaces and their consumers coexist. These results are not a substitute
   for full object transactions, remaining descriptor families, or the erased
   tree, graph and generic format contracts. Do not count conditionally excluded
   legacy functionality as migrated.
2. Extend the now-implemented virtual CType result contract directly through
   the remaining semantic descriptors and actual property/transaction consumers.
   Sprint 10 connected Text/legacy field grammar and erased field/retained
   layout operations to existing reflected traversal; scalar and supported
   nested vector/optional descriptors implement the initial virtual operations.
   Sprint 12 adds safe native fixed-array replacement and result-native writable
   property validation, copy, assignment, restoration, independent constraints
   and managed setters. The object apply/rollback phase now propagates native
   property failures as values, adapting only at its remaining legacy boundary.
   Finish parsing, snapshot capture, custom staging, translated/unknown/dynamic
   operations and publication in the outer object transaction. Supported dynamic
   section codecs and bag edits now have result chains, but legacy custom types
   and enclosing object/graph publication still use mixed contracts. Sprint 17
   provides result-native default/copy construction, reset, erased variant and
   collection capabilities and nested edit-path helpers. Convert the existing
   session/history consumers and remaining custom descriptor families; do not
   add another duplicate layer. Prioritize removing mandatory legacy throws from
   metadata/registration, enum, object/list references and lifetime contracts,
   then the actual graph/transaction/configured services that depend on them.
   Sprint 19 covers direct borrowed/shared/weak reference validation, storage
   and identity I/O; legacy traversal services still require migration.
   Preserve per-element restore guarantees, managed setters and independent
   property constraints.
   Make reflected object staging/commit and recovery result-native, and remove
   transitional adapters as the consuming paths migrate. Remaining erased
   generic/tree/graph/envelope contracts need the same treatment. Preserve
   configured and custom formats and avoid new duplicate convenience APIs.
3. Preserve the now-implemented reflected diagnostic bootstrap. The owner
   prioritized this before resuming property migration. `CError` directly
   derives from `CObject`, with captured `CErrorContext` and built-in derived
   Boolean diagnostic registered lazily using provisional descriptor publication.
   Narrow construction and native casts work without application providers;
   result-bearing headers now complete the lightweight object base but not
   `CClassInfo`. Keep pure declaration probes unchanged. Full metadata access
   explicitly installs accessors during bootstrap, analogous to descriptor
   self-reflection. The transitional `CLegacyException` shares the diagnostic
   and preserves old runtime-error catches; remove it as the remaining callers
   migrate. Do not interpret the qualified inheritance change as full
   exception-disabled reflection. Monitor provider/link/metadata contracts
   and diagnostic reflection regression tests.
4. Monitor actual CI performance in parallel. Interim full CI target 45 min,
   longer-term 10 min, comparable behavioral test runtime <=45 s. Ask me for
   new CI logs when I push; do not claim a new full green run or speedup without
   evidence. Last recorded owner-confirmed full green is `c00835f1` (before
   these migration sprints). Preserve strict diagnostics, independent header
   probes, sanitizer/SDK gates and coverage source-line identities and branch
   evidence. No new full CI jobs merely to multiply feature combinations.
   Prioritize measured build bottlenecks rather than speculative optimizations.

## Agreed architecture — preserve it

- Exceptions and RTTI are useful C++ language features. Independence is a
  portability/deployment requirement, not a claim of superior substitutes.
  Preserve substantially equivalent diagnostics, propagation and recovery on
  restricted targets, and the source-site debugger break with native propagation
  selected. See the README and portability rationale recorded in `45907356`.

- CError is ultimately a serializable reflected CObject, separate from the
  optional CException deriving from std::exception. CSpecificException<Err>
  owns the corresponding error; exact-type and common-base catching suffice.
  Automatic mirrored hierarchy is optional, not required. Generic error
  description design is flexible. Shared const error ownership and ordinary
  const immutability are provisional implementation defaults, not a new
  intrinsic object-freezing subsystem. Causal errors retain the original.
- CCallStackDebugContext is explicitly propagated, with named
  RETURN_ERROR/THROW_EXCEPTION modes, semantic RAII frames, and immutable
  captured diagnostic snapshots. LO6RS_FAIL accepts an error object/expression,
  evaluates once, preserves type, and throws at the actual terminal failure
  site when requested. Ordinary result propagation preserves the original
  error. Do not defer throwing to an outer public wrapper.
- LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(callStackDebugCtx) temporarily forces
  return mode and restores it on scope exit; it expands to nothing when the
  optional exception API is off and does not evaluate its argument. The guard,
  mode storage and depth bookkeeping also disappear. Distinguish compiler
  capability (LO6RS_HAS_EXCEPTIONS) from API enablement
  (LO6RS_ENABLE_EXCEPTIONS, default off). Result `tryRead`/`tryWrite` etc. stay
  available; optional throwing public APIs must be absent when disabled.
  Existing HAS-guarded legacy wrappers are explicitly temporary scaffolding.
- Actual OOM has no recovery guarantee. Reject invalid extents/overflows and
  configured limits before allocating. Prefer concepts/static_assert, then
  development assertions, plus production safeguards wherever otherwise unsafe.
  Catch foreseeable dependency exceptions used by our code when supported;
  no universal interception of application exceptions. Script-language failure
  translation belongs in the scripting configuration, respecting the language's
  native control flow and C++ API/build contract.
- Recovery callbacks are application behavior owned by the compatibility mapper;
  consult them where applicable before reporting a terminal failure. They may
  inspect candidate errors and the active context, act or queue actions.
  Speculative queries distinguish ordinary nonmatches from operational failures;
  scoped return mode is permitted. No hidden thread-local diagnostic state.
- Root compatibility mapper contains global classes, loaded script objects and
  global system state. Child overlays inherit, override and stage changes;
  application-approved promotion to the parent/root, discard or retention is
  explicit. Unknown class discoveries are local first; the application may
  retain/promote even after an unsuccessful read. Exclusive per-class shims
  replace native definitions for persistence and property editing; no native
  fallback while installed. STRICT/TRANSLATED/PERMISSIVE and mapper selection
  remain application-authorized, not changed automatically by a mismatch.
- Prefer constructing replacement objects/graphs and publishing on success.
  Transactional edits where supported: stage fallible work before commit;
  rollback failure must not be silently ignored. Irreversible I/O can have
  documented partial effects. The layered mapper and named stream-block handler
  dispatch remain roadmap requirements, not finished features. Block framing,
  identifier encoding and payload codecs configurable; application chooses
  automatic decode+execute or separate decode and execution.
- Pre-alpha: prioritize a clear simple API, not old API compatibility. Document
  breaking changes in `docs/pre-alpha-migration.md`; temporary internal adapters
  for independently green commits must be removed by migration completion.
  Review topics 07–11 only when genuine decisions block implementation; keep
  question IDs and distinguish confirmed decisions, proposals, and open details.

## Delivery expectations

Make several substantive, coherent implementation commits where practical;
never pad commit count. No known-red commits. Use strict compiler warnings,
complete targeted success/error/invariant tests and neighboring integration
regressions. Exercise GCC and Clang in optional-exceptions-enabled, passive
(compiler exceptions supported but optional API off, RTTI off), and actual
compiler-exceptions/RTTI-disabled modes. Run sanitizer and umbrella probes as
appropriate. Preserve independent header/source/install contracts. Record
unqualified configurations honestly, including pinned clang-format/Doxygen,
MSVC/Apple, SDKs and ZaxReadTest; never imply the whole matrix passed.

Keep changes narrowly relevant, preserve unrelated identifiers, and write
reasonably complete docs and unit tests. Update the sprint report, migration
guide, design review index, roadmap/current goals, and continuation prompt in
Git every sprint. Measure real progress by migrated end-to-end contracts and
compile blockers; lexical throw/catch counts are only a secondary inventory,
not a completion percentage. Include actual commit IDs, test commands/results,
known limitations, and next actionable priorities. Return a full main Git
bundle (independent clone/fsck/ancestry verified), commit-preserving and combined
patches, and verification logs. Keep the working tree clean; no remote push.

Sprint 15 checkpoint: [Text graph grammar, generic/erased format contracts,
raw variants/maps and configured raw dispatch](../design-migration/sprint-15.md).
Six implementation commits follow sprint 14. The format-only umbrella now
executes tested native codecs with compiler exceptions and RTTI both disabled;
the full-core umbrella still fails with either actual exception-disabled
combination, beginning in `reflection/type.hpp`. Prioritize the remaining
metadata/capability and virtual descriptor contracts and consumers, semantic
variant/associative and object/list references, class registration and storage,
configured field/transform/section/class dictionaries, and complete reflected
object and graph transaction/compatibility/publication paths. Higher-level
consumers must migrate too. Retain configured/custom format behavior and remove
legacy-only interfaces and adapters as their actual consumers migrate. Physical
Text graph discovery does not imply graph reconstruction, and native raw map
framing does not imply semantic map validation or transactional replacement.
Keep substantial qualified implementation batches (aim for four or more commits
per turn) and finish the migration; no publication until owner approval.
