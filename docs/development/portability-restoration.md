# Restore RTTI-independent and exception-independent LO6RS

The [December 12 engineering priorities](near-term-engineering-priorities.md)
clarify CI allocation and supersede any interpretation requiring additional
full builds for each feature combination.

## Portability rather than language-feature preference

Support for resource-constrained, embedded and game-console deployments and
other restricted toolchain configurations is the motivation. Historical
PlayStation development environments are one motivating example; this is not
a claim about every PlayStation generation, SDK or compiler configuration.
C++ exceptions and RTTI are useful facilities when available. LO6RS does not
claim its alternatives are universally superior. The goal is substantially
equivalent recoverable diagnostics, propagation and recovery without requiring
compiler exceptions, and reflection without requiring compiler RTTI (LO6RS
already needs its own richer metadata). Optional native propagation deliberately
throws at the original terminal failure site so debuggers can inspect the
native stack and local state before unwinding. The full-core exception-disabled
build remains a migration target, not a completed capability.

## Governing owner decision (December 11, 2026)

This is restoration of an existing architecture requirement, not an optional
new feature. The [coding style error policy](coding-style.md#error-handling-and-portability)
requires structured failures and independent compiler RTTI/exception settings.
The initial implementation used compiler RTTI and exceptions before the policy
was enforced; subsequent development accumulated dependencies. The owner has
reaffirmed that LO6RS must not depend on compiler RTTI, and that the primary
operations must work without compiler exceptions. An optional numeric
`LO6RS_ENABLE_EXCEPTIONS` define enables convenience wrappers that call the
same structured-result operations and select native throwing at the failure
site, rather than translating returned errors at the public boundary.
Default wrappers are off. ILCPL's existing independent implementation is the
model, not a competing reflection or error library.

Prioritize this restoration ahead of additional R20–R25 features. Preserve
R01–R25 and all earlier architectural goals, readable interfaces, the pre-alpha
policy, existing qualification fixtures where useful, and no red commits.
A focused local run is not full CI; report actual configurations and gaps.

## First increment: native subobject casting (historical)

Starting HEAD: `1677e5d955d784630bb835aa256973248a068155`.

- Originally used `ilcpl::CTypeId` for the native subobject query (superseded
  below), independent of reflected
  metadata, registration order or the effective contextual class description.
- `object_cast<T>()` and `shared_object_cast<T>()` are nonthrowing pointer
  APIs. The normal class declaration macros implement the query. Explicit
  manual native classes can opt in with `LO6RS_DECLARE_NATIVE_CAST`.
- Native registration and reference-returning property/method bindings require
  an exact declared target at compile time. Existing throwing callers retain
  their bad-cast failure contract pending the result-API migration.
- CObject metadata objects, concrete CRTP CType descriptors and runtime slots
  use the native query; the private runtime-property access interface is
  exposed only by its real compiled bridge. No contextual class description
  can authorize access to an incompatible native subobject.
- The lightweight standalone casting target does not use class registration or
  metadata. It compiles with `-fno-rtti` on the standard any backend. The full
  reflection integration test still uses the compiler's normal settings.
  The Boost.Any workaround is not yet qualified without compiler RTTI.
- Migrate 61 of 67 explicit compiler casts in the core headers. The remaining
  six are non-CObject resource/collection/provenance interface queries and
  complete-object-address calculation. `CProperty::offset()` currently
  measures relative to the most-derived native object. Do not substitute the
  CObject subobject address or assume zero adjustment in multiple inheritance.
- Do not replace `typeid(*this)` exact-type checks with an ancestry query.
  `CNativeType<T>` uses exact-type checks to avoid bypassing custom descriptor
  copy/assignment behavior. Replace those with explicit safe native storage
  capabilities, or another exact declaration contract, and qualify custom
  descriptors before deleting the RTTI. A native base query alone is not exact
  dynamic identity for undeclared subclasses.

The [casting guide](../native-object-casts.md) documents usage and migration.
No serialized representation or default format is intentionally changed.
The baseline still requires the standard RTTI-bearing semantic identity,
format IDs, type-erased value identity, and exceptions in many paths. This
increment is not a claim that full LO6RS compiles without either feature.

## Local verification of this increment

- Strict Clang 17 Debug standard-any build, optional SDK adapters disabled:
  ten rebuilt CTest invocations passed (0.10 s): standalone native cast,
  reflected native cast, self-reflection, smart objects, runtime classes,
  runtime layouts, class publication, metadata coverage, packed records and
  allocation-failure context binding. The standalone cast target explicitly
  compiles with `-fno-rtti` and fatal warnings.
- Independent GCC 14.2 standalone native cast test with `-fno-rtti` and strict
  warnings passed. Clang ASan/UBSan plus `-fno-rtti` also passed the standalone
  test. These are not full-core disabled-runtime/sanitizer runs.
- The first test failed before introducing the native cast declaration.
  An intentional wrong-class macro declaration failed compilation after the
  migration. New tests also enforce missing declaration detection, native
  pointer adjustment, constness, ownership, incompatible class claims and
  actual runtime storage access.
- Repaired pre-existing context migration mistakes in runtime class/layout
  tests (model `m_objects` had been replaced with context bindings) and in
  the allocation-failure context test (obsolete aggregate assertion). Those
  tests now compile and pass. No expected serialized bytes were rewritten.
- 65 fixture checksum entries verified. Public type-name audit and the 27
  public-type/style/reference tooling unit tests passed; identifier audit
  had eight passes and two configured skips. Local file destinations checked
  in edited guides; heading anchors/external links not exhaustively qualified.

Full external CI, the complete test inventory, ALife and separate consumer
rebuilds, all SDK configurations, pinned formatting and Doxygen generation
remain outstanding. The current checkout is a focused local checkpoint, not
an externally green baseline.

## Second increment: restore LO6RS ownership of native casting

Authoritative starting HEAD: `32fd39e054f5582256e5aff034c0861cd371fca8`.
Owner clarification: LO6RS owns native CObject reflection and casting;
ILCPL owns native value/callable type identity, invocation and conversion.
Do not build general compiler RTTI. The effective contextual class describes
serialization/editing, not proof of native inheritance. No redundant class
hierarchy registration is permitted.

Investigated `GetStaticClassInfo()`, first-use class registration, and the
self-reflecting descriptor CRTP. Class metadata itself is built from CObjects
and can be unregistered or contextual; a direct descriptor-address token
would introduce construction/registration dependencies. Instead, existing
native declarations emit the address of a LO6RS-owned inline class token
(`detail::CNativeClassId`), distinct from ILCPL's native value token. It is
restricted to CObject-derived classes and has no persistent meaning.
`CObjectCastAccess` is now restricted to CObject targets; runtime slots have
a dedicated typed query on CObject. Neither ordinary native class macros nor
application calls to `object_cast` / `shared_object_cast` change. No ILCPL
implementation change is needed.

Five non-CObject RTTI queries replaced:

| Previous query | Explicit contract |
|---|---|
| Catalog validation and residency metadata | `CListBase::resourceCatalog()` returns the retaining interface or null. |
| Contextual ordinary named list | `matchesNamedList` checks exact native value and tag IDs; all operations use the base list interface, no downcast. ILCPL's native value identity is appropriate here. |
| Plain counted collection | `countCodec()` explicitly promises plain count framing or returns empty; portable descriptions still recognize only approved count encodings. |
| Binary recovery provenance | Typed `binaryRecovery()` capability returns the owned evidence or null; shared pointer aliasing retains the source control block. Implementations must return a pointer whose lifetime is owned by the source provenance. |

The two resource call sites count separately. `CProperty::offset()` remains
the sole unconditional compiler `dynamic_cast` in core headers: keep its
complete-object semantics, including undeclared descendants, until a safe
explicit contract is designed. Merely inheriting a native declaration does
not prove the declared class is the complete most-derived object.

Compiler capability detection lives in `lo6rs/config.hpp`. Compiler support
and optional wrappers are distinct. The new wrapper macro defaults to 0 and
rejects unsupported enablement; legacy throwing paths remain pending.
Debug native cast cross-checking is a program-wide opt-in, with no checks
in NDEBUG or RTTI-disabled builds. It checks successful unambiguous declared
casts; false negatives may be intentional (undeclared classes). No production
algorithm uses the debug cast to decide success. All TUs must agree on the
verification and assertion settings; disabled verification does not depend
on the compiler RTTI macro in the inline cast body.

The recursive structural-record registry now uses ILCPL's existing exact
native value type ID for its typed codec declaration/definition checks; no
native CObject identity is involved. Four RTTI-dependent source lines were
removed from that registry. 117 source lines matching `typeid(`,
`std::type_index` or `std::type_info` remain in core headers; this is a line
inventory, not a count of expressions or completed portability.

See [the programming guide](../native-object-casts.md) and [build guide](../build.md)
for the new configuration and migration notes. No format or fixture changes.

### Second-increment local verification

- Clang 17 Debug, `-O0 -g0`, standard-any, strict fatal warnings, optional
  scripting/PhysicsFS disabled, examples disabled: rebuilt and ran 16 selected
  CTest invocations (16 passed, 0.77 s). These comprise native casting (two
  TUs, RTTI disabled), native casting with independent RTTI verification,
  reflected casting, runtime classes, runtime layouts, asset catalogs,
  metadata coverage, recursive/owned record values, binary compatibility
  authority, and the six config-header-only feature combinations.
- The first test run had one failure: the new collection-description check
  used `record_integer`, which does not promise a portable description. The
  final test checks a described `record_scalar` as well as the undescribed
  integer and marker cases. The corrected complete selected rerun passes;
  no implementation semantics or historical goldens were changed for this.
- Independently built and ran the two-TU standalone cast test with GCC 14.2
  and Clang 17, strict warnings, in each of RTTI off, RTTI on with verification,
  and RTTI on with verification plus NDEBUG. Six valid config-header-only
  combinations passed for each compiler, and both invalid combinations
  (wrappers on without exceptions, verification on without RTTI) produced
  the required compiler diagnostics. Clang ASan/UBSan with RTTI disabled
  passed the two-TU standalone cast test. A separate strict Clang full
  reflected casting integration executable with verification enabled uniformly
  across its three TUs passed.
- All 65 independent historical fixture hashes match. Public type-name audit
  and 21 formatting/reference-tool unit tests pass. These unit tests are not
  a run of the pinned clang-format formatter or Doxygen generation.
- Not qualified: full compiler matrix, full test inventory, full-core RTTI
  or exception disablement, MSVC/Apple Clang, Boost.Any, ALife, installed and
  source consumers, optional SDKs, full-core sanitizers, pinned clang-format
  and Doxygen. The MSVC config-only test matrix is not wired up yet; it needs
  a directory-local inherited runtime flag policy to avoid driver diagnostics.
  No external CI success is claimed. The config-only matrix is not a wrapper
  behavior test or a full-core runtime-feature gate.

## Ordered remaining work

1. Resolve complete native object address/offset semantics without silently
   accepting base-relative offsets for undeclared derived objects. Inventory and
   migrate the remaining `typeid`, `std::type_index`, `std::type_info` usages by
   responsibility, not by blindly introducing a shared generalized RTTI.
   Use existing ILCPL native value identity where appropriate (typed recursive
   records, resource tags, native CType value identity); use explicit physical
   format and editor contracts for those distinct responsibilities. Exact
   descriptor copy/assignment and inline-object storage checks require explicit
   safe contracts, not a native ancestry check. Add custom-descriptor
   regression tests before changing them.
2. Review type-erased value storage (including the temporary MSVC Boost.Any
   workaround); ensure checked access without RTTI and without exceptions.
   Migrate tests, ALife, docs and optional SDK boundaries. Gate the **whole**
   core and consumers under RTTI-disabled builds. Do not claim the narrow
   target is sufficient for this gate.
3. Define the common structured result/error and diagnostic location contract.
   Reuse the existing ILCPL result conventions where appropriate. Adopt
   structured validation, checked factories, callbacks and value/storage APIs.
   Replace exception-driven recovery and rollback with explicit errors and
   uncommitted RAII transactions. Preserve semantic failures and error context.
4. Migrate primitive codecs, reflected descriptors/properties, graphs and
   structural serialization, resource catalogs, editor and scripting APIs.
   Reuse actual implementations from optional throwing wrappers; do not catch
   exceptions to implement the primary nonthrowing API. Resolve allocation
   exhaustion, invariants and exceptions from external SDKs/callbacks as
   separate policy decisions before making blanket recovery guarantees.
5. Qualify compiler-feature contracts using existing full CI jobs and targeted
   tests, as specified in the December 12 direction. The valid combinations are: RTTI off, compiler exceptions
   off, wrappers off (default); RTTI off, compiler exceptions on, wrappers off;
   RTTI off, compiler exceptions on, wrappers on. Also test interoperability
   with applications enabling RTTI (compiler exceptions on and off), and
   reject wrappers on with compiler exceptions off. Propagate configuration
   consistently across translation units; do not force RTTI or exceptions on
   in exported core usage requirements. Keep independently tested ILCPL
   settings coordinated. Qualify GCC, Clang, Apple Clang and MSVC, relevant
   optional SDKs, actual consumers, sanitizers and existing test-time budget.

## Migration notes

A native declared class needs no change to its declaration. Replace
`dynamic_cast<T*>(ptr)` with `object_cast<T>(ptr)` for native CObject targets,
checking the result; replace `std::dynamic_pointer_cast<T>(owner)` with
`shared_object_cast<T>(owner)`. For a const pointer the returned pointer is
const. There is intentionally no general public reference-throwing cast or
arbitrary cross-cast to unrelated polymorphic interfaces. Add the explicit
native declaration to manually bound native targets. Logical `isA()` remains
available for reflected ancestry and must not substitute for native casting.

## Structured-result migration constraints (owner clarification)

Make structured-result operations primary, with a shared diagnostic vocabulary
and location/context; reuse applicable ILCPL conventions. Do not catch legacy
throwing operations as the final implementation of a result API. Optional
throwing wrappers translate the *same* diagnostic. Preserve rollback with
RAII guards, private staging and explicit commit, not exception-only unwinding.
Cover semantic validation, malformed input, property/class lookup, checked
factories, resource retention, callbacks/recovery, editor and scripting
operations. Allocation exhaustion, internal invariants and external SDK or
application exceptions need distinct explicit policies. Do not promise
recoverable standard-container allocation failure without qualification.
Recoverable failures must not become assertions, process termination or
silent loss. The eventual default disables RTTI, compiler exceptions and
wrappers. The present core cannot yet use that default; do not make a red
whole-core build gate the normal build. Add progressively broader real gates.

## Third increment (WIP): owner-directed bootstrap and interface simplification

Owner requests `GetStaticClassInfo()` as the static native accessor, with the
function-local descriptor pointer established before population. The generated
class builder now uses a recursive mutex and an early pointer; the old accessor
is a transitional forwarding alias. A recursive property declaration tests
identity availability. This is not yet a universal bootstrap: parent resolution
precedes pointer establishment, self-reflection still uses accessor globals,
and manual native declarations still use separate tokens. In particular, do not
assume incomplete metadata is safe to enumerate or publish, or that resetting a
failed slot is sufficient if another descriptor retained its address. Resolve
failure/lifetime and cross-class publication semantics before removing tokens.

Resource traversal now carries `CResourceList` directly. Metadata inspection
requests optional retention information rather than a concrete resource
interface. Resource dependency tags use existing ILCPL native type identity
rather than compiler RTTI; these tags are not CObject classes. No new general
RTTI system is intended.

Next: unify bootstrap for descriptor metaclasses, test mutual recursion and
concurrent first use, then remove redundant native identity. Audit contextual
list ownership, codec descriptions, provenance and runtime property operations;
review removal of unused native property offsets. Continue remaining typeid
migration, then structured nonthrowing core results and optional throwing
adapters. Preserve all existing serialization goals and historical fixtures.
Memory exhaustion policy remains open. This WIP is explicitly authorized by
the owner when a green checkpoint cannot be established; it is not a green
baseline or a claim of full RTTI/exception independence.

### Follow-up WIP: format policy identity and accessor migration

The generated `GetStaticClassInfo()` declaration introduced in 69414aa7 conflicted
with handwritten `GetStaticClassInfo()` definitions. Rename those definitions to
match the new declaration, retaining the forwarding alias. This does not yet
convert their initialization bodies to the two-phase protocol.

Physical format policy dispatch now compares exact ILCPL native type identities
rather than compiler RTTI. These are non-CObject policy types; the persistent
format identifiers and wire encodings are unchanged. This is not a replacement
for CObject class identity. Self-reflection bootstrap, remaining native value
RTTI, structured error propagation and full compiler-feature builds remain open.

### Catalog binding WIP

Repair ordered-line limit tests to use CContext::limits() and pointers to
CSerializationLimits members. Context-local catalog bindings now use existing
ILCPL exact native type identity, with equality lookup in a vector instead of
ordering compiler type_index keys. Binding and lookup share the same typed
key; duplicate and null bindings remain rejected. This trades logarithmic
lookup for linear lookup in the small context-local catalog set. No new RTTI
mechanism or persistent identity is introduced. The existing throwing binding
interface still requires migration to explicit results. Universal class-info
bootstrap and complete portability qualification remain outstanding.

### Native storage identity WIP

CType::nativeType() now returns ilcpl::CTypeId rather than std::type_index.
Storage comparisons normalize top-level cv/ref qualifiers, preserving the
previous typeid contract; ILCPL's exact callable identity remains unchanged.
Custom scripting conversion registration uses one equality-searched identity
key instead of two parallel identities. This changes a pre-alpha public API,
not persistent wire identifiers. Concrete descriptor dynamic-type checks are
intentionally retained until the native class-info bootstrap is resolved.
The native reflection target builds and passes; full qualification is pending.

### Native property offset removal

Removed the unused complete-object offset API rather than substituting an
incorrect base-relative offset. Regression tests now verify actual member
addresses and runtime storage access. The optional compiler RTTI cast verifier
remains; no unconditional dynamic_cast remains in core headers.

### Initial result-first catalog binding

`CCatalogBindings::tryBind` reports success, null input or duplicate type
without explicit throws. Existing `bind` is a transitional result-to-exception
adapter, not yet feature-gated because public callers still use it. Allocation
failure policy remains undecided. This is a narrow migration, not the general
structured diagnostic contract or an exception-disabled core build.

### Editor identity, final string descriptors and type-erased storage

After the build-efficiency checkpoint `a36911eb`, remove the editor registry's
compiler type-index dependency using existing ILCPL exact type identity.
`CTypedBackend<Derived, Base>` opts a final backend into typed property and
value editor overrides. Generic backends do not require an identity. The final
leaf requirement prevents a subclass from silently inheriting a different
concrete backend's key; shared behavior remains extensible through an untyped
base. `CStreamBackendBase` preserves the reusable stream implementation.
This is a pre-alpha source API change for previously implicit typed backend
registrations. All four built-in backends and the scene example opt in.
No persistent identity is introduced. Backend identity alone is tested across
translation units with RTTI and (on GCC/Clang) compiler exceptions disabled.
The full editor still depends on the reflected core and throwing operations.

The Boost.Any compatibility wrapper exposes the legacy `type()` query only
when compiler RTTI is present, while its checked casts retain the existing
storage and error behavior. The memory-any test now also runs with RTTI off,
and the existing disabled-RTTI native object cast gate runs with either
configured Any backend. Compiler exceptions are still required for the Any
contract. MSVC's disabled-exception flag policy remains outstanding.

The compact fallback string carriers recognize the library's two final string
semantic descriptors via the existing native cast hook, independent of
metaclass registration. Same-native-storage custom descriptors keep their
owned-value lifecycle rather than being treated as the built-in descriptors.

Seven source lines still require compiler RTTI unconditionally: four in
`reflection/native_type.hpp`, two in `serialization/inline_objects.hpp`, and
one in `detail/text_class_layouts.hpp`. The optional native cast verifier and
the now-conditional Boost.Any type query remain intentionally RTTI-dependent.
Do not equate a successful ancestry cast with an exact type query. The plain
native descriptor optimizations need an explicit plain-storage contract, or
an equivalent exact-identity design preserving custom descriptor lifetimes,
equality and defaults. Inline-object validation needs an explicit contract
for undeclared native subclasses: the existing ancestry hook cannot identify
an undeclared most-derived type. Universal class-info bootstrap and whole-core
RTTI/exception-disabled qualification remain outstanding.


## December 12: callback-based result migration, first increment

Owner direction: prefer a synchronous optional application callback to decide
how a potential serialized-data failure can be resolved before terminal
failure. Null or rejection fails otherwise unresolved conditions. Existing
compatibility authorizations remain sufficient; do not ask again or relax
hard physical constraints. The initial implementation used
`std::variant<T, lo6rs::CError>` (`CResult<T>`) for success or terminal error,
with `std::monostate` for successful void-like operations. The third increment
below supersedes that representation. Keep optional throwing convenience APIs
on top of that same core.

Starting from the owner-supplied `e6d40ced` main, the first migrated paths are
native byte/fixed/varint/Boolean reads and external Binary version authorization.
`CError` now has a structured `ErrorCode`; the existing exception base remains
transitional to preserve the many current catch sites. No reflection or
allocator provider is needed for the new narrow result APIs. The native
Binary/Wire application Boolean reader allows an explicit replacement callback
for a complete invalid byte, including the known field name. No callback or
rejection fails. Raw framing, custom representations, speculative value probes
and strict convenience readers do not authorize this repair. Existing
object-level rollback is tested on denial after an earlier field was read.
The legacy readers bridge results into exceptions; this is not full disabled
exception or RTTI support. Existing version authorization behavior is preserved.
See the [usage guide](../error-handling.md).

Next migrate a family of higher-level readers using the same result approach,
with structured locations/causes, transaction guards, and explicit distinctions
between candidate mismatch and terminal errors. Do not introduce a universal
ignore-error callback or recover non-delimitable input. Allocation-failure
policy remains unresolved. Track compilation and runtime costs rather than
assuming result propagation is free. Preserve the existing CI matrix and
continue progressively broader compiler-enforced portability qualification.

## Callback-based result migration, second increment

The original error code and `what()` survive propagation through immutable,
owned diagnostic frames (`CError::withContext`). `describe()` renders the
context chain; individual byte counts are operation-relative, not fabricated
absolute stream offsets. Native fixed, varint, Boolean and external version
failures now attach available context. Native Binary, Wire and quoted Text
string readers return results from the full read operation, including length,
limit, escape and payload failures. Existing built-in throwing readers delegate
to them. These narrow APIs require neither RTTI nor exceptions. The existing
object reconstruction transaction and compatibility authority are unchanged.
See the [error handling guide](../error-handling.md) for the propagation pattern.

Next migrate multi-field readers by staging values until success and explicitly
propagating errors. Do not move potentially throwing snapshot restoration into
a noexcept destructor. Establish a nonthrowing restore/commit contract or an
explicit rollback result before converting native property transactions. Full
object and graph result APIs, allocation/dependency failure policy, and
end-to-end diagnostic paths remain outstanding.

Local strict GCC 14/Clang 17 qualification: four relevant CTest entries per
compiler pass, including all 94 codec scenarios, both result-reader modes,
and Binary compatibility authority. Standalone ASan/UBSan passes with both
compiler features disabled; the core-only inventory remains 376. The repeated
primitive benchmark against `e54e795d` is effectively unchanged within noise
(104.43 ms versus 103.25 ms median, ten trials each); the diagnostic adds
16 bytes to `CResult<unsigned>` on this platform (32 to 48 bytes). This does
not resolve the previously observed result-reader overhead compared with the
pre-result implementation, nor qualify full-object performance. Full CI,
pinned formatting and Doxygen regeneration remain outstanding.

## Callback-based result migration, third increment: owned diagnostics

At this historical checkpoint the owner preferred the `CValueOrError<T>` pair rather than a
variant (superseded December 13 by the typed variant described below): most payloads will be pointers, and the error-pointer nullness is the
only outcome discriminator. A successful value can itself be a null pointer
or an owned diagnostic. Results are move-only; a failed result has a
non-null `std::unique_ptr<CError>` and an unused default-initialized value.
`CResult<T>` aliases the pair. Propagate the original diagnostic by moving
its owner, adding context in place without slicing. The optional exception
carrier preserves that polymorphic diagnostic; existing by-value throwing
bridges remain transitional. No callback authority or parser semantics change.

The intended `CError` derives from `CObject` rather than an exception class.
The direct diagnostic dependency is now removed from `object_base.hpp`:
`formats/opaque_data.hpp` holds the opaque values and shared forward-declared
recovery evidence, while `formats/opaque.hpp` preserves the former convenience
include. Result-returning opaque editing and its legacy adapters live in
`reflection/generic_properties.hpp`; the legacy required cast and descriptor
lookup helpers are in higher-level reflection headers. Independent object-base
probes assert that the diagnostic and recovered definition types are incomplete.
A Clang disabled-feature compile of the object base now diagnoses only the
remaining allocation operations in `memory.hpp` (container allocation-size
overflow and aligned-allocation overflow). Resolve that contract and class-info bootstrapping
before changing `CError`'s base. Avoid conditional diagnostic class layouts,
metadata-dependent error construction, and treating malformed data as fatal
invariant violations. Resolve allocation-provider and out-of-memory policy before
requiring all diagnostic allocations to use CObject ownership.
The current CError retains its legacy exception base pending that work.

Local strict GCC 14/Clang 17 qualification: eight selected CTest entries per
compiler pass, including all 94 codec scenarios and Binary compatibility
policy tests. Four new narrow null-failure-invariant tests bring the local
core-only CTest inventory to 380. Independent header checks and ASan/UBSan
pass with RTTI and exceptions disabled. The two-member result and an
experimental pointer-backed variant both occupy 16 bytes for unsigned and
pointer payloads and 40 bytes for string payloads on the measured Linux x64
platform; the previous by-value variant was 48 bytes in all three cases.
A repeated primitive benchmark (ten trials each, Clang 17 -O2) reports
140.98 ms median before and 127.78 ms after, with overlapping ranges. This
is a local microbenchmark, not a full-object or CI speedup guarantee. Full
CI, pinned formatting and generated-reference regeneration remain unverified.

## Descriptor identity without compiler RTTI

The extensible native storage implementation is now `CNativeTypeBase<T>`;
`CNativeType<T>` is the final ordinary descriptor. The ordinary native fast
paths are virtual overrides on that final class, not runtime type tests.
`TypedType<T>` retains the extensible base pointer. Custom descriptors keep
their boxed hooks and default to identity-only equality, preventing two
instances with different semantic settings from accidentally interning as one.
Built-in stateless descriptors explicitly implement exact-class equality;
stateful descriptors retain their configuration comparisons. Text schema
metadata recognizes the final plain/default descriptors using native casts.
This is a source-level migration for custom descriptor authors; rebuild all
consumers. The value-only regression executable now compiles without RTTI.
The two previously unconditional compiler RTTI checks in
`serialization/inline_objects.hpp` are now conditional supplementary checks.
Exact declared native identity is checked even without RTTI; the native
class declaration contract cannot detect an undeclared derived instance
through a base reference without RTTI. Full reflected-core syntax and the
native reflection integration regression have been exercised locally without
RTTI (compiler exceptions on). The class-info bootstrap redesign and full
exception independence, including reflected CError, remain outstanding.

## Native output result migration

The independent `formats/primitive_write.hpp` now provides checked byte, bulk
byte, fixed integer, varint, Binary/Wire length and length-prefixed string
output. The old built-in writers delegate to it, preserving wire bytes.
`OUTPUT_FAILURE` and `OUTPUT_SIZE_EXCEEDED` are distinct terminal categories;
length/payload context is preserved. Unrepresentable sizes are rejected before
a prefix is emitted; partial I/O is not rolled back or silently retried.
The result path is tested with compiler RTTI and exceptions both disabled.
Higher-level property, graph and document writes still use the legacy throwing
interfaces. See [error handling](../error-handling.md).

## Native object dependency and Text output increment

The retained opaque storage header is independent of diagnostics and recovered
metadata; checked opaque editing preserves historical rejection and replacement
semantics, including nonthrowing moves into validated slots. The object base
still cannot be compiled without exceptions because of `memory.hpp`. The two
remaining inline-object RTTI checks are unchanged.

Ordinary Text numeric, Boolean and quoted-string output now uses the shared
owned-result implementation in `formats/text_write.hpp`, tested with both
compiler features disabled. The exact floating evidence path remains separate.

`memory::make_unique()` now owns the raw allocation in an RAII guard until
construction succeeds. This removes the explicit catch/rethrow cleanup and
preserves exact provider size/alignment and single destruction. Allocator
size overflow and aligned-allocation overflow still require an agreed failure
policy; do not silently convert those failures to termination.

## December 13: typed variant result (historical checkpoint)

The owner supersedes the two-member design. `CValueOrError<T, Err = CError>`
constrains Err to CError or a public subclass; its variant holds T or a nested
CFailure with unique_ptr<Err>. The forward declaration in `result_fwd.hpp`
retains the CObject dependency boundary. `hasValue()` is distinct from
`encounteredError()` for consumed failures and valueless variants. `getValue()`
and `getError()` return nullable borrows, `value()` checks success, and
`std::move(result).takeError()` consumes a valid failure. Factories reject null;
programmer-invariant violations terminate, recoverable errors never do. No T
is constructed on failure. Explicit error widening moves a unique pointer and
retains its object identity. Optional throwing wrappers accept typed results;
legacy by-value bridges still slice and must be removed. Existing operations
use the default error type; do not invent specialized types without semantic need.
The direct strict GCC/Clang suite passes with both features disabled and with
wrappers enabled, including non-default move-only values, typed propagation,
valueless assignment, null failure and invalid access. Full CI, MSVC, and
AppleClang remain unqualified.

## December 13: immutable typed outcomes (current contract)

`CValueOrError<T, Err = CError>`
is an immutable typed outcome. Its private `std::variant<T, CFailure>` holds
an inline success or shared `const Err` with immutable per-result context.
`Err` must publicly derive from CError or be CError. `CResult<T, Err>` remains
an alias. Publish exclusively owned errors through `failure()`; share the
original typed error through `propagateFailure(child, frame)` without consuming
or modifying either outcome. `getValue()`/`getError()` return const borrows,
`value()` returns a checked const lvalue reference, and `shareError()` copies
an immutable diagnostic owner. Use result `context()`/`describeError()` for
full propagated context; the original error retains its own context. No public
variant, assignment or `takeError()`. Copy construction follows T's semantics;
whole-result moves may move a successful payload but preserve failures. Keep
move-only success inspectable, not extractable. Optional `valueOrThrow()` copies
success and shares failure; internal legacy bridge may move its local temporary.
Do not treat shallow const as deep const for pointer payloads.

No new recovery permissions or wire changes. The original diagnostic identity
and independently enriched contexts survive explicit widening and copying.
The standard shared ownership control block adds failure-path allocation;
measure the larger inline result and any success-path overhead before broad
migration. Preserve no-RTTI/no-exception standalone tests and the CObject
forward declaration boundary. The reflected error base, allocation policy,
exact inline-object checks and nonthrowing transactions remain outstanding.

Targeted qualification of this increment (parent `61486308`): strict GCC 14
and Clang 17 result suites passed with RTTI/exceptions disabled and with
optional wrappers enabled, including five invariant invocations in each
configuration. Clang Debug CTest selection passed 15/15 entries; disabled
feature ASan/UBSan passed. Tests cover copying and moving failures, sibling
context isolation, typed widening, move-only values, const access, null
failure rejection, and preserved legacy exception context and string allocator.
Local 64-bit Clang/libstdc++ sizes of unsigned/pointer/string results change
from 16/16/40 to 40/40/40 bytes. No success-path runtime benchmark yet.
Naming and style synchronization checks pass. Full CI, MSVC, Apple Clang,
SDKs, pinned formatting and Doxygen regeneration remain unverified. No CI
workflow or coverage setting changed in this increment.

## Native Binary/Wire scalar result completion (December 13)

Starting source checkpoint `661e83e5`. The independent
`formats/binary_scalar.hpp` composes existing result-first primitives for
native signed and unsigned integers, Boolean and IEEE floating values.
`CBinary` and `CWire` legacy scalar functions delegate rather than maintaining
separate representations. No change to frozen physical identities, the
immutable result representation, contextual Boolean recovery, or application
compatibility authority. Primitive errors propagate with their existing
context and typed owner, without adding a redundant frame. No whole-object
transactions or unreflected-subclass checks have been converted.

Focused Clang 17 Debug: 14/14 CTest entries (both result suites and five
invariant cases per suite, codec contract and Binary compatibility authority).
Both new independent header probes compile in those result-target modes;
they do not include reflection and remain independent of the configured format
header. GCC 14 and Clang 17 standalone strict builds each pass with both
compiler features disabled and with both enabled plus optional exception
wrappers (four suite executions and five invariant checks per mode).
Disabled-feature Clang ASan/UBSan passes. New tests include independent bytes
for signed integer extrema, canonical varints, signed zero, NaN bits, nonseekable
input, exact next-byte boundaries, invalid Boolean, overflow, noncanonical
varint, truncated input, bounded partial output and unsupported stream masks.
The standalone runs do not qualify the full library in those modes. Full
configured Binary linking, other CI lanes, SDKs, pinned formatting/reference
generation and end-to-end performance remain outstanding. Two new independent
header probes supplement the prior inventory; no existing probe removed.

Next continue compound result-first staging with explicit restore/commit or
rollback results. Resolve the metadata bootstrap and allocation contracts
before changing the CError base. The two exact inline-object compiler RTTI
checks remain blocked on exact native identity without accepting undeclared
subclasses; do not silently substitute ancestry. Measure scalar result cost
before broader rollout. See [error handling](../error-handling.md) for the
native scalar API and its limitations.


## Native Text names and decimal graph identities (December 13)

Owner bundle `aa067df0` retains the preceding scalar result increment and adds
format/reference updates. After the separate stream/checksum consolidation
increment, migrate the Text-name lexical operations and canonical 32-bit
address identity conversion to independent result-first headers. Optional
absence is successful nullopt, required absence and empty quoted names are
errors, and existing quote/bare spelling, limit, nonseekable input and delimiter
behavior are retained. The name reader propagates the original quoted-string
diagnostic with an outer lexical frame; no new repair decision is introduced.
Graph identity parsing preserves the empty/null sentinel and rejects explicit
zero, noncanonical spellings, overflow and trailing bytes. Checking for a
leading zero avoids the old successful integer-to-string round trip.

The legacy internal adapters delegate with existing messages and are declared
only when compiler exception support exists. Public `valueOrThrow` remains
opt-in via `LO6RS_ENABLE_EXCEPTIONS=1`, not a prerequisite for these result
headers. This is not yet a result-based object/graph reconstruction API.
Required quoted names return the original successful result; optional quoted
names copy the immutable string into an optional payload, so longer quoted
names may allocate again. This cost and wider result performance remain
unmeasured; retain immutable outcomes and improve private staging if warranted.

Qualification: test-first Clang disabled-feature compilation rejected the
old throwing headers. Final strict Clang 17 Debug CTest 16/16, including both
result targets and ten invariant invocations, Text structural objects, Text
dynamic extension, Text document bodies and graph address identity. Strict
GCC 14.2 and Clang 17 standalone suites pass in disabled and enabled/wrapper
modes (four suites and 20 invariant invocations); disabled-feature Clang
ASan/UBSan passes. Four new independently compiled header probes (two headers
in each mode) verify no reflection or configured format dependency. Existing
probes and behavior remain. Public naming, style synchronization and whitespace
checks pass. Full configured Binary linking, SDKs, MSVC, Apple Clang, pinned
clang-format and generated Doxygen reference for this candidate remain
unqualified. The exact inline-object RTTI checks, reflected diagnostic base,
allocator failure policy, early metadata publication and explicit transactional
restore/commit are unchanged and still open.

### Sprint 08 follow-up

The native collection-framing and Binary/Wire result collection call chains
are qualified locally without compiler exceptions or RTTI. Full umbrella
compilation without exceptions remains blocked, now first in legacy Text
grammar operations (`formats/legacy_text.hpp`). Full RTTI-disabled syntax
qualification remains successful. See [sprint 08](../design-migration/sprint-08.md)
and the [current handoff](exception-migration-continuation.md) for scope,
legacy adapters and the next reflection/error bootstrap tasks.

### Sprint 09 follow-up

Built-in Text/legacy Text and erased collection framing now have result
contracts. This is not full format or reflected property migration. The direct
reflected error base experiment confirmed real provider-free linkage and
incomplete-CObject header conflicts; no production base or provider contract
was changed. See [sprint 09](../design-migration/sprint-09.md) for the exact
qualification and [handoff](exception-migration-continuation.md) for remaining
work.


### Sprint 10 follow-up

Native Text/LegacyText field grammar and the erased ordinary field/retained
layout contract now have independently usable result operations. Initial
virtual CType result implementations cover supported native scalars and
semantic vector/optional traversal, including staged reads. Existing reflected
callers use them through temporary exception boundaries. The full umbrella
still fails with compiler exceptions disabled, now first at legacy Text
facade adapters (rather than the old field grammar implementation). Other
legacy headers remain to migrate. RTTI-disabled umbrella syntax is qualified
locally. See [sprint 10](../design-migration/sprint-10.md) for exact scope and
qualification; the reflected CError bootstrap conflict is unchanged.


### Sprint 11 follow-up

Direct reflected diagnostic inheritance and a separate transitional legacy
carrier replace the previous bootstrap conflict. Narrow result code can
construct and destroy errors without application providers or compiler
exceptions or RTTI. Full metadata and persisted diagnostic reconstruction use
the existing reflection/provider infrastructure. Full exception-disabled
umbrella compilation remains a separate outstanding migration milestone. See
[sprint 11](../design-migration/sprint-11.md).

### Sprint 12 follow-up

Native fixed-array replacement and writable native property policy callbacks
now participate in the result contract. This is not a full exception-disabled
object transaction or a claim of external CI qualification. See
[sprint 12](../design-migration/sprint-12.md).

### Sprint 14 follow-up

Built-in byte-string and Unicode operations, configured string role dispatch
and physical Binary identities now propagate results. The updated umbrella
passes strict Clang `-fno-rtti` syntax checking; both `-fno-exceptions` and
combined flags still fail at the LegacyText facade and downstream legacy
contracts. The independent session, identity and string-dispatch headers and
asset-context behavioral test pass with both compiler features disabled; the
latter also passes ASan/UBSan. These are scoped results, not full-core
qualification. See [sprint 14](../design-migration/sprint-14.md).


### Sprint 15 follow-up

The format-only umbrella `<lo6rs/formats.hpp>` now supports tested native raw
operations with actual `-fno-exceptions -fno-rtti`. Text graph and generic
framing, raw variants/maps, and envelope counts use native results. The full
umbrella's first exception-disabled compilation failures have moved past the
format registry to `reflection/type.hpp` metadata/capability methods. The
full-core RTTI-disabled syntax probe passes. Actual compiler-disabled semantic
reflection and complete transactions remain unqualified. See
[sprint 15](../design-migration/sprint-15.md).

## Sprint 16: semantic descriptor increment

The owner-directed portability rationale is recorded independently of code
changes. Supported semantic variants/maps and packed/named bitfields have
result-native validation and staging; erased bitfield and map editing propagate
structured errors. These reflection tests still require compiler exceptions
(the optional native propagation API is independently selectable). The format
registry/erased format tests continue to run with actual `-fno-exceptions
-fno-rtti`; the full core still fails at legacy metadata/capability throws in
`reflection/type.hpp`. Do not count the new result overloads as removal of
those compiler dependencies. See [sprint 16](../design-migration/sprint-16.md).

## Sprint 17: owned values and dynamic properties

Runtime value construction, copy, assignment and semantic defaults now have
native result paths; supported dynamic sections and staged bag edits consume
those operations. Erased variant/collection capabilities and nested edit-path
helpers also propagate native results. These reflection paths still depend on
headers containing legacy throwing contracts: actual exception-disabled
full-core compilation remains blocked. Do not interpret optional native
propagation being disabled as compiler exception independence. See
[sprint 17](../design-migration/sprint-17.md) for qualification and limitations.

## Sprint 18: configured field framing and planning

The result-native continuation and built-in fixed, length, delimiter, quoted,
positional and Base64 field contracts remove the legacy exception dependency
from framed integer, string and index operations. Section dependency and reader
knowledge planning also return checked results. These standalone contracts are
qualified with actual compiler exceptions and RTTI disabled. Other transforms,
section I/O and the full reflected core still require migration. See
[sprint 18](../design-migration/sprint-18.md).

## Sprint 19: native transforms and direct reference contracts

Built-in modular delta, planar, optional DEFLATE, checksum and indented framing
have targeted actual compiler-disabled behavioral qualification. Direct borrowed,
shared and weak reference storage and I/O have targeted exception-capable
qualification. The full umbrella continues to pass local RTTI-disabled syntax
qualification, but both compiler-exception-disabled configurations still fail
at legacy reflection capability contracts. See
[sprint 19](../design-migration/sprint-19.md).

## Sprint 20: checked views, bit framing and profile selection

The isolated object-view and bit-frame/component result tests run with compiler
exceptions and RTTI disabled. The profile selection path uses native results but
remains in the exception-dependent reflection layer. Full umbrella RTTI-disabled
syntax passes; both actual exception-disabled combinations still fail in
`reflection/type.hpp`. See [sprint 20](../design-migration/sprint-20.md).

## Sprint 21: enumeration and runtime class publication

The new native enumeration and runtime publication contracts pass targeted
exception-capable behavioral tests. The full umbrella passes actual
`-fno-rtti` syntax checking; both actual `-fno-exceptions` configurations still
fail first at `reflection/type.hpp:30` (descriptor metadata initialization).
Static native registration and legacy reflection capability consumers are not
yet exception-independent. See [sprint 21](../design-migration/sprint-21.md).

## Sprint 22: named identities and retaining indices

Resource name lookup and retention now return structured results in the covered
built-in catalogs. Checked retaining-index transactions release staged ownership
on returned failures and optional native unwinding. Full-core `-fno-rtti` syntax
passes; actual `-fno-exceptions` and both flags still fail at the descriptor-class
accessor and downstream contracts. These resource operations are not yet
qualified in compiler-exception-disabled builds. See [sprint 22](../design-migration/sprint-22.md).

## Sprint 23: normal class initialization correction

The owner requires infallible normal metadata retrieval through a uniform
static initialization architecture. Early identity publication and accessor
registry storage are implemented. Remaining special descriptor and diagnostic
hooks require resolution of the narrow-header linkage/provider boundary, not
a termination substitute. Strict full-core no-RTTI syntax passes, but both
exception-disabled probes fail. See [sprint 23](../design-migration/sprint-23.md).

## Sprint 24: persistent class bindings and graph preflight

See [sprint 24](../design-migration/sprint-24.md). Editor/layout/profile class
bindings now retain CClassReference values, and concrete descriptor registration
uses CNormalClassInfo with rollback. Narrow asset-context results pass with both
compiler features disabled. Special metadata hooks remain; resolving their
linkage and allocation-provider dependency without weakening ordinary identity
invariants is still a prerequisite for the full core.

## Sprint 25: startup registration and Binary dictionary sections

Opt-in metaclass headers now register built-ins at startup. Narrow-header
accessor hooks and provider linkage remain unresolved. Canonical fingerprint
and configured Binary string-section tests pass with both compiler features
disabled, but outer document sessions still adapt to legacy errors. See
[sprint 25](../design-migration/sprint-25.md).

## Sprint 26: dictionary, negotiation and configured value results

Five focused suites pass with actual `-fno-exceptions -fno-rtti`, and their
exception-enabled counterparts pass. Full-core no-RTTI syntax remains green;
both full-core exception-disabled probes remain red at the descriptor hook.
The narrow reflected-object metadata linkage/provider boundary still needs
resolution, not a fallible identity accessor. See
[sprint 26](../design-migration/sprint-26.md).

## Sprint 27: metadata vocabulary boundary and checked object construction

Fundamental root, principal metaclass, numeric descriptor and diagnostic
registration no longer invokes the application metadata schema. These
definitions still require the memory provider, and optional self-reflection
headers still install the descriptor and diagnostic accessors. Application
classes retain the application schema contract. Native runtime property
slot access and default/parameterized factory validation use results; outer
readers and arbitrary custom callbacks remain legacy. The complete core
passes the Clang RTTI-disabled syntax probe but fails both actual
exception-disabled probes. See [sprint 27](../design-migration/sprint-27.md).

## Sprint 28: isolated development trees and reconstruction results

The separate CMake preset commit provides independent compiler exception,
LO6RS propagation and RTTI settings. See [build](../build.md), [IDE setup](../ide-setup.md)
and [sprint 28](../design-migration/sprint-28.md). Focused graph identity
results pass actual disabled modes; full-core Clang no-RTTI passes, both
exception-disabled probes still fail in the existing descriptor bootstrap.
Unknown factory recovery and property snapshot result chains remain part of
mixed-contract reconstruction.

## Sprint 29

The existing full-core exception-disabled gate still fails at the descriptor
hook; both baseline and integrated no-RTTI syntax probes pass. A linked
diagnostic-foundation experiment preserves incomplete metadata in a narrow TU
but requires both allocator and foundation, changing the provider-free
standalone linkage contract. It is not a production change. See
[sprint 29](../design-migration/sprint-29.md) for evidence and critical path.

## Sprint 30

Fixed fundamental and concrete metaclass storage no longer needs separate
descriptor-object allocation; metadata payload and registry providers remain.
Graph class resolution, configured Binary class references, positional table
headers and suffixes share checked paths. Actual disabled record acquisition
is qualified; full compiler-disabled reflection still fails at `reflection/type.hpp:30`.
The narrow linkage decision remains an owner approval item. See [sprint 30](../design-migration/sprint-30.md).

## Sprint 31

Physical component graph reading joins the native format-only acquisition
paths; GCC and Clang exercise the narrow graph record and plan suites in all
three modes. This does not establish actual-disabled reflected reconstruction.
The full umbrella still fails at the legacy capability contract in
`reflection/type.hpp:30`; no gate or consumer linkage requirement was relaxed.
See [sprint 31](../design-migration/sprint-31.md).

## Sprint 32

Direct object and graph body transactions connect native results with rollback,
but the full disabled umbrella is still red at `reflection/type.hpp:30`.
The [blocker inventory](exception-migration-blockers.md) records actual
compiler diagnostics and remaining dependency chains. No approval of a linked
foundation requirement. See [sprint 32](../design-migration/sprint-32.md).

## Sprint 33 — concentration-driven migration

Owner recommends starting with the headers with the highest concentration of
compiler-rejected `throw` and `try` operations. Four implementation commits
address structural record publication, the complete ordered-line lexical
algorithm, Binary class dictionary sections and Binary configuration planning /
default headers. The actual-disabled probe still fails at `reflection/type.hpp:30`.
The same uncapped scan now identifies 982 throw and 49 try sites (previously
1,079 and 49); this is diagnostic evidence, not a completion percentage. See
[sprint 33](../design-migration/sprint-33.md) and the [remaining blocker inventory](exception-migration-blockers.md).
Prioritize complete high-density consuming contracts rather than merely hiding
legacy APIs or eliminating keywords. Q11.06 remains open; no linkage change.

## Sprint 34 qualification

Same actual-disabled Clang scan: 35 try and 972 throw locations, from 49/982.
Full no-RTTI umbrella passes; first disabled error remains `reflection/type.hpp:30`.
Neighboring narrow asset-context result suite passes GCC/Clang in enabled,
passive and actual-disabled modes. Changed reflected layout, resource and
recovery paths are qualified only in compiler-enabled modes. See
[sprint 34](../design-migration/sprint-34.md). No Q11.06 linkage change.

## Sprint 35 qualification

The shared narrow rollback operation runs with compiler exceptions and RTTI
disabled on GCC and Clang, including sanitizer qualification. The full disabled
umbrella remains red at reflection/type.hpp:30 (960 throw, 22 try locations).
Editor and reflected transaction integration is not yet disabled-qualified.
See [sprint 35](../design-migration/sprint-35.md). No Q11.06 linkage change.
