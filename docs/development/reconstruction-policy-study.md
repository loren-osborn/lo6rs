# Reconstruction policies: streaming, identities and ownership

> Historical record: native identifiers in older examples and quoted findings refer to the source revision being discussed. For current C++ spellings, see the [shared coding standard](coding-style.md) and current API guides. Persistent file and script names are unchanged by the C++ naming migration.

This note records the design investigation following checkpoints 09–10. Read
it before changing the graph/tree scheduling or identity mechanisms. The goal
is to preserve existing formats and safety contracts while permitting historical
first-encounter formats. This is an architecture decision record, not a claim
that Velocity files have been authenticated or that a new streaming reader has
been implemented.

## Contents

- [Independent decisions](#independent-decisions)
- [First-encounter reconstruction](#first-encounter-reconstruction)
- [Why the existing reader stages records](#why-the-existing-reader-stages-records)
- [Proposed streaming boundary](#proposed-streaming-boundary)
- [Explicit identities in trees](#explicit-identities-in-trees)
- [Remaining decisions and acceptance tests](#remaining-decisions-and-acceptance-tests)

## Independent decisions

| Concern | Existing behavior | Desired separation |
|---|---|---|
| Topology | Tree rejects repeated native identities; graph preserves aliases and cycles. | The encounter rule does not dictate wire identity presence. |
| Representation | Inline Text graph definitions, positional graph tables, inline tree headers. | Physical headers and body placement belong to format components. |
| Construction schedule | Strict tree reads on encounter; graph readers discover headers first. | Choose encounter construction when the grammar and validation policy allow it. |
| Ownership | Tree returns owning roots; graph returns a population owner. | Shared handles protect all independently allocated objects during reconstruction. |
| Recovery | Permissive class inference can require population-wide discovery. | Do not make strict known-schema formats depend on inference. |

Raw, shared and weak pointer codecs now report a relationship to a common
read service. A weak-first or raw-first encounter is not a reason to select a
separate reconstruction algorithm. A graph's owning population keeps such
objects alive until they acquire an application owner or the population is
released. Existing root-owned trees reject non-null non-owning relationships.
Changing that lifetime contract is distinct from changing the topology.

## First-encounter reconstruction

For a format that guarantees a definition at the first encounter, a single
front-to-back reconstruction pass is feasible for strict known-schema data:

```text
read class and optional identity / definition marker
if null: return null
if reference: resolve an already registered identity; reject a missing one
if definition:
    resolve and authorize the class, check declared native base
    check count, depth, identity uniqueness and construction parameters
    construct object; take initial reflected snapshots for rollback
    register the shared owner before reading any fields
    populate fields recursively through the common relationship service
    return the same shared owner
```

A reference to an object still being populated is valid: construction and
registration, not completion of the body, are the prerequisite. Registering a
shared owner is independent of the destination pointer kind. The enclosing
reader must keep all newly constructed owners until successful publication and
must break newly formed owning cycles on failure, using the existing reflected
rollback guarantees. Temporary shared ownership is not a garbage collector for
arbitrary application-created cycles.

The ordinary strict tree implementation already constructs on encounter in
`tree/read_session.hpp`; no generic pre-scan is needed unless a recovery policy
and a compatible structural scanner require it. Table graph formats already
read the record directory before reconstructing bodies, which is natural for
that physical layout. Neither requires a new generic scheduler just to share
common class validation, object registration or pointer assignment.

## Why the existing reader stages records

`Text::inline_graph_codec()` uses `MergeGraphScanner` to extract definitions
and preserve their reference spellings in staged bodies. `graph/records.hpp`
checks the envelope and its limits; `graph/read_session.hpp` validates identity
and class tables, constructs objects and then populates them (`graph/read.hpp`
is the entry point after checkpoint 20). Three behaviors
would be lost by unconditionally changing that path:

1. **Forward reference acceptance.** `tests/merge_graph.cpp` moves a child
   definition to a later field while keeping the earlier reference. Both the
   ordinary reader and the explicit strict reader accept it. This is a current
   compatibility contract, even though the normal writer emits the definition
   on first encounter. A native front-to-back reader cannot resolve the later
   definition without a deferred reference or prior discovery.
2. **Whole-directory class preflight.** `tests/graph.cpp` denies a later class
   and verifies that no earlier native constructor runs. A streaming reader
   cannot know that a later class is denied until it reaches it. Restoring
   reflected state cannot undo arbitrary constructor side effects.
3. **Opaque evidence and class-wide inference.** `tests/merge_graph.cpp`
   preserves a definition inside an unknown field and re-exports it exactly;
   `tests/unknown_classes.cpp` and `tests/unknown_inference.cpp` exercise
   class-wide native-base narrowing. An untyped opaque field cannot simply be
   skipped if it contains the first definition of a later typed reference.

The strict field/class policy controls recovery, not the scheduling contract.
A strict read is not necessarily a one-pass read. Retain the staged reader for
existing formats and for recovery requiring structural discovery.

## Proposed streaming boundary

If a historical format requires immediate construction or the measured cost of
staging warrants it, add a distinct format capability describing an inline
header as null, reference or definition. A definition decoder must consume
only the header, leaving its body on the stream. The existing
`InlineGraphFraming::read_reference` returns only a class/identity pair;
`read_document` extracts the complete record population. Do not hard-code a
lookahead for Text's opening brace in the generic engine: custom formats may
use a definition flag, an implied definition, or another delimiter.

The format or explicit read policy must guarantee no forward references,
select per-definition authorization rather than whole-directory preflight,
and specify what happens to unknown fields that contain object definitions.
For the first increment, require strict known-schema data and reject unsupported
recovery options rather than silently losing opaque objects. Share the existing
construction helper, owning identity population, reference assignment, and
rollback primitives with the staged reader. Keep the streaming and staged
algorithms small; avoid a new class hierarchy of scheduler strategies.

Do not add a production streaming reader until those contracts are selected.
This would be a new capability with observable callback ordering, not a
behavior-neutral optimization of `read_graph_strict`.

## Explicit identities in trees

A tree may include an explicit ID for each definition without permitting any
references. The existing contextual class-header hooks can already express a
simple case: `tests/build_contracts/identified_tree_config.hpp` defines a
synthetic Binary-derived tree grammar with a nonzero sequential ordinal after
each non-null class name. The caller creates a shared document counter in
`Context::format_state`, and nested context copies share it. Nulls consume no
ordinal. The read hook checks the next expected ordinal. The counter is reset
for each new document or bounded forest; the caller must discard it after
failure rather than reuse partially advanced format state.

`tests/identified_tree.cpp` checks exact physical bytes, the ordinary
owning-child path, bounded multi-root reads without consuming a
following payload byte, rejection of duplicate/zero IDs, and rejection of
aliases both within a root and across roots. Giving the repeated object a new
wire ID is not a loophole: the shared traversal rejects the repeated native
address before invoking the format header. This is a synthetic format test,
not evidence about an actual historical binary format.

This demonstrates that an ID-bearing tree is possible without a second
traversal engine. It does not demonstrate a complete arbitrary identity policy:
`ObjectWriteTraversal::discover` and `retain_identity` still reject tree mode,
and contextual header hooks do not receive the actual native object address.
A sequential header ordinal does not require either of those capabilities.
For address-derived IDs or common collision handling across tree/graph modes,
introduce a definition identity service that accepts the native object and
provides a format-selected token (or no token). Let encounter policy decide
whether a repeated native object is rejected or represented by a reference.
The header strategy decides whether that token is emitted and where. Reuse the
existing identity allocators rather than duplicating them in every tree format.
Do not make trees allocate unused strings or require wire IDs when no format
consumes them. Keep embedded-value addressability separately explicit.

## Remaining decisions and acceptance tests

Before changing public behavior, establish these contracts with the owner:

- Select the streaming format's forward-reference rejection and per-definition
  authorization rules. Keep existing Text preflight and forward acceptance.
- Specify how definitions are marked, how IDs are allocated and encoded, whether
  tree IDs are emitted, and whether embedded values can be addressed. A shared
  identity allocator must validate collisions and malformed tokens in both modes.
- Retain current returned ownership unless an additional population-returning
  or root-owned-validated API is deliberately selected. Strong reachability,
  not a mere positive reference count, is needed if the owner is discarded.
- Exercise first-encounter self/back references, raw/weak-first definitions,
  later shared owners, missing/duplicate/zero identities, incompatible class
  labels, constructor failure, allocation failure, depth/byte limits,
  nonseekable/concatenated streams, malformed late fields and owning-cycle
  rollback. Verify original opaque recovery and all existing physical outputs.

No new streaming reader or arbitrary tree identity allocator is included in
checkpoint 11. The independently verified header-hook example and existing
strict/preflight regressions establish the current boundary, and the optional
editor history implementation is an independent completed simplification.
