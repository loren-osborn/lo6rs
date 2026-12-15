# Design migration decision log

Initial record: 2026-12-13. These are owner discussion outcomes, not claims of implemented behavior. The dated topic reviews below supersede earlier proposals where they conflict; partial agreements do not settle remaining alternatives.

## Confirmed direction

- Q03.01, Q03.02, Q03.05 (partial): primary result API remains available and does not deliberately throw; optional throwing methods disappear when exception support is disabled. Both use common implementation. Terminal failures in the throwing path originate at the failure site, not an outer result-to-exception adapter. Owner initially proposed a Boolean (superseded by the named enum below) in active diagnostic state and a macro selecting throw or return, attaching captured diagnostics in either case. Exact names, signatures and visibility remain open.
- Q01.01, Q01.02, Q01.03 (partial): CError derives from CObject; exception does not. Exception can provide its corresponding error for serialization. Eager versus lazy conversion, typed subclasses and ownership remain open.
- Q02.03, Q02.05 (partial): accumulate diagnostic information during descent and capture at failure. Separate diagnostic reporting from representation selection. Frame mechanics and granularity remain open.
- Q07.01–Q07.04 (partial): CClassInfo becomes a predominantly virtual interface; CNormalClassInfo serves ordinary native CObjects. Distinct implementations for script-defined, unknown/reconstructed and remapped class definitions. Exact interfaces and intermediate bases remain open.
- Q08.01, Q08.08, Q09.02 (partial, owner’s current direction): normal, scripted and unknown definitions register in the global class-name list; remapped definitions register separately under CCompatibilityMapper and need not have globally unique names, often sharing the name of the class they emulate. Publication, collision and lifetime rules remain open.
- Q10.06 (partial): existing CompatibilityMode terminology is approved; ownership remains open.
- Q09.03, Q11.01–Q11.02 (existing requirement): an installed class shim is the exclusive effective definition for serialization, deserialization and editing; no implicit fallback to native properties or definitions. Native reflection is not globally mutated. Application retains authority over compatibility decisions; permissive mode is prior authorization within its permitted scope.
- Naming principle: names should describe what an object is or does, not merely why it is passed. Context is acceptable when it adds clarity.

## Proposals awaiting review

- CErrorReportingContext / CCallStackDebugContext / CErrorScope and CErrorTrace naming; explicit parent-linked stack frames; eager shared immutable reflected error; source-location capture; speculative child result-only behavior.
- CCompatibilityMapper name and scope; CScriptClassInfo, CUnknownClassInfo and CRemappedClassInfo names; intrinsic/effective lookup separation; CSerializationSession name.
- Allocation policy, rollback, bootstrap, callback exception translation and migration sequencing remain undecided.

## Topic review entries

Append dated entries with question IDs, owner decision, implications, remaining ambiguity, and implementation/test references when available. Do not silently promote proposals to decisions. No implementation changes are authorized by this initial log alone.


## Owner review — 2026-12-13 (local date)

### Topic 12 — Implementation and qualification

- **Q12.01 (partial):** Prioritize removing mandatory exception support using the agreed source-site reporting mechanism. Avoid repeatedly switching projects. RTTI removal is understood by the owner to be done; full configuration qualification is not established by this discussion. Bring forward reflection changes only as needed; detailed dependency sequencing remains open.
- **Q12.02 (confirmed):** Pre-alpha API clarity takes precedence over old API compatibility. ZaxReadTest is the external consumer of concern. Document breaking changes in a pre-alpha migration guide in `docs/`; do not maintain old APIs merely for compatibility. Temporary internal migration mechanisms are explicitly approved when necessary for independently testable green commits, and must be removed at migration completion.
- **Q12.03 (confirmed policy):** Monitor CI duration while continuing exception removal. When the owner reports pushing a checkpoint to CI, request logs and analyze measured bottlenecks. Existing targets remain 45 minutes interim full CI, 10 minutes long-term, and 45 seconds comparable behavioral tests. No new CI result is claimed.
- **Q12.04 (partial):** API should be clear, easy to understand, and as simple as possible but no simpler. Stabilize LO6RS and ZaxReadTest so the owner can move on to other projects. Proposed qualification includes exception-free compilation and operation, optional API absence, source-site throwing, equivalent diagnostics, documented migration and green configurations. Detailed class-info/mapper acceptance criteria remain open.

