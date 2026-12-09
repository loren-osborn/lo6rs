# Current source-cohesion review: preparation for the next clarity phase

Inventory at `44b45ca`, December 8, 2026. The previous [cohesion review](source-cohesion-review.md) remains historical evidence.
The original inventory prepares phase 6; phase 5 (documentation) is still active.
The dispositions below record five bounded extractions after the inventory.
Counts and the historical queue below retain their original baseline. File length is a review signal, not a target or a reason
to split a cohesive abstraction. Preserve public header paths, macro names,
serialized names, ABI expectations, exception/RTTI contracts, standalone
header checks, installed consumer behavior and regression tests.

## Inventory

Counts include tracked C++ headers and translation units in LO6RS `include/`,
`src/`, `tests/`, `examples/` and the corresponding ILCPL directories. Blank
and comment lines are included. Generated documentation, build products, SDK
headers and private notes are excluded.

| Area | Files | >200 lines | >250 lines |
|---|---:|---:|---:|
| ILCPL | 37 | 13 | 11 |
| LO6RS examples | 84 | 7 | 4 |
| LO6RS core and adapters | 250 | 57 | 37 |
| LO6RS tests | 243 | 51 | 37 |
| Total | 614 | 128 | 89 |

## First candidates to inspect

These are proposed boundaries, not an approved set of new public APIs or a
mechanical refactor prescription. Verify with tests before moving code.

| File | Candidate responsibility boundary | Qualification needed |
|---|---|---|
| `include/lo6rs/configured_stream.hpp` | Separate prepared native Text/Wire execution from the common variant-backed compiled-document facade; keep the existing public include as an umbrella. | Named modes, mixed-bit direct objects, independent headers, installed consumers, default bytes. |
| `include/lo6rs/physical_profiles.hpp` | Separate data-only reflected component definitions and registration from component preparation/registry and profile compilation. Prefer cohesive families over one header per component. | Portable-profile round trips, registry errors, exact golden bytes, Doxygen class registration links. |
| `include/lo6rs/binary/document.hpp` | Review operation/session setup, physical transport, and per-shape public operations; avoid duplicating the transaction boundary. | Direct/tree/forest/graph tests, routed/external sections, recovery and rollback. |
| `include/lo6rs/text_runtime_schema.hpp` | Separate envelope framing/revision policy from schema selection/installation and root-specific operation orchestration if the dependency direction permits. | Revision 7 optional sections, on-demand declarations, mismatch callback, strict/permissive loads. |
| `include/lo6rs/binary/class_dictionary.hpp` | Inspect schema layout computation and dictionary validation/encoding; distinguish logical catalog rules from physical I/O. | Inheritance, indexed identity, dictionary evidence, external providers, malformed records. |
| `embedded/ilcpl/include/ilcpl/native_function.hpp` | Review direct conversion/matching, native object argument and return ownership, signature binding and public function handle. Retain the current include and namespaces. | Normal and no-runtime standalone variants, overload/error and native ownership contracts. |
| `embedded/ilcpl/include/ilcpl/bindings/node.hpp` | Consider separating proxy/member callback handling and boundary value conversion from binding/session lifetime. Defer extraction until an actual Node SDK lane can qualify it. | Engine identity, retention, callback finalization, shared-state, Node SDK. |
| `tests/schema_definitions.cpp`, `tests/physical_profiles.cpp`, `tests/binary_schema_validation.cpp`, `tests/asset_context.cpp` | Review large collections of independent fixtures for family-specific source files; keep shared fixture classes and existing CTest invocation contracts intact. | No weakened assertions, registration/lifetime changes or omitted cases. |

## First extraction after the inventory

The former 462-line `configured_stream.hpp` is now a 161-line common document
facade plus the 310-line `stream/document.hpp`, which owns `StreamGrammar`,
`CStreamConfiguration`, `CCompiledStreamFormat` and its operation-local
session. The latter remains over 250 lines because preparation, session
lifetime and document execution are cohesive. Its definitions were moved
unchanged, rather than renamed or reimplemented. The old include remains
valid; the new header retains existing shared dependencies intentionally.
Both headers have first-include/repeated-include compile probes. This is a
bounded preview of phase 6, not a completion of either clarity phase.

