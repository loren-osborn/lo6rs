# Exception migration: remaining work inventory (sprint 36)

This is a dependency-ordered engineering inventory, not a release scope reduction
or completion percentage. See [sprint 36](../design-migration/sprint-36.md),
[design decisions](../design-migration/decisions.md) and the [full roadmap](../roadmap.md).

## Current prioritized inventory

See the [per-header exception inventory](../exception-migration-inventory.csv)
measured on commit `16d6b4bd` (2026-12-16). It includes all 334 tracked LO6RS
headers, excluding ILCPL, tests, and generated documentation. The sortable
subsystem prefix is a recommended dependency-oriented migration order, starting
with LO6RS core. Within each subsystem, rows are ordered by descending
preprocessed disabled-mode `try`, `catch`, and `throw` counts, then by the same
raw source counts and header name.

The source counts approximate lexical keyword occurrences, excluding comments
and string/character literals. The disabled counts use the preprocessed
`lo6rs/lo6rs.hpp` umbrella with GCC 14.2, C++20,
`-DLO6RS_ENABLE_EXCEPTIONS=0 -fno-exceptions -fno-rtti`, including its 281
reached LO6RS headers. The corresponding syntax-only probe
(`-fmax-errors=0`) reported 1,069 distinct header/line error locations in 98
headers. Counts of zero for headers not reached by the umbrella do not
establish disabled-mode compatibility. Diagnostics may cascade; absence of
exception keywords does not establish that all callers or virtual interfaces
have migrated.

The historical Sprint 36 checkpoint below was measured on implementation
commit `dc636d3e`.

## Compiler evidence

This environment supplies GCC 14.2, not Clang 17. The identical GCC
C++20 umbrella probes before/after, using
`-fno-exceptions -fno-rtti -fmax-errors=0 -fsyntax-only`, report:

| Metric | Sprint 35 (GCC) | Sprint 36 (GCC) |
|---|---:|---:|
| Headers with errors | 93 | 92 |
| Unique header/line error locations | 1101 | 1096 |
| Distinct header/line/message combinations | 1198 | 1192 |
| Total header error messages | 1266 | 1260 |

GCC first rejects `reflection/type.hpp:122`. GCC suppresses repeated
exception-disabled diagnostics and is not directly comparable with the
prior Clang counts. The last comparable Clang 17 scan (sprint 35) had
960 rejected throw and 22 rejected try locations, 123 affected headers.
New Clang metrics must be obtained before claiming an updated global count.
Dependency cascades and template expansion limit both metrics.

Targeted source inventory (previously diagnosed active locations):

| Header | Try before | Try after |
|---|---:|---:|
| editor/command_model.hpp | 3 | 0 |
| graph/read_session.hpp | 2 | 0 |

Graph consumes shared result-driven population rollback; a guarded legacy
nested-exception policy preserves historical catches. Editor command
grammar and native codec rendering report outcomes, with still-legacy
session actions, lookup and custom codecs using the existing guarded bridge.
These five previously rejected locations are gone; the replacement nested
handler is explicitly compiler-enabled. Actual-disabled core remains red.

## Remaining try/catch priorities

Owner continues to prioritize `try`/`catch` concentrations first. The
remaining headers from the prior Clang ranking (not a fresh Clang scan):

| Header (relative to `include/lo6rs/`) | Try lines | Throw lines |
|---|---:|---:|
| `stream/record_layout.hpp` | 2 | 23 |
| `stream/bit_record_values.hpp` | 2 | 10 |
| `binary/document_transport.hpp` | 1 | 21 |
| `serialization/supplementary_metadata.hpp` | 1 | 18 |
| `resources/basic_list.hpp` | 1 | 17 |
| `serialization/text_dynamic_extension.hpp` | 1 | 13 |
| `detail/object_traversal.hpp` | 1 | 12 |
| `graph/inline_write.hpp` | 1 | 9 |
| `reflection/array.hpp` | 1 | 7 |
| `resources/index.hpp` | 1 | 5 |
| `reflection/scalar_types.hpp` | 1 | 4 |
| `resources/detail/name_directory.hpp` | 1 | 4 |
| `resources/borrow.hpp` | 1 | 2 |
| `serialization/recovered_metadata.hpp` | 1 | 0 |
| `serialization/recovery_candidates.hpp` | 1 | 0 |

Largest direct throw concentrations (secondary priority):

| Header | Throw lines | Try lines |
|---|---:|---:|
| `serialization/record_layout.hpp` | 60 | 0 |
| `reflection/class_info.hpp` | 37 | 0 |
| `stream/record_values.hpp` | 32 | 0 |
| `reflection/native_type.hpp` | 29 | 0 |
| `reflection/type.hpp` | 29 | 0 |
| `serialization/object_write.hpp` | 28 | 0 |
| `binary/class_dictionary.hpp` | 27 | 0 |
| `binary/document.hpp` | 24 | 0 |
| `scripting/session.hpp` | 23 | 0 |
| `serialization/modes.hpp` | 23 | 0 |
| `stream/record_layout.hpp` | 23 | 2 |
| `scripting/detail/value_conversion.hpp` | 22 | 0 |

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
3. **Reflected object/graph/tree transactions.** Sprint 35 shares result-native
   publication and snapshot restoration across direct and structural readers;
   graph rollback uses the same snapshot operation. Sprint 36 connects graph
   population and document completion through shared result-driven rollback.
   The outer asset/graph entry adapter and remaining result-incomplete callbacks
   still need migration. Sprint 32 connects ordinary
   staged native body results and graph scheduling/completion to rollback.
   Sprint 34 connects speculative Text/Binary candidate reads to native results,
   preserving nonmatch versus operational failure. Remaining `object_read.hpp` paths include `CAssetReadScope`, class-body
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
5. **Editing, resources, scripting and remaining adapters.** Sprint 35 connects
   editor snapshots, managed assignments and history replay to result-driven
   rollback, retaining primary/restoration failure evidence. Sprint 36 connects command operand grammar and result-native rendering to
   the command model. The public editor session action APIs, contextual lookup,
   legacy codecs and command action dispatch remain transitional. Migrate remaining editor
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

Next prioritize stream record layout and bit record values (2 prior Clang
try sites each). Follow with the
single-site headers, and continue the high-density throw/capability work.
Preserve actual operational paths, independent rollback and both diagnostics;
remove legacy adapters as their consumers migrate. Q11.06 remains open;
continued development alone does not approve new linkage.
