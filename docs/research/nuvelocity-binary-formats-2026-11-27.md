# NuVelocity binary asset formats — decoder survey

**Status:** source observations, not an implemented LO6RS codec, a complete
original Velocity specification, or a verified upstream defect report. The
owner has directed us to use NuVelocity compatibility as a development and
acceptance target. Keep our default Text independent. The release gates and
normative semantic contracts remain applicable.

## Provenance and scope

Read the public `master` sources on 2026-11-27 (Pacific). The GitHub repository
page was reachable, but the commit API and commit-history page were not; the
revision remains unpinned. No upstream executable was built or run, no source
was imported, and no authentic binary fixtures were available. The following
are preliminary reader-side observations, not an assertion of a historical
writer contract. The existing property serializer survey covers the text
objects contained in some of these envelopes.

## Physical formats observed

| Reader | Outer representation | Payload variants |
|---|---|---|
| Frame Mode 3 | Signed 32-bit little-endian hotspot coordinates, one-byte branch selector | Packed RGBA, DEFLATE-compressed planar RGBA, JPEG with possible separately compressed alpha |
| Sequence Mode 3 | Optional font header (three signed 32-bit little-endian values), signature, compressed metadata lengths and bytes | No image; compressed planar RGBA atlas; JPEG and optional compressed alpha |
| Sequence Mode 4 | Unsigned 32-bit little-endian text byte length and metadata bytes | No image; DDS remainder; or marker, size-prefixed image and dimensions for interleaved RGBA |

Mode 3 sequence metadata is decompressed before invoking the ordinary property
reader; Mode 4 metadata is plain text. Both can reconstruct a sequence and a
frame-information list from up to two top-level objects. The frame list may
need a revision-specific blit mapping. Atlas slicing, offsets and presentation
are application semantics, not generic serialization requirements. The export
path writes separate property text and TGA images; a function writing bytes to
a file does not establish a general binary reflected-object writer.

The source confirms a need to compose text and binary framing within a single
asset, including bounded sections, different numeric widths, and optional
payloads. It does not yet establish a general historical binary CObject graph
format, class/property tags, relocation rules, or all title variants. Unknown
marker bytes and exact compression recognition must be investigated with
fixtures rather than assigned speculative meanings. Check the decoder and
header declarations together, then pin and run the upstream reader before
calling an independent writer compatible.

## Implementation and verification implications

- Start with Mode 4 metadata-only and raw atlas cases as a candidate minimal
  mixed-format acceptance fixture: read bounded text roots using the same
  reflection path as standalone text, validate dimensions and checked byte
  arithmetic, reconstruct the image as an ordinary semantic property. The
  fixture must be labeled synthetic until confirmed by upstream execution.
- Extend to DDS, then Mode 3 packed/planar and JPEG/alpha, font and image-empty
  cases. Use independent optional compression/image adapters; no SDL, JS or
  mandatory compression dependency in the reflection core. This is proposed
  sequencing, not a commitment to writing general media compression algorithms.
- Require checked sizes and resource budgets before allocating or inflating;
  reject truncation, invalid dimensions, conflicting roots, integer overflow,
  invalid payload sizes and decompression bombs without publishing partial
  objects or changing resource retain counts. Test channel order, row pitch,
  alpha, signed offsets and image ownership through edit/undo and copies.
- For each verified external variant keep an evidence record: upstream SHA,
  source path, format/title/version, fixture provenance/license/hash, expected
  semantic contents, tested reader/writer directions and failure cases.
  Exact bytes are an additional check where encoding is deterministic, not a
  substitute for external-reader acceptance. A supported upstream decoder
  does not guarantee an upstream writer exists for that representation.
- Preserve the distinction between intentional per-instance dynamic properties
  and opaque unknown ordinary fields. Neither image data nor alternate section
  framing requires a scripting engine.

## Source index (mutable branch links, approximate zero-based lines)

- [FrameLoaderMode3.cpp](https://raw.githubusercontent.com/NuVelocity/NuVelocity/master/src/system/decoders/FrameLoaderMode3.cpp), 25–185: frame branches and size fields.
- [SequenceLoaderMode3.cpp](https://raw.githubusercontent.com/NuVelocity/NuVelocity/master/src/system/decoders/SequenceLoaderMode3.cpp), 12–86, 230–443: image chunks, font prefix, metadata and atlas decoding.
- [SequenceLoaderMode4.cpp](https://raw.githubusercontent.com/NuVelocity/NuVelocity/master/src/system/decoders/SequenceLoaderMode4.cpp), 84–236: text chunk and optional atlas variants.
- [DecodeUtils.cpp](https://raw.githubusercontent.com/NuVelocity/NuVelocity/master/src/system/decoders/DecodeUtils.cpp), 154–244, 246–362: length-limited reads, decompression and root handling.
- [AssetExporter.cpp](https://raw.githubusercontent.com/NuVelocity/NuVelocity/master/src/system/AssetExporter.cpp), 103–163, 183–249: exported TGA and separate text metadata.
- [Decoder build inventory](https://raw.githubusercontent.com/NuVelocity/NuVelocity/master/src/system/decoders/CMakeLists.txt).

See also [earlier property survey](nuvelocity-compatibility-2026-11-27.md)
and [dynamic properties and images](nuvelocity-dynamic-properties-and-images.md).

## Subsequent implementation: bounded metadata forests

The generic `encode_tree_section` / `read_tree_section` APIs now stage and
reconstruct a byte-bounded ordered forest using ordinary LO6RS reflection
with a single object budget and no seeking past the declared boundary. A
synthetic test combines a 32-bit little-endian metadata length, two reflected
Text roots and following binary bytes; Binary/Wire forest sections are also
tested. ALife exercises a level and independent bookmark followed by binary
bytes. This closes the generic bounded multi-root tree capability, not the
Mode 4 grammar, image payloads or exact external acceptance. The enclosing
format still chooses its length/compression/image codecs. No source copied
from upstream and no authentic external fixture is asserted.

## Built-in versus external format clarification

LO6RS Text, Binary and Wire are independently designed defaults, not
NuVelocity-compatible codecs. The inspected reflected text grammar differs
from default LO6RS Text; the inspected binary asset envelopes are not evidence
of a general reflected Binary or Wire equivalent. Exact compatible external
formats remain an explicit acceptance obligation: independently authored
codecs and authenticated fixture/oracle verification in each supported
direction. Synthetic framing tests do not satisfy that gate.

## Follow-up provenance and historical Wire scope

The subsequent [three-format cross-check](velocity-three-format-acceptance-2026-11-27.md)
located the FreeRS42 engine gitlink at `814f9c879de343bd57b5d875dc9119eb57496269`
and inspected raw sources at that revision. The owner recalls original
Ricochet Wire playback of recordings in interstitial ads. All three original
formats are therefore acceptance targets, even where the current upstream
implementation lacks coverage. The new note distinguishes actual pinned
source observations, owner recollection and open questions. It also records
FreeRS42's compressed-text Stats.dat reader/writer and a third-party original
cache-format lead. No authentic fixture or external execution yet.
