# Resource residency and retention

> **Legacy API:** This guide documents the original `ResourceManager` / `ResourceCatalog` eager-lease API. New development should use [resource catalogs and retaining indices](catalogs.md), which implement the agreed retention/residency separation. The legacy API remains for source compatibility with earlier examples and tests.

The catalog's identity, the resident payload and a user's active lease have distinct lifetimes. `ResourceManager::add<T>` takes two names, an estimated byte size, a loader returning `std::unique_ptr<T>`, and optionally IDs of already registered dependencies. `ResourceHandle<T>` identifies the manager domain and slot. `ResourceCatalog<T,Tag>` binds a named list to handles. A native `ListIndex<Tag>` is not a residency lease.

```cpp
lorrs::resources::ResourceManager manager;
auto tex = manager.add<std::string>({"tex","Texture"}, 8,
    [] { return std::make_unique<std::string>("pixels"); });
auto mesh = manager.add<std::string>({"mesh","Mesh"}, 12,
    [] { return std::make_unique<std::string>("geometry"); }, {tex.id()});
{
    auto lease = manager.acquire(mesh);
    // Both payloads are resident; a lease grants access to the mesh.
}
manager.drain(); // both payloads can be evicted; handles remain valid
```

Dependencies are immutable, deduplicated, same-manager edges to earlier registered nodes. Therefore the strong retention graph is acyclic by construction. For every node the count equals active external leases plus one incoming edge from each resident dependent. Unloaded resources do not retain dependencies. Cached zero-count resources still retain their dependencies until actual eviction. The eviction queue contains zero-count resident nodes only.

Acquisition increments a count and cancels pending eviction. If the resource is already resident, it does not revisit dependencies. Otherwise it walks the dependency DAG with an explicit stack, retains dependencies before invoking loaders, and records increments and newly constructed payloads. A failed loader unwinds in reverse order, destroying only newly loaded payloads and releasing all increments. Release is constant time and queues a zero-count resident node. `evict_one` destroys the payload before releasing its dependency edges; those releases may enqueue more candidates. `drain` empties the eligible queue; `evict_until` tries to meet a soft budget, but cannot evict retained resources. The intrusive FIFO tracks candidate age without allocations on release. An already resident acquire/release is O(1); a first load/eviction traverses affected nodes/edges, not the entire catalog, excluding loader work. No latency claims are made without benchmarking.

`Lease<T>` is move-only RAII and retains the manager state if the public manager goes out of scope. Explicitly acquire before using a resource. Do not keep a raw payload pointer past the lease. No automatic residency acquisition occurs merely from setting a reflected list reference; ordinary native assignments are deliberately not intercepted. Counts are non-atomic: the library requires serialized use, with no concurrent mutation or reentrant loading callbacks. The byte count is an application estimate. GPU completion fences, asynchronous loaders, eviction by time, resource hot reload, cycle collection and dynamic dependency mutation are not implemented. The graph-model test in `tests/resources.cpp` checks the incremental algorithm against reachability over randomized operation sequences. It is intentionally independent of the production queue.

`ResourceManager::snapshot()` returns an O(V+E), non-retaining diagnostic view of all resources, including stable identity, names, native type, estimated bytes, resident and queued flags, total retain count, external lease count and dependency IDs. The external count is calculated by subtracting resident incoming edges, including edges from cached dependents. The randomized reference-model test now checks exact counts as well as residency. `metadata::Snapshot(&manager)` makes these diagnostics navigable through the editor. The generic catalog-list mutation interface is disabled: add catalog entries through the catalog, not by replacing its resource handles.
