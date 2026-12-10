# Compatibility authority and explicit legacy geometry checkpoint

Starting HEAD: `e869d5076ba52dd7c840fdc0c36ae7bce94ce9df`.

## Owner requirement

The application, not the library's ability to decode or recover input, decides
whether a compatibility/version mismatch is valid for its purpose. A known
physical representation is not authorization. An application rejection must
not lead to another automatic fallback.

## Implementation

- `9cc24662`: known dictionary Binary class schema reconciliation now requires
  application approval for absent or reordered known fields, with explicit
  prior recovery policies preserved only for supported additional fields or
  typed alternatives. An installed callback may reject them as well. Evidence
  consists of the serialized class identity and ordered physical schemas. The
  decision is per class per read session, before its field plan is cached.
- External version mismatch approval is an attestation of layout equivalence,
  not a general migration or physical plan switch. The existing application
  envelope can select authorized profiles before class resolution. Exact
  evolution, hard representation errors and native validation remain strict.
- `5f819c24`: legacy point and color descriptor factories moved to the explicit
  legacy geometry header. No factory names, storage types, codec bodies,
  metadata guards or ALife bindings were changed. Modern reflected headers
  no longer expose the legacy factories. Update consumers to include
  `<lo6rs/legacy_geometry.hpp>` when using the historical adapters.
- Scope: known reconcilable Binary class layouts and version aliases only.
  Wider recovery and compatibility paths remain open; trusted callbacks and
  custom codecs are not sandboxed. No complete bridge or image extraction.

## Verification

Clang 17 strict Debug CTest 10/10 (0.51 seconds), GCC 14.2 strict Debug new
suite 1/1; baseline unauthorized missing-field test failed as expected.
The passing test covers callback evidence, matching schemas, exact historical
profile selection, no implicit acceptance, rejection despite ignore and
permissive policies, direct/graph/tree rollback, successful typed recovery and
staged asset rollback, external versions. Configured Binary, embedded
traversal, native metadata, geometric values, legacy geometry, property
constraints, asset context, contextual overrides, and ALife model contract
all passed. 63/63 fixture SHA-256 checks; historical byte-exact document
round trips exercised by both legacy geometry and ALife suites. Python CI
82 passed, 2 skipped; public type naming, style synchronization, diff check
passed. No warning or assertion relaxation. Builds use Debug `-O0 -g0` and
optional SDKs disabled; full local regression, external CI, sanitizers, full
ALife CLI, installed package, pinned formatting and Doxygen remain unverified.

## Next steps

Follow [roadmap](../roadmap.md), [application authority](../asset-contexts.md#application-authority-over-binary-mismatches)
and [legacy geometry](../legacy-geometry.md). Qualify generic physical schema
evidence for the application-owned image type, retain explicit legacy image
support until frozen document acceptance, then continue metadata carriers and
portable declarations. Extend application authority deliberately to remaining
mismatch/recovery paths rather than treating it as an already universal hook.
