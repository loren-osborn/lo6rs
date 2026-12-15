# Design migration review

Working owner-review record for error reporting, exception independence, polymorphic class information and compatibility mapping. Dated owner decisions govern implementation; unapproved proposals remain open. Existing requirements remain in force.

- [Questions](questions.md): permanent topic IDs, with original IDs retained.
- [Decisions](decisions.md): confirmed decisions, proposals and open items.
- [Cross-reference](question-index.md): original Q01–Q75 mapping.
- [Implementation checkpoint](implementation-checkpoint.md): initial source-site implementation and evidence.
- [Sprint 02](sprint-02.md): Text and configurable integer migration.
- [Sprint 03](sprint-03.md): native scalar and metadata result APIs, exact native RTTI removal, causal errors and composed exception carrier.

- [Sprint 04](sprint-04.md): exact floating evidence, bounded digests, staged unknown definitions, retained-property edits and lifetime guards.
- [Sprint 05](sprint-05.md): compile-time propagation elimination, result-first identity bindings, compatibility mode/catalog checks, nested contexts and asset-read preparation.
- [Sprint 06](sprint-06.md): virtual index codecs, staged Binary dictionaries and digest evidence.
- [Sprint 07](sprint-07.md): Unicode and integer codecs, configured numeric sessions and native scalar dispatch.
- [Sprint 08](sprint-08.md): bounded Text evidence, virtual collection framing and native collection dispatch.
- [Sprint 09](sprint-09.md): native Text and erased collection framing; concrete reflected-error bootstrap probe.
- [Sprint 10](sprint-10.md): erased field framing and initial virtual CType result operations through semantic scalars, sequences and optionals.
- [Sprint 11](sprint-11.md): reflected diagnostic inheritance, provider-free early errors, lazy metadata, and legacy carrier separation.
- [Sprint 12](sprint-12.md): fixed-array semantic operations, native property policy contracts and result propagation through object apply/rollback.
- [Fresh continuation prompt](../development/exception-migration-continuation.md): current implementation priorities and owner constraints.

Review one topic conversationally, summarize prior agreements, identify only remaining choices, record owner answers and their implications. Silence is not approval. Mark each question open, partial, confirmed, implied (with rationale), delegated (explicitly), or superseded (with link). Do not renumber; append new questions within a topic.

| Topic | Subject | Questions | Review status |
| --- | --- | ---: | --- |
| 01 | Error and exception object model | 6 | Reviewed; ownership/freezing and trace details open |
| 02 | Diagnostic information and lifetime | 7 | Reviewed; external context optional, representation details open |
| 03 | Failure reporting and public APIs | 6 | Reviewed; implementation details remain |
| 04 | Recovery and speculative operations | 3 | Reviewed; callback signatures and promotion mechanics deferred |
| 05 | Allocation and failure guarantees | 4 | Reviewed; production safeguards and dependency policy confirmed |
| 06 | Property operations and transactions | 3 | Reviewed; in-place rollback contracts open |
| 07 | Polymorphic class information | 8 | Not yet reviewed as a topic |
| 08 | Class registration, identity and lifetime | 8 | Root/child publication direction recorded; detailed review pending |
| 09 | Remapped class definitions | 10 | Not yet reviewed as a topic |
| 10 | Compatibility mapper | 10 | Root and layered transaction direction recorded; detailed review pending |
| 11 | Subsystem integration | 6 | Not yet reviewed as a topic |
| 12 | Implementation and qualification | 4 | Reviewed; detailed sequencing and acceptance open |

Current work: source-site exception migration, authorized by the owner. Topics 07–11 remain for focused review as dependencies arise. See the dated owner review in [decisions.md](decisions.md).

Current implementation checkpoint: [sprint 23](sprint-23.md), building on [sprint 22](sprint-22.md) and
[sprint 21](sprint-21.md). Complete exception independence remains the
immediate engineering objective.

- [Sprint 24](sprint-24.md): accessor-backed editor, layout and contextual class bindings; concrete descriptor publication and graph preflight.

- [Sprint 25](sprint-25.md): opt-in startup registration, canonical fingerprints and Binary string sections.
- [Sprint 26](sprint-26.md): stored dictionaries, Wire negotiation, configured value sessions and embedded Binary class records.

- [Sprint 27](sprint-27.md): fundamental metadata schema separation, runtime property access and native/document factory validation.

- [Sprint 28](sprint-28.md): isolated development presets and checked graph identities, property snapshots and recovery bindings.
- [Sprint 29](sprint-29.md): graph policy/inline preflight and non-production foundation linkage experiment.
- [Sprint 30](sprint-30.md): static storage for fixed foundation identities, result-native graph class resolution, Binary class references and positional graph header acquisition. The standalone linkage decision remains open.
- [Sprint 31](sprint-31.md): native configured graph envelope reads, population preflight and snapshot rollback; graph reconstruction still transitional; foundational linkage decision remains open.
- [Sprint 32](sprint-32.md): direct body transactions, exhaustive rollback, graph body/completion result propagation; [remaining blocker inventory](../development/exception-migration-blockers.md).

- [Sprint 33](sprint-33.md): concentration-driven structural record publication, ordered-line grammar, Binary class dictionary and planning/header migration; [remaining blocker inventory](../development/exception-migration-blockers.md).

- [Sprint 34](sprint-34.md): try/catch-first structural append cleanup, resource rollback and speculative field recovery.

- [Sprint 35](sprint-35.md): native editor snapshots, history replay and shared reflected transaction rollback; 22 remaining rejected try sites.


- [Sprint 36](sprint-36.md): result-native terminal operand parsing and rendering,
  graph reconstruction rollback; five previously rejected try locations removed.