## Second extraction after the inventory

`physical_profiles.hpp` formerly combined 1,319 lines of reflected records,
metadata registration, executable component factories, dependency resolution
and profile preparation. `physical/declarations.hpp` now contains the
reflected records and metadata definitions (669 lines). The original include
retains the prepared Binary policy, registry and executable preparation
(663 lines), and includes the declarations. The moved definitions and the
registry implementation are unchanged. This is a responsibility boundary,
not a line-count target: record definitions and their reflection metadata
remain together. The declaration header can be used independently of the
executable component registry. New characterization tests verify persistent
class identities, inheritance, property order and factory identity. The old
and new headers have first/repeated-include compile probes, and an independent
installed consumer verifies declaration construction.

## Third extraction after the inventory

The 588-line `binary/class_dictionary.hpp` now delegates physical metadata
strings, index selection and recursive type-shape I/O to the 70-line
`binary/class_metadata_codec.hpp`. The dictionary retains its original state
and public methods (547 lines), including class identity, validation,
reconciliation and section orchestration. A borrowed codec uses the same
configuration, index and value session, including the shared string pool
when no dedicated metadata component is selected. The new first/repeated
include probe verifies that native `CObject` remains incomplete. The
characterization test compares embedded class record bytes against the
standalone stored dictionary codec, including inherited and nested types;
it passed before and after the extraction. Further dictionary splitting
should follow the logical reconciliation boundary, not a line count.

## Fourth extraction after the inventory

ILCPL's 560-line `native_function.hpp` now consists of a 114-line free-function
registration header, a 431-line `native_call.hpp` containing shared invocation
results, direct-value assessment, typed argument preparation and return
ownership, and a 36-line `prepared_call.hpp` containing the typed call seam.
The last header requires only standard C++ headers: application holders need
not use neutral boundary values, registries or signatures. The original header
continues to expose the same definitions and transitive interfaces. Namespace,
public class layouts and call semantics are unchanged; moved definitions are
identical. The shared machinery remains together for now because free and
member invocation, construction and native ownership use the same contracts.
Characterization tests verify native mutable and const reference results,
void and zero-argument calls, runtime member selection and propagation of
native exceptions to the adapter, with real disabled-runtime variants.
See the [native function guide](../../embedded/ilcpl/docs/native-functions.md).

## Fifth extraction after the inventory

