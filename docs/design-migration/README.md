# Design migration review

Working owner-review record for error reporting, exception independence, polymorphic class information and compatibility mapping. This is not implementation approval. Existing requirements remain in force.

- [Questions](questions.md): permanent topic IDs, with original IDs retained.
- [Decisions](decisions.md): confirmed decisions, proposals and open items.
- [Cross-reference](question-index.md): original Q01–Q75 mapping.

Review one topic conversationally, summarize prior agreements, identify only remaining choices, record owner answers and their implications. Silence is not approval. Mark each question open, partial, confirmed, implied (with rationale), delegated (explicitly), or superseded (with link). Do not renumber; append new questions within a topic.

| Topic | Subject | Questions | Review status |
| --- | --- | ---: | --- |
| 01 | Error and exception object model | 6 | Reviewed; ownership/freezing and trace details open |
| 02 | Diagnostic information and lifetime | 7 | Reviewed; external context and representation details open |
| 03 | Failure reporting and public APIs | 6 | Reviewed; implementation details and speculation open |
| 04 | Recovery and speculative operations | 3 | Partial callback direction recorded |
| 05 | Allocation and failure guarantees | 4 | Not yet reviewed as a topic |
| 06 | Property operations and transactions | 3 | Not yet reviewed as a topic |
| 07 | Polymorphic class information | 8 | Not yet reviewed as a topic |
| 08 | Class registration, identity and lifetime | 8 | Not yet reviewed as a topic |
| 09 | Remapped class definitions | 10 | Not yet reviewed as a topic |
| 10 | Compatibility mapper | 10 | Partial callback ownership recorded |
| 11 | Subsystem integration | 6 | Not yet reviewed as a topic |
| 12 | Implementation and qualification | 4 | Reviewed; detailed sequencing and acceptance open |

Next discussion: Topic 05 or 04, then 06. See the dated owner review in [decisions.md](decisions.md).
