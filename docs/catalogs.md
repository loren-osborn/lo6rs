# Resource catalogs and retaining indices

This is the current resource architecture implementing the [November 25 design decisions](design-decisions-2026-11-25.md). The old `ResourceManager` is retained as a legacy API and is described separately in [resources.md](resources.md). Its eager lease semantics are **not** the behavior of the new catalog API.

## Catalog identity and discovery

Include `<lorrs/catalogs.hpp>` (or `<lorrs/lorrs.hpp>`). Declare a tag per catalog, with its permitted direct dependency list. For instance:

```cpp
using namespace lorrs;
using namespace lorrs::resources;
struct ImagesTag { using dependencies = Dependencies<>; };
using Images = StaticResourceList<Image, ImagesTag>;
Images& images() { static Images result({"images", "Images"}); return result; }
struct ModelsTag { using dependencies = Dependencies<ImagesTag>; };
using Models = DynamicResourceList<Model, ModelsTag>;
```

`Image` and `Model` are application types. Discover entries with `append(Name, loader)`; the loader returns `std::unique_ptr<Payload>`. `seal()` fixes a static catalog's membership. Dynamic catalogs continue to accept append and `erase(index)`, provided the target is unreferenced, not loading and not permanently resident. There is no implicit filesystem policy: the application controls discovery and loader paths. Duplicate programmatic or human names fail. Both name lookup tables use hash maps; `find_id(name, human)` does not load anything. Stable indices are allocated in insertion order; deletion leaves the reserved refcount tombstone and does not recycle the index. `extent()` includes tombstones, `size()` does not. `ids()` and range iteration over a catalog visit live **indices** in the catalog's ordering policy, not payloads or physical storage order. The default policy compares human names lexically as unsigned bytes. A custom strict weak ordering functor is a template parameter. Ties use assigned index. Both names are immutable for the lifetime of an entry. A rename is creation of a different named resource with a fresh index, explicit migration of any referring values, and optional deletion of the old resource once unreferenced. No index manifest is required across runs; persisted references resolve names using the current catalog, even when discovery order changes. Reusing a deleted name currently creates a fresh slot (the policy for allowing that long-term is still open).

## Retention is independent of loading

Each live entry has an unsigned count and an optional unique payload. `retain(index)` and `release(index)` change the count; neither loads nor unloads. `get(index)` dereferences and loads once on demand; `preload(index)` loads without incrementing the count. `resident`, `count`, `item_name` and lookup never load. Null and deletion are separate sentinels: null resource index is `-1`; deleted count is `UINT32_MAX`. Checked arithmetic never increments into the sentinel, and an underflow cannot change zero. A failed loader cannot publish an incomplete payload. A loaded object at count zero remains cached until explicit `purge()` (or explicit deletion or catalog destruction).

The normal reference is `ResourceIndex<images, Nullable, OwnerTag>`: a typed integer with RAII retention, no owner pointer, no callback stored in each instance, and tested size equal to `int32_t`. Default nonnullable references retain index 0, so register resources before constructing such objects. Nullable references start at `-1` and retain nothing. Copy retains; move transfers and leaves a null moved-from object (a moved-from nonnullable reference cannot be copied or serialized until reset). Destruction releases. Direct assignment is deleted; use the checked setter. For a payload's own resource references specify the payload catalog's `OwnerTag`, so undeclared dependencies fail compilation. `void` owner is for external/application references. A loader scope additionally rejects undeclared direct low-level retain/dereference operations. An unmanaged integer is only an identifier; it does not retain a resource. Manual low-level calls or ownerless wrappers embedded in payloads outside loader scope can bypass the compile-time contract; do not use those to establish catalog dependencies.

## Native and reflected setters

