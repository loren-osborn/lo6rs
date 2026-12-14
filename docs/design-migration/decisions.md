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
