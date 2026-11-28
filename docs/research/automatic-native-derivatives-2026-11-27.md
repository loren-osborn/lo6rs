# Automatic native derivatives — inheritance experiment

**Status:** research prototype, not the installed API. R03's owner-approved
requirements are in the [design specification](../design-decisions-2026-11-25.md)
and [release plan](../release-plan.md). X-macros are acceptable; the owner's
Boost.Preprocessor suggestion was to investigate techniques, not necessarily
adopt the library. No Boost source or dependency is used here.

The earlier one-class X-macro demonstration did not establish inheritance.
[method-inheritance.cpp](experiments/method-inheritance.cpp) tests a three-level
native hierarchy, including abstract parents and concrete overrides of formerly
pure methods. A local-only generated runtime derivative initially failed the
assertion that inherited calls dispatch to the installed callbacks. Composing
layers in native ancestry order fixes it, without copying inherited entries
into each child's method list or creating a second native base subobject.

For the unknown family, per-method layers compare pointer-to-member *types*
for the original declaring class and the most-derived native class. In this
restricted unoverloaded single-inheritance example, a different declaring class
means a later native declaration superseded the earlier pure method. A later
PURE declaration would supply its own error stub; a concrete declaration should
be inherited, not overridden by a stub. A pure method with no implementation
throws an explicit error. Runtime layers include both pure and concrete methods;
concrete fallback makes a qualified native call to avoid virtual recursion.

Build and run independently (no LO6RS or scripting dependency):

```sh
for compiler in g++ clang++; do
  "$compiler" -std=c++20 -Wall -Wextra -Wpedantic -Werror \
    docs/research/experiments/method-inheritance.cpp -o /tmp/lo6rs-methods && \
    /tmp/lo6rs-methods || exit 1
done
```

Both GCC 14.2 and Clang 17 passed, without warnings. Tests cover native fallback,
callbacks through ancestor references, errors for unavailable pure implementations,
concreteness of both generated families, and preservation of implemented native
methods in unknown derivatives.

## Remaining implementation work at the time of the experiment

This is a historical section. Production automatic bridges and inherited method composition now exist; explicit strict/permissive entry points isolate exceptional factory dependencies as described in the [current runtime-class guide](../runtime-classes.md). Full automatic enumeration and implementation isolation remain open.

This prototype deliberately uses toy callbacks, manually composed type aliases,
public unoverloaded integer methods and simple single inheritance. It does not
prove registration, actual reflection descriptor generation, RuntimeMethod
boxing/validation, constructors, final classes/methods, overloaded/qualified
signatures, noexcept policy, cross-TU linkage, or strict-only dead-code elimination.
The pointer-to-member technique needs explicit signature/owner disambiguation for
overloads; final virtuals cannot be overridden, and unknown noexcept overrides
cannot throw. Do not freeze macro syntax based on this experiment. Next, drive
actual class declaration/metadata integration and permissive-only factory
requirements with positive and negative compile/link tests, then migrate ALife.
The existing `UnknownContract<T>` registration in reflection still forces factory
symbols into strict-only consumers, so simply adding named wrappers to the old
runtime-policy readers would not complete R03.
