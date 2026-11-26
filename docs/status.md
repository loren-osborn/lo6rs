# Current implementation status

This is an independently implemented C++20 development baseline, not a completed production engine or a reproduction of Velocity. No original Velocity source or assets were used. APIs remain provisional. The [agreed design decisions](design-decisions-2026-11-25.md) are governing requirements, not a list of shipped features. The [roadmap](roadmap.md) maps requirements to evidence and remaining work. This status describes the PMR and allocator-aware string checkpoint; earlier behavioral verification is retained in the verification history.

## Implemented capabilities and explicit boundaries

| Area | Delivered | Outstanding / limitations |
|---|---|---|
| Class reflection | Macros, dual names, native access, single inheritance, eager parent/lazy cooperative accessor, static registration contracts, typed factory registration; permanently resident class catalog, eager built-in unknown placeholder | Additional compiler/linker platforms; runtime script classes and live metadata self-reflection deferred |
| Types | Bounds, scalar and compile-time/runtime enum types, custom codecs, arrays/vectors/optional, inline/pointer/reference semantics, shared/weak object pointers, retaining indices, semantic interning, nested native pointers | Arbitrary native type algebra, noncopyable property snapshots, inline subobject identity, full multiple inheritance |
| Lists | Separate ordinary native ordered collections and named stable slots; static/dynamic resource catalogs, hash lookup, policy iteration, stable tombstones, immutable name identity, name-based resolution across runs, permanent class list, registered topological master list, optional deterministic lazy directory discovery | Deleted-name reuse policy, archive/virtual filesystem discovery (application-defined) |
| Retention | Exclusive resource payloads, counted indices independent of loading, explicit preload/purge, checked sentinel arithmetic, owner-tag and runtime loader dependency restrictions, reflected publication and explicit resident dependency audits, same-list cycle reclamation, reflected edge discovery, independent loading with recursive dereference rejection and cached prerequisites, intrusive sparse purge/resident queues, model-based tests and microbenchmark | Unobservable native/manual changes outside typed/loader/audit paths, decrement-triggered cycle candidate tracking (optional optimization), concurrency, asynchronous loading; old eager lease API retained as legacy |
| Allocation | Required link-selected default/custom provider, standard allocator adapters, `memory::String`, process-lifetime PMR resource, allocator-aware string and PMR-vector codecs and reflected values, provider-backed reflection/catalog names and preserved opaque field/layout text, localized text/context/translation storage, allocator-aware shared control blocks, principal library-owned registries/catalog/graph/editor storage, Duktape heap callbacks, first-use and failure tests | Remaining ordinary storage and temporary strings; arbitrary non-PMR stateful-allocator policies and standard PMR copy semantics; standard-library opaque/native allocations via application global replacements as applicable, other SDK hooks, no universal interception claim; see [memory.md](memory.md) |
| Ownership | Ordinary `shared_ptr`/`weak_ptr` properties and collections, common control blocks in graph reconstruction and editor | Application must break arbitrary shared-pointer cycles; resource collector is not general object GC; borrowed reference lifetimes and graph-wide external side effects remain application responsibilities |
| Serialization | Standard streams, three illustrative formats, fourth-format contract, per-class profiles, graph reconstruction, optional 32-bit address-derived identities, unknown-field reject/ignore/preserve/delegate, typed unknown-class placeholders with build-time obligations, original graph ID preservation, opaque field-header spelling and optional named object layout, nested collection and field limits, symmetric unknown-class authorization, structural unknown-base inference, known-class table and body-count preflight, nested opaque graph export guard | Historical Velocity grammar and fixtures, Krisztián editor comparison (not available here), byte-exact formatting, opaque cross-format conversion, inference through arbitrary custom codecs (explicit hints supported), hardened untrusted-input audit |
| Editor | Startup backend injection, headless/stream/curses, nested collection mutation and terminal commands, inline and smart-pointer navigation, grouped undo/redo and history clearing, reference selection, five-tier overrides, application-configured readable codec fallback (including configurations without Text), generic field editing, undoable generic field membership and duplication, read-only metadata | Qt/ImGui SDK verification, rich native specialized controls, deletion/ownership and arbitrary native side-effect transactions |
| Localization | Source/context keys, language packs, source fallback, invariant serialization, opt-in extraction, separate executable/resource files and manifest, file-backed extraction example/test | Asset selection and application language selection remain application-defined; concurrent pack changes and atomic directory replacement not implemented |
| JavaScript | Existing optional engine-neutral bridge and Duktape regression tests | Expansion deliberately deferred: script-defined classes, native virtual dispatch, arbitrary custom marshaling, dynamic generic properties, callbacks, engine choice and sandboxing |
| Networking | Format extension contract and illustrative wire codec | Synchronization, negotiation, delta encoding and protocol design deferred |
| Documentation and packaging | Current usage guides, complete quick-start examples, migration notes, typed placeholder instructions, compiled examples, relocatable header-only core CMake package, GNU Make launcher, direct-source optional adapter targets, source-consumer test with host C++ allocation replacements | Stable API, exhaustive signature-level reference, further tutorials; remaining allocator coverage and SDK-specific hooks as described above |

