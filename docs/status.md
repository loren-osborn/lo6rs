# Delivery scope and open work

This is an independently implemented development baseline, not a completed production-grade engine or a reproduction of Velocity. The architecture and APIs are provisional and not yet stable. No original Velocity source or assets were used. No performance measurements are asserted.

| Area | Delivered | Outstanding |
|---|---|---|
| Class reflection | Macros, dual names, native access, single inheritance, eager parent/lazy cooperative accessor, pre-main tests | Broad linker/platform verification; more general hierarchy and full metadata self-reflection |
| Types | Bounds, scalar types, enum, copyable custom values, arrays, vectors, optional, class inline/pointer/reference semantics, list item | Complete general C++ type algebra, arbitrary const and nested pointer combinations, move-only values, descriptor canonicalization |
| Methods | Explicit native registration, checked invocation, argument and result types, const/reference handling | Overloads, richer signatures, arbitrary callbacks and structured JS values |
| Serialization | Standard streams, three concrete formats, configured fourth-format example, pair completeness checks, per-class migration profiles | Historical Velocity grammar/fixtures, unknown-field preservation, automatic graph construction, general cross-base schemas, full untrusted-input audit and network protocol integration |
| Lists | Typed stable slots, dual names, registry list views, list-reference serialization | Additional ownership/storage policies, complete graph identity and editing |
| Retention | Immutable DAG, leases, deferred eviction, rollback and graph-model tests | Concurrent/asynchronous loading, strong cycles, dynamic dependencies, broader policies and benchmarks |
| Editor | Injected backend, headless/stream, ncurses, graph selection, fields, methods, undo | Rich controls, full graph mutation and inspectable metadata; Qt/ImGui SDK verification |
| JavaScript | Engine-neutral bridge, real optional Duktape | Complete type coverage, callbacks, untrusted execution security, alternative engines |
| Documentation | README, guides, source examples and test specifications | API stability, additional worked examples and cross-platform packaging |

Decisions made provisionally: C++20, CMake, no third-party reflection dependency, header-oriented core, explicit ownership and leases, no required GUI, Duktape for available runtime, stream-based illustrative encodings. No license has been selected pending the owner's decision. The program-wide format configuration must be consistent across all TUs. Static archive participation needs explicit link anchors or equivalent build configuration. Neither arbitrary shared-library plugin ABIs nor GUI hot swap is required.

The available GCC full suite passed 20/20 CTest entries (including intentional build-failure tests, ncurses pseudo-terminal and real embedded JavaScript). Qt and ImGui configuration attempts were blocked by absent development headers/libraries. Their sources and SDK-gated tests are provided but not validated in this environment. macOS and Windows were not exercised.

Independent verification: Clang 17 Debug with AddressSanitizer and UndefinedBehaviorSanitizer passed all 20 available CTest entries, including the optional runtime adapters. GCC 14.2 Release with interprocedural optimization, function/data sections and linker garbage collection passed the two targeted linkage contracts (positive archive registration and deliberate missing codec definition). The complete optimized suite was not run. These runs do not establish absence of all undefined behavior or memory errors.