### Topic 01 — Error and exception object model

- **Q01.01 (confirmed direction):** CError derives from lo6rs::CObject and is reflected/serializable; CException derives from std::exception, not CObject. Avoid multiple inheritance. Error classes may represent semantic categories and carry structured fields. Owner has no strong preference between concrete CError with description and CGenericError subclass; mixing generic and structured errors is acceptable. Exact description storage remains flexible.
- **Q01.02 (partial):** Compose the corresponding error inside the exception, rather than duplicate fields or convert them afterward. This concerns LO6RS exceptions, not arbitrary third-party exceptions. Shared immutable ownership is proposed, not explicitly approved.
- **Q01.03 (confirmed direction):** Use CSpecificException<Err> constrained to CError-derived types. A manually mirrored hierarchy is unnecessary. Exact typed catching and common CException are the baseline; automatically mirroring reflected base types is an optional investigation, not a migration requirement. C++20 traits alone cannot discover immediate bases; existing macro support has not been verified.
- **Q01.04 (confirmed):** Errors and results are immutable in ordinary use. A genuinely causal higher-level error may own a pointer to or copy of the causing error. Captured diagnostic information belongs to CError, not a separate result-only chain. Ordinary propagation need not manufacture new errors.
- **Q01.05 (partial):** Immutable published errors/results and immutable diagnostic snapshots are agreed. Const-qualified ownership versus intrinsic reflection freezing remains open; prefer the former as a proposed implementation default, not an owner decision.
- **Q01.06 (partial):** Capture an independent immutable copy of active CCallStackDebugContext into CError at creation; heap allocation for this snapshot is acceptable. Persistent trace type/name and independent reflection/serialization details remain open.

### Topic 02 — Diagnostic information and lifetime

- **Q02.01 (confirmed):** Name the active facility CCallStackDebugContext. It holds semantic stack-like diagnostic entries and the two-state failure-reporting preference (named enum, not bool).
- **Q02.02 (confirmed):** Explicit propagation through most or all private methods requiring it, directly or through an explicitly supplied operation/mapper carrier. No hidden thread-local current context. Owner is undecided about accepting pre-populated external contexts; defer public exposure as a proposal. Public read/tryRead contract must determine reporting mode.
- **Q02.03 (confirmed):** RAII push/pop of scoped entries, automatically removed at scope exit, including exception unwinding. Avoid heap allocation where practical, but not at the expense of clarity or correctness.
- **Q02.04 (partial):** Capture semantic details not readily visible in native stack traces, such as file position, enclosing object and property name. Exact frame representation and extensibility remain implementation questions.
- **Q02.05 (confirmed):** Select meaningful boundaries useful to library and application debugging; roughly one or two of five calls is illustrative, not a quota.
- **Q02.06 (implied):** Selective semantic instrumentation is the initial verbosity policy; no separate configurable verbosity requirement was requested. Revisit only if needed.
- **Q02.07 (confirmed direction):** Context may travel with the compatibility mapper when present, or independently. Keep diagnostics distinct from behavior selection. Per-operation lifetime/isolation is a proposed implementation constraint to prevent concurrent operations sharing a mutable diagnostic stack. Exact ownership/accessor arrangement remains open.

### Topic 03 — Failure reporting and public APIs

