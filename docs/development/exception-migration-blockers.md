# Exception migration: remaining work inventory (sprint 33)

This is a dependency-ordered engineering inventory, not a release scope reduction
or completion percentage. See [sprint 33](../design-migration/sprint-33.md),
[design decisions](../design-migration/decisions.md) and the [full roadmap](../roadmap.md).
The starting point for the inventory is implementation commit `ef323e36`.

## Compiler evidence

Clang 17, C++20, Linux, strict warnings, full `lo6rs/lo6rs.hpp` umbrella,
`-fno-exceptions -fno-rtti -ferror-limit=0 -fsyntax-only`: fails. The first
failure remains `reflection/type.hpp:30`, the descriptor class accessor.
The same umbrella with RTTI disabled but compiler exceptions available passes.
The final uncapped scan reports 124 affected LO6RS headers,
1,606 unique header/line error locations (2,157 distinct header/line/message
combinations), including 982 distinct lines with explicit disabled-`throw`
diagnostics and 49 with disabled-`try` diagnostics. The exact same parser on
the sprint 32 transcript yields 127 headers, 1,748 locations, 2,402 combinations,
1,079 throw lines and 49 try lines. Template expansion, macro attribution,
dependency cascades and uninstantiated/conditionally excluded code limit this
inventory: these are not counts of independent bugs, nor a completion percentage.
The full transcript, parser and per-header TSV are delivered in the verification
archive. No operational feature is excluded to make the full probe pass.

| Targeted header | Sprint 32 throw / try | Sprint 33 throw / try |
|---|---:|---:|
| `serialization/record_layout.hpp` | 70 / 10 | 69 / 10 |
| `binary/class_dictionary.hpp` | 41 / 0 | 27 / 0 |
| `binary/plan.hpp` | 40 / 0 | 0 / 0 |
| `stream/ordered_lines.hpp` | 40 / 0 | 0 / 0 |
| `binary/header.hpp` | 2 / 0 | 0 / 0 |

No diagnostic sites in the three cleared headers does not imply their legacy
consumers or custom extension contracts have migrated. Both narrow grammar and
plan/header suites actually run with exceptions and RTTI disabled. The user
recommends using diagnostic concentration as a starting point for prioritization.
The highest remaining concentrations are:

| Header (relative to `include/lo6rs/`) | Throw lines | Try lines |
|---|---:|---:|
| `serialization/record_layout.hpp` | 69 | 10 |
| `reflection/class_info.hpp` | 37 | 0 |
| `stream/record_values.hpp` | 32 | 0 |
| `reflection/native_type.hpp` | 29 | 0 |
| `reflection/type.hpp` | 29 | 0 |
| `serialization/object_write.hpp` | 28 | 0 |
| `binary/class_dictionary.hpp` | 27 | 0 |
| `stream/record_layout.hpp` | 23 | 2 |
| `binary/document.hpp` | 24 | 0 |
| `scripting/session.hpp` | 23 | 0 |
| `serialization/modes.hpp` | 23 | 0 |
| `binary/document_transport.hpp` | 21 | 1 |
| `scripting/detail/value_conversion.hpp` | 22 | 0 |
| `detail/runtime_class_impl.hpp` | 21 | 0 |
| `serialization/supplementary_metadata.hpp` | 18 | 1 |
| `stream/document.hpp` | 19 | 0 |
| `resources/basic_list.hpp` | 17 | 1 |
| `serialization/object_read.hpp` | 11 | 7 |

## Dependency-ordered work

1. **Foundation and class identity (owner decision Q11.06).** Ordinary class
   identity is infallible and normal class info is statically initialized;
   those decisions are settled. `reflection/type.hpp` uses `g_pDescriptorClass`,
   `error.hpp` uses `g_pErrorClassAccessor`, with special bootstrap/provider
   paths in the full reflection layer. In particular, the disabled diagnostic
   fallback currently terminates; it is not the desired final architecture.
   Sprint 29 experimentally proved a narrow diagnostic TU can link real
   metadata with a foundation TU and memory provider, without application
   metadata schema, but omitting either failed. Sprint 30 removed separate
   heap allocation for fixed class-info objects, not variable metadata/registry
   allocation. Obtain explicit approval if changing the current narrow
   provider-free source/linkage contract; recommend the small foundation target
   automatically linked by normal CMake consumption. Otherwise separate the
   foundational ABI and variable metadata more deeply. Keep the narrow
   declaration/standalone probes and prove cross-TU startup ordering,
   descriptor class identity and diagnostics without nullable identity,
   throwing or terminating accessors. Complete persistent accessor audit.
