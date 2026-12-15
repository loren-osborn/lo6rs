# Sprint 14: configured strings and physical object identities

Baseline: `6d2523cfdbb53e490bbb3bc3a918d3d7471f02dc` (the exact owner-designated bundle, recovered from the file Library).

## Implementation commits

- `5d0f63551c57f805634d9ec572f1ef4a7e0d9b12`: native result virtuals and six byte-string representations (quoted, terminated, length-prefixed, counted-and-terminated, pooled and hex). Nested index/string and pool failures propagate; focused tests exercise encoding, limits and malformed input.
- `5e2135fee31d252895866a074942e79f74e695ff`: Unicode result operations preserve UTF-8/UTF-16 and counted byte/code-unit/scalar representations; tests cover malformed extents and following-field boundaries.
- `0626c30048fe33c8a1f182ee1d7e8ee05ad3da75`: configured string role selection, Binary session virtuals, and reflected standard/managed/PMR strings and enum names share result dispatch. Configured wire representation and custom format distinctions are retained. PMR reads stage with the destination allocator; tests cover limits, context and failed-read invariants.
- `350b1306ecec68cc623417b228b1fc3727b9069e`: physical identity encoding and decoding in built-in formats and configured Binary sessions now use native scalar/string/index results. Tests cover ordinary and configured fixed32 and string identities, nulls, exact bytes, malformed and truncated data. This is not migration of semantic pointer binding or graph reconstruction.

## Qualification

Linux Clang 17.0.0 and GCC 14.2.0, C++20, `-Wall -Wextra -Werror` for focused checks. Clang focused stream primitives (passive and optional exception API enabled), Unicode strings (no RTTI), complete stream-component behavioral suite, standalone Binary string dictionary suite, and GCC focused primitives (no RTTI) passed. Clang asset-context result suite with actual `-fno-exceptions -fno-rtti` passed, including ASan/UBSan. Independent syntax probes for `formats/sessions.hpp`, `formats/string_result_dispatch.hpp` and `formats/identity.hpp` passed with both compiler flags. The umbrella syntax probe passes `-fno-rtti` alone. Baseline and final umbrella compilation fail with `-fno-exceptions` alone and with both flags, starting at LegacyText facade adapters. These are real compiler flags, not simply optional public exception API selection.

The complete configured-Binary suite and other unreported suites are not qualified here. A first complete stream-suite command timed out; a subsequent run passed. Full CMake/CTest/CI, MSVC, Apple Clang, pinned clang-format/Doxygen, optional SDKs, performance and external consumer acceptance remain unqualified. No new CI job or third-party dependency was introduced.

## Remaining work

The six byte-string and Unicode codec execution paths are native; configuration constructors and framed/custom legacy codecs still require exception support. `CLegacyStringCodec` is an explicitly transitional base used by the framed string and three legacy test components. It cannot reconstruct the original live diagnostic stack. The existing field/transform and exactly-once continuation contracts, configured section/class dictionaries, semantic object/resource references, erased generic/tree/graph dispatch and complete reflected transactions remain legacy or mixed. Prioritize their consuming call chains and the actual exception-disabled umbrella diagnostics. Do not disable functionality or terminate instead of reporting recoverable failures. Remove transitional wrappers and adapters as each consuming chain migrates; do not regard any syntax-only or narrow behavioral probe as complete core independence. Keep the full roadmap and architecture decisions. The branch remains unpublished pending owner approval.
