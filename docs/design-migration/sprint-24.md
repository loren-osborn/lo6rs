# Sprint 24 — persistent class identities and graph preflight

Baseline: `7af980a0e76c67c6fe588d3aeeb01143f8d8aef8` (sprint 23).
Five implementation commits:

- `75144d7d`: property views and composite editor definitions retain
  accessor-backed class references; inherited composite owner test.
- `88d033a1`: prepared reflected record layouts, captured class bindings,
  and per-class serialization mode overrides retain class references.
- `31c8b99f`: registered concrete descriptor metaclasses use the normal
  class constructor, with provisional publication and rollback of the
  slot and temporary legacy hook if configuration fails. Registration
  remains explicit for these descriptors.
- `dcce32f5`: graph record envelope bounds, identity indexing, and class
  authorization use result-native implementations. New diagnostics distinguish
  invalid envelopes, unknown and rejected classes. Validation occurs before
  native factory invocation; unknown-class preservation remains policy-controlled.
  The outer graph reader still adapts failures to its legacy carrier; native
  exception selection is tested on the result implementation, not the whole reader.
- `3bf35546`: standalone and asset-local profile selection, alternative property
  type bindings, and unknown-root hints retain class references. The class-reference
  header can be included with incomplete CClassInfo; resolving an accessor does
  not itself require the complete definition. The pointer-to-reference constructor
  remains defined with complete class information. Tests check normal profile keys
  store the static accessor, not the resolved address.

## Qualification

Direct Clang 17 C++20 builds with `-Wall -Wextra -Werror` passed the editor
presentation, reflected record layout, contextual record layout, self-reflection,
error reflection, context contract, compatibility-profile and asset-context
result tests at their respective checkpoints. The graph regression passed with
`-DLO6RS_ENABLE_EXCEPTIONS=1 -Itests/build_contracts
-DLO6RS_FORMAT_CONFIG='"merge_text_config.hpp"'`. It tests malformed/limited
record envelopes, denied/unknown class decisions, no premature construction,
permissive preservation, and optional source-site native propagation. An initial
self-reflection build lacked a dependent `template` disambiguator and was fixed;
an initial graph invocation lacked the format configuration and was rerun.
The final narrow asset-context result test passed with actual
`-fno-exceptions -fno-rtti`. Full umbrella syntax probes remain blocked with
`-fno-exceptions` alone or combined with `-fno-rtti`. The full umbrella syntax probe with `-fno-rtti` alone passes. The first diagnostic is
still `reflection/type.hpp:30` (special descriptor self-reflection hook).
See the delivery logs for exact exit statuses. No external CI, GCC, MSVC,
Apple Clang, sanitizer, full CTest, formatting, Doxygen, optional SDK or private
acceptance qualification is claimed. The earlier cross-process runtime-class
fixture failure was not retested.

## Remaining architecture and implementation work

The owner's sprint 23 class-initialization rules remain authoritative. This
increment is **not** completion of those rules. In particular, the special
`g_pDescriptorClass` and `g_pErrorClassAccessor` mechanisms remain. Existing
narrow descriptor/error consumers instantiate CObjects and require their
virtual metadata accessor definitions even when not called, while complete
metadata uses the reflection registry and provider-backed names/containers.
Separate the metadata construction/linkage boundary from those dependencies,
without adding a second fallible identity API or substituting termination for
missing metadata. All normal classes must be initialized at startup with the
constructor publishing its identity before resolving its parent; do not retain
special metaclass exceptions to that rule. Audit remaining persistent class
pointers (including traversal, runtime and compatibility state); scoped lookup
results are distinct from persistent normal-class bindings. Preserve contextual
runtime-class ownership and the narrow independent-header contract. Temporary
legacy hook installation in concrete descriptor registration is transitional,
not the intended final implementation.

Finish result-native reflection capability contracts and their consumers,
resource operations, document/dictionary services and complete transactional
object/graph reconstruction, including compatibility and rollback. Graph
preflight alone does not migrate factories, body population, recovery, or
publication. Remove legacy adapters as their callers migrate. No GitHub push.