2. **Reflection and semantic contracts.** Remove throwing virtual defaults
   and migrate actual `CType`, native type, property, class-info, registration,
   runtime class and lifetime consumers. Finish enum, compound/container,
   object/list/resource reference, managed setter, schema validation,
   retained descriptor/index and registry ownership contracts. Resource load,
   retention, purge, catalogs and collection ownership must propagate results.
   Distinguish unsupported capabilities from operational errors; preserve
   independent validation and diagnostic source-site propagation.
3. **Reflected object/graph/tree transactions.** Sprint 32 connects ordinary
   staged native body results and graph scheduling/completion to rollback.
   Remaining `object_read.hpp` paths include `CAssetReadScope`, class-body
   dispatch, translation and custom payloads, Binary inline dispatch,
   dynamic schema/section and bag publication, retained generic data,
   unknown population recovery, and finalization. Native direct reference
   bindings are not traversal (`RESULT_DIRECT_BINDINGS_ONLY`,
   `supportsResultIO`, `CContext` execution `m_readObjectEdge`,
   `m_readGraphReference` and read-object-value callbacks). Convert these
   contracts through graph and tree reads, unknown base inference and final
   definition publication. Graph entry and custom-body continuation still
   adapt errors to exceptions. Complete read/write and rollback of tree,
   graph, inline/embedded and polymorphic values; preserve independent
   restoration after failure and both primary/restoration diagnostics.
   Validate owning cycles, aliases, forward refs, unknown/shim authority,
   failed staging and publication without mutation, and cleanup under
   actual disabled compilation. Prefer replacement and atomic publication.
4. **Erased/configured format and document chains.** Sprint 33 migrated native
   structural publication, ordered-line grammar, Binary planning/default header
   and physical class-dictionary sections. Outer sessions, reflected dictionary
   reconciliation, legacy custom header codecs, erased record and value consumers
   remain. Finish generic field,
   record-layout, ordered-line, record-value, custom format and section
   virtual interfaces (read and write), compiled plans and dispatch,
   Binary dictionary and document transport/session, Wire and Text
   configured class bodies, graph envelope writer and document suffix,
   external sections/codecs and actual asset publication. Preserve physical
   layout, partial irreversible I/O documentation, source context, and
   custom format extension points. Prioritize connected transactions over
   adding stand-alone helpers.
5. **Editing, resources, scripting and remaining adapters.** Migrate editor
   paths/history and transaction consumers, runtime and script sessions,
   native function invocation/argument conversion, optional script-language
   bridges and resource/catalog/VFS boundaries. Preserve native language
   error translation and independent ILCPL. Retire `CLegacyException` and
   temporary `LO6RS_HAS_EXCEPTIONS` adapters as consumers migrate; optional
   throwing APIs must be absent with `LO6RS_ENABLE_EXCEPTIONS=0`. Test
   enabled, passive and actual-disabled virtual dispatch and equivalent
   diagnostic type, causal context and source-site throwing behavior.
6. **Qualification and enforcement.** No full disabled-core pass yet.
   Rebuild all operational tests, actual disabled source/install and umbrella
   contracts, GCC/Clang/MSVC/Apple Clang, Release, ASan/UBSan and native SDK
   configurations; verify pinned clang-format/Doxygen and coverage evidence.
   Enforce actual disabled mode in existing CI lanes, retaining a native
   exception/RTTI wrapper lane. No new full CI jobs merely to multiply
   combinations. External green remains owner-confirmed `c00835f1`;
   obtain fresh CI logs. Interim 45-minute full CI, longer-term 10 minutes,
   comparable behavioral tests <=45 seconds; no speedup claim without data.
7. **Original acceptance and later roadmap (not all migration blockers).**
   Preserve R01–R25, reflection/serialization/editor/script requirements,
   ALife and private ZaxReadTest byte-faithful historical format reconstruction
   with generic configured infrastructure (opaque replay is not proof).
   Layered compatibility mappers and configurable named stream-block
   dispatch remain required, not finished. Keep private format research and
   game-specific data out of the public repo. Do not confuse narrow compiler
   qualification with complete application acceptance.

The next sprint should prioritize the largest remaining concentrations above,
including the metadata/virtual contract compile boundary, structural record and
record-value contracts, and complete their connected object/graph/tree and
document consumers. Do not infer progress percentages from lexical counts. A source/linkage decision materially affects the foundation
implementation; continued development alone is not approval of a new dependency.
