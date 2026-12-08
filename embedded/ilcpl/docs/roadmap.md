# ILCPL implementation roadmap

Develop in small, independently verifiable steps. Each item below can be
split into multiple TDD commits. Keep the existing LO6RS implementation
working until the replacement is ready. A completed item means its stated
acceptance evidence exists, not that all subsequent features are implemented.
The [design contract](design-contract.md) defines the intended behavior;
[design decisions](design-decisions.md) records unresolved policies.

The [shared naming conventions](naming-conventions.md) and historical mappings
record the source/API refactor separately from Phase C behavioral work.
Complete external CI, pinned formatting and reference generation as described
in the qualification boundary.

## Phase A — Establish ILCPL

| Item | Milestone | Acceptance evidence | Status |
|---|---|---|---|
| A1 | Independent directory, namespace and CMake project | Configure and compile an isolated copy; source consumer links `ilcpl::core` without LO6RS. | Complete |
| A2 | README, license and design contract | Standalone build instructions, identical MIT license and documented architectural boundaries. | Complete |
| A3 | Independent testing infrastructure | Durable standalone and embedded build-contract tests, explicit test selection and ordinary positive/negative test conventions. | Complete: automated isolated and embedded builds |
| A4 | Agreed and deferred decisions | Review the decision ledger and refine outstanding policies as needed. | Complete: reviewed decision ledger; deferred items tracked |

## Phase B — Native invocation fundamentals

| Item | Milestone | Acceptance evidence | Status |
|---|---|---|---|
| B1 | Native type identity | Same native type has consistent identity across translation units, with RTTI disabled; distinct types stay distinct. | Complete: GCC, Linux/Apple Clang and MSVC, including disabled RTTI and exceptions |
| B2 | Recursive structural registration | Encountering a pointer, reference or qualified type also registers its constituents. | Complete: pointer, reference and cv structure |
| B3 | Canonical names and lookup | Equivalent spellings resolve to the same type; structurally different types and namespaced types remain distinct. | Complete: fundamental and named leaf types, pointer/reference/cv grammar |
| B4 | Neutral values and binding capabilities | Simulated bindings express different numeric categories and widths without engine-specific core branches. | Complete: direct values and simulated binding profiles |
| B5 | Primitive and enum conversions | Tests cover conversion eligibility, rounding tolerance, numeric limits, parsing and actual enum values. | Complete: initial primitive and registered enum conversions |
| B6 | Native function descriptors and calls | Register and invoke a simple global/static function with a typed signature, independently of CType. | Complete: direct primitive and typed object signatures, registered enum calls and structured errors |
| B7 | Overload resolution | Viability, ranking, defaults, ambiguous calls and explicit native typing are verified. | Complete: direct primitive overload sets, defaults, diagnostics and checked runtime casts |

B1–B7 are complete for the initial primitive invocation scope across the green
compiler matrix at `57383e4`. Extend the native type catalog and
invocation features in vertical slices as later milestones require them.

## Phase C — Objects and bidirectional calls

| Item | Milestone | Acceptance evidence | Status |
|---|---|---|---|
| C1 | Native handles and lifetime | Non-reused identities, constness, ownership and expiry tested. | Initial scope complete: exact types, explicit public base conversions, borrowed invalidation, dependent views and explicit exclusive transfer. |
| C2 | Member functions and constructors | Ordinary native objects can be constructed and called without CObject. | Initial scope complete: primitive, registered enum and handle arguments, explicit base conversions, owned class results, registered and receiver-bound reference returns, exclusive and shared pointer factories. |
| C3 | Member lookup and introspection | One exposed method per overload set, properties and read-only class query. | Initial scope complete: exact-type interfaces and explicit inherited member exposure; automatic member discovery pending. |
| C4 | Reverse invocation and callables | Signature-checked calls in both directions using a simulated binding. | Initial scope complete: typed direct values (including registered enums) and retained handles. |
| C5 | Error translation | Structured errors independent of C++ exceptions and native script error translation; define reverse-call failure policy before C4 requires it. | Neutral contract and actual Node translation tested; other engine mappings follow C6. |
| C6 | Actual scripting bindings | Duktape, Lua and Node/V8 individually pass shared behavioral tests; application bindings remain possible. | In progress: Node-API direct values, retained callbacks, named reverse calls, proxies, numeric casts, enum round trips and error tests pass. Duktape and Lua pending. |
| C7 | Shared state and advanced argument handling | Cross-language shared values, deferred destruction, mutable references and ownership transfer. | In progress: neutral shared state, script-accessible arithmetic reference cells, deferred destruction and two cooperating Node bindings; explicit unique ownership adoption/extraction, unique/shared pointer factory returns and shared-pointer value arguments; automatic consuming arguments and actual cross-engine tests pending. |

