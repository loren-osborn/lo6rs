# Exception migration sprint 03 — December 14, 2026

Baseline: `f3a7d547` (the complete preceding sprint bundle, not a remote
snapshot). Four independently scoped implementation commits; no remote push.
The owner priority is mandatory exception removal, with related high-priority
portability work and continued CI performance monitoring. No unrelated
feature development or compatibility wrappers for obsolete public APIs.

## Implemented work

1. `5573a394` — Native Binary/Wire scalar composition, address identity and
   external Binary version authorization now share the active source-site
   reporting context. Optional throwing entry points are paired with the
   existing result APIs. Signed integer, Boolean and IEEE float bytes are
   unchanged; version resolution still needs affirmative application authority
   and invokes a callback at most once for a mismatch. Legacy format and
   dictionary callers retain their temporary adapters.
2. `1fe8fcfc` — Metadata vocabulary construction and lookup now have result
   interfaces independent of CType behavior or class registration: name
   creation and validation, immutable schema construction, required-value
   lookup, and checked append. Duplicate names within overlapping target
   domains, missing types, invalid targets, missing keys and invalid names
   produce structured diagnostics; invalid append does not mutate the vector.
   Legacy native exception categories are retained in compiler-enabled
   declaration adapters. Without compiler exceptions invalid legacy
   declaration preconditions terminate; untrusted input must use the result
   APIs. Existing dynamic callers still require migration. Two small test
   targets qualify the isolated vocabulary without bootstrapping reflection.
3. `0ee8cf5e` — Remove both previously unconditional RTTI checks. Exact
   native-class identity is a separate virtual query from ancestry/address
   adjustment; declaration macros and built-in descriptor/bridge
   implementations supply it. Inline serialization and validation reject
   declared derived, runtime and generated unknown classes without RTTI.
   RTTI, when available, additionally diagnoses undeclared derived instances
   through base references. The latter cannot in general be distinguished
   without RTTI and remains a programming contract. The existing full native
   reflection regression becomes a no-RTTI gate on non-MSVC standard-any
   builds, rather than adding another full compilation job. Rebuild all TUs
   for the changed object virtual interface.
4. This commit — Implement immutable causal-error ownership and retire the
   obsolete `CErrorException` (which inherited from CError). Both source-site
   reporting and the explicit `valueOrThrow` adapter use composed
   `CSpecificException<Err>`/`CException` carriers. The adapter retains the
   original error and full legacy result-local context, but cannot recover
   the live source stack; use the paired throwing API for that. A distinct
   causal failure owns its prior published diagnostic through a fixed
   `shared_ptr<const CError>`; ordinary propagation does not invent causal
   errors. `describe()` renders the complete causal chain and context while
   `what()` still reports the immediate message. Causal ownership is fixed at
   construction; CError is no longer assignable. No intrinsic object-freezing
   mechanism is added; const-qualified ownership is provisional. New
   source-site and adapter tests verify original identity, nested cause
   lifetime, copied context, optional declaration availability, and typed
   catching. Significant changes are in the pre-alpha migration guide.

## Verification

- Commit 1: strict optimized GCC 14 and Clang 17, six compiler/mode
  combinations (API enabled; compiler exceptions available, API off and RTTI
  off; compiler exceptions and RTTI both off). Behavioral suite passed in
  all six. Existing scalar byte and partial-output cases plus shared context,
  typed Boolean failure, identity and version tests.
- Commit 2: same six strict compiler configurations for metadata result
  contracts, including non-overlapping target domains and duplicate/invalid
  declarations, and four Clang Release CTest entries (both new result
  targets, existing name validation and metadata integration) all passed.
- Commit 3: standalone native casts and exact identity in four strict
  GCC/Clang configurations (RTTI on with cast verification; RTTI and
  exceptions off). Both GCC and Clang complete `lo6rs.hpp` syntax probes
  passed with RTTI disabled and compiler exceptions on. Clang direct full
  reflected native-cast test, including runtime and unknown bridges and
  inline-write rejection, passed without RTTI. Four selected native-cast
  and generated-bridge CTest entries passed; independent reflection header
  probes built. The existing full native test was changed to disable RTTI
  on non-MSVC standard-any builds; final merged qualification below.
- Commit 4: six strict optimized result compiler/mode configurations passed
  the behavioral suite and five existing invariant invocations each (36
  invocations, not unique cases). Additional final optional API declaration
  checks passed GCC and Clang with and without exceptions. Clang ASan/UBSan
  result suite passed, and final umbrella syntax probe without RTTI passed.
- Final merged Clang Release CMake build: all 15 selected CTest entries
  passed, including the result/header probes in both exception modes, both
  metadata result targets and the existing full reflected native-cast target
  with RTTI disabled. Selected test runtime 0.07 s is not full CI runtime.
- Full compiler-exception-disabled core syntax still fails; the diagnostic
  probe capped at 12 errors shows legacy byte I/O adapters, exact float
  inference, checksum identity, unknown definitions and session contracts.
  This expected blocker is evidence, not a passing disabled-core build.

## Progress and remaining blockers

Lexical source inventory (headers only; comments and strings stripped,
conditioned throws still counted): 2,039 -> 2,038 explicit `throw` tokens,
83 -> 83 catches, 84 -> 91 `LO6RS_FAIL` occurrences (including two macro
definitions). Seven additional failure-reporting sites; do not equate this
to seven removed mandatory exception sites. The substantial progress is
shared source-site composition, metadata bootstrap primitives, removal of
both remaining unconditional RTTI checks, and causal/carrier consolidation.
Raw throw count is not a reliable completion percentage; major stream,
serialization, Binary, reflection and other virtual call chains remain.

The next high-priority dependency is changing CError itself to derive from
CObject and making snapshots and causes serializable. It still derives from
std::runtime_error to preserve existing legacy catches; the new carrier is
composition-only. The narrow error/result include contracts currently avoid
completing CObject or linking application allocator and metadata providers.
Moving the error base requires deliberately reconciling those contracts and
breaking the reflection/metadata bootstrap dependency rather than adding
multiple inheritance or fabricating an uninitialized descriptor. Validate
first-use diagnostic metadata, allocator-provider behavior, and reflection
registration before migrating CType virtual validation/copy/assign/restore
contracts. Continue complete call chains (legacy byte/numeric evidence,
unknown definitions, sessions, then object graph, editing and resource paths).
Keep root/child mapper transactional publication and configurable named
block dispatch as documented requirements, not implemented features.

No full external CI, Apple/MSVC, Boost.Any no-RTTI core, SDK integrations,
pinned formatting/Doxygen, or ZaxReadTest integration claimed. No full CI
build time measured; request fresh owner CI logs when a checkpoint is pushed.