```cpp
using ModelRef = ResourceIndex<models>;
class CCharacter : public CObject {
    ModelRef model;
    void on_model_changing(const ModelRef& previous, int old_id, int next_id) {
        // Preflight all fallible checks first. Then reconcile animation state.
        // The callback can access this, the old property and both indices.
    }
public:
    void change_model(int next) { LORRS_SET_RESOURCE(model, next); }
    LORRS_DECLARE_CLASS(CCharacter, CObject);
};
LORRS_BEGIN_CLASS(CCharacter, "Character")
    LORRS_RESOURCE_PROPERTY(model, "Model");
LORRS_END_CLASS()
```

`LORRS_TRY_SET_RESOURCE` returns `{index, success, error}` where `error` is the original `std::exception_ptr`; the throwing macro calls the same operation and rethrows it. Identical values are a no-op. The operation preflights indices/counts, retains the new value without loading, invokes the optional callback, commits the change and releases the old reference. On rejected preflight, the original reference is retained and the temporary new reference released. Arbitrary callback side effects are **not** rolled back. Callbacks must finish fallible checks before making changes and must not manipulate the same retention counters behind the setter's back. Reentrant changes to the same reference are rejected. The reflection property binds the same owner-aware operation; native, editor, deserialization and undo use it. Generic rollback can call setters again; callback authors must account for that. Undo snapshots are real retained values, and they may keep otherwise unused resources retained until history is cleared or the editor is destroyed.

Array, vector and optional descriptors compose with `resource_index_type<Ref>()`. The nested values do not have owner-specific callbacks; edit the owning property via a custom editor or setter if application-specific reconciliation is necessary. Native vector operations that require element assignment, such as `erase`, cannot be applied directly to nonassignable `ResourceIndex` elements; construct a replacement collection and swap, or use generic collection editing. All such serialization uses resource names, not process pointers or unstable numeric slots, in the format's canonical name convention.

## Dependencies and manual purge

`MasterResourceList master(models(), images(), class_list())` is itself a registered read-only list. It orders prerequisites before dependents (compile-time topological sort), regardless of the argument order, and rejects missing prerequisite tags, duplicate tags and inter-list cycles. The optional first argument `Name` names a distinct master list. `preload_all()` visits forward, and `purge()` visits backward. These are explicit bulk operations, not automatic loading or eviction. The catalog of classes implements `CResourceList` with hash lookup, stable parent-before-child enumeration and permanent residency. It references the singleton-owned descriptors, rather than claiming exclusive ownership of their metadata. Reference counts represent actual retaining indices, not an artificial permanent pin. `class_list().purge()` always returns zero.

A catalog with `static constexpr auto same_list = SameList::cyclic` permits same-list references. This is independent of the acyclic inter-list dependency graph. Catalogs without it prohibit same-list dependencies. During explicit purge, cycle-enabled catalogs take a sparse snapshot of the live same-list edges, subtract those incoming counts from each total, trace from remaining external roots, detach all unreachable resident payloads, then destroy the detached group and release their outgoing reference values. The algorithm accounts for unloaded targets: they can have counts but no outgoing payload edges. External references and references from other catalogs protect reachable residents. It visits only published resident entries and their actual targets using an intrusive resident queue and a sparse trial-count table. The randomized test compares it against a separate reachability implementation over 1,000 operations.

For reflected CObject payloads the default edge visitor follows directly contained reflected resource-index values, arrays, vectors, optionals and inline objects. It never follows arbitrary shared/raw object pointers. For other payload types, or unreflected/nested ownership, provide an explicit `Edges` visitor listing every actual counted intra-list reference owned by the payload exactly once (including duplicate references). This replaces the default visitor. Omitting an owned edge can leak a cycle; falsely reporting an external edge can reclaim a live resource. Do not perform loading or mutation in an edge visitor. Use explicit owner tags and correct visitor contracts for sound cycle collection. For same-list dependencies without actual cycles the same algorithm is correct, but no separate optimized acyclicity-only policy is provided yet.