- **Q03.01 (confirmed):** Explicit propagation with a named two-state enum (return error / throw exception), superseding the earlier Boolean proposal. Public entry point selects mode. Capture an immutable heap-owned snapshot at error creation. Exact enum name and rules for speculative overrides remain open (Q04.01); ordinary callees should not arbitrarily change caller policy.
- **Q03.02 (confirmed direction):** Prefer Option A: macro accepts a constructed error or error expression, including complex errors initialized over several statements. Other forms may be considered if useful. Preserve concrete type, avoid slicing, evaluate once, attach snapshot before publication; actual throw occurs at failure site. Exact syntax and ownership transfer remain implementation details.
- **Q03.03 (delegated):** Implement compatible failure conversion without requiring callers to repeat the enclosing success type. Owner delegates mechanics; decltype is a suggestion, not a requirement. Preserve error type checking.
- **Q03.04 (confirmed):** tryRead-style result API always exists; read-style throwing API is declared only when exceptions are enabled. Same result API contract in both builds. Apply consistently to fallible operations; do not change return contract by build mode.
- **Q03.05 (confirmed direction):** Shared implementation with explicit context, internal where possible; expose necessary participation points for extensibility. No duplicate operational implementation solely for reporting mode.
- **Q03.06 (confirmed direction):** Preserve immutable error during ordinary propagation; encapsulate a causal error when semantically appropriate, decided case by case. Do not routinely wrap or modify errors on ascent.

### Cross-topic decisions and follow-up

- **Q04.02 (partial):** Existing application callbacks for unrecognized input must have the opportunity to handle applicable conditions before promotion to terminal errors. Preserve existing application authority and permissive-mode authorization. Detailed callback payloads, timing and recovered diagnostic retention remain open.
- **Q10.01/Q10.08 (partial):** Owner explicitly assigns recovery callbacks to CCompatibilityMapper because they define behavior, not error or system state. The active diagnostic context may travel with the mapper when present; do not conflate its mutable operation state with reusable behavior configuration. Exact mapper ownership, callback scope and operation isolation remain to be designed.
- **Next review:** Topic 05 (allocation and failure guarantees) or Topic 04 (recovery and speculation), followed by Topic 06. Avoid reopening settled choices merely to exhaust the questionnaire. Outstanding low-cost implementation choices can be delegated explicitly; silence is not approval.

No source changes or implementation qualification are implied by this review.

## Owner review — 2026-12-14

These entries supersede the earlier wording where it conflicts. Owner authorizes
implementation of the exception migration now, without waiting for every
reflection/mapper question to be settled.

### Topic 05 — Allocation and failure guarantees

- **Q05.01/Q05.02 (confirmed):** Genuine memory exhaustion, including failure
  to allocate a diagnostic, is outside recovery guarantees. No emergency
  diagnostic allocator is required. Validate representational size overflow,
  malformed lengths and configured resource limits before allocation; ordinary
  invalid requests are reportable failures, not genuine exhaustion.
- **Q05.03 (confirmed):** Prefer compile-time enforcement (constraints and
  static assertions), then runtime assertions for programming violations.
  Assertions disappear in release builds: retain production safeguards where
  unchecked violations could cause corruption, undefined behavior or cascading
  failure. Recover safely where possible; controlled termination is acceptable
  where safe continuation is impossible. Malformed input is not a programming
  invariant violation merely because it is inconvenient to handle.
- **Q05.04 (confirmed):** Catch reasonably anticipated dependency exceptions
  from calls made by LO6RS when compiler exception handling is available
  (`LO6RS_HAS_EXCEPTIONS`), independently of optional public throwing APIs
  (`LO6RS_ENABLE_EXCEPTIONS`). Do not universally catch arbitrary application
  C++ exceptions. Preserve invariants through RAII where practical. Script
  exceptions are language-native control flow; whether an unhandled script
  failure crossing into C++ is translated to a C++ exception or an error is
  scripting integration configuration, subject to receiving API/build
  constraints. Preserve generator/resumption semantics. Specific adapters and
  interfaces remain implementation work.

### Topic 04 — Recovery and speculation

- **Q04.01 (confirmed):** Provide `canParse`/`canOperate`-style queries where
  meaningful; they may use the corresponding try implementation. A scope guard
  may temporarily override propagation mode on the existing diagnostic context,
  restoring it at scope exit. Ordinarily LO6RS overrides toward returning
  errors; support both directions in exception-enabled builds. Query effects
  must be isolated as appropriate; do not confuse a no-match with unrelated
  operational failure. Exclusive shims never implicitly fall back to native.
  This supersedes the earlier immutable-mode proposal (Q03.01).
