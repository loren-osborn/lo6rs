# Gates A–D evidence audit (2026-11-28)

> Historical record: native identifiers in older examples and quoted findings refer to the source revision being discussed. For current C++ spellings, see the [shared coding standard](development/coding-style.md) and current API guides. Persistent file and script names are unchanged by the C++ naming migration.

Scope: generic LO6RS release requirements in `release-plan.md` and the agreed
`design-decisions-2026-11-25.md`. This is a traceability record, not permission
to remove a requirement. Gate E, final publication policies, and authenticated
external historical integration are separate. R01–R03 were resolved on the recovered branch. This records pre-merge evidence, not post-merge qualification.

| Gate / obligation | Executable or documented evidence | Boundary / remaining evidence |
|---|---|---|
| A: ordinary Text and explicit legacy migration | `tests/formats.cpp`, `tests/merge_text.cpp`, `tests/merge_graph.cpp`, `examples/alife/tree_acceptance.cmake`, `tests/scene/acceptance.cmake` | Actual Git three-way tree merge and frozen legacy Maze migration are ALife acceptance cases; graph output does not promise tree mergeability. |
| A: stable logical enum/resource identity, strict input | `tests/static_enum.cpp`, `tests/resource_identity.cpp`, `tests/address_identity.cpp`, `tests/serialization_limits.cpp`, `tests/serialization_fuzz.cpp` | Wire remains name-based; it is not a network synchronization protocol. |
| B: shared class-qualified inference, narrowing, typed editing and rollback | `tests/unknown_inference.cpp`, `tests/unknown_definitions.cpp`, `tests/merge_text.cpp`, `tests/unknown_classes.cpp`, `tests/metadata_contract/main.cpp`, ALife | Capable structural scanners only; opaque values are not guessed to be typed references. Embedded native storage cannot be replaced with an unknown subtype. |
| B: opaque layout, identity context and authoritative restoration | `tests/unknown.cpp`, `tests/unknown_framed.cpp`, `tests/merge_text.cpp`, `tests/runtime_classes.cpp`, `tests/graph_rollback.cpp` | Known native values may be canonicalized; same-format opaque preservation is not whole-document or cross-format fidelity. Specialized unknown construction requires trustworthy external schema. |
| B: generated bridge abstraction and enforcement (R04) | `tests/generated_bridges.cpp`, `tests/build_contracts/unknown_*`, `tests/build_contracts/bridge_factory_negative.cpp`, `tests/build_contracts/final_inheritable_method.cpp`, `tests/runtime_dispatch.cpp`, examples and ALife | Header-visible signatures are required to compose automatically across TUs. Untyped root hints and manually supplied factories require runtime validation. |
| C: independent structure and scalar composition | `tests/build_contracts/custom.cpp`, `tests/contextual_sequence.cpp`, `tests/tree_sections.cpp`, `tests/parameterized_tree.cpp`, `tests/sectioned_graph.cpp`, `tests/unknown_framed.cpp`, source/installed consumer tests | Exact synthetic bytes, alternate class/property/reference organization, graph factory/body and field payloads, bounded sections and file-local resource dictionaries are distinct from authenticated external-format bytes. |
| C: property families and typed retention | `tests/associative.cpp`, `tests/images.cpp`, `tests/geometric_values.cpp`, `tests/dynamic_properties.cpp`, `tests/resource_collections.cpp`, `tests/memory/owned_value_failure.cpp`, ALife | Specialized GUI controls are not established by generic reflection/editing; actual GUI SDK verification remains separate. |
| C: runtime-owned layouts, metadata, trusted declarations and engine independence | `tests/runtime_layouts.cpp`, `tests/runtime_values.cpp`, `tests/runtime_classes.cpp`, `tests/script_class_declarations.cpp`, `tests/runtime_dispatch.cpp`, `tests/metadata_contract/main.cpp`, optional `tests/duktape.cpp` | Trusted callbacks are not a sandbox. Persistent engine-owned function handles, arbitrary native ABI synthesis, and general reentrancy are not established. |
| D: integrated runtime populations, resource retention, determinism, migration, recovery/edit | ALife four acceptance suites, `tests/scene/acceptance.cmake`, ordinary demo round trips | Runtime turnover checks world membership, 256 generations, expiration and retention balance; unresolved objects are not simulated. |
| D: provider lifetime and failure behavior | `tests/memory/`, `tests/graph_rollback.cpp`, `tests/catalog_loading.cpp`, `tests/catalog_mutations.cpp`, `tests/editor_transactions.cpp`, `tests/build_contracts/`, packaging consumers | Providers are link-selected and must survive their consumers. Shared owning cycles in arbitrary application code are not a garbage collection contract. Throwing external native side effects cannot be guaranteed transactional. |
| D: public API and documentation audit | `runtime-classes.md`, `serialization.md`, `unknown-recovery.md`, `metadata-contract.md`, `roadmap.md`, `release-plan.md`, `research/continuation-prompt.md` | Record tested revisions and remaining limitations; no promise of arbitrary external layouts, universal platform support, or final release API freeze. |

