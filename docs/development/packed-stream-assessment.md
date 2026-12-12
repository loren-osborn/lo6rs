# Packed stream requirements: implementation and acceptance status

Baseline: `877d1ad166c96b859201c91a96ce152e2b55f454` (owner-selected options/context interface).
Authoritative request: [consolidated R20–R25](packed-stream-requirements.md).
R01–R19 and all release goals remain in force. Neither experimental patch was
merged. The following are neutral, opt-in additions; do not change default Wire.

| ID | Initial implementation and evidence | Remaining scope |
|---|---|---|
| R20 P0 | Reuse memory/stream cursors. `bitFields`, `record_bit_group`, `bit_aligned_value`, `bit_field_from`, explicit padding value; paired conditional bounded-integer codecs. Exact staged reflected body, limits, alignment and nonseekable transport. | Wider bit-group nesting/ownership shapes, authorized arbitrary-padding discard, portable evidence and broader contextual editor qualification. |
| R21 P0 | Frozen numeric `bit_variant` table over existing native variant, explicit aliases via distinct alternatives, reserved rejection, zero-payload controls; independent byte-ended EOF stream helpers. Twelve-tag synthetic fixture and reflected value variant. | Owning polymorphic class variants, unknown tag retention with independently bounded extent, graph identity and broader per-record publication integration. |
| R22 P0 | Test-side lazy size/index/name policy, independent namespaces, fixed external size, reset, exact source index/name/size versus resolved local ID, fresh options session and discard on failure. No extra core dictionary framework. | Actual resource catalog integration and wider resolver/alias/unknown policies; consumer must select those. Shared arbitrary consumer state is not automatically transactional. |
| R23 P0 | Checked context-selected bound/encoding and earlier decoded field factories. Contextual reflected fixture with 1/3/21 counts, independent source/local mapping and explicit facts revision check in lazy-reference example. | Automatic stale-fact inference is impossible without independent evidence; integrate authentic resource facts, richer evidence and contextual editor usage. |
| R24 P0 | `CBitBoundedIntegerCodec<T>` exact fixed/low-prefix contract, zero singleton, full signed/unsigned width, skip, reject/clamp, arbitrary offsets and both packing orders. Reflected integration with separately selected profiles. | Full required compiler and CI qualification. |
| R24 P1 | Existing fixed signed/unsigned and bounded-offset integer components reused. Scale-one ten-bit biased float acceptance example with exact or explicit ties-away rounding, finite/range checks and endpoint goldens. | General checked biased/scaled integral/floating conversion, explicit quantization/rounding and saturation policies remain open. |
| R25 | [Complete compiled guide](../packed-records.md), independent neutral goldens and failure tests. | Full CI, actual consumer integration and optional SDK/reference qualification. |

The consolidated request asks for default no exceptions/RTTI. Current LO6RS
core explicitly requires both, as documented in the build guide. The narrow
bounded codec does not; test it with both disabled independently. Do not
claim the reflected path meets that conflicting build requirement. Retain it
as the active owner-prioritized [portability restoration](portability-restoration.md)
acceptance item rather than introducing a parallel reflection system. No R26 allocated.

The native semantic variant is a CType; physical tag numbers are a separate
frozen table. A compact range's extent is min/max bits, not a byte-level
`CStreamBoundary`; prepared bit groups explicitly end on byte boundaries and
make no portable schema claim. User callbacks are trusted synchronous code.
Read staging preserves object state on failure; nonseekable transport cannot
rewind. A failed lazy stream's mutable session is discarded, not reused.

## Verification

Final strict Clang 17 Debug selected CTest: 16/16 (0.64 s), including the
four new suites, existing bit/frame/record/mode/dispatch/metadata/contextual
regressions and the compiled reflected guide. The exact compiled guide also
passes an independent strict GCC 14.2 build. Narrow bounded codec: strict
Clang and GCC 14.2 with conversion warnings, `-fno-exceptions -fno-rtti`,
and Clang ASan/UBSan with both disabled; all passed. Exhaustive cases:
1,052,672 range/value/offset/packing/policy combinations. All 65 frozen
fixture checksums match; 27 naming/style/reference tool unit tests pass.
The first missing-property negative test was corrected to accept the existing
reflection lookup exception contract before qualification. See the supplied
verification logs for the actual selected invocations. Full required
external CI remains unqualified. Do not mark the numbered requirements complete
or the full checkpoint green from focused tests. No consumer repository changed.