Ordinary one-phase loaders still reject recursive *dereferencing during construction*. For genuinely mutually dependent payload initialization, use the explicit staged API described below. Cyclic index references can be constructed without loading regardless of which loader API is used. `purge` cannot run during loading, and retaining/dereferencing/mutating catalogs during purge or cycle destruction is prohibited; destructor release is allowed. Under these contracts one reverse master traversal reclaims eligible resident payloads. Explicit deletion also destroys the unreferenced payload, if any. Keep a retaining index alive while borrowing a payload reference and do not use it past purge/destruction. Catalog instances must outlive all their references; destroy dependent catalogs before prerequisites (or explicitly purge and release before teardown). The code assumes serialized single-threaded access. Audio callbacks should consume preloaded, retained resources, not load, purge or allocate. Real-time safety and synchronized handoff have not been implemented.

See `examples/catalog.cpp`, `tests/catalogs.cpp`, `resource_properties.cpp`, `resource_collections.cpp`, `class_catalog.cpp`, `catalog_graph.cpp`, and `reflected_catalog.cpp` for compiled examples and error conditions.

## Two-phase loading and rollback

Use `append_staged(name, allocate, initialize)` when two resources must inspect one another during initialization. The allocation function is an ordinary loader returning a fully constructed C++ object (with safe default values). The initializer receives the object and a temporary, noncopyable `LinkContext`. It may use `links.link(id)` to load a same-catalog peer or inspect a peer's already constructed shell before its initializer has completed. A normal `get(id)` and reflected `item_address(id)` reject access to unfinished/unpublished payloads. `resident(id)` remains false until the staged group in that catalog completes. Successfully loaded prerequisite catalogs publish independently.

```cpp
// For a cycle-enabled catalog of Payload with a `std::vector<Ref> refs`,
// an `int value`, and a `bool ready`:
catalog.append_staged({"a", "A"},
    [] { return std::make_unique<Payload>(Payload{10, false, {}}); },
    [](Payload& self, auto& links) {
        self.refs.emplace_back(1); // retain, without loading
        auto& peer = links.link(1); // deliberately access the peer shell
        // Use only fields known to be established by allocation.
        if (peer.value != 20) throw std::runtime_error("wrong peer");
        self.ready = true;
    });
catalog.append_staged({"b", "B"},
    [] { return std::make_unique<Payload>(Payload{20, false, {}}); },
    [](Payload& self, auto& links) {
        self.refs.emplace_back(0);
        if (links.link(0).value != 10) throw std::runtime_error("wrong peer");
        self.ready = true;
    });
// Both IDs must exist before either is loaded. No automatic loading occurs
// during catalog discovery or index retention.
catalog.preload(0);
```

The complete, executable setup is `tests/staged_catalog.cpp`. A synchronous load stages newly allocated payloads in a single catalog; its outermost successful load publishes the group. An exception during allocation or initialization destroys that catalog's pending payloads without allocating during cleanup, releases their owned references through RAII, and leaves previously resident payloads intact. A nested actual load failure in the same catalog prevents publication of that staged group even if caught, because peers may have observed an unfinished shell. Recursive access before allocation finishes is prohibited. `LinkContext` is not an ordinary resource reference: do not store it, publish references obtained from it, invoke methods requiring completed initialization on unfinished peers, or assume rollback of arbitrary external side effects. Store retaining indices rather than escaping shell addresses. Across catalogs, successfully initialized prerequisite resources remain published and cached, even if a dependent subsequently fails. An application can catch a prerequisite's load error and use a fallback. Only explicit purge/deletion/destruction removes valid cached resources. The reverse master purge order still applies. There is no cross-catalog rollback coordinator; this intentionally supersedes the earlier all-or-nothing design. `preload_all()` is a sequence of individual loads. A master list verifies the acyclic tag graph at compile time. Catalog mutation and purge remain forbidden during loading. See `tests/cross_catalog_loading.cpp` for cross-list success, failure, fallback and pre-existing resident cases.

## Sparse purge candidates and benchmark

