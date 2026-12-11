# Restore RTTI-independent and exception-independent LO6RS

## Governing owner decision (December 11, 2026)

This is restoration of an existing architecture requirement, not an optional
new feature. The [coding style error policy](coding-style.md#error-handling-and-portability)
requires structured failures and independent compiler RTTI/exception settings.
The initial implementation used compiler RTTI and exceptions before the policy
was enforced; subsequent development accumulated dependencies. The owner has
reaffirmed that LO6RS must not depend on compiler RTTI, and that the primary
operations must work without compiler exceptions. An optional numeric
`LO6RS_ENABLE_EXCEPTIONS` define enables convenience wrappers that call the
same structured-result operations and translate failures into exceptions.
Default wrappers are off. ILCPL's existing independent implementation is the
model, not a competing reflection or error library.

Prioritize this restoration ahead of additional R20–R25 features. Preserve
R01–R25 and all earlier architectural goals, readable interfaces, the pre-alpha
policy, existing qualification fixtures where useful, and no red commits.
A focused local run is not full CI; report actual configurations and gaps.

## First increment: native subobject casting

Starting HEAD: `1677e5d955d784630bb835aa256973248a068155`.

- Use `ilcpl::CTypeId` for the native subobject query, independent of reflected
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

## Ordered remaining work

1. Consolidate exact native semantic/format/resource/editor IDs using ILCPL
   tokens, including any needed in-process hash/ordering operations. Preserve
   the existing distinctions between native C++ identity, semantic descriptor
   equality and persistent application names. Replace six remaining compiler
   casts with specific interface contracts and resolve offset semantics.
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
5. Add and enforce full compiler matrix gates: RTTI off, compiler exceptions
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