Phase C remains in progress for independent binding and advanced capability
work. The implemented native contracts have passed MSVC and Apple Clang CI;
the Phase D LO6RS application-adapter path is qualified. Single-threaded synchronous execution remains
the initial contract. See the individual implementation contracts for each
slice's limits.

## Phase D — LO6RS integration

| Item | Milestone | Acceptance evidence |
|---|---|---|
| D1 | Connect reflection | Implemented: production package composition, native descriptors and typed CObject exposure with public base adjustments and guarded lifetimes. |
| D2 | Migrate invocation | Implemented: prepared native member invocation, shared overload ranking, guarded object handles and retained callable identities for the LO6RS transport. |
| D3 | Migrate generated virtual overrides | Implemented: exact declaring ABI checks and ILCPL-retained callbacks, with native-only or semantic value signatures and existing fallback policy. |
| D4 | Separate CType | Implemented: invocation-only registration requires no CType or codec; semantic constraints and construction remain LO6RS responsibilities. |
| D5 | Qualification | Complete for initial integration: the full local Linux Clang Debug inventory and all nine compiler/SDK lanes, full SDK GCC coverage, formatting, generated reference and coverage publication passed at `57383e4`. The new strict-warning CI policy still needs its first external run. |

LO6RS production targets use the in-tree core interface and install both
SDK-independent packages together. The rich LO6RS script transport remains
an explicit application adapter; it exchanges the supported neutral subset
and retained callbacks with independent bindings, without promising every
neutral ILCPL value or reference-cell capability. The independent Duktape/Lua
reference bindings and cross-engine `CSharedState` tests using those standalone
bindings remain Phase C work. See the
[parent integration contract](../../../docs/ilcpl-integration.md) for the precise
supported path and qualification boundary.

Phase D is closed for the agreed initial integration scope. Do not block the
LO6RS semantic CType and composable serialization work on independent binding
features, arbitrary native reference cells, exact-width legacy script values,
or new generated virtual signature forms. Reopen integration work when a
concrete application requirement or regression requires it.

## Phase E — Return to the LO6RS CType redesign

After Phase D, resume the semantic type redesign: defaults, units, allowed
value and editor increments, enumeration/bitfield composition, editing and
serialization contracts. These are LO6RS milestones, not ILCPL requirements.
See the [parent roadmap](../../../docs/roadmap.md).


## Shared quality milestones (2026-12-08)

The [owner-approved parent roadmap](../../../docs/roadmap.md#owner-approved-sequence-2026-12-08)
now governs scheduling across LO6RS and ILCPL. The immediate feature work is
LO6RS shared bit/byte reflected execution, application-defined serialization
types and virtual per-class configuration selection. These are not reasons to
reopen the ILCPL invocation architecture or make ILCPL depend on LO6RS.

After those feature phases, establish a fresh comparable GCC coverage baseline
and add meaningful ILCPL tests until its own non-throw branch-record coverage
exceeds 20%, independently of the LO6RS result. Then review documentation
for correctness, navigation, clarity and natural prose; repeat the source
comprehensibility pass with roughly 200–250 lines as a review heuristic,
not a mechanical splitting limit. Afterward improve coverage in roughly
10–20 percentage-point increments until ILCPL and LO6RS each exceed 80%.
Keep standalone consumer tests and disabled-RTTI/exception contracts intact.
Report raw and non-throw branch records and line coverage, with comparable
configuration and no denominator manipulation. See the parent
[coverage guide](../../../docs/testing.md#coverage-and-serialization-fuzzing).
These are planned development exit criteria, not a new automatic CI gate. The
parent roadmap records a proposed scheduling compromise for owner review:
retain the initial corrective coverage phase and both targets, then interleave
bounded later coverage tranches with ordinary development. Coverage of failure
paths and lifetime contracts takes priority over chasing easy branch counts.

The initial [coverage recovery report](../../../docs/development/coverage-recovery.md)
records 35/35 native suites passing under instrumented GCC 14.2. Native
non-throw coverage rises from 9012/23526 (38.31%) to 9111/23526 (38.73%)
after the conversion, type-name and native-class test tranche. This native
subset exceeds 20%, but the full SDK/host workload must still be measured
before the shared milestone closes.
