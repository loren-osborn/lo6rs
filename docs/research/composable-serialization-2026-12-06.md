# Composable serialization: recovered design intent and boundary audit

2026-12-06 (owner's local date). Baseline: `01bc1492ddac4f6fbe678468ebdc10088ff940fb`.
This is a research and planning note, not a claim of implemented capabilities.
The current CI result was not independently established; work proceeds on the
owner's provisional assumption that it will pass. No native APIs or wire bytes
are changed by this note.

## Recovered discussion

The following summarizes the recovered conversations rather than reproducing
verbatim transcripts. The current owner message explicitly reaffirms the
representation distinction and multiple-buffer/multiple-file examples.

| Discussion date (UTC) | Recovered intent |
| --- | --- |
| 2026-11-27 | Keep convenient default Text/Binary/Wire profiles; allow independent, reusable overrides so a consumer supplies only the differences. Value encodings and structural framing are independent. |
| 2026-11-29 02:07–02:35 | Deduplicated encounter-order string pool with offset directory and concatenated blob; one traversal producing separate string, class and object buffers; parent-first classes; header records section starts. Dictionary use and external schemas are configurable strategies. |
| 2026-11-29 03:49 | Text-compatible and binary-only representations are component capabilities, not semantic types or two independent architectures. A binary payload can be adapted to text using Base64. |
| 2026-11-29 20:28 | Multiple formats/files may share external dictionaries or type definitions, checked against expected hashes; one serialization format can be embedded within another. |
| 2026-11-30 | Physical transport and semantic interpretation separated; CRC32 was the owner's provisional default for accidental mismatch detection, with pluggable alternatives; no commitment to a digest wire format. |
| 2026-12-06 | Distinguish immutable physical plan from application-selected historical class compatibility; contextual changes are explicit and transactional. |

Related current documents: [stream composition](../stream-formats.md),
[configured Binary](../configured-binary.md), [asset contexts](../asset-contexts.md),
[schema definitions](../schema-definitions.md), and the historical
[checksum discussion](../development/understandability-completion.md).

## Architectural model

A semantic value, its encoded representation, its framing, and its physical
placement are different decisions. A `uint32_t` can use decimal, fixed
little-endian or variable-width encoding. Base64 can adapt a bounded binary
encoding to printable text without changing that semantic type. The enclosing
grammar still needs a boundary, e.g. a quoted token or a length frame. Printable
bytes alone do not establish syntactic compatibility, or a Unicode guarantee.
Representation-neutral traversal and dictionary identity management do not
have their own encoded byte boundary.

A dictionary is not fundamentally a binary codec. Interning/lookup, index
encoding, dictionary entry encoding, dictionary serialization, storage
placement, and scope/lifetime are independently variable concerns. For
example, a textual integer index may refer to a binary sidecar dictionary;
only the exposed bytes of each channel must satisfy that channel's contract.
A binary file can contain a human-readable header or ASCII values without
converting the whole document to Text.

Complete dictionary encodings can themselves be text-compatible or binary-only.
For example, a dictionary with a textual entry grammar and textual count or
entry delimiters can remain text-compatible; a dictionary of printable entries
with a raw binary count or offsets is binary-only. The dictionary's exposed
encoding and the encoding of references to it are independent contracts.
A text adapter around an entire bounded binary dictionary may make its exposed
representation text-compatible without altering its internal encoding.

Likewise, class identity, serialized schema and compiled native binding are
not interchangeable. A class dictionary may contain names/IDs only, or names,
parent relations and recursive property type/layout definitions. A separately
stored dictionary could be encoded with a different fixed physical profile
from the object data. It can be supplied by an application, shared by many
assets, or generated as part of an explicitly coordinated output operation.
A schema does not authorize native code execution, mutate compiled classes or
implicitly select historical translations.

### Placement and scheduling

Logical sections should be distinguishable from physical destinations and
from the ordering constraints needed to encode and decode them. A destination
could be an in-memory buffer, a region of one stream, or an application-
provided distinct stream/file. This is an intended capability, not a current
public API. The same logical components should not need reimplementation just
because their bytes go to another destination.

The existing default Binary is a concrete example: the writer discovers
objects, classes and strings during the same traversal, assigns indices on
first encounter, and writes payloads into staged buffers. Class definitions
can introduce more strings. The string table is therefore finalized only
when its producers are finished, even though the table may be physically
written first. The reader consumes the dependency dictionaries before
reconstructing objects. Physical ordering, read dependencies, write/discovery
order, and finalization order must not be confused.

Possible placements of the same conceptual sections (illustrative, not wire
specifications):

- Single file: header, strings, classes, objects; directory records offsets.
- Single file in another order: header, objects, classes, strings; read
  dependencies remain unchanged and a nonseekable reader may stage sections.
- Multiple files: a shared string/class dictionary and independent object
  documents containing references into the explicitly identified dictionary.
- Mixed output: textual object records containing a quoted Base64 payload,
  where the nested payload uses its own agreed binary codec or compiled plan.

For shared external dictionaries, distinguish immutable supplied snapshots
from writable session-local discovery pools. Index stability across assets
must be explicit; appending to a shared dictionary must not silently change
existing meanings. The application supplies or resolves the external data;
serialized paths are not implicit permission to open arbitrary files. Missing,
wrong or corrupt dictionaries must fail before dependent data is interpreted.
A future integrity component should identify algorithm and coverage and hash
canonical underlying bytes when that is the agreed contract, not accidentally
hash a transport's Base64 line wrapping. CRC32 remains a provisional preference
for accidental errors, not authentication or collision-resistant identity.
Cross-file output atomicity is not implied by in-memory transaction rollback;
external publication requires an explicit policy.

Nested encodings need an explicit scope contract: independent dictionaries and
object identities by default are a candidate safe starting point; inherited
services may be useful when the host deliberately binds them. Child payloads
need bounds, full-consumption checks and resource limits. Opaque recovery must
retain source representation/provenance or reject an unsupported conversion.

## Current implementation audit

| Concern | Existing implementation at baseline | Gap |
| --- | --- | --- |
| Representation and framing | `stream/boundaries.hpp`: `StreamRepresentation`, `CStreamBoundary`; `stream/values.hpp`: representation/boundary checks; string, integer, index and field codecs | General bounded payload adaptation (Base64/hex), arbitrary grammar support, Boolean/floating-point seams; no need to replace semantic CType. |
| Dictionary identity and services | `stream/dictionary.hpp`, `stream/sections.hpp`, `CStreamStringServices`; role-based strings and consumer sections | General external dictionary providers, explicit immutable/shared snapshots and cross-document identity/version/integrity contract. |
| Section planning | `CStreamSectionPlan` validates names, dependencies and cycles; physical declaration order independent of read order; finalization is reverse read order | Distinct finalization dependencies where reverse read order is insufficient; channel-aware placement and transport capabilities. |
| Transport | `binary/document_transport.hpp`: bounded encoded section buffers and one input/output stream; `binary/session.hpp` owns session state | Multi-destination/source bindings; no public arbitrary multi-file document transport, general seek strategy or publication policy. |
| Class schema | `binary/class_dictionary.hpp`, embedded and external positional policies, portable schema declarations in `schema_definitions.hpp` | General source schema providers and externally serialized shared schema dictionaries, including controlled installation before dependent class lookup. |
| Declarative composition | `physical_profiles.hpp`: `CPhysicalProfile`, `CPhysicalBinding`, typed registry and stable IDs; trusted components compiled before I/O | General component parameters/child composition and channel routing declarations; currently several slots and policies remain specific to the selected base profile. |
| Version handling | `read_asset_document`, `CContext::m_prepareAssetRead`, configured header hooks, `tests/asset_context.cpp::versioned_read()` | Audit existing seams; prove two historical layouts use the same fixed plan, no implicit transition, absent/unknown version behavior, context isolation and rollback. |

The current `hex_text_string()` is a string-specific adapter, not a general
nested-payload codec. Custom Binary sections are implemented and tested, not
merely proposed: the `tests/stream_components/external_sections.cpp` example
writes an extra dictionary and permits it to appear after the objects.
Despite the filename, that example is a consumer-defined section within one
document, not an external-file dictionary. Existing external positional
schema mode is also not equivalent to a shared external serialized dictionary.

## Suggested bounded increments (not an approved new API)

1. Complete the existing version-notification acceptance coverage before adding
   a new hook: fixed plan, explicit application-selected historical layout,
   absent/unknown notifications, independent contexts, rollback. The existing
   `versioned_read()` already covers one historical layout and rollback; do not
   duplicate that mechanism gratuitously.
2. Add an actual bounded text-adaptation component using Base64 when a concrete
   existing field/payload seam can consume it. Test known vectors, zero bytes,
   malformed and noncanonical input policy, truncation, full consumption,
   decoded-size limits, grammar integration and unchanged default fixtures.
   Extend hex only where sharing implementation is beneficial. Avoid encoding
   an entire document just to prove a scalar example.
3. Introduce a small application-supplied external dictionary/schema provider
   acceptance case: two documents, one shared immutable snapshot, correct and
   missing/wrong dictionary cases, same fixed physical profiles, isolated
   session state. Keep checksum selection separate and test it when needed.
4. Generalize section placement to multiple caller-supplied streams only once
   the provider/section contract demonstrates what must be shared. Test a
   leading dictionary and a physically separate one with the same logical
   codec, read/finalization dependencies, aggregate bounds, truncation and
   destination failures. Do not imply cross-file atomicity.
5. Continue Boolean/floating-point, positional/extent-driven layouts and specialized image
   work driven by authentic historical fixtures. Preserve the current default
   Text/Binary/Wire byte representations and the existing profile interfaces.

These candidates refine, rather than replace, the current roadmap. They do not
make Base64, external dictionaries or a hash implementation mandatory for all
profiles. No external-format compatibility has been established by
this audit. The next implementation checkpoint remains a small, test-driven,
independently verified change.

### Implementation follow-up: general payload adaptation

The first Base64 milestone now has a concrete bounded field adapter in
`stream/base64.hpp`, documented in the [stream format guide](../stream-formats.md#general-binary-to-text-adaptation).
It composes with an independently selected outer frame, reuses the existing
string and integer adapters, and can wrap a complete dictionary Binary
document without altering its bytes or graph identity. Built-in physical
component IDs select quoted Base64 field, raw string and little-endian
integer configurations. No default format changes. General declarative
composition, separately encoded dictionary contents, external destinations
and shared dictionary integrity remain subsequent increments.