- **Q04.02 (confirmed direction):** Recovery callbacks belong to the mapper,
  define behavior, and run before terminal reporting. Supply practical,
  case-specific evidence, including the active diagnostic context and likely a
  constructed candidate CError. Callbacks may act immediately, queue actions,
  decline/fail or cancel where meaningful. Cancellation semantics, warnings and
  specific signatures remain case-by-case; construction is not publication.
- **Q04.03 (confirmed):** Unknown classes discovered during reading normally
  enter the operation's compatibility mapper, available for serialization,
  deserialization and editing as discovery proceeds. The application decides
  whether to publish them farther up the mapper hierarchy, ordinarily after
  success, but may retain discoveries even from an unsuccessful read. Never
  automatically publish discoveries globally merely because they were read.
- **Q02.02/Q03.05 (refinement):** Scoped propagation override makes supplying an
  external context possible without overriding the public API's chosen mode.
  External context API is permissible, not required immediately. Do not use
  hidden thread-local state. Reuse active context in internal calls.

### Topic 06 — Property operations and transactional integrity

- **Q06.01 (confirmed direction):** Prefer deserializing into fresh objects and
  graphs, discarding an incomplete replacement on failure. In-place editing
  differs; rollback is generally appropriate for reversible operations.
  Irreversible effects (file/network output) cannot generally be rolled back;
  document partial effects. Mapper changes should be transactional by layering.
- **Q06.02 (partial):** Prefer staging rather than modifying and undoing where
  practical. In-place editing and identity-preserving replacement require
  separate treatment; exact response to failed rollback remains open. Never
  silently pretend restoration succeeded. Production safeguards remain required.
- **Q06.03 (partial):** Proposed implementation direction is fallible
  preparation/validation before commit, reliable commit or restore for
  operations claiming transactional guarantees, compile-time checking where
  possible. Specific CType capabilities/contracts still to qualify. No blanket
  guarantee for arbitrary external effects or types has been approved.

### Cross-topic — Root and layered compatibility mappers

- **Q08.01/Q08.02/Q10.01/Q10.04/Q10.05/Q10.08/Q10.09 (confirmed direction):**
  Global system state is itself a root compatibility mapper, from which other
  mappers originate. Global class definitions and loaded script objects live
  there. This supersedes the earlier picture of a wholly separate global
  registry. A child mapper inherits parent state, overrides/adds locally and
  can apply approved changes to its parent; avoid copying the entire parent
  when partial overlays suffice. Operations that may fail use a child mapper;
  application approval controls publication. Promotion to a parent may itself
  be global publication when that parent is root. Keep active diagnostics
  operation-local even when carried with the mapper. Conflict handling, deletion,
  ownership, object lifetime, isolation and exact commit mechanics remain open.
  Preserve exclusive effective class descriptions and explicit application
  authority. This is a design direction, not a claim that the existing registry
  already implements it.

### New roadmap requirement — Named stream block dispatch

Provide an application-configurable stream dispatcher. Related objects can
advertise named stream handlers and receive/act on data addressed to them.
The default protocol may differ from external protocols; identifier encoding,
framing, payload representation and routing must be configurable. Support both
immediate execution as blocks are decoded and deserialization of blocks followed
by separately requested execution. The application selects automatic versus
explicit execution as policy; automatic is expected to be common, not mandatory.
Do not assume arbitrary reflected method names authorize execution. Keep this
requirement separate from the immediate exception-independence work; exact API,
security policy, lifetime, transaction boundaries and qualification remain open.

### December 14 follow-up — disabled propagation mechanism

- **Q03.01/Q04.01 (confirmed refinement):** Use
  `LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(callStackDebugCtx)` at lexical scopes
  that temporarily select returning errors. In optional-exception-disabled
  builds it expands to nothing without evaluating its argument; the
  `CPropagationScope` class, live mode and mode-depth bookkeeping are absent.
  The diagnostic frames remain available. Exception-enabled builds restore
  the previous mode on scope exit. This changes LO6RS reporting behavior,
  not compiler exception handling for dependencies. Prefer compile-time
  removal of state and bookkeeping belonging exclusively to disabled features
  when reasonably practical. No additional public error-mode policy is implied.

