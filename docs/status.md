# Delivery scope and open work

> **Design update (2026-11-25):** See [agreed design direction](design-decisions-2026-11-25.md) for the next implementation requirements. This guide describes the existing baseline; newer requirements there may supersede it.

This is an independently implemented development baseline, not a completed production-grade engine or a reproduction of Velocity. The architecture and APIs are provisional and not yet stable. No original Velocity source or assets were used. No performance measurements are asserted.

| Area | Delivered | Outstanding |
|---|---|---|
| Class reflection | Macros, dual names, native access, single inheritance, eager parent/lazy cooperative accessor, pre-main tests; read-only metadata graph projection | Broader linker/platform verification, multiple inheritance if needed, direct live metadata self-reflection |
| Types | Bounds, scalar types, enum, copyable custom values, arrays, vectors, optional, class inline/pointer/reference semantics, list item, weak interning and nested native pointers | Full C++ type algebra, arbitrary cv/ref combinations, move-only values |
| Methods | Explicit native registration, checked invocation, argument/result types, const/reference handling, explicitly named overload bindings | Automatic overload selection, richer parameter metadata, arbitrary callbacks |
| Serialization | Standard streams, three formats, fourth-format example, pair completeness, per-class migration profiles and historical class names, owned cyclic polymorphic graph reconstruction with byte limits | Historical Velocity grammar/fixtures, unknown-field preservation, arbitrary cross-base schemas, inline-subobject identity, complete untrusted-input audit and network protocol integration |
| Lists | Typed stable slots, dual names, registry views, generic copy/insert/assign/erase and typed reference selection | Additional ownership/storage policies, reference invalidation/retention on deletion |
| Retention | Immutable DAG, leases, deferred eviction, rollback, diagnostic snapshots and exact-count graph-model tests | Concurrent/asynchronous loading, strong cycles, dynamic dependencies, broader policies and benchmarks |
| Editor | Injected backend, headless/stream, ncurses, mutable/const navigation, nested edits, collection mutation, compatible choices, shallow duplication, metadata inspection and undo | Rich toolkit-specific controls, deletion, graph-wide transactions, live metadata editing, Qt/ImGui SDK verification |
| JavaScript | Engine-neutral bridge, actual Duktape, recursive arrays/vectors, optional values, enum names, typed object and list references | Arbitrary custom and inline value marshaling, callbacks, untrusted execution security, alternative engines |
| Documentation | README, architecture guides, source examples, test specifications and integrated graph demo | API stability, broader tutorials and cross-platform packaging |

Decisions made provisionally: C++20, CMake, no third-party reflection dependency, header-oriented core, explicit ownership and leases, no required GUI, Duktape for available runtime, stream-based illustrative encodings. At this baseline no license had been selected; the owner has since agreed to a permissive MIT-style license compatible with ScummVM (see the design update; formal license file pending). The program-wide format configuration must be consistent across all TUs. Static archive participation needs explicit link anchors or equivalent build configuration. Neither arbitrary shared-library plugin ABIs nor GUI hot swap is required.

Second-pass additions continue the original 22-commit history. The metadata implementation is an immutable-at-the-editor-boundary snapshot of actual reflection descriptors, not a second independently maintained set of class registrations. The automatic graph is root-reachable and owns reconstructed nodes; native pointer fields are borrowed. Shallow editor duplication is deliberately distinct from graph reconstruction. The first internal graph encoding used escaped bodies; a subsequent tested revision replaced those with actual object bodies under a class table. The encoding is experimental; no backward compatibility with that interim development checkpoint is promised.

Qt and ImGui remain experimental and unverified because development SDKs are unavailable in the Linux environment. macOS and Windows were not exercised. See the verification section of `testing.md` for exact test runs. No test result establishes the absence of all undefined behavior, security bugs or memory errors.
