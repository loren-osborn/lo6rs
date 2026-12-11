# Recursive reflected owning record checkpoint — December 10, 2026

## Baseline and implementation

Start from the delivered bundle's `main`. The feature commit is
`e73b76b684310ea6ce4630999c8a51d1ae89297a`, based on
`896741f4ddf39d2ad6cea22f9e2d226abd8c8f12`. The recovered starting history
includes the owner's `d337805793a88a8ce6e344ade69ec6f31a81d97d` bundle.

`CReflectedRecordLayout::sharedObject()` and `sharedObjects()` explicitly
bind direct native shared owning properties and vectors of shared pointers.
The declared descriptor must match; ordinary value bindings remain restricted.
`asSharedValue<T>()` creates a fresh concrete object privately and supports
approved derived classes. Compose `record_nullable_shared()` or
`record_binary_shared_object<T>()` with `CRecursiveRecordValues` for nullable,
exact or polymorphic tree edges. Explicit contextual class profiles work for
supported direct native properties. No new default document format is added.

Structural writes claim object identities in a shared operation scope. A
recursive class definition is legal, but a repeated runtime object or cycle
is rejected. Independent explicitly nested documents have independent scopes.
Read reconstruction stages fresh pointees before assigning the parent; it
checks an existing subtree for retained metadata and unsupported relationships
before consuming input. An old pointee retained elsewhere is not mutated.
Direct owned bindings do not permit managed/runtime-owned fields or by-value
embedding of a layout with owning fields. Trusted custom callbacks must obey
the contracts; this is not general graph identity or arbitrary callback proof.

## Qualification

Strict Clang 17 Debug selected CTest: 13/13 passed (1.35 s), including owned,
recursive, binary/ordered object, stream/reflected/contextual layouts, binary
inline bodies, mixed strings, metadata, supplementary metadata, smart objects
and the exact new compiled guide. Strict GCC 14.2 independently compiled and
ran the expanded owned-record suite with configured fatal GNU warning flags.
The tests cover a 50-level real reflected tree, self and mutual recursive
class definitions, independent golden bytes, all truncated prefixes of the
small tree, nulls, polymorphic name aliases, wrong profiles, identity/cycle
refusal, depth/byte limits, old-target and retained-metadata refusal, private
construction cleanup, contextual replacement and late asset-profile rollback.
Independent header probe and public naming audit passed; naming, style-sync
and reference tooling unit tests passed 27/27. Earlier test build issues
(private access and expected exception type) were corrected before commit.
Full external CI, optional SDKs, sanitizer qualification, pinned formatting
and generated reference freshness remain open. No game-specific consumer
changes or authentic whole-asset acceptance were made in this increment.

## Next work

Use the new public APIs in the independent reader's next real whole-asset
attempts, including neutral regressions for generic failures. Continue R12/R16
with other ownership shapes and independent graph/class reference mechanisms;
R13 named nullable slots; R06 portable recursive schema evidence; R15/R18
context-selected dynamic grammar and resource names; R19 aggregate/indexed
validation, and the contextual editor work. Keep explicit ownership eligibility,
exclusive contextual profiles, preservation, transaction and resource limits.
Do not add silent fallback, infer arbitrary custom callback fidelity, or restart
numerical coverage machinery. Follow the governing roadmap and release gates.