## Sprint 09 implementation evidence (not a new owner decision)

The direct-inheritance diagnostic experiment under Clang 17, strict warnings,
`-fno-exceptions -fno-rtti` changes the experimental `CError` base to `CObject`
with an independent message and deliberately aborting `classInfo()` stub.
Before any metadata query, construction and failure return succeed when the
explicit test allocation provider is linked. Removing that provider fails
linking on `memory::allocate`/`memory::deallocate`. The existing independent
scalar header's `!Complete<CObject>` assertion also fails at compile time.
This distinguishes a fundamental contract conflict from a registration-order
bug. No metadata identity or serialization behavior was qualified by the
stub. The experiment is not production code and does not settle Q01/Q05/Q11
or replace the approved reflected-error destination. Keep all provider and
header probes; either design a boundary that retains their substantive
independence or obtain an explicit, justified revision to incompatible
contracts. The [sprint 09 report](sprint-09.md) records the evidence.


## Sprint 10 implementation evidence (not a new owner decision)

The initial virtual property result interface explicitly opts in concrete
storage/semantic descriptors and queries I/O support per format/context. It
stages scalar and supported vector/optional reads, retains native range checks,
and separates validated assignment from restoration of saved state. The
ordinary reflected object consumer still has legacy transactional boundaries.
This is partial Q06 implementation evidence, not a general guarantee about
arbitrary custom setters, object identity replacement, allocation failure or
failed rollback. The sprint 09 reflected-error bootstrap constraints remain
unchanged. See [sprint 10](sprint-10.md).


## Sprint 11 implementation evidence

Owner directed that direct `CError : CObject` inheritance be addressed before
remaining exception migration, suggesting first-query initialization and early
address publication. The implementation uses the existing native builder lock
and provisional slot guard. Early construction does not query metadata. The
new explicit accessor installation follows descriptor self-reflection's
bootstrap pattern. Standard-heap diagnostic allocation preserves the former
provider-free result contract; ordinary provider-backed allocation binds its
matching deallocator at allocation, not in an emitted abstract destructor.
Complete `CError` necessarily completes its base, so the result-header probes
now assert complete lightweight `CObject` and incomplete `CClassInfo`, retain
poisoned format configuration tests and provider-free executable links, and
leave pure declaration-only probes unchanged. This is a necessary boundary
revision for the requested inheritance, not a relaxation of full-reflection
independence or approval of a hidden fallback allocator. These are engineering
choices, not new owner decisions on general allocation failure, transaction
rollback or error freezing. See [sprint 11](sprint-11.md).

## Sprint 12 implementation evidence

Native fixed-size array descriptors opt into virtual result operations only
when semantic element descriptors implement those operations and native copy
assignment is both permitted and nonthrowing. Allocator-sensitive and custom
replacement still need the existing per-element transaction, not a blanket
whole-array assignment. Writable native property result operations support
independent constraints and managed setters taking the active diagnostic
context. Legacy callbacks and runtime slots do not silently opt in. Restoration
preserves old storage without revalidating semantic constraints; a managed
setter can still reject restoration, which must be reported. These are scoped
implementation choices, not owner approval of a new general rollback or
allocation policy. See [sprint 12](sprint-12.md).

In the object reader, staged native assignments and final validation return
failures to a shared rollback routine before adapting to the legacy outer
interface. Restoration failure remains explicit. The original result failure
is retained as a cause in the rollback-failure carrier; the restoration
message is included but its separate diagnostic identity is not yet retained
in that carrier. No new general rollback guarantee is implied.

### Sprint 14 implementation evidence (not new owner decisions)

Q02.02/Q03.02–Q03.06: native byte-string and Unicode codecs and configured
string and Binary identity operations now pass the live context and return
results. Temporary legacy-only frame/custom codecs adapt at a documented
boundary; no new propagation architecture or compatibility authority was
introduced. See [sprint 14](sprint-14.md) for the exact scope, tests and
remaining blockers.


### Sprint 15 implementation evidence (not new owner decisions)

