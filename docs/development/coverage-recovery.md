# Initial coverage recovery — December 8, 2026

Phase 4 of the [governing roadmap](../roadmap.md) is in progress. The goal
remains **above 20% non-throw branch-record coverage in each library** on
comparable published workloads. No milestone or external CI pass is claimed
from the local measurements below.

## Measurement scope

Starting revision: `8201c8f` (owner formatting/reference ancestor `f41444b`).
GCC 14.2 Debug, matching gcov, existing `LO6RS_ENABLE_COVERAGE=ON` and strict
warning configuration, `--coverage -O0 -g`. Optional scripting, GUI and
filesystem SDKs were not enabled; examples were not built. The existing
`tools/scripts/coverage.py` reporter, source inclusion and exclusions were
unchanged. Native ILCPL measurement uses its own build subtree, not all host
translation units. LO6RS measurement uses a selected 11-suite workload, not
all native tests. Uncompiled code is not measured. Reset execution counters
between comparable runs. Line records are merged; branch records include
separate template instantiations and compiler-generated control flow.

The LO6RS baseline includes the header repair `e4c1533`. A test-source
edit after initial compilation produced a stale-source gcov diagnostic for
that excluded test file; measured library sources and denominators are
unchanged. The final workload was rebuilt and rerun. Obtain the full CI
coverage artifact and repeat the same complete configuration before declaring
phase 4 complete.

## Results

| Scope and revision | Lines hit | Raw branch records taken | Non-throw records taken |
|---|---:|---:|---:|
| ILCPL native baseline | 1363/1398 (97.50%) | 9024/25116 (35.93%) | 9012/23526 (38.31%) |
| ILCPL native after `0bb0d97` | 1379/1398 (98.64%) | 9123/25116 (36.32%) | 9111/23526 (38.73%) |
| LO6RS selected baseline | 4486/9826 (45.65%) | 7278/53795 (13.53%) | 7163/41987 (17.06%) |
| LO6RS selected after `0bb0d97` | 4502/9826 (45.82%) | 7305/53795 (13.58%) | 7190/41987 (17.12%) |
| Isolated bit-stream baseline | 184/214 (85.98%) | 128/166 (77.11%) | 128/165 (77.58%) |
| Isolated bit-stream after | 206/214 (96.26%) | 155/166 (93.37%) | 155/165 (93.94%) |

All three comparison denominators are unchanged. The native ILCPL workload
adds 99 non-throw hits; the selected LO6RS workload adds 27. The isolated
bit-stream measurement is a diagnostic subset, not another library-wide
result; in that translation unit the bit-stream header reaches 105/105
measured non-throw records. It does not establish exhaustive path coverage.

## Correctness repair and additional tests

The broader GCC build exposed a narrow-header regression: the lightweight
object header declared an inline default-registry function used by a default
argument without its definition. `e4c1533` replaces those default arguments
with explicit convenience overloads defined alongside the registry. Existing
call syntax is preserved; explicit registry calls remain available. A narrow
header probe reproduced the original failure and passes with the repair under
GCC and Clang. Catalog retention builds and passes. The overload set changes
for code taking member-function addresses.

`0bb0d97` adds assertions for native conversion underflow, lossy conversion
rejection, invalid numeric and Boolean input, invalid type-name syntax,
constructor and native class dispatch failures, stream cursor bounds,
invalid packing/padding, finalization, raw I/O failures and long aligned
transfers without consuming the next frame. Six affected ILCPL Clang variants
and the focused Clang bit-stream test passed. All 35 native ILCPL suites and
all 11 selected LO6RS GCC suites passed in both measured workloads. The
LO6RS workload comprises bit cursor, bit stream, bit component, bit frame,
numeric encoding, variable integer, Base64 payload, serialization modes,
serialization dispatch, catalog retention and graph rollback.

## Next coverage tranche

1. Obtain a fresh complete GCC CI report for both libraries and use that
   configuration for milestone comparisons. Continue local targeted work
   meanwhile. Do not extrapolate the local percentages to the full SDK job.
2. Prioritize behavior tests for native semantic codecs, resource reference
   handling, context evidence and rollback, class dictionary validation and
   unknown-class reconstruction. The selected report identifies substantial
   unhit branch records in those areas; zero hits may reflect omitted suites,
   not absent tests. Inspect existing tests before adding duplicates.
3. Build additional existing test targets and distinguish expanded workload
   coverage from test-driven improvement on a fixed denominator. Keep raw
   counts, filtered counts and line counts. Do not exclude hard paths or
   decrease test quality to raise a badge.
4. After both complete comparable reports exceed 20%, move to documentation
   and source comprehensibility as planned. Preserve the proposed later
   coverage/feature scheduling compromise pending owner approval.

Fresh pinned formatting, Doxygen regeneration, full external CI, complete
native LO6RS workload and optional SDK coverage remain outstanding. No new
sanitizer qualification is claimed.
