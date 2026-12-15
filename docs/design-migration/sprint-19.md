# Exception migration sprint 19 — transforms and direct object references

Baseline `81f3c4eb1291fcaffc54491446d4a90d57717cab`, exact sprint 18 main bundle. No remote push. The portability and source-site debugging rationale is unchanged.

## Implementation checkpoints

- `a5a0bace`: checked erased object capability inspection/composition and borrowed/shared/weak native storage, assignment, restoration and lifetime operations. Tests cover invalid boxed types, class incompatibility, constness, nullability, absent ownership and expired weak observations.
- `5a912758`: result-native byte-transform pipeline and modular delta framing, checked factories, complete consumption and bounds, staged transformed frame operations. Legacy custom byte transforms retain an exception-capable adapter.
- `5b7e437a`: migrate planar rearrangement and optional DEFLATE to result contracts, including shape/stride/extent/permutation checks, wrapper validation, input/output limits, truncation, trailing bytes and codec-state cleanup.
- `c8e8b04a`: direct borrowed/shared/weak reference identity I/O for Text, Binary and Wire. Checks binding, class, constness and ownership and preserves destination on failed read. Direct-only native reference dispatch explicitly excludes traversal callbacks; existing legacy tree/graph traversal and raw collection dispatch remain intact.
- `2725d58e`: migrate checksummed field framing, digest extent, prefix/trailer and reversed digest, staging and verification before child decoding. Trusted digest callbacks retain their existing contract.
- `6bb2e0e0`: migrate indentation frame factory, staged writes, scan/read/skip, prefix and LF/CR behavior, limits and malformed/truncated input.

## Qualification

Clang 17.0.0, GCC 14.2.0, C++20, strict manual `-Wall -Wextra -Werror`, Release CMake warnings-as-errors and zlib 1.3.1. All ten selected CTest targets passed (0.06 s test execution excluding compilation): five optional-native-exception-enabled and five actual `-fno-exceptions -fno-rtti` suites for byte transforms, arrays, checksum, indentation and DEFLATE. GCC byte transforms and Clang ASan/UBSan DEFLATE pass with both compiler features disabled. Focused reference tests passed with optional native propagation enabled and with RTTI disabled (passive mode). Existing smart-object graph/editor regression passed on retry after an initial compilation command timeout; byte transform, transform framing, indentation and DEFLATE regressions pass on the integrated implementation. Full umbrella syntax passes `-fno-rtti`; actual `-fno-exceptions` and both flags continue to fail first at `reflection/type.hpp:30` and further legacy contracts. No complete test matrix or external CI, MSVC, Apple Clang, pinned formatting, Doxygen, other optional SDKs, performance or private acceptance-consumer qualification is claimed.

## Remaining critical path and limitations

Direct reference I/O is not graph discovery or transactional reconstruction. Legacy traversal services, reflected metadata/capability/registration and resource-list reference contracts, section I/O, dictionaries/schema, compatibility translation, object and graph parsing/staging/rollback/publication and higher-level resource/editor/invocation consumers must still migrate. Custom legacy transforms and their compatibility adapters are not compiler-disabled implementations. The digest callback is not a general exception-to-result adapter; arbitrary custom callback exceptions or stream side effects do not imply rollback guarantees. Remove superseded interfaces as consumers move, preserve application-controlled compatibility and source-site native propagation, and qualify the complete core with compiler exceptions and RTTI independently and jointly disabled. Do not claim release readiness or count added result APIs as completed call chains. No publication before owner approval.