The 630-line `binary/document.hpp` now delegates static knowledge planning
to `binary/reader_knowledge.hpp` (93 lines), leaving a 551-line prepared
format and document operation facade. The public `readerKnowledge()` method
retains the same contract. The moved algorithm is unchanged except for
indentation and explicit configuration/layout parameters. The new header
needs neither the native object definition nor reconstruction traversal.
Characterization tests cover a custom external mapping prerequisite, reordered
physical sections, no provider invocation during knowledge analysis, and
operation reuse after a failed read. The [Binary guide](../configured-binary.md#what-does-the-reader-need-to-know)
explains structural analysis separately from actual inspection and reading.

Disposition: retain the remaining document operation scope and its
`CSession` lifetime binding together for now. The session already owns
mutable dictionaries and per-document services, and `document_transport.hpp`
handles physical section placement separately. A further extraction of the
scope merely to shorten the facade would spread the transaction/lifetime
boundary across files without a demonstrated independent consumer. Review
logical class reconciliation and Text schema envelope boundaries next, then
prioritize concrete integration work rather than continuing cosmetic splits.

## Files exceeding 200 lines

This inventory is a work queue; every remaining file needs an individual
cohesion disposition. It is not a list of required splits.

### ILCPL

| Lines | File |
|---:|---|
| 873 | `embedded/ilcpl/include/ilcpl/bindings/node.hpp` |
| 560 | `embedded/ilcpl/include/ilcpl/native_function.hpp` |
| 414 | `embedded/ilcpl/include/ilcpl/conversions.hpp` |
| 414 | `embedded/ilcpl/include/ilcpl/callables.hpp` |
| 358 | `embedded/ilcpl/include/ilcpl/object_handles.hpp` |
| 342 | `embedded/ilcpl/tests/bindings/node_module.cpp` |
| 293 | `embedded/ilcpl/include/ilcpl/type_names.hpp` |
| 284 | `embedded/ilcpl/tests/native_ownership.cpp` |
| 275 | `embedded/ilcpl/include/ilcpl/overload.hpp` |
| 258 | `embedded/ilcpl/tests/overloads.cpp` |
| 257 | `embedded/ilcpl/include/ilcpl/native_classes.hpp` |
| 216 | `embedded/ilcpl/tests/conversions.cpp` |
| 208 | `embedded/ilcpl/tests/callables.cpp` |

### LO6RS examples

| Lines | File |
|---:|---|
| 472 | `examples/alife/tests/replay.cpp` |
| 324 | `examples/alife/tests/reproduction.cpp` |
| 284 | `examples/alife/main.cpp` |
| 271 | `examples/alife/model/reflection.cpp` |
| 220 | `examples/alife/tests/local_contracts.cpp` |
| 218 | `examples/demo.cpp` |
| 205 | `examples/scene.cpp` |

### LO6RS core and adapters

| Lines | File |
|---:|---|
| 1319 | `include/lo6rs/physical_profiles.hpp` |
| 630 | `include/lo6rs/binary/document.hpp` |
| 623 | `include/lo6rs/text_runtime_schema.hpp` |
| 588 | `include/lo6rs/binary/class_dictionary.hpp` |
| 540 | `include/lo6rs/reflection/class_info.hpp` |
| 525 | `include/lo6rs/schema_definitions.hpp` |
| 469 | `include/lo6rs/formats/context.hpp` |
| 462 | `include/lo6rs/configured_stream.hpp` |
| 426 | `include/lo6rs/stream/wire_reconciliation_session.hpp` |
| 421 | `include/lo6rs/serialization/object_read.hpp` |
| 405 | `include/lo6rs/reflection/type.hpp` |
| 399 | `include/lo6rs/reflection/native_type.hpp` |
| 394 | `src/node.cpp` |
| 393 | `include/lo6rs/stream/fields.hpp` |
| 393 | `include/lo6rs/resources/basic_list.hpp` |
| 393 | `include/lo6rs/detail/text_class_layouts.hpp` |
| 368 | `include/lo6rs/binary/session.hpp` |
| 358 | `include/lo6rs/scripting/session.hpp` |
| 355 | `include/lo6rs/metadata.hpp` |
| 352 | `include/lo6rs/reflection/type_capability_bindings.hpp` |
| 352 | `include/lo6rs/detail/runtime_class_impl.hpp` |
| 348 | `include/lo6rs/reflection/method.hpp` |
| 343 | `src/lua.cpp` |
| 339 | `src/duktape.cpp` |
| 339 | `include/lo6rs/graph/read_session.hpp` |
| 314 | `include/lo6rs/binary/document_transport.hpp` |
| 311 | `include/lo6rs/serialization/population.hpp` |
| 309 | `include/lo6rs/self_reflection.hpp` |
| 304 | `include/lo6rs/scripting/detail/value_conversion.hpp` |
| 293 | `include/lo6rs/stream/bit_cursor.hpp` |
| 288 | `include/lo6rs/binary/plan.hpp` |
| 284 | `include/lo6rs/serialization/object_write.hpp` |
| 277 | `include/lo6rs/localization.hpp` |
| 276 | `include/lo6rs/stream/wire_dictionary.hpp` |
| 267 | `include/lo6rs/reflection/type_capabilities.hpp` |
| 265 | `include/lo6rs/image.hpp` |
| 253 | `include/lo6rs/bitfield.hpp` |
| 248 | `include/lo6rs/stream/numeric.hpp` |
| 248 | `include/lo6rs/formats/factory.hpp` |
| 246 | `include/lo6rs/stream/wire_reconciliation.hpp` |
| 245 | `include/lo6rs/reflection/macros.hpp` |
| 239 | `include/lo6rs/stream/unicode.hpp` |
| 232 | `include/lo6rs/detail/merge_text_graph.hpp` |
| 228 | `include/lo6rs/serialization/field_selection.hpp` |
| 227 | `include/lo6rs/stream/bit_stream.hpp` |
| 225 | `include/lo6rs/reflection/method_parameters.hpp` |
| 223 | `include/lo6rs/binary/resource_mapping_validation.hpp` |
| 220 | `include/lo6rs/serialization/asset_evidence.hpp` |
| 220 | `include/lo6rs/formats/legacy_text.hpp` |
| 219 | `include/lo6rs/stream/wire_mixed_session.hpp` |
| 218 | `include/lo6rs/stream/wire_reconciliation_dictionaries.hpp` |
| 216 | `include/lo6rs/stream/values.hpp` |
| 214 | `include/lo6rs/stream/strings.hpp` |
| 207 | `include/lo6rs/stream/wire_reconciliation_messages.hpp` |
| 207 | `include/lo6rs/script_class_declarations.hpp` |
| 205 | `include/lo6rs/formats/sequence.hpp` |
| 204 | `include/lo6rs/formats/text_evidence.hpp` |

### LO6RS tests

| Lines | File |
|---:|---|
| 1788 | `tests/schema_definitions.cpp` |
| 1508 | `tests/physical_profiles.cpp` |
| 914 | `tests/binary_schema_validation.cpp` |
| 777 | `tests/asset_context.cpp` |
| 477 | `tests/scripting.cpp` |
| 456 | `tests/numeric_encodings.cpp` |
| 450 | `tests/stream_profiles.cpp` |
| 447 | `tests/memory/pmr.cpp` |
| 416 | `tests/serialization_fuzz.cpp` |
| 415 | `tests/unknown_definitions.cpp` |
| 405 | `tests/unknown_framed.cpp` |
| 365 | `tests/context_contract.cpp` |
| 362 | `tests/memory/main.cpp` |
| 353 | `tests/runtime_layouts.cpp` |
| 347 | `tests/runtime_classes.cpp` |
| 345 | `tests/parameterized_tree.cpp` |
| 343 | `tests/semantic_defaults.cpp` |
| 334 | `tests/contracts/object.cpp` |
| 326 | `tests/metadata_contract/main.cpp` |
| 323 | `tests/self_reflection.cpp` |
| 319 | `tests/contextual_sequence.cpp` |
| 318 | `tests/runtime_dispatch.cpp` |
| 308 | `tests/graph_rollback.cpp` |
| 299 | `tests/unknown_classes.cpp` |
| 285 | `tests/bit_frames.cpp` |
| 279 | `tests/asset_catalogs.cpp` |
| 278 | `tests/dynamic_properties.cpp` |
| 275 | `tests/catalogs.cpp` |
| 265 | `tests/resource_mapping_validation.cpp` |
| 263 | `tests/contextual_overrides.cpp` |
| 259 | `tests/contracts/catalog.cpp` |
| 259 | `tests/associative.cpp` |
| 257 | `tests/runtime_values.cpp` |
| 254 | `tests/text_schema_configuration.cpp` |
| 254 | `tests/object_traversal.cpp` |
| 251 | `tests/generated_bridges.cpp` |
| 251 | `tests/bit_components.cpp` |
| 250 | `tests/binary_section_directory.cpp` |
| 247 | `tests/bit_cursor.cpp` |
| 239 | `tests/fallback_values.cpp` |
| 230 | `tests/source_consumer/main.cpp` |
| 222 | `tests/contracts/codec.cpp` |
| 218 | `tests/script_class_declarations.cpp` |
| 214 | `tests/javascript_conformance/shared_engines.cpp` |
| 213 | `tests/unknown_inference.cpp` |
| 212 | `tests/graph.cpp` |
| 206 | `tests/resource_collections.cpp` |
| 205 | `tests/merge_graph.cpp` |
| 205 | `tests/bit_stream.cpp` |
| 203 | `tests/unknown.cpp` |
| 201 | `tests/editor_transactions.cpp` |
