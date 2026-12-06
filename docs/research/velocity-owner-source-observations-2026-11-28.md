# Original Velocity source observations — owner report, 2026-11-28

> Historical record: native identifiers in older examples and quoted findings refer to the source revision being discussed. For current C++ spellings, see the [shared coding standard](../development/coding-style.md) and current API guides. Persistent file and script names are unchanged by the C++ naming migration.

**Non-normative evidence.** These observations were reported by the project owner
while inspecting original Velocity source, not obtained by inspecting that
source in this development environment. The public NuVelocity decoder survey
is independent evidence about another implementation. No original source,
private code excerpt, or binary fixture was imported into LO6RS. The title,
revision, call sites, ABI and exact bytes still require authorized evidence.

| Observation | Confidence / implications |
|---|---|
| `CFrame` may use a native-layout frame-information header and separate color/alpha buffers. The owner supplied a candidate header with version, bit depth, inverse upper-left coordinates, dimensions, flags, color-byte count and four alpha-byte counts. | Candidate layout only. Historical `CSmallPoint` size, signedness, packing, byte order, version handling, flags, payload order and encodings are unverified. Do not equate this resource-specific representation with general binary reflection. |
| `ReadBin` is used for Zax models; both `WriteBin` and `ReadBin` exist. | Owner-confirmed existence and usage. Strong evidence for a distinct binary persistence mechanism; scope, property dispatch, traversal, framing, schema dependence and supported classes remain to be established. |
| `ReadXML` and `WriteXML` also exist and appear unused. | Owner-confirmed method discovery; unused status is the owner's observation, not a verified call-graph analysis. Completeness, grammar and intended usage unknown; no XML compatibility requirement is added. |
| `WriteBin` writes a list index as its string name, whereas `WriteDeltasToNetwork` writes its numeric index. | Owner-confirmed behavior for the inspected code. Named persistent list identity and numeric network references are distinct policies, independent of text versus binary. Encoding of strings, nulls, other reference kinds and versions remains unknown. |
| `WriteDeltasToNetwork` may assume synchronized resource lists rather than maintain synchronization. | Owner hypothesis. Numeric indices require compatible mappings or explicit translation; actual establishment/maintenance, delta selection and transport are not established. |

## Consequences for the LO6RS workstream

- Retain the independently extensible Text/Binary/Wire formats, historical text
  and general binary compatibility targets, and separate resource-specific
  codecs. NuVelocity's mixed metadata/image envelopes do not disprove a separate
  historical binary reflection mechanism. Conversely, the existence of a method
  named `ReadBin` is not a specification of a universal binary grammar.
- All **current** built-in LO6RS persistence codecs, including Wire, use named
  resource references (`Codec<ResourceIndex<...>, F>` in `catalogs.hpp`;
  `tests/resource_identity.cpp` verifies reordering across executions). Wire's
  compact scalar encoding is not Velocity delta replication. The agreed design
  §8 permits numeric indices in a consumer network codec only with compatible
  mappings. Do not silently alter default Wire bytes or add a canonical delta
  protocol based on this report. Mapping negotiation, delta tracking semantics
  and synchronization remain deferred by the existing design.
- A native memory dump, if confirmed, is a historical physical encoding. Use
  explicitly sized, endian-aware reads/writes, checked arithmetic, and validated
  historical padding and lengths rather than writing contemporary C++ object
  memory. A 36-byte aligned or 34-byte packed candidate header was discussed
  **conditionally** on two 16-bit coordinates, 16-bit dimensions and 32-bit
  unsigned-long fields; neither size is an established historical contract.
- Study the actual binary reader/writer pair for object headers, property order,
  per-type dispatch, list name encoding, optional/unknown fields, references,
  and specialized overrides. Compare a nontrivial nested collection across
  text, binary, and XML if lawfully accessible. Investigate delta selection and
  index-mapping assumptions separately, without adding release scope.
- Continue generic release work and independent synthetic acceptance fixtures.
  Exact compatibility requires authorized authentic input, an established title
  and version, and external reader/writer evidence. No actual Velocity or
  NuVelocity compatibility was verified by the owner report alone.

See [public decoder survey](nuvelocity-binary-formats-2026-11-27.md),
[property survey](nuvelocity-compatibility-2026-11-27.md), and
[agreed design](../design-decisions-2026-11-25.md), especially §§7–8.
