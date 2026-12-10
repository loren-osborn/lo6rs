# Derived serialization consumer checkpoint — December 10, 2026

## Baseline and scope

Continued the previous complete bundle `lo6rs-count-free-collections-main.gitbundle`,
`main` at `d1caf56d29d932dd5714218659519deeee8829b2`. Implementation:
`9bf8a1932922bbc9328cf0322657c29128957838`. No earlier patches need replaying. All preceding history is
preserved; no changes were pushed to GitHub.

The independent consumer's R01–R11 feasibility assessment is recorded in
`docs/development/derived-serialization-feedback.md`. New public opt-in
components and usage are documented in `docs/byte-transforms.md`:

- `CByteTransformPipeline`, `transformed_field()`, and `modular_byte_delta()`:
  reversible byte transforms with independent representation limits and exact
  consumption; stage output before invoking an outer writer/semantic reader.
- `deflate_transform()`: optional explicitly linked zlib, raw/zlib/gzip wrappers,
  compression levels and optional exact decoded length; strict one-stream
  policy only. No mandatory new dependency or automatic format selection.
- `planar_byte_transform()`: checked fixed-width elements and channel permutation,
  interleaved row stride and separate preserved padding tail.
- `inclusive_length_framed_field()`: own fixed-width prefix included in length.
- `adler32_digest()`, `checksummed_field()`: bounded contiguous covered payload,
  prefix/trailer, canonical/reversed digest bytes, selected transform stage.
- `checked_byte_region()`: checked borrowed byte/element slices, explicit base
  and alignment, nonmonotonic/repeated/overlapping/empty regions.

The new APIs deliberately reuse the existing stream-field and typed record
interfaces. No semantic image class, historical constants, private data,
new default wire grammar, or alternate contextual resolver was introduced.

## Local qualification

Strict Clang 17 Debug CMake, warnings-as-errors, optional SDKs OFF except the
explicit optional zlib adapter test (zlib 1.3.1): 6/6 selected suites passed,
including stream field contracts, native stream records, checksum, byte
transform, transform framing and DEFLATE. New public independent-header
probes compiled. The final expanded tests include actual nonseekable framing,
truncated input, intermediate budget and consumption failures, golden delta,
plane order, padded rows, explicit checksum byte order/coverage, inclusive
lengths and independent indexed regions. Optional compression tests use
Python-generated raw/zlib/gzip fixtures and independent zlib decode, exercise
large/empty input, wrapper/trailer/truncation errors, no concatenated streams,
exact size/expansion limits and a semantic edit of a typed record. A separate
preimplementation red run was not performed; no known failing test committed.

Strict GCC 14.2 direct builds and execution: 4/4 focused suites passed.
Clang ASan/UBSan (leak detection enabled): 3/3 new implementation suites passed.
Reconfigured CMake with `LO6RS_TEST_ZLIB_ADAPTER=OFF`: 3/3 new core/checksum
suites passed, optional test absent from CTest inventory, and core byte
transform executable had no zlib linkage. All 65 frozen historical fixture
SHA256 checks passed. Public type naming and style configuration synchronization
passed, as did staged diff whitespace check. Nothing relaxed.

Not qualified: authentic ZaxReadTest integration, full ALife/scene and full
local/external CI, AppleClang/MSVC, installed-package tests, optional SDKs other
than zlib, pinned clang-format and Doxygen generation, or any additional
exception-disabled configuration. Stream components use existing CError
contract; external zlib workspace uses backend default allocator, not the
pipeline byte budget. Core configuration is unchanged apart from opt-in tests
and new public headers.

## Next priorities

Use these new APIs in the actual independent consumer and reconcile any
additional requirements before declaring historical compatibility. R05 later
or cyclic derivation and retained padding, R06 arbitrary/cross-buffer coverage
and schema stamp derivation, R07 coordinated cursors, R08 contextual ownership
and mapped/synthetic fields, R09 retained physical fragments and external
knowledge, R10 semantic lexical replay/multi-artifact publication, and R11
candidate policy/fidelity remain open. Keep existing supplementary document
metadata integration, portable declarations, geometry bridge work and all
0.1.0 release gates. Preserve the exclusive application-selected shim contract.
Prioritize CI failures whenever new logs arrive. No release scope is silently
deferred by this response.
