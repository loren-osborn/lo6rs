# Sprint 21 — enumeration contracts and staged class publication

Baseline: `fd92552c42b2866f85bdc57bac31a4d61b385895` (sprint 20). Independent
bundle clone, clean tree and full Git integrity check before editing. No remote
checkout or push. Five implementation commits:

| Commit | Scope |
| --- | --- |
| `dd093568` | Replace erased enumeration name/value slots and typed capability bindings with native results; retain exception-capable legacy wrappers. |
| `f27281bb` | Checked method lookup (including ambiguous overload names) and runtime definition validation; append reflected error codes. |
| `ee6dce9a` | Native boxed snapshots and staged metadata normalization, including PMR strings and variants; preserve original input on failure. |
| `49016ec4` | Global runtime class publication with structured preflight, staged metadata, duplicate recheck and exact-owner rollback. |
| `b998806b` | Share the publication transaction with asset-local and contextual runtime classes, including read-transaction staging and rollback. |

Implementation/test/build delta: 20 files, 613 additions, 117 deletions. The old
private metadata and runtime validation implementations were removed; native
publication shares the same staging contract, and existing exception-capable
wrappers explicitly enable legacy descriptor compatibility where needed. The
new checked APIs do not retry failed native validation through exceptions.
Custom enum capability signatures and runtime definition overrides change in
this pre-alpha migration. Native metadata descriptors need a result-native
boxed snapshot contract. Legacy wrappers can translate returned diagnostics
at their boundary; this does not replace source-site throwing when selected.

## Qualification

Clang 17, C++20, strict warnings: direct focused enumeration, class registration,
metadata publication and expanded compatibility profile/asset-local registration
suites passed. Tests cover invalid enum name/value/type, selected native
exceptions, method ambiguity, required method definitions, invalid parents and
factories, duplicate names, rejected owner destruction, factory reconstruction,
PMR snapshot allocation, metadata constraints and unchanged input, strict/frozen
or busy context checks, local isolation and transaction commit/rollback.
The enumeration suite also passed with RTTI disabled and passive result handling.
Existing type-capability, class-publication, metadata-contract (including legacy
custom descriptor) and asset-context regressions passed. The metadata regression
was rerun after global publication was migrated.

Debug CMake/CTest: three new targets (enum, metadata publication, class
registration) built and passed. The expanded compatibility-profile CMake target
was interrupted by the command execution limit during compilation; its direct
strict-warning test passed. No Release or full regression/CI claim. An initial
manual metadata build lacked its required format configuration and was rerun
with that configuration. An initial focused required-method fixture was corrected
before qualification and commit.

Actual Clang full umbrella syntax probes: `-fno-rtti` passed; `-fno-exceptions`
and both flags failed. The first failure is still `reflection/type.hpp:30`, the
reference-returning descriptor-class accessor when self-reflection is not
initialized. Other legacy bitfield/collection and static registration contracts
remain. No new compiler-disabled behavioral coverage of these reflection paths
is claimed. GCC, sanitizers, MSVC, Apple Clang, optional SDKs, pinned formatting,
Doxygen, performance and the private acceptance consumer were not qualified in
this sprint. Reentrant arbitrary application mutation is not comprehensively
qualified; the publication name check is repeated after metadata validation.

## Remaining work

Prioritize the descriptor metadata accessor and native static registration,
remaining erased capability contracts and their consumers. Global and local
runtime publication alone do not migrate class construction, reference traversal,
configured document sections and dictionary services, whole-class compatibility
translation, or full object/graph reconstruction and rollback. Higher-level
resource, editor and scripting consumers and legacy adapter removal remain.
Do not count exclusion of a legacy entry point as full-core migration. No change
to the original completion criteria or publication threshold.
