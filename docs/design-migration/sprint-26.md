# Sprint 26 — stored dictionaries and configured serialization services

Baseline: `06232bac9ff81242034b07a3825016a584d850a6` (Sprint 25).

## Implementation commits

- `dd0d8bdd`: stored string dictionaries; checked configuration, staged encoding and bounded decoding. Independent external dictionary provider declarations.
- `aa0cdb49`: stored class dictionaries and recursive type-layout framing; shared layout codec, canonical validation, limits and malformed-record rejection.
- `ef8e559c`: ordered Wire dictionary negotiation; checked endpoints, offer/decision/transfer/confirmation, digest verification and negotiated provider factories. Failed messages preserve endpoint state.
- `b67ccf27`: configured value bindings and session construction; checked plan compilation, binding role validation and checked session services. Sessions borrow their compiled plans.
- `c459863d`: embedded Binary class record metadata shares recursive layout framing; complete individual records are decoded before identity insertion. The outer class section still adapts native results to legacy errors.

No intentional serialized representation change. Native result operations preserve canonical bytes in focused tests. Input cursor consumption and partial transport writes are not transactional. Complete outer class-section/document publication is not yet result-native. Existing throwing adapters remain in applicable exception-capable configurations.

## Qualification

Clang 17, C++20, strict warnings. Ten Debug CMake/CTest targets passed (five native exception API enabled, five actual `-fno-exceptions -fno-rtti`); test execution 0.06 seconds excluding compilation. Suites: stored string and class dictionaries, Wire dictionary negotiation, stream value configuration, Binary class metadata. GCC 14.2 compiler-disabled Wire negotiation passed. Clang ASan/UBSan compiler-disabled Binary class metadata passed. Existing Binary string dictionary and Wire string/class/session regressions passed at implementation checkpoints; Wire regressions repeated against integrated implementation. Binary inline-body compilation exceeded the execution limit on both attempts; not qualified.

Full-core umbrella syntax with `-fno-rtti` passes. With `-fno-exceptions` alone and with both flags it fails at `reflection/type.hpp:30`, the descriptor metadata hook. An unrestricted baseline probe was interrupted after emitting many cascading diagnostics, not a count of unique blockers.

## Outstanding architecture and next work

No change to the special descriptor/diagnostic metadata hooks this sprint. The owner requires normal class metadata to be statically established and identity retrieval infallible. Independent narrow headers currently allow instantiation/linking of reflected diagnostics and descriptors without the registry/provider symbols and with incomplete `CClassInfo`. Their virtual identity methods nevertheless need implementations. Resolve the actual linkage/provider boundary: one potential approach is a separately linked metadata implementation with provider-independent built-ins (would change the existing standalone linkage contract); another is extracting a self-contained metadata layer with suitable allocation semantics (larger structural work). Neither is an approved change to the owner requirements. Do not silently relax them, introduce fallible identity retrieval or substitute termination. Prioritize this boundary before more independent codec work. Then finish legacy reflection capabilities, complete class/document/graph transactions and consuming chains, retire transitional adapters, and qualify the actual full core without either compiler feature.

Full suite, Release, external CI, MSVC, Apple Clang, optional SDKs, pinned formatting, Doxygen, performance and private acceptance consumer not qualified. Previous runtime-class graph consumer failure not retested. See delivery verification logs and reproduction script.
