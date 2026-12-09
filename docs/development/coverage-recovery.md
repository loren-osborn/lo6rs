# Initial coverage recovery — December 8, 2026

> **Current direction (December 8, 2026):** The owner approved proceeding to documentation and source clarity without further coverage machinery. Numerical GCC branch-record gates are deferred; historical measurements and instructions below are retained as evidence, not current phase exit criteria. Follow the [governing roadmap](../roadmap.md#owner-approved-sequence-2026-12-08).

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

## Second tranche: expanded native workload (2026-12-08)

Test-only commit `60ef121` strengthens the existing reader-knowledge,
asset-context and resource-mapping suites. It covers repeated and conflicting
fidelity facts, duplicate unresolved requirements, invalid evidence keys and
independent analyses; exact observed ranges for all eight integer storage
width/sign combinations and both floating-point types, incompatible semantic
alternatives, and empty and length-bounded resource mappings. No production
representation, warning setting or coverage rule changed.

The three changed suites pass strict Clang 17 Debug (0.02 s). GCC 14.2
Debug with coverage passes the original eleven plus seven additional suites
(18/18, 0.49 s): binary schema validation, resource mapping validation,
reader knowledge, type capabilities, asset context, serialization limits and
framed unknown classes. Build the additional `lo6rs_*_tests` targets using
`--parallel 1` in memory-constrained environments. Reset core execution
counters, run all eighteen suites, and use the same reporter and matching gcov
as above. The newly compiled targets expand the measured source and branch
population; the following rows are not a controlled test-only comparison.

| Scope | Lines hit | Raw branch records taken | Non-throw records taken |
|---|---:|---:|---:|
| Selected LO6RS, 11 suites (`0bb0d97`) | 4502/9826 (45.82%) | 7305/53795 (13.58%) | 7190/41987 (17.12%) |
| Expanded LO6RS, 18 suites (`60ef121`) | 10640/14099 (75.47%) | 25195/163683 (15.39%) | 24787/126944 (19.53%) |
| Isolated reader knowledge, before | 79/80 (98.75%) | 106/136 (77.94%) | 103/109 (94.50%) |
| Isolated reader knowledge, after | 82/82 (100.00%) | 113/136 (83.09%) | 108/109 (99.08%) |

The isolated strict GCC build uses the same library sources, compiler and
branch denominator, but its emitted line inventory expands by two records
when the new tests use additional inline accessors. It is not whole-library
coverage. The expanded core report contains 41 measured object reports, all
with execution data; compiler-only header probes without executable functions
emit gcov notices but do not enter the source/branch totals. All seven added
suites contain existing tests, and three have new assertions. Do not attribute
the change in aggregate percentage solely to the added assertions. ILCPL's
prior 35-suite 38.73% native measurement remains the latest; no new ILCPL
measurement is claimed. The optional SDKs, examples and remaining native core
targets are not qualified here.

The next step is to acquire the full successful CI coverage artifacts (or
build the complete matching workload), retain the same published metric and
prioritize genuinely untested paths. Next candidates include native runtime
value ownership and conversion, reference binding and graph reconstruction,
portable schema recovery and dictionary errors. Do not chase a percentage by
selectively removing targets or inflating the number of tests. Phase 4 remains
open; proceed to the documentation clarity phase only after both comparable
complete reports exceed 20%.

## Third tranche: native values and a broader workload (2026-12-08)

Test-only commit `f088d38` extends the independent native value contract
without registering metadata or a class. It verifies ownership transfer,
self-assignment, swapped semantic descriptors and storage, moved-from
access and recovery, weak descriptor interning, and the difference between
validated assignment and restoration of saved native state. Strict Clang 17
and GCC 14.2 Debug pass the extended suite. No production code or coverage
reporting settings changed.

Five more core targets were built with the same GCC coverage configuration:
reflection value-only, reflection value layout, runtime values,
reconstruction factories and resource properties. The native runtime probe
is a separate invocation of the runtime values executable. Reset the core
execution counters and run all 24 selected invocations (24/24 pass, 0.46 s).
The unchanged reporter measures 51 library object reports, all executed.

| Scope | Lines hit | Raw records taken | Non-throw records taken |
|---|---:|---:|---:|
| Core, 18 invocations | 10640/14099 (75.47%) | 25195/163683 (15.39%) | 24787/126944 (19.53%) |
| Core, 24 invocations | 10905/14339 (76.05%) | 28383/198263 (14.32%) | 27931/153755 (18.17%) |
| Isolated value-only, before | 356/1562 (22.79%) | 184/2104 (8.75%) | 181/1591 (11.38%) |
| Isolated value-only, after | 423/1592 (26.57%) | 228/2120 (10.75%) | 221/1602 (13.80%) |

The broader core workload exercises 3144 additional non-throw records but
adds 26811 measured records. Its lower percentage is not a comparable
regression; neither result qualifies the full CI milestone. The isolated
before test is compiled from `19f4e2a` with the same GCC 14.2 flags and
unchanged library sources, default allocation provider and reporter. The
isolated after report uses the executed value-only target's gcov notes and
data. The extra inline operations expand the emitted record population;
`reflection/native_type.hpp` alone has the same denominator and improves
from 30/153 (19.61%) to 49/153 (32.03%) non-throw records. The runtime value
header improves from 17/28 to 26/39 with a changed denominator. These are
not whole-library measurements. ILCPL's last native measurement is 38.73%;
no new ILCPL run is claimed.

Keep phase 4 open. Acquire complete CI coverage reports and use a stable
workload for subsequent comparisons. Prioritize reference binding and
schema/graph failure contracts using the complete report, not the apparent
holes of a partially compiled workload. Do not reduce the measured source
set to improve the percentage. Pinned formatting, reference regeneration,
full CI/SDK and sanitizer qualification remain outstanding.

## Fourth tranche: reconstruction and resource rollback (2026-12-08)

`1f20ac3` extends the custom reconstruction factory tests to reject both null
and incompatible placeholders, accept compatible placeholders with original
class evidence, and validate parameterized construction (including truncated
parameters and preserving the following byte). Resource-property tests now
check that callback rejection during each default format's direct read
preserves the old reference and exact catalog counts without loading either
asset, and that a subsequent successful read works. Strict Clang 17 Debug
passes both modified suites (2/2, 0.01 s). GCC 14.2 Debug coverage rebuild
passes the same 24 invocations as the third tranche (24/24, 0.55 s). No
production code or coverage configuration changed. Both reports contain 51
measured and executed object reports. All three denominators are identical.

| Scope | Lines hit | Raw records taken | Non-throw records taken |
|---|---:|---:|---:|
| Core, before | 10905/14339 (76.05%) | 28383/198263 (14.32%) | 27931/153755 (18.17%) |
| Core, after | 10908/14339 (76.07%) | 28716/198263 (14.48%) | 28262/153755 (18.38%) |

An additional 331 non-throw records were exercised in the fixed workload.
`detail/object_construction.hpp` improves from 54/288 to 82/288 non-throw
records; its measured lines improve from 17/21 to 20/21. The complete
all-SDK coverage report remains outstanding; native ILCPL's last result is
38.73%, not remeasured here. Keep phase 4 open. Continue with the complete
CI workload when available; prioritize reference resolution callbacks,
portable schema validation and graph failure paths, comparing fixed workloads.
Do not treat these partial measurements as complete milestone qualification.

## Fifth tranche: reference discovery and ownership (2026-12-08)

`d5d67f3` strengthens the existing graph rollback suite with direct shared
reference codec tests across Text, Binary and Wire. Discovery and resolution
callbacks receive the correct object and declared class; explicit bindings
take precedence; resolved references retain the original ownership control
block. Missing, incompatible and ownerless targets, empty nonnull identities
and unregistered references are rejected. Null references bypass discovery
and resolution. Document edge hooks can return an identity or write the
whole representation; incompatible read results are rejected, and custom
identity decoding preserves following input. The original cyclic rollback
tests still pass. Strict Clang 17 Debug passes the modified suite (1/1);
GCC 14.2 Debug coverage passes the same 24 invocations (0.48 s). No production
code or coverage settings change. Both reports contain 51 measured and
executed object reports and identical denominators.

| Scope | Lines hit | Raw records taken | Non-throw records taken |
|---|---:|---:|---:|
| Core, before | 10908/14339 (76.07%) | 28716/198263 (14.48%) | 28262/153755 (18.38%) |
| Core, after | 10932/14339 (76.24%) | 28933/198263 (14.59%) | 28475/153755 (18.52%) |

An additional 213 non-throw records were exercised. `reference_codecs.hpp`
improves from 174/5580 to 341/5580 non-throw records and 44/70 to 68/70
measured lines. At this denominator 2277 more non-throw records must be
exercised to exceed 20%. This is a selected local workload; phase 4 remains
open pending complete comparable CI reports. Native ILCPL's latest result
remains 38.73%, not remeasured. Next prioritize portable schema validation,
reference ownership beyond shared pointers, and graph failure handling;
review existing tests before expanding the workload.

## Sixth tranche: non-owning references and bounded class dictionaries (2026-12-08)

`cf04b01` extends the graph rollback and Binary schema validation suites.
Borrowed stack targets need no shared owner; read-only bindings reject mutable
access; weak references preserve control-block identity without retaining
objects. Document callbacks distinguish borrowed and weak edges, reject
incompatible results, and encode expired references as null. The standalone
stored class dictionary tests enforce inherited collection limits, validate
before output, reject failed streams and excessive physical extents without
consuming input, and reject empty class/property/type names and missing
providers. Both modified strict Clang 17 Debug suites pass (0.17 s).
GCC 14.2 Debug coverage passes the same 24 invocations (0.46 s); 51 object
reports are measured and executed in both runs. New inline/template operations
increase the measured denominator even though the invocation list is unchanged.

| Scope | Lines hit | Raw records taken | Non-throw records taken |
|---|---:|---:|---:|
| Core, before | 10932/14339 (76.24%) | 28933/198263 (14.59%) | 28475/153755 (18.52%) |
| Core, after | 10952/14350 (76.32%) | 29016/198455 (14.62%) | 28550/153894 (18.55%) |

An additional 75 non-throw records are exercised and 139 measured. The
reference codec header changes from 341/5580 to 384/5696; all 76 currently
measured source lines are exercised. Stored class dictionary storage changes
from 107/141 to 124/146 non-throw records. These are not fixed-denominator
comparisons. No production behavior or coverage configuration changed.
Native ILCPL remains 38.73% on its last local workload. Complete comparable
CI reports are still needed; phase 4 stays open. At the new denominator,
2229 additional hits would exceed 20% if the denominator remained fixed.
Prefer the complete coverage artifact and higher-impact existing failure-path
fixtures before investing in further small isolated improvements.
