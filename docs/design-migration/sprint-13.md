# Sprint 13: reflected strings and enumerations

Baseline: `7e06c1a9ed0f8552b3b13ef3b908cd20bd78189a`.
Implementation: `46fb5d36c2a7339bed9d9611008390f7ccbf229f`.

Ordinary and defaulted native descriptors now opt into result operations for
standard, managed and PMR strings and native enums. Semantic enumerations
validate declared choices before publishing decoded values; named encodings
use the existing string grammar, numeric encodings use the underlying scalar
codec. String restoration stages with the destination allocator. The erased
string dispatch is independently includable with compiler exceptions disabled.

The new string result path deliberately excludes configured stream-value and
Binary document sessions, whose string callbacks remain legacy-only. It does
not silently substitute native string framing for those sessions. Custom
formats retain legacy behavior. This is not a complete object call-chain
migration and does not eliminate the full-core LegacyText compilation blocker.

Qualification: strict Clang reflection tests in passive and optional-exception
modes, GCC passive reflection tests, Clang actual `-fno-exceptions -fno-rtti`
asset-context tests, and independent string dispatch header syntax check.
The full umbrella still fails at LegacyText adapters. Full CI, MSVC, Apple
Clang, formatting, Doxygen and performance are not qualified. A combined
compiler invocation timed out during GCC compilation; a separate GCC passive
rerun passed. No new test executable or CI job was introduced.

Next: migrate session string contracts and complete object/format call chains
in large dependency-ordered batches; remove transitional adapters rather than
adding parallel implementations. Prioritize actual exception-disabled core
compilation and behavioral tests. All existing roadmap requirements remain.
