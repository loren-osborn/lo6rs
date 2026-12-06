# Cohesion review of sources above 200 lines

> Historical record: native identifiers in older examples and quoted findings refer to the source revision being discussed. For current C++ spellings, see the [shared coding standard](coding-style.md) and current API guides. Persistent file and script names are unchanged by the C++ naming migration.

This is the checkpoint 21 targeted review of the existing source inventory. It
records a decision for each file above the preferred size, based on its declaration
and responsibility boundaries, fixture relationships and relevant implementation
paths. It is not a claim of a fresh line-by-line correctness audit of every file.
No size-only splits are required; the 500-line upper limit remains in force.
Future CType and hashing work is outside the [completion plan](understandability-completion.md).

## Reviewed inventory

| Source | Lines | Decision | Rationale |
|---|---:|---|---|
| `examples/alife/main.cpp` | 270 | Keep | One command dispatcher owns argument validation, script host lifetime and exit diagnostics; already delegates scenario and kernel work. A future command registry is not needed for clarity. |
| `examples/alife/model/reflection.cpp` | 239 | Keep | Keep schema registration and generated bridge ordering together. Splitting static publication across translation units risks changing observed metadata order. |
| `examples/alife/tests/local_contracts.cpp` | 218 | Keep | Small local acceptance and allocation contracts share a runner and reflected fixtures; no production dependency. |
| `examples/alife/tests/replay.cpp` | 454 | Keep | Sequential catalog, migration, round-trip and replay scenario; retains identity, resource and checkpoint witnesses in one scope. Extract only if a genuinely reusable fixture emerges. |
| `examples/alife/tests/reproduction.cpp` | 311 | Keep | Common native reproductive fixture and progression checks; shared world and RNG lifetime make the scenario easier to follow together. |
| `examples/demo.cpp` | 217 | Keep | Self-contained example teaches custom codecs, catalogs, reflection and optional scripting in one compilation unit. |
| `examples/scene.cpp` | 202 | Keep | Small standalone scene tool with model, command dispatch and application-specific I/O; a source split would make the tutorial harder to reproduce. |
| `include/lo6rs/binary/class_dictionary.hpp` | 341 | Keep | Dictionary publication, parent ordering, layout decoding, schema reconciliation and retained provenance share one state owner. |
| `include/lo6rs/binary/document.hpp` | 378 | Keep | Public compiled Binary profile and its single-operation physical scope centralize transport, provenance and validation. |
| `include/lo6rs/binary/plan.hpp` | 209 | Keep | One validation/compilation boundary for section layout and selected scalar components; do not distribute configuration precedence across codecs. |
| `include/lo6rs/binary/session.hpp` | 255 | Keep | Owns dictionaries and physical document services; section dispatch, recovery provenance and string/identity operations depend on that lifetime. |
| `include/lo6rs/bitfield.hpp` | 235 | Defer design | Field descriptor, packed-value validation and codecs are one family. Future CSubField and CType hierarchy discussion is explicitly deferred. |
| `include/lo6rs/configured_stream.hpp` | 347 | Keep | Contains compiled stream profile and common document facade. The latter is a natural optional future boundary, but separating it now would add navigation churn without eliminating policy duplication. |
| `include/lo6rs/detail/merge_text_graph.hpp` | 232 | Keep | Inline reference spelling, graph scanner and opaque re-emission share one lexical grammar and bounded traversal. |
| `include/lo6rs/detail/runtime_class_impl.hpp` | 314 | Keep | Runtime definition, bridge storage, dispatch and generated signature machinery have tight template dependencies; future type-system work may justify separating the generation layer, not a file-size-only split. |
| `include/lo6rs/formats/factory.hpp` | 248 | Keep | One compile-time Format factory resolves every paired hook and capability; keep the precedence and static assertions in one place. |
| `include/lo6rs/formats/legacy_text.hpp` | 219 | Keep | Frozen counted textual grammar and layout capture; splitting its scanner/grammar togetherness risks compatibility churn. |
| `include/lo6rs/formats/text_evidence.hpp` | 204 | Keep | Generic parser and exact decimal/lexical equivalence implement the same lossless evidence contract; the lexical parser can be extracted if another grammar actually needs it. |
| `include/lo6rs/graph/read_session.hpp` | 338 | Keep | One unpublished graph transaction owns directory, population, relationships and rollback; named stages already provide navigation. |
| `include/lo6rs/image.hpp` | 264 | Keep | Public byte buffer/image values, constraints, physical codecs and descriptors form one self-contained optional value family. |
| `include/lo6rs/localization.hpp` | 245 | Keep | Localized key, extraction scope, translation codec and language-pack contract are a small cohesive facility. Keep executable example as entry point. |
| `include/lo6rs/metadata.hpp` | 305 | Keep | Read-only reflected projection owns its generated nodes and projection helpers; not the future full self-reflection design. |
| `include/lo6rs/reflection/class_info.hpp` | 355 | Keep | Stable descriptor builder, publication guards, inherited members and default construction checks; trailing CObject-dependent definitions resolve complete-type constraints. No CType redesign here. |
| `include/lo6rs/reflection/macros.hpp` | 205 | Keep | Class and generated bridge macro grammar needs one readable reference; avoid splitting mutually dependent preprocessor definitions. |
| `include/lo6rs/reflection/native_type.hpp` | 263 | Defer design | Native lifetime, boxed value operations, portability traits and canonical descriptor factories are tightly related. Future native-binding split requires owner's CType design. |
| `include/lo6rs/reflection/type.hpp` | 249 | Defer design | Broad existing CType virtual interface remains unchanged; capability/realization architecture reserved for owner-led design. |
| `include/lo6rs/resources/basic_list.hpp` | 389 | Keep | One catalog owns slot/name publication, retention, loading and purge. Existing name-directory and cycle-collector components already isolate independent responsibilities. |
| `include/lo6rs/script_class_declarations.hpp` | 203 | Refactored | Named borrowed protocol records and separate property/method assembly now make publication order explicit; no new script protocol or eager validation. |
| `include/lo6rs/scripting/session.hpp` | 205 | Keep | Coordinates value conversions, object bindings and callable registration; engine-neutral implementation helpers already separated. |
| `include/lo6rs/serialization/object_read.hpp` | 266 | Refactored | One staged destination transaction; common native snapshot operation extracted, keep commit/rollback order and deferred recovery together. |
| `include/lo6rs/serialization/object_write.hpp` | 226 | Keep | One object body chooses selected fields, retained order, dynamic and opaque output; consistent physical framing within the function matters. |
| `include/lo6rs/serialization/population.hpp` | 272 | Refactored | Named discovery, population, metadata, proof and publication phases; privileged final-storage discovery stays with population builder. |
| `include/lo6rs/stream/fields.hpp` | 300 | Keep | Frame strategy family and shared checked callback/budget helpers; useful to compare positional, fixed, length, delimiter and quoted frames in one header. |
| `include/lo6rs/stream/strings.hpp` | 212 | Keep | String encoding strategies share a narrow interface and factories. Splitting each strategy would increase jumps for implementers choosing an encoding. |
| `src/duktape.cpp` | 338 | Keep | Engine stack and protected call/lifetime implementation; shared JS protocol and ABI primitives already extracted. |
| `src/lua.cpp` | 340 | Keep | Lua userdata stack, registry and retained handle lifetime stay specific to Lua; shared semantic Session beneath it. |
| `src/node.cpp` | 386 | Keep | Node realm, handle scopes, callback finalization and rooted values; common JS bridge already shared with Duktape. |
| `tests/associative.cpp` | 251 | Keep | One mapped/ordered collection fixture demonstrates codec, reflection and editing behavior across formats. |
| `tests/catalogs.cpp` | 269 | Keep | Catalog dependency and purge cases share retained resource setup and lifecycle assertions. |
| `tests/context_contract.cpp` | 252 | Keep | Named independent Context and plan cases including component mode queries and operation isolation. |
| `tests/contextual_sequence.cpp` | 308 | Keep | Synthetic context-dependent sequence and class framing fixture couples hand-authored byte witnesses with extension hooks. |
| `tests/contracts/catalog.cpp` | 242 | Keep | Shared catalog contract fixture with individually selected cases; preserve CTest case names and local ownership. |
| `tests/contracts/object.cpp` | 295 | Keep | Shared native model with independently selected serialization/reflection cases. |
| `tests/dynamic_properties.cpp` | 272 | Keep | Dynamic bag schema, assignment, reflection, codec and editing acceptance on the same native fixture. |
| `tests/generated_bridges.cpp` | 248 | Keep | Macro declarations, inherited runtime contracts, strict/permissive link promises and recovery reuse the same class set. |
| `tests/graph.cpp` | 206 | Keep | One graph identity fixture covers embedded aliases, native relationships and round trips; already named separate alias test. |
| `tests/memory/main.cpp` | 338 | Keep | One instrumented provider runner selects independent allocation/lifetime cases. Case extraction optional if new families grow, no requirement now. |
| `tests/memory/pmr.cpp` | 437 | Keep | Provider setup and per-format allocation witnesses share one process-isolated runner. Future split of PMR case families may help if expanded. |
| `tests/metadata_contract/main.cpp` | 289 | Keep | Single custom metadata provider and native/runtime/recovery expectations; keep publication checks in one fixture. |
| `tests/object_traversal.cpp` | 243 | Keep | Named topology, relationship and external binding cases share native fixture and compare formats. |
| `tests/parameterized_tree.cpp` | 340 | Keep | Independent format hook implementations next to literal construction/body/rejection witnesses; no need separate test ABI. |
| `tests/resource_collections.cpp` | 204 | Keep | Nonassignable retaining collection replacement, failure injection and integrated reflected owner share one catalog setup. |
| `tests/runtime_classes.cpp` | 337 | Keep | Two-process produce/consume and literal recovery fixtures use shared runtime class definitions; preserve fresh registry process boundary. |
| `tests/runtime_dispatch.cpp` | 240 | Keep | Native bridge signatures and dispatch success/failure cases need the same reflected methods. |
| `tests/runtime_layouts.cpp` | 348 | Keep | Two-process authoritative layout/default/slot and failure contracts share bridge classes and instrumented provider. |
| `tests/script_class_declarations.cpp` | 214 | Keep | Two-process protocol declaration and on-demand definition test; malformed cases and metadata provider tied to same native class. |
| `tests/semantic_defaults.cpp` | 242 | Keep | Scalar, enum, packed and parameter defaults test a shared native fixture. Future type-design tests remain separate. |
| `tests/serialization_fuzz.cpp` | 414 | Keep | Seed generation, bounded parser exercise and fuzz entry point are already named; retain exact corpus and failure diagnostics. |
| `tests/source_consumer/main.cpp` | 228 | Keep | Independent consumer owns allocation providers and demonstrates custom configured formats, with other checks already separate TUs. |
| `tests/stream_profiles.cpp` | 334 | Keep | Named physical-profile cases share custom grammar and nonseekable fixture; exact witnesses remain local. |
| `tests/unknown_classes.cpp` | 284 | Keep | Related native bases, explicit placeholder and authoritative restoration use one fixture. |
| `tests/unknown_definitions.cpp` | 387 | Keep | Population, proof, typed editing and round-trip checks share the recovered state. Natural future split if expanded, no test weakening or lifetime change now. |
| `tests/unknown_framed.cpp` | 393 | Keep | Synthetic physical format hooks, custom equivalence proofs and retained identity provenance share exact bytes; named staged recovery case. |
| `tests/unknown_inference.cpp` | 207 | Keep | Whole-population native-base constraints and incompatible relationship checks use one explicit model. |

All 64 files have an individual cohesion disposition. Total source files: 470; largest: 454 lines.
The three deferred type-design files are deliberately not treated as new implementation
obligations. Revisit a retained file if a new independent responsibility appears,
not merely because its line count crosses the preferred threshold.

The final comment-only documentation pass retains the same 470-file inventory
and 64 files above 200 lines; the largest remains 454 lines. No additional
cohesion exception is needed. Actual clang-format verification remains pending.
