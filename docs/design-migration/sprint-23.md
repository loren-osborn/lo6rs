# Sprint 23 — static class identity architecture correction

Baseline: `33d4e03d5da0da72763b24ed9ca9309d04e9aac8` (sprint 22). The supplied
bundle was independently cloned and checked with `git fsck --full` and a clean
working tree. This sprint responds to the owner's correction of the normal
class-information architecture; it is **not completion of that correction**.

| Commit | Scope |
| --- | --- |
| `14c29632` | Rename static native class access to `GetStaticClassInfo()` and virtual object class identity to `GetClassInfo()` throughout the tree. |
| `c063d16d` | Introduce `CNormalClassInfo` and publish its accessor's slot in the constructor before parent resolution; migrate macro and handwritten builders. |
| `8fca9279` | Move the five descriptor metaclass builders onto the same provisional-publication constructor. |
| `47220466` | Store normal registry and erased class-catalog entries as accessor-backed `CClassReference` values; retain runtime identity and contextual ownership. |
| `e41dd3ee` | Migrate diagnostic cause/context cycle checks to native result managed setters with an appended structured error code and legacy exception-category compatibility. |

## Owner decision and implemented subset

The static accessor identifies a native class; the virtual accessor identifies
an object's effective reflected class (including runtime classes). This rename
is intentionally source-breaking; persistent wire names are unchanged. The
implementation retains the existing non-null reference return contract
(`const CClassInfo&`) and the corresponding `ClassAccessor` function-pointer
type. Native builders supply the address of a function-local pointer as the
first `CNormalClassInfo` constructor argument. The constructor publishes `this`,
records its non-invoked accessor and resolves the parent, then validates the
name. Remaining metadata is populated by the builder. Recursive calls may
observe identity, not a completed definition. Constructor/builder RAII clears
the provisional slot on failure. Macro registrars invoke the accessor during
static initialization without storing another descriptor pointer.

The owner's target is that **all** normal class infos are established during
static initialization, normal metadata access does not fail, and persistent
normal class relationships retain accessor functions, except that the direct
parent pointer is permitted after early identity publication. Runtime class
identities require separate lifetime handling. The registry and class catalog
now follow that storage rule for `CNormalClassInfo`; existing ordinary object
reference descriptors already store accessors. The registry exposes a projected
range of pointers, not a reference to a vector of stored pointers. Erased class
catalog items now contain `CClassReference`, not `const CClassInfo*`; typed
`get()` and retaining class indices still resolve the same descriptor identity.
Global runtime descriptors are owned by the permanent registry; a contextual
reference retains its shared owner when available. Other borrowed runtime
references still depend on the originating owner's lifetime.

**Outstanding prerequisites:** `g_pDescriptorClass` and `g_pErrorClassAccessor`
remain, as do explicit self/diagnostic reflection initialization and the
fallible missing-hook path. Standalone narrow header tests explicitly require
an incomplete `CClassInfo`, usable descriptor/error vtables without registry
linkage, and no metadata provider for those operations. Simply replacing the
hook with an out-of-line definition makes those narrow vtables require a
registry definition even if the class accessor is never called. A complete
solution must reconcile that linkage/initialization boundary with the owner's
uniform eager metadata rule, not turn the missing hook into termination or
propagate it as an ordinary result. The existing provider dependency must
also be reconciled with static initialization. Do not treat the current
partial implementation as a new owner decision. Concrete late-registered
metaclasses, remaining handwritten/on-demand builders, class policy and
schema/session dictionaries, layout/editor bindings and other retained raw
normal-class identities remain to audit/convert. Static registration still
has legacy validation and exception dependencies.

## Exception migration and qualification

Diagnostic cause and context cycle validation now returns a structured
`CYCLIC_DIAGNOSTIC_CHAIN` failure at its source. Managed setters validate before
mutation and return the original diagnostic; legacy property wrappers retain
`std::invalid_argument` for that code. Appending the code preserves the existing
numeric code assignments. Error reflection tests exercise rejected direct and
indirect cycles, successful cause clearing, legacy catches and round trips.

Strict Clang 17 C++20 direct tests passed: class publication (including recursive
parent access and startup identity), class catalog (including boxed accessor
identity), self-reflection, reflected diagnostic graph/tree round trips and
cycle validation. Native cast cross-TU and compositional types tests passed at
earlier implementation checkpoints. The runtime-class producer passed, but the
consumer failed with `unknown graph class: Behavior futureText`; the same
failure was reproduced independently on the untouched sprint 22 baseline.
Its test expects a `CError` where the legacy graph path throws `CLegacyException`.
No pass is claimed for this regression. Full-core strict syntax: `-fno-rtti`
passed; `-fno-exceptions` and both flags failed (first error still the
uninitialized descriptor-class hook at `reflection/type.hpp:30`). No actual
full-core exception-disabled behavioral qualification is claimed. GCC, ASan,
UBSan, full CMake/CTest, Release, external CI, MSVC, Apple Clang, pinned
formatting/Doxygen, SDKs, performance and private acceptance consumer were not
qualified for the delivered tree. No publication gate is waived.

## Next work

Finish the class initialization architecture before migrating the remaining
legacy reflection accessors: remove special hooks with a real narrow/full
linkage design, ensure all normal metadata is created at startup, finish the
persistent class-reference audit and test independent headers and startup order
across translation units. Do not introduce fallible ordinary class identity.
Then complete remaining reflection contracts and consumers, graph/transaction
and document services, resource ownership and higher-level integration;
retire transitional throwing implementations. Do not confuse more result APIs
with completion of actual compiler-exception independence.
