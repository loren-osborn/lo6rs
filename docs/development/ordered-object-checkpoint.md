# Ordered polymorphic child checkpoint — December 10, 2026

## Authoritative baseline

Owner-supplied `lo6rs-dump-2026-12-10-10-05.gitbundle`, `main` at
`684d0a2df764f3164387606e9a30e09aa968de13` (format/reference generation).
The preceding metadata CI repair and fixed-tag nested block work are ancestors.
Do not replay earlier development patches. Feature commit:
`0ba0fc945d8c2727d2086c91402fcdf41b0b37cf`.

## Implemented and qualified

- `lo6rs/serialization/ordered_object_values.hpp` implements
  `record_ordered_object()` and `COrderedObjectAlternative`: explicitly approved
  tag/exact-class/prepared-layout tables, uniquely owned polymorphic child
  definitions and optional explicit nulls. Class visibility, exact effective
  definition, base relationship and constructibility are checked as specified
  in the guide; mismatch/unknown-tag paths do not call a class factory.
- Reuses existing `CClassInfo::create()`, reflected record reconstruction,
  ordered lexical grammar and asset transactions. No game-specific type or
  dependency. No automatic context transition, unknown recovery or graph identity.
- Existing `record_sequence()` and typed local dependencies compose counted
  nullable child lists. No new count parser or collection-boundary contract.
- Read an entire enclosing asset record under `read_asset_document()` or an
  existing active reflected transaction. An asset read without that transaction
  rejects. `hasActiveAssetRead()` exposes the safe lifetime check without
  exposing staged state. A late conflict rolls back application-installed
  profiles and destroys privately staged children. New objects retain their
  factory defaults for fields omitted by a shim.

## Local verification

Clang 17 Debug, strict warnings through CMake, `-O0 -g0`, optional SDKs off:
`lo6rs_stream_record_layout_tests`, `lo6rs_ordered_line_tests`,
`lo6rs_ordered_line_record_tests`, `lo6rs_ordered_object_value_tests`,
`lo6rs_contextual_record_layout_tests`, `lo6rs_external_record_schema_tests`
all passed. Independent header probes built. Focused GCC 14.2 strict C++20
and Clang ASan/UBSan with leak detection passed the new suite. All 65
frozen fixture checksums unchanged. Public naming and style synchronization
checks passed. Tests were developed alongside implementation, not an
independent preimplementation red run; an initial test configuration used
native identifiers where effective serialized names were needed and was
corrected. Final whitespace-only source wraps followed qualification.
No warning/validation relaxation. Full fresh ALife, scene, complete suite,
external CI, authentic ZaxReadTest, optional SDK, installed package, pinned
formatting and Doxygen qualification not performed in this increment.

## Continue in roadmap order

See `docs/development/consumer-format-feedback.md`, `docs/ordered-line-grammar.md`,
`docs/roadmap.md` and `docs/release-plan.md`. Next qualify ownership-bearing
reflected parent bindings and explicit count-free occurrence/cardinality
rules; preserve nested class visibility, exclusive shims and transactional
publication, not just parse success. The current unique-pointer codec is a
native record value, not a general reflected ownership or graph codec. Do not
weaken `CReflectedRecordLayout`'s value-only restrictions without a proven
ownership/rollback contract. Keep actual lexical evidence separate from
canonical semantic output. Continue retained original transformed bytes and
regeneration policy, managed/synthetic/compound contextual transactions,
portable external schema compilation, authentic downstream qualification and
supplementary document metadata integration. All agreed release gates remain
in force. Prioritize any external CI failures before further expansion.
Nothing pushed.