The physical Text graph scanner, opaque replay and native raw variant/map
codecs now propagate the active context. Envelope counts have a distinct
result table so configured property collection framing does not silently
replace their representation. Configured raw dispatch rejects an unregistered
format descriptor before reading/writing. Custom native result tables are
explicit opt-ins; native capability is not inferred from inherited legacy
format hooks. Semantic descriptor operations and object reconstruction are
still distinct from physical framing. See [sprint 15](sprint-15.md).

## Owner clarification — 2026-12-14 (local date)

Exception and RTTI independence are portability and deployment requirements,
not philosophical opposition to either feature. Preserve meaningful structured
diagnostics, propagation and recovery in restricted toolchains. Native
exception selection must throw at the original terminal failure site for
debugger access to the native stack and local state. Standard RTTI is useful,
but LO6RS needs richer metadata independently. This confirms the rationale
for the existing architecture, not completion of legacy call-chain migration.

### Sprint 18 implementation evidence (not new owner decisions)

The result-native field continuation enforces synchronous exactly-once
completion and preserves a reported callback failure even if the hook ignores
it. Built-in framed string/integer/index codecs now share native field execution;
Base64 preserves the nested frame's configured representation and budget.
Legacy custom frame bridges are transitional exception-capable interfaces,
not evidence of compiler-disabled support for those custom implementations.
Dependency planning preserves deterministic section order and reverse
finalization. See [sprint 18](sprint-18.md).

### Sprint 19 implementation evidence (not new owner decisions)

The checked continuation contract now covers built-in transform pipelines,
checksum and indented fields. Direct reference identity results retain existing
traversal behavior by refusing direct-only dispatch in a legacy traversal context.
This is a migration boundary, not a new restriction on supported graph/tree
serialization. Full-core exception independence remains outstanding; see
[sprint 19](sprint-19.md).

### Sprint 20 implementation evidence (not new owner decisions)

Checked views, bit framing and compatibility profile selection use the existing
result contract. Staged profile selection is not whole-class translation; no
change to application authority or the source-site error policy. See
[sprint 20](sprint-20.md) for tested behavior and remaining dependencies.

### Sprint 21 implementation evidence (not new owner decisions)

Erased enum and runtime definition validation now use result contracts. Global
and contextual publication share staged class/property metadata normalization,
with allocator-aware snapshots and rollback of rejected ownership. Legacy
custom descriptors remain available through explicit exception-capable adapters;
no retry of failed native validation. Static registration and the remaining
metadata/capability accessors still need conversion. No change to source-site
propagation or application compatibility authority. See [sprint 21](sprint-21.md).

### Sprint 22 implementation evidence (not new owner decisions)

Built-in resource name codecs preserve canonical names, contextual owners,
configured index encoding and separate null identity. Checked retaining-index
replacement stages acquisition before callback approval and uses RAII to release
staged ownership on failure. Legacy custom catalog/format contracts remain
explicit migration work, not permission to bypass application policy. No change
to native exception selection or completion criteria. See [sprint 22](sprint-22.md).

### Owner decision — normal class identity (sprint 23)

Use `GetStaticClassInfo()` for the native static accessor and `GetClassInfo()`
for effective virtual object identity. All normal class infos must be created
during static initialization without ordinary recoverable failure. The first
argument to `CNormalClassInfo` is its accessor's function-local pointer's
address; publish `this` before resolving and storing the parent. Persistent
normal class dependencies hold accessors, except the direct parent pointer.
Runtime classes retain lifetime-aware identity. This supersedes the earlier
special bootstrap mechanism; its implementation is still incomplete. See
[sprint 23](sprint-23.md) for completed changes and unresolved linkage/provider
constraints.

### Implementation checkpoint — sprint 24

The owner decision above is unchanged. [Sprint 24](sprint-24.md) extends
accessor-backed bindings and normal constructor publication to registered
concrete descriptors. Their temporary hook and explicit registration are not
new architectural exceptions or approved final behavior. The narrow header
and metadata/provider boundary remains unresolved.

### Implementation checkpoint — sprint 25

The owner decision on normal identity is unchanged. Opt-in self-reflection and
diagnostic headers now register built-ins at startup; this is not removal of
the narrow-header hooks. Serialization caches and declaration policies retain
accessor-backed identities. Native result fingerprints preserve canonical bytes;
external string dictionary evidence must be validated before publication. See
[sprint 25](sprint-25.md).