For non-permanent catalogs that prohibit same-list dependencies, a doubly linked intrusive index queue contains exactly the resident, unreferenced entries. Retain and release update membership in constant time without allocating, publication inserts zero-count payloads, deletion unlinks them, and explicit purge visits only candidates. A candidate count of zero is inexpensive even if the catalog contains millions of unloaded entries. Cycle-capable catalogs use the same intrusive links to track every published resident, regardless of count. Their reachability collector builds a sparse trial table for those residents and their actual edge targets (including unloaded targets). It never allocates scratch arrays proportional to the historical index extent. Expected time and temporary space are O(R + E), where R is the resident count and E is the number of counted outgoing same-list references; hash table worst cases and payload destruction costs are separate. This is a resident-set collector, not a decrement-triggered trial-deletion collector. `resident_count()` exposes the queue length on non-permanent cycle-enabled catalogs. `tests/sparse_cycles.cpp` exercises a catalog with 10,000 entries, only two residents, an unloaded target, invalid edge reporting, deletion, and failed staged loading. `purge_candidate_count()` is a diagnostic on the queue-enabled specialization. The separate randomized test `tests/catalog_candidates.cpp` exercises 3,000 append/retain/release/load/delete/purge operations against a straightforward full-scan model.

A standalone benchmark is provided in `benchmarks/catalog_purge.cpp`:

```sh
c++ -std=c++20 -O3 -DNDEBUG -Iinclude benchmarks/catalog_purge.cpp -o /tmp/catalog-purge
/tmp/catalog-purge 100000 32 200
/tmp/catalog-purge 100000 0 200
/tmp/catalog-purge 100000 100000 5
```

The arguments are number of entries, candidates per trial, and repetitions. It measures a full scan identifying eligible slots (no destruction), then actual queued purge (including destruction) after preloading the same candidates. The two costs are intentionally labeled separately; they are not identical workloads. In one local GCC 14.2 optimized run on Linux, the mean scan/actual purge times in microseconds were 174.75/1.02 for 32 candidates, 172.68/0.09 for zero candidates, and 749.05/3609.49 for all 100,000 candidates. This illustrates the sparse-case scaling, not a universal speedup or performance guarantee. The benchmark does not include catalog discovery or preload in either timing.

Two additional invariants: a moved-from nonnullable wrapper cannot successfully set itself to the null sentinel, even as a no-op; and a loader cannot use same-list permission to access a *different* catalog instance with the same tag. Tags designate dependency categories, but instance identity matters for same-list cycle collection.

A second standalone benchmark measures actual reclamation of an unrooted ring
of mutually retaining resident payloads, with a much larger catalog of unloaded
entries. It uses the common API and can be compiled against previous revisions:

```sh
c++ -std=c++20 -O3 -DNDEBUG -Iinclude benchmarks/catalog_cycles.cpp -o /tmp/catalog-cycles
/tmp/catalog-cycles 100000 32 200
/tmp/catalog-cycles 100000 0 200
```

The measured interval is explicit `purge()` including destruction; discovery,
preload and count checks are outside it. Use identical builds and workloads for
comparison. Dense resident sets may favor contiguous storage; this optimization
is aimed at catalogs with relatively few resident resources.

Measured locally on Linux with GCC 14.2, `-std=c++20 -O3 -DNDEBUG`, comparing the previous `d33f405` headers against this pass using the same benchmark source and actual purge workload:

| Catalog entries | Resident ring | Repetitions | Previous mean (µs) | Sparse mean (µs) |
|---:|---:|---:|---:|---:|
| 100,000 | 32 | 200 | 3077.80 | 3.31 |
| 100,000 | 0 | 200 | 3339.84 | 0.08 |
| 10,000 | 10,000 | 10 | 1171.03 | 1509.84 |

These are single-environment illustrative measurements, not general performance guarantees. The dense case is slower; the sparse representation avoids work proportional to historical catalog size at the cost of hashing resident edges. The independent `tests/catalog_mutations.cpp` reachability oracle additionally checks 2,500 randomized operations with changes to dependencies while resident, append/delete, retain/release and purge.
