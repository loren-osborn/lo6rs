# Design migration decision log

Initial record: 2026-12-13. These are owner discussion outcomes, not claims of implemented behavior. All 75 questions remain open for formal topic review unless explicitly resolved below; partial agreements do not settle the remaining alternatives.

## Confirmed direction

- Q03.01, Q03.02, Q03.05 (partial): primary result API remains available and does not deliberately throw; optional throwing methods disappear when exception support is disabled. Both use common implementation. Terminal failures in the throwing path originate at the failure site, not an outer result-to-exception adapter. Owner proposes a Boolean in active diagnostic state and a macro selecting throw or return, attaching captured diagnostics in either case. Exact names, signatures and visibility remain open.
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
