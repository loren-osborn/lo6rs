# Application-owned image extraction checkpoint

Starting HEAD: `74cc2727d760bfec23de0765aacc399cfdf5c699`.

## Implemented

- `9b462fdb`: Add optional `CBinaryLayoutCapability` to the existing immutable
  descriptor capability table. The erased `CType::binaryTypeLayout()` returns
  the declaration supplied by `capBinaryTypeLayout()` or no evidence. The
  explicit `CBinaryConfiguration::m_describeType` result takes precedence.
  Remove automatic `image-v1` inference from a native C++ type and semantic
  category. This evidence describes a trusted codec; it does not approve any
  mismatch, suppress application rejection, or authorize opaque recovery for
  arbitrary custom layouts.
- `eb866f90`: Move the concrete packed image value, pixel formats, descriptor
  and original codec into `examples/alife/model/image.hpp` (`alife` namespace).
  ALife's preview, pheromone and mating-field model uses this application-owned
  native type. Both former core image headers are removed; the umbrella retains
  generic `CByteBuffer`. Explicit historical `image-v1` evidence preserves the
  existing positional and dictionary representation. `TypeKind::IMAGE` and the
  historical opaque-replay tag remain, not the concrete type. Existing codec
  arithmetic, blob limits, palette validation and atomic replacement are intact.
- This is an intentional source/API migration. It does not change default
  persistence formats. The example preserves a custom native codec rather than
  converting image storage into reflected CObject fields in this increment.
  New applications can use the ordinary reflected frame examples.

## Qualification

Strict Clang 17 Debug final CTest 6/6 (0.43 seconds): image/bulk codecs,
standalone native reflection, provider allocation-failure rollback, Binary
compatibility authority, historical geometry, ALife model contract. Strict GCC
14.2 Debug image suite 1/1. Baseline undeclared-image regression fails as
expected, then passes with explicit schema evidence and configured override
precedence. Header probe confirms core umbrella no longer defines the native
image class. Four image-using ALife simulation, scenario and replay translation
units pass strict syntax checking. Both frozen fixture groups pass SHA-256
verification (63 files); ALife's 36 historical documents round-trip byte-exactly
through default and explicit historical profiles. CI tooling 82 passed/2 skipped;
public type naming, style configuration sync, 238 changed-guide relative file
links and Git diff check pass.

The broader configured Binary/inline traversal rebuild was deliberately
interrupted to prioritize the migration-specific checks. Full local regression,
ALife CLI, external CI, optional SDKs, installed package, sanitizers, pinned
clang-format 23.1.1 and Doxygen 1.18.0 remain outstanding. API docs are not
regenerated. No compiler warning or assertion relaxation.

## Next

Follow the [governing roadmap](../roadmap.md#owner-approved-class-representation-and-value-class-migration-2026-12-08).
Retain explicit historical geometry adapters until fully qualified replacements
preserve actual physical bytes and interaction behavior. Continue generalized
application-authorized compatibility and supplementary Binary/Wire metadata
carriers, with stable paths or serialized identities and one transactional
publication. No carrier encoding has been selected. Never infer application
acceptance from a codec's mechanical ability to interpret data. Continue
portable declarations, comprehensibility and release qualification. Fresh CI
failures take precedence. Independent reader research remains out of scope.