### Implementation checkpoint — sprint 26

Stored dictionary and class-record framing share native result codecs; Wire
negotiation advances state only after successful validation of each message.
This is implementation of existing decisions, not a new bootstrap policy.
The owner-directed metadata initialization correction remains incomplete. See
[sprint 26](sprint-26.md).

## Sprint 27 implementation checkpoint (not a new owner decision)

[Implementation and qualification](sprint-27.md): fundamental library-owned
metadata is validated against an empty vocabulary without calling the
application's schema; ordinary class metadata keeps the application contract.
This is a dependency separation, not approval to relax the static
initialization invariant or provider-free narrow result contract. The
remaining memory-provider and vtable linkage dependencies are unresolved.
Native runtime slot and factory validation replace legacy internal virtual
contracts; tree/graph consumers still adapt results. Existing owner decisions
remain authoritative.

## Sprint 28 owner build requirement and implementation checkpoint

Use isolated named CMake schema-2 presets with independent compiler exception,
LO6RS propagation and RTTI options, managed identity checks and native IDE
integration. Keep consumer flags independent. See [sprint 28](sprint-28.md),
[build](../build.md) and [IDE setup](../ide-setup.md). Graph identity, unknown
recovery and snapshots advance; retained placeholder base uses class references.
The mandatory uniform metadata architecture is unchanged and incomplete.

## Sprint 29 experiment (not a new owner decision)

Three diagnostic hooks were removed in a scratch-copy linked-foundation
experiment; narrow headers remain incomplete, but linking the foundation and
allocator is mandatory. No authorization to change the existing public linkage
contract is implied. The experiment and its reproducible source are recorded in
[sprint 29](sprint-29.md). Owner-directed static initialization remains mandatory.

## Sprint 30 implementation evidence (not a new owner decision)

Fixed fundamental and concrete metaclass objects use static storage while
variable metadata and registry storage retain their providers. Narrow linkage
contracts and transitional hooks remain. A linked foundation plus allocator
for narrow diagnostic users would require explicit owner approval (Q11.06).
Graph class authorization, Binary class references and positional headers now
propagate native results. See [sprint 30](sprint-30.md) for exact scope.

## Sprint 31 implementation evidence (not a new owner decision)

Configured graph envelope read operations and known-node population preparation
share native diagnostics before reflected bodies are applied. Migrated
snapshot restoration retains the first failure and continues independent
cleanup. Legacy graph
entry points and custom grammars retain transitional adapters. The owner
requested continuation, not a change to the standalone linkage contract;
Q11.06 remains open. See [sprint 31](sprint-31.md) for qualification.

## Sprint 32 implementation evidence (not a new owner decision)

Ordinary reflected body results now propagate into graph scheduling and population
rollback. Independent direct restoration continues after a setter failure.
Q11.06 remains open; no change to narrow standalone linkage. See
[sprint 32](sprint-32.md) and the [remaining blocker inventory](../development/exception-migration-blockers.md).

## Sprint 33 implementation evidence (not a new architecture decision)

Owner recommends concentration-driven prioritization. The ordered-line lexical
algorithms and built-in Binary planning/header algorithms now use native results;
legacy consumers and custom header overrides remain transitional. Structural
record publication and physical class dictionaries propagate supported native
failures. The full actual-disabled gate remains red and Q11.06 remains unresolved.
See [sprint 33](sprint-33.md).

## Sprint 34 implementation evidence

Owner prioritizes try/catch concentrations. Append-only and retained-index
rollback use scope cleanup; speculative native reads distinguish nonmatches
from operational failures. Legacy custom codecs retain an adapter. Q11.06
remains unresolved; see [sprint 34](sprint-34.md).

## Sprint 35 implementation evidence

Owner continues try/catch-first prioritization. Editor history restores independent
changes even after failed restoration and retains primary/restoration failures.
Shared reflected publication preserves source-site throwing and native results.
Q11.06 remains open; see [sprint 35](sprint-35.md).
