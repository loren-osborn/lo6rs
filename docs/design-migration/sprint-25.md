# Exception migration sprint 25

Baseline: `f78d6d589979f806fab40c9ab0915b093f0bd74e` (sprint 24).

## Implementation

- `2072c153`: startup registration of built-in descriptor and diagnostic
  metaclasses when their complete opt-in reflection headers are included.
  Existing manual entry points remain compatible. Narrow result/descriptor
  headers retain their hooks; this does not solve the underlying ABI/provider
  boundary or guarantee arbitrary cross-TU initialization order.
- `0ae4e9cf`: use accessor-backed class references in Binary and Text
  serialization caches and declaration policies, including physical profiles.
- `9288acd9`: native results throughout canonical schema, dictionary, dynamic
  vocabulary and resource mapping fingerprint construction, preserving the
  canonical representation and legacy boundary categories.
- `a311f693`: native configured Binary offset, counted and external string
  sections; validate external evidence and full section consumption before
  installing a fixed mapping. Session boundaries remain legacy adapters.

## Qualification

Clang 17, C++20, strict warnings. Direct tests for self-reflection, reflected
errors, Text schema configuration, Binary inline bodies, physical profiles,
script class declarations (producer and consumer), canonical fingerprints and
Binary string dictionaries passed at their implementation checkpoints. New
fingerprint and string-section result suites passed both with optional native
exceptions enabled and with `-fno-exceptions -fno-rtti`. Existing Binary string
dictionary regression rerun against the integrated implementation passed.
New suites are registered in CMake; full CTest, GCC, sanitizers and external CI
are not qualified by this sprint.

Final full-core syntax probes: `-fno-rtti` passes; `-fno-exceptions` and both
flags fail. First failure remains `reflection/type.hpp:30`, the legacy
self-reflection accessor hook. No new fallible normal metadata API is intended.

## Outstanding work

Resolve the narrow-header object ABI and provider-backed metadata construction
boundary. The opt-in header registrars are only partial progress toward uniform
normal class startup. The persistent normal metadata pointer audit remains
incomplete. Migrate the remaining class dictionary and document session
contracts, descriptor capabilities, reflected object/graph transactions and
higher-level consumers. Do not replace recoverable failure with termination or
claim the full compiler-disabled core is ready. The baseline runtime-class graph
consumer failure noted in sprint 23 has not been requalified. Keep all original
acceptance and release gates.
