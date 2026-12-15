# Sprint 22 — named resource identities and retaining indices

Baseline: `fee749a9ae835e42385d67bddc2bfea2ffc19969` (sprint 21). The
supplied bundle was independently cloned, verified with `git fsck --full`, and
checked for a clean working tree. Five implementation commits:

| Commit | Scope |
| --- | --- |
| `7fc9b508` | Native result access to verified Binary resource mappings and configured index codecs. |
| `ace70043` | Ordinary named-list descriptor validation, storage and contextual name serialization. |
| `d07f8841` | Checked resource catalog retention arithmetic, loader dependency checks, tombstone lookup and purge candidate maintenance. |
| `cbfd2a3d` | Checked retaining index creation, same-catalog construction and transactional replacement with result callbacks. |
| `a5f365d2` | Built-in retained resource name codecs and class-catalog lookup; legacy built-in codecs delegate to the checked path. |

Implementation/test/build delta: 21 files, 933 additions, 93 deletions.

The checked ordinary list descriptor propagates invalid identities without
mutating the destination and distinguishes contextual owners from compact
indices. Binary resource mapping uses the configured index representation, with
zero remaining the null code. The mapping's creation and external digest/section
I/O remain legacy. Existing custom Binary document sessions must opt in to the
result resource-name contract; legacy custom format hooks are retained.

Checked retained-index construction acquires ownership before publishing the
value. Checked replacement retains the candidate, invokes a result-returning
callback, releases the original on acceptance, and uses RAII to release the
candidate on failure or native unwinding. A callback must not directly alter the
transaction's owned retentions. A broken retention invariant during destruction
or cleanup remains fatal, as in the old implementation; this is not the normal
recoverable failure path. Legacy constructors and exception-pointer setters
remain during consumer migration. The checked APIs do not invoke legacy custom
catalog retention methods. Built-in retained-resource serialization delegates to
checked name lookup and construction; collection and reflected managed setter
contracts are not yet migrated. Checked resource codec entry points are not
advertised as raw result-serializable collection elements, because copying and
assigning containing collections still require checked retention semantics.

## Qualification

Clang 17, C++20, strict warnings: four new focused suites (resource mapping,
ordinary named references, catalog retention, retaining indices/codec) passed at
implementation checkpoints. The retaining-index suite was expanded and rerun
after codec integration. Tests cover indexed bytes, null/hole/unknown names,
truncation and context, Text/Binary/Wire round trips, contextual catalogs with
different local IDs, nested ordinary-list references, unchanged destinations,
count overflow/underflow, loader dependencies, deleted entries, purge candidates,
retained class entries, reentrant and rejected changes, owner transfer, and
source-site optional native exceptions including staged retention rollback.
Existing narrow resource/list regression passed before and after integration;
existing catalog retention regression passed after integration. An initial test
fixture used the wrong contextual constructor/binding contract and was corrected
before committing. The larger existing resource-identity regression compilation
was interrupted by the execution limit; no pass is claimed. Four focused targets
were registered with CMake, but CMake/CTest execution is not qualified this sprint.

Actual Clang full umbrella syntax: `-fno-rtti` passed; `-fno-exceptions` and both
flags failed, beginning at `reflection/type.hpp:30` (the descriptor-class
accessor with uninitialized self-reflection). No new actual compiler-disabled
behavioral qualification of these resource headers is claimed. GCC, sanitizers,
Release, full CI, MSVC, Apple Clang, pinned clang-format/Doxygen, optional SDKs,
performance and private acceptance consumer are unqualified in this sprint.

## Remaining work

The static descriptor-class accessor returns a reference; uninitialized metadata
must be handled without silently substituting termination. Migrate the accessor,
static registration and erased capability contracts together with actual
consumers. Finish retained-resource descriptor storage, managed setters,
collection retention, loader/purge and catalog mutation contracts. Complete
configured document section I/O, mapping creation/digest, dictionaries,
compatibility translation, full reflected object/graph transaction and higher
level consumers; retire transitional adapters. No publication gate is waived.