## Pre-merge integration evidence

Source checkpoint `baa6943`: clean engine-free GCC 14.2 C++20 Linux Debug
build (`-O0 -g0`), **172/172 CTest entries passed**, 100.37 s. Includes all
four ALife suites, fuzz smoke, source and installed consumers and negative
build contracts. The owned-value failure sweep separately passed 179
injections across five codecs. Optional Duktape/ncurses tests passed 3/3
and Duktape-enabled ALife passed 4/4. Cross-TU native bridge tests passed
Clang 17 and GCC optimized/LTO; the optimized missing-custom-symbol test
failed linkage as required. See `verification-history.md` for the exact
configurations.

Gate A exit evidence is met. The generic B and C acceptance obligations in the
release-plan gate table have executable evidence in the supported format
contracts; the R04 implementation and build-enforcement checks are verified.
Gate D pre-merge Linux integration run and focused API/provider/ownership audit
are complete. This is a generic A–D checkpoint, not closure of the separate
external C.1/C.2/C.5 workstream or final release qualification. Broader format
combinations and specialized GUI controls remain unverified as listed above.

## Evidence boundaries

- Synthetic exact-byte fixtures establish the generic extension boundary, not
  compatibility with historical files. The external C.1/C.2/C.5 workstream still
  requires a pinned authorized source revision, representative fixtures and
  executable validation. No new external information was acquired here.
- Gate D required a completed integration test run, recorded above for the pre-merge checkpoint;
  selected successes and successful compilation alone do not establish that run.
  Further platform and release qualification is Gate E work.
- The public native bridge contract has source changes for exceptional definitions:
  at this pre-merge checkpoint a custom promise was unconditional and nonrecoverable declarations
  could not be ordinary non-final pointer targets. The reconciliation moves those requirements to explicit permissive targets. Normal class declarations
  and their serialized representations do not change. Header visibility is needed
  for automatic inherited override composition, not duplicate declarations.
- The review of existing documentation corrected stale descriptions of inferred
  metadata and bridge construction, not the governing scope. Final publication,
  platform/SDK qualification and license audits are Gate E work.

## Ownership / extension review

- `memory.hpp` deliberately keeps the PMR adapter alive through static teardown;
  `memory::share` allocates the control block through the linked provider and
  retains the native deletion contract. The application must keep its provider
  callable during static initialization and destruction. Exact-type
  `memory::UniquePtr` is not a polymorphic deletion mechanism.
- `CObjectView` and `CReflectedPropertyView` validate object lifetime and
  read-only status; retained boxed values are copies and raw view addresses
  are borrowed until mutation or destruction. Inferred values do not expose
  writable native addresses. Runtime-owned slots retain their descriptors and
  ordinary reference ownership; opaque evidence does not become a native
  resource edge without a validated typed interpretation.
- Native descriptors and authoritative runtime definitions are permanent and
  append-only; runtime registration is not a concurrent plugin/unload API.
  Application callbacks must own their captured state or use checked weak
  handles. A serialized class name is not permission to execute code.
- Structural hooks must preserve exactly-once ordinary reflection or explicitly
  supported staged reconstruction, forward the bounded Context, and reject
  unknown layouts whose framing or identity cannot be recovered. The synthetic
  sectioned graph and framed opaque tests exercise these independent capabilities.
- The ordinary examples and ALife no longer declare generated bridge types or
  authorize placeholder implementation descriptors. Explicit exceptional
  factories remain in targeted test fixtures to verify that supported path.
