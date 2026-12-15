# Exception migration sprint 06 — December 14, 2026

Baseline: `dcaf0c9d` (sprint 05 main bundle). Continue mandatory exception
removal under the agreed design; no remote push. This increment moves
configured Binary's index dispatch, dictionary storage and evidence I/O to
shared result contracts rather than attempting to change the persisted format.

## Implementation checkpoints

| Commit | Scope |
| --- | --- |
| `aae4b23c` | Result-first stream boundary validation and virtual index codec contracts. Native fixed32, network32, varuint, decimal and base-128 index paths propagate the active diagnostic context. Explicit temporary legacy adapter for framed and Unicode index codecs. |
| `05874b2a` | Result-first string pool and encounter-order dictionary APIs. Binary pool decoding and fixed installation stage the complete mapping; invalid offsets, duplicate entries, truncation and resource limits leave it unpublished and retryable. Encoding checks the complete byte budget. |
| `1574c306` | Shared checked Binary count, byte and section-end helpers; digest record generation, reading and verification use the same active diagnostics. Invalid digest parts are checked before writing either part. Existing string dictionary uses the shared helpers. |

Three implementation commits, 16 distinct files, +821/-179 lines before
this documentation checkpoint. No new test executable or full CI job.
Existing tests cover native encoding and boundary contracts; new cases cover
all truncated prefixes, retry, fixed and empty pools, exact budgets, invalid
representations, nested error equivalence, digest identity and mismatch.
The reader pool is fixed on successful publication, even when empty. Decoded
pools do not permanently duplicate their keys in a separate lookup map.
The uncommon intern query against a decoded pool scans its entries; its cost
has not been benchmarked. Application digest implementations remain trusted
code, not subject to automatic exception translation.

## Qualification

- Each implementation checkpoint passed the expanded narrow suite on GCC 14
  and Clang 17 with strict warnings as errors, in enabled, passive (compiler
  exceptions available but optional API disabled and RTTI off), and disabled
  (compiler exceptions and RTTI off) configurations: 18 suite invocations.
- Combined first two commits and final combined implementation: 24/24
  selected Clang Release CTest entries pass in each run,
  including Binary dictionary, section directory, compatibility authority,
  framed indices, variable integers, bit components, result readers and
  asset context result tests. Existing independent header probes compiled.
  Five additional independent Clang header probes pass with exceptions and
  RTTI disabled and CObject incomplete (indices, string pool, shared Binary
  I/O, digest I/O and string dictionary).
- Clang ASan/UBSan on the final asset-context/dictionary/digest result suite
  passes with compiler exceptions and RTTI disabled.
- Final full umbrella Clang RTTI-disabled syntax probe passes. Full umbrella
  exception-disabled probe still fails first in `formats/binary.hpp` legacy
  `legacy_result_value` adapters. This is not a full no-exception build.
- No new CI evidence, Apple/MSVC, SDK, pinned format/Doxygen or private
  consumer qualification. No measured CI speedup.

## Source inventory and next steps

Explicit throw tokens 2,006 -> 1,971; catch clauses 79 -> 82; source-site
`LO6RS_FAIL` calls 131 -> 171 (macro definitions excluded). The additional
catch clauses are explicitly guarded legacy index adaptation and anticipated
stream errors. This lexical audit is not a mandatory dependency count or a
completion percentage. A legacy adapter may lose the original failure-site
stack; it cannot stand in for the native result implementation. Its old
`CError` throws remain temporarily available only with compiler exception
support, and must be removed after the dependent callers migrate.

The principal blockers remain `CError`'s reflected base and the `CType`
virtual operations. The current error still derives from `std::runtime_error`;
changing it in isolation breaks legacy exception consumers. Several narrow
header tests explicitly require an incomplete `CObject`; resolve the
bootstrap and provider dependency contract deliberately before changing those
probes. Do not conceal the dependency by adding multiple inheritance or by
silently removing operations from exception-disabled builds.

Prioritize a coherent format-policy/collection/virtual-property call chain
and the reflection/error bootstrap, rather than more stand-alone convenience
APIs. Migrate framed/Unicode index adapters and higher Binary class dictionary
and document/session paths as their dependencies become result-native.
Root/child transactional mappers and configurable block dispatch remain
approved roadmap requirements. Preserve the application recovery authority,
pre-alpha clarity policy, and no-known-red policy. Request owner CI logs when
pushed; retain the 45-minute interim and 10-minute long-term CI goals.
