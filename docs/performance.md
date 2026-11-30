# Resource purge implementation and benchmarks

> **Implementation notes and historical measurements, not API guarantees.** The observable contracts are documented in [catalogs.md](catalogs.md). Algorithms may change without changing the contract. See [testing.md](testing.md) for durable test criteria.

Read this guide when changing the resource collector or comparing alternative
implementations. It covers sparse candidate tracking, resident-cycle collection,
benchmark commands and historical tradeoffs. For application use, start with
the catalog guide above rather than relying on these internal data structures.

## Contents

- [Sparse purge candidates and benchmark](#sparse-purge-candidates-and-benchmark)
- [Resident-cycle reclamation benchmark](#resident-cycle-reclamation-benchmark)

## Sparse purge candidates and benchmark

For non-permanent catalogs that prohibit same-list dependencies, a doubly linked intrusive index queue contains exactly the resident, unreferenced entries. Retain and release update membership in constant time without allocating, publication inserts zero-count payloads, deletion unlinks them, and explicit purge visits only candidates. A candidate count of zero is inexpensive even if the catalog contains millions of unloaded entries. Cycle-capable catalogs use the same intrusive links to track every published resident, regardless of count. Their reachability collector builds a sparse trial table for those residents and their actual edge targets (including unloaded targets). It never allocates scratch arrays proportional to the historical index extent. Expected time and temporary space are O(R + E), where R is the resident count and E is the number of counted outgoing same-list references; hash table worst cases and payload destruction costs are separate. This is a resident-set collector, not a decrement-triggered trial-deletion collector. `resident_count()` exposes the queue length on non-permanent cycle-enabled catalogs. `tests/sparse_cycles.cpp` exercises a catalog with 10,000 entries, only two residents, an unloaded target, invalid edge reporting, deletion, and failed loading with a successfully loaded prerequisite. `purge_candidate_count()` is a diagnostic on the queue-enabled specialization. The separate randomized test `tests/catalog_candidates.cpp` exercises 3,000 append/retain/release/load/delete/purge operations against a straightforward full-scan model.

A standalone benchmark is provided in `benchmarks/catalog_purge.cpp`:

```sh
make build BUILD_DIR=build/benchmarks CONFIG=Release \
  CMAKE_ARGS='-DLO6RS_BUILD_BENCHMARKS=ON -DBUILD_TESTING=OFF -DLO6RS_BUILD_EXAMPLES=OFF'
./build/benchmarks/lo6rs_catalog_purge_benchmark 100000 32 200
./build/benchmarks/lo6rs_catalog_purge_benchmark 100000 0 200
./build/benchmarks/lo6rs_catalog_purge_benchmark 100000 100000 5
```

To register small benchmark correctness tests, enable both `LO6RS_BUILD_BENCHMARKS` and `BUILD_TESTING`. No timing threshold is tested. For direct CMake instead of GNU Make, see [build.md](build.md).

The arguments are number of entries, candidates per trial, and repetitions. It measures a full scan identifying eligible slots (no destruction), then actual queued purge (including destruction) after preloading the same candidates. The two costs are intentionally labeled separately; they are not identical workloads. In one local GCC 14.2 optimized run on Linux, the mean scan/actual purge times in microseconds were 174.75/1.02 for 32 candidates, 172.68/0.09 for zero candidates, and 749.05/3609.49 for all 100,000 candidates. This illustrates the sparse-case scaling, not a universal speedup or performance guarantee. The benchmark does not include catalog discovery or preload in either timing.

Two additional invariants: a moved-from nonnullable wrapper cannot successfully set itself to the null sentinel, even as a no-op; and a loader cannot use same-list permission to access a *different* catalog instance with the same tag. Tags designate dependency categories, but instance identity matters for same-list cycle collection.

## Resident-cycle reclamation benchmark

A second standalone benchmark measures actual reclamation of an unrooted ring
of mutually retaining resident payloads, with a much larger catalog of unloaded
entries. It uses the common API and can be compiled against previous revisions:

```sh
# Built by the same CMake configuration as the first benchmark.
./build/benchmarks/lo6rs_catalog_cycles_benchmark 100000 32 200
./build/benchmarks/lo6rs_catalog_cycles_benchmark 100000 0 200
```

The measured interval is explicit `purge()` including destruction; discovery,
preload and count checks are outside it. Use identical builds and workloads for
comparison. Dense resident sets may favor contiguous storage; this optimization
is aimed at catalogs with relatively few resident resources.

Measured locally on Linux with GCC 14.2, `-std=c++20 -O3 -DNDEBUG`, comparing the previous `71a7660` headers against the sparse-collector revision using the same benchmark source and actual purge workload:

| Catalog entries | Resident ring | Repetitions | Previous mean (µs) | Sparse mean (µs) |
|---:|---:|---:|---:|---:|
| 100,000 | 32 | 200 | 3077.80 | 3.31 |
| 100,000 | 0 | 200 | 3339.84 | 0.08 |
| 10,000 | 10,000 | 10 | 1171.03 | 1509.84 |

These are single-environment illustrative measurements, not general performance guarantees. The dense case is slower; the sparse representation avoids work proportional to historical catalog size at the cost of hashing resident edges. The independent `tests/catalog_mutations.cpp` reachability oracle additionally checks 2,500 randomized operations with changes to dependencies while resident, append/delete, retain/release and purge.
