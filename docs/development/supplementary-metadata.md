# Supplementary metadata carrier — implementation worklist

This is a proposed decomposition of the owner-approved preservation requirement
in [the roadmap](../roadmap.md), not an implemented API or a choice of wire
encoding. Keep the primary physical body, its contextual field definition,
and the carrier's physical encoding independent. The active application
context is authoritative: adding a metadata carrier must not re-enable a
native field omitted by a selected shim, authorize recovery beyond the chosen
policy, or change the selected layout.

## First supported slice

Start with a bounded direct structural Binary/Wire body and typed dynamic
properties belonging to its value-only reflected children. Use an explicit
supporting enclosing plan (potentially a separate buffer) and preserve the
compact primary body byte for byte. A plan with no carrier still rejects any
additional data it cannot retain. Do not introduce a suffix into existing
Binary/Wire revisions or pretend that the legacy image and polygon adapters
support this facility.

* Collect only the dynamic entries the selected body cannot encode, into
  operation-owned storage. Do not remove/reinsert entries on the source
  object, attach a temporary property to an ancestor, or copy a graph to
  bypass identity and resource semantics. Validate the same registered
  dynamic property vocabulary used by ordinary bodies.
* Bind entries to typed structural locations relative to the document root.
  Initial steps should identify the actual selected field binding and a
  positional collection element. Optional/variant discriminators and map keys
  need explicit semantics before admission. A printable concatenated path or
  a native address is not a sufficient identity. A graph carrier can later
  start with a document-local serialized object identity followed by an
  embedded-value path; an alias is not a second destination.
* Resolve the location against the privately reconstructed native values and
  selected class descriptions, not an unscoped global registry or the previous
  destination's shape. Apply the metadata before transactional publication.
  Verify that destinations did not already encode those entries, and reject
  duplicates, ambiguous locations, invalid indices, incompatible tags,
  collisions with declared fields and trailing bytes. An empty complete carrier
  must not retain stale destination metadata implicitly.
* Treat raw retained generic data as a separate provenance problem. Do not
  advertise support for it merely because typed dynamic entries can be carried.
  Do not attempt to supplement a class whose selected shim does not declare
  that its contextual representation permits the added data.
* Count carrier records, path lengths, metadata values and their physical
  bytes against operation limits. Preserve the existing limits on primary
  bodies, and qualify nonseekable bounded reads. Any sharing of dictionary,
  identity or section services must be explicit and tested; no independently
  encoded IDs may be interpreted as IDs from an enclosing document.

## Incremental tests and qualification

1. A fixed nested geometry body with one tagged scalar dynamic property must
   fail without a carrier. With a carrier, round-trip its primary data and
   exact metadata while leaving source state untouched. Empty and decorated
   cases must have identical *primary* bytes, not necessarily identical full
   envelopes.
2. Extend to two fields with identical child classes, nested sequences and
   repeated value contents. Validate operation-local target identity, including
   wrong field/element paths, duplicate entries and an empty carrier.
3. Fail on corrupted carrier data after primary-body parsing and on native
   validation/allocation errors. Confirm exact destination and context rollback,
   including existing metadata and owning handles. Confirm no partial output
   for prepared writers.
4. Integrate packed Binary and Wire as separate prepared physical plans;
   expand to dictionary Binary only after schema and shared dictionary evidence
   describes the selected carrier. Then qualify trees/forests and graph node
   identities, including repeated references and cyclic ownership rollback.
5. Compile examples and qualify application-selected shims, default fixture
   bytes, optional and map/variant locations, portable carrier declarations and
   unsupported provenance. Do not claim whole-document preservation solely
   from a single body's capability report.

Remaining design decisions: the concrete typed path encoding, physical section
framing/placement, value codecs and dictionary scope, aggregate byte budgets,
and how an explicitly contextual property mapping declares supplementary
metadata applicability. Do not freeze these before the first end-to-end
regression establishes the semantics. The current body rejection guard remains
in force until such an opt-in plan is implemented and qualified.
