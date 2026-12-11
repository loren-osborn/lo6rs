# Documentation and comprehensibility review — December 10, 2026

## Active direction

The owner requested one final important development increment, followed by a
pause for documentation and comprehensibility. The named-slot feature commit
`3e869f1a` is that boundary. Resume feature work only on the owner's direction.
This is a review and stabilization period, not a change to the agreed scope,
release criteria, semantics, or priorities. Read the [current goals and roadmap](current-goals-and-roadmap.md)
and [named-slot handoff](named-record-slots-handoff.md) for the retained feature
work. No numerical coverage targets or new coverage machinery are implied.

## Initial findings and completed navigation improvements

Source inspection of the current guides found the following concrete issues:

| Finding | Initial disposition |
|---|---|
| The ordered-record guide was 1,542 lines / 82,713 bytes and introduced recursion and owning records before the first complete native record. | Reordered existing sections to present the basic example first and added a recommended reading path. Existing headings, anchors and compiled program contents are retained. |
| The index still described structural reflection as value-only despite the explicit owning APIs. | Corrected the description and linked the new focused named-slot guide. |
| The status and release-plan introductions still described direct contextual owning parents as wholly open. | Updated them to distinguish the qualified direct native shared subset from remaining storage, graph, and consumer acceptance. |
| The stream-format guide was 2,706 lines / 166,101 bytes, the serialization guide 1,071 lines / 86,187 bytes, and the semantic-types guide 971 lines / 53,111 bytes. | Review the readers' tasks and prerequisites before moving content. Size is evidence for inspection, not a mechanical splitting threshold. |
| The reflected record adapter was 1,182 lines and handles eligibility, staging, validation, contextual fields, metadata, native ownership and multiple entry points. | Trace its contracts and responsibilities in the source pass. Do not split cohesive code or rename APIs solely to meet a line-count target. |

The new [named-slot tutorial](../named-record-slots.md) is deliberately a
separate focused guide. It includes a complete, compiled example, error
behavior, independent name/class discriminators, and explicit limitations.
The first documentation-only pass does not claim that the rest of the library
or generated API reference has been audited.

## Review sequence

1. **First-use experience.** Follow the README and [quick start](../quickstart.md)
   as a new consumer. Build and link an installed consumer with the correct
   allocator/metadata providers; test a small reflected object, an ordinary
   serialization round trip and property editing. Ensure the minimum CMake,
   compiler, provider and optional-dependency requirements are discoverable.
2. **Conceptual model and naming.** Explain CObject, CClassInfo, CProperty,
   CType, native invocation/ILCPL, value lists/maps, resource retention and
   dynamic/runtime/retained metadata in dependency order. Check native versus
   semantic types, Type suffix direction, ownership terminology, index/name
   contracts and historical compatibility descriptors. Log API inconsistencies
   for owner review rather than silently change persistent identities.
3. **Persistence by task.** Give readers a clear choice of native direct/tree/
   graph document, named application mode, ordered structural body, contextual
   shim, and portable component profile. Separate semantic property definition,
   physical value codec, layout and document policy. Distinguish default native
   behavior from experimental opt-in mechanisms. Show what identity and
   information each representation preserves, and when it must reject.
4. **Advanced workflows.** Audit recursive, nullable and polymorphic bodies,
   dependent metadata, mixed bit/byte operations, external reader knowledge,
   supplementary data, resource names, runtime classes, editor and scripting
   integrations. Provide small complete programs before exhaustive component
   inventories. Document limitations, failure/rollback behavior, bounds and
   nonseekable I/O explicitly.
5. **Source and reference.** Map public entry points to implementation and tests;
   verify header isolation, responsibilities, naming, ownership and errors.
   Consolidate duplicated explanations, not necessary distinctions. Add
   explanatory comments or propose scoped refactoring when they reduce actual
   conceptual burden. Regenerate pinned Doxygen reference and verify its
   freshness when the required tools are available. Keep internal and historical
   documents distinct from current public guides.
6. **Independent validation.** Compile published examples exactly as written,
   test malformed input and rollback, verify installed-package use, internal
   links/anchors and guide inventories. Run strict tests relevant to any changes,
   preserve existing fixtures, and record full CI, SDK and sanitizer status
   accurately. Make a short remaining-findings list for owner review.

## Exit criteria for this review phase

- A new developer can follow a short, task-oriented path from build/install to
  a reflected object and then select a persistence/editing/resource workflow.
- The key architecture choices and error/ownership contracts are understandable
  without reading implementation files or historical development logs.
- Every advertised public feature is connected to a current example or tested
  contract; unsupported or experimental scope is explicit. Plans are never
  presented as implemented merely because a roadmap mentions them.
- Examples compile, links and anchors work, and the source/reference map agrees
  with actual declarations. Pinned formatting/reference checks and external
  CI are reported as passed only if run successfully.
- Findings that would require breaking or substantive API changes are separated
  from the documentation cleanup for owner review. The owner decides when to
  resume the existing feature roadmap.