The core remains toolkit- and engine-independent and C++20. Initial single-threaded contracts apply; no real-time or general thread-safety claims. Qt and Dear ImGui sources are experimental: SDKs were not available in this Linux environment. macOS and Windows have not been exercised. The standard MIT license is provisionally applied using the neutral notice `LO6RS contributors`; the project owner can choose the exact copyright attribution before publication. This is not a third-party dependency-license audit or a guarantee of acceptance into ScummVM. Existing format fixtures and demos are internal encodings, not claimed to be compatible with actual Velocity titles.

See [testing.md](testing.md) for verified compiler/test configurations and [catalogs.md](catalogs.md) for the distinction between revised retention semantics and the earlier eager API.

## Verification

The pre-rename PMR completion checkpoint passed 34 targeted PMR tests on both GCC and Clang with sanitizers, plus eight affected GCC integration executables. The full-suite results below describe the previous `99e50da` revision; they are not newly run full regressions for the latest changes.

| Configuration | Result | Scope |
|---|---:|---|
| Linux GCC 14.2 Debug | 314/314 passed | Core, examples, Duktape, both ncurses PTY tests, installed and source consumers, GNU Make launcher and negative build contracts |
| Linux Clang 17 Debug + ASan/UBSan and leak detection | 314/314 passed | Identical inventory and optional adapters |
| Qt Widgets, ImGui | Not verified | Adapter source and SDK-gated tests exist; development SDKs unavailable |
| Apple Clang/macOS, MSVC/Windows, native 32-bit | Not verified | Required platform/toolchain environments unavailable |
| Release benchmarks (previous checkpoint) | 2/2 smoke tests passed | Both benchmark targets built through GNU Make/CMake; result invariants, no timing thresholds |
| Linux GCC 14.2 Release (`-O3 -DNDEBUG`) | 314/314 passed | Full optimized regression; identical available test inventory |
| Linux Clang 17 Release (`-O3 -DNDEBUG`) | 314/314 passed | Full optimized regression; identical available test inventory |

The complete PMR Debug regressions rebuilt the affected source targets in the
existing GCC and Clang build directories, with Duktape and ncurses enabled.
All 285 previous entries remain registered; 29 new PMR/string entries bring the
matched inventories to 314, none disabled. GCC used `-g0`; Clang used
`-gline-tables-only -fsanitize=address,undefined -fno-omit-frame-pointer`, with
leak detection enabled and UBSan configured to halt on error. Both new complete
PMR documentation examples compiled and ran on both compilers. The PMR Release regressions also rebuilt the affected targets in the existing
optimized build directories and passed all 314 tests on both compilers; all
four exact inventories match. These Release runs used `-O3 -DNDEBUG`, not
LTO or sanitizers. The earlier allocator-provider checkpoint and controlled
LTO probe are recorded separately in the [verification history](verification-history.md). No measured line/branch
coverage is claimed; test counts are registered executions, not assertions
or exhaustive behavior.

## What to use and what not to assume

- **Current API:** new resource code should use `StaticResourceList`, `DynamicResourceList`, and `ResourceIndex`. The legacy eager `ResourceManager`/`ResourceCatalog` remains for old callers only. Successful prerequisites remain resident after failures; recursive dereference is rejected without affecting support for circular retaining references.
- **Experimental but exercised:** Duktape bridge and terminal inspectors. The bridge is for trusted scripts only, not a sandbox. **Experimental and unverified:** Qt/ImGui source and SDK-specific tests.
- **Not yet established:** historical file compatibility, byte-exact document preservation, arbitrary cross-format opaque conversion, stable API/ABI, general native side-effect rollback, general thread safety, real-time safety and network synchronization.
- **Open or deferred:** see [roadmap.md](roadmap.md). Persistent resource index manifests, staged initialization and coordinated load rollback are not outstanding requirements. The present implementation permits reusing deleted names with fresh indices; this is not a finalized policy.
