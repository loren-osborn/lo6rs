# Original Velocity Text, Binary and Wire — FreeRS42 cross-check

> Historical record: native identifiers in older examples and quoted findings refer to the source revision being discussed. For current C++ spellings, see the [shared coding standard](../development/coding-style.md) and current API guides. Persistent file and script names are unchanged by the C++ naming migration.

**Date:** 2026-11-27 (Pacific). **LO6RS baseline:** `e4ed07b`.
**Status:** source research and owner-stated compatibility direction; not an
implemented codec, verified historical specification, or upstream defect report.

## 1. Scope and provenance

The owner recalls that original Ricochet used Wire for recordings of gameplay
played in interstitial advertisements, and Binary for images. The owner expects
all three historical formats to be supported by fully implemented FreeRS42 and
NuVelocity. This is firsthand historical testimony, not a recovered byte-level
specification. The resulting acceptance target is original Velocity Text,
Binary AND Wire, even where present-day reverse-engineering implementations
are incomplete. Preserve the independently designed LO6RS defaults of the
same names. Do not infer equivalence from terminology.

FreeRS42's public repository root exposes its engine submodule at
`814f9c879de343bd57b5d875dc9119eb57496269`. The full SHA was recovered from
its submodule link; raw source files at that SHA were accessible. This provides
a reproducible **engine revision**, not a pin for the FreeRS42 parent revision
or the latest engine master. FreeRS42 source below was read from mutable master.
GitHub tree navigation and recursive tree API requests failed, so the search was
bounded by the CMake source inventories and reachable individual files. No full
checkout, upstream executable, original game binary, recording or authentic
asset was obtained. No upstream code was imported. Prior surveys based on
mutable master remain correctly described as unpinned; do not retroactively
attribute every earlier observation to the submodule SHA.

## 2. Text — real Ricochet level acceptance target

`RoundSetManager::Populate` enumerates round sets, loads their property files,
and builds a flattened round index. `LoadRoundLayout` constructs a resource
path with the `.Ricochet` suffix and loads it via the engine property loader.
`AssetManager::LoadPropertyFile` reads text and invokes `PropertySerializer`.
The pinned engine's `PropertySerializer.h` exposes string/istream text readers
and a string writer; no selectable general Binary/Wire codec is exposed there.

The FreeRS42 `CBrickLayout` schema is an especially useful integrated fixture:

| Field | Shape | Acceptance implication |
|---|---|---|
| Display Name, Author, Background Type | strings | historical names and logical asset identity |
| Brick Palette | string sequence, item label `Brick Type` | contextual framing |
| Rows Offsets | integer sequence, item label `X Offset` | contextual framing |
| Power Up Weights | ordered string-to-int map | first-class associative properties |
| Layout | `Frame*` | specialized image-containing object |
| Floating Bricks | pointer sequence, item label `Brick` | nested object reconstruction |
| Use Default Power Up Weights, Weighting Comment | boolean, string | ordinary named fields |

This is more useful than a collection of isolated synthetic examples: a single
level can exercise several unresolved generic capabilities simultaneously. The
schema itself is evidence from the reimplementation; field ordering, lexical
spelling, requiredness, actual instance values and title/version variations must
be checked against authentic assets. Do not claim that this table describes a
complete original `.Ricochet` file. A proposed initial external Text acceptance
case is an independently authored representative level with a palette, row
offsets, weights, a tiny multichannel layout image and floating bricks. Obtain
an authentic authorized counterpart and use FreeRS42/NuVelocity as a second
reader/writer oracle where supported. Compare reconstructed contents, not just
parser success; independently verify image channel/pitch handling.

## 3. Binary — confirmed workloads and additional format leads

The pinned NuVelocity decoder build inventory lists Frame Mode 3 and Sequence
Modes 3/4, consistent with the earlier binary asset survey. Spot checks of the
pinned decoder sources confirmed these distinct asset envelopes (signed
hotspots, little-endian lengths, compressed image branches and text metadata).
This is positive evidence of asset-specific binary decoding, not proof of a
general reflected-object Binary writer or of the original Binary serializer's
complete grammar. See the earlier survey for variant-level detail. These
physical formats may combine different encodings in one document.

An additional independent lead: Wine-Assembly's public investigation of
Ricochet Xtreme 1.4 build 75 reports the original executable generating
`.frm16` and `.seq16` cache files while loading original resources. It identifies
a local executable by SHA-256 and describes a reproducible original-game run.
This is a third-party report, not an experiment performed by LO6RS. The cache
files were not obtained. Their relation to Mode 3/4 or other original image
encodings, pixel formats and version naming is unknown. Investigate them as
separate candidates, not interchangeable extensions. The reported version is
also not necessarily the FreeRS42 target version.

### Additional mixed-format persistence: Stats.dat

FreeRS42's `StatsManager::LoadImpl` and `Save` provide a bidirectional example
not covered by the frame/sequence survey. At the inspected revision, its
container layout is:

| Offset | Length | Meaning |
|---:|---:|---|
| 0 | 1 | version, required value 1 |
| 1 | 4 | compressed byte count |
| 5 | 4 | declared inflated byte count |
| 9 | compressed byte count | compressed property text |

The four-byte fields are read/written directly from `uint32_t` memory, without
an explicit endian conversion in this code. Little-endian is a candidate
historical interpretation, not a cross-platform guarantee. The compression
calls delegate to `DecodeUtils::Inflate`/`Deflate`; inspect the wrappers and
original fixtures before fixing exact wrapper/stream requirements. The
inflated content is fed to the text property serializer for `Stats`; the writer
uses that same serializer before compression. The reflected root name is
`CStats`; it includes player entries, totals/best/current game data, and a
scalar called `Demo Time Extensions`. The latter name is not evidence of a
recording stream. Suspended-game persistence in `ArenaScreen` saves statistics,
remaining balls and round information through this manager, not a demonstrated
frame-by-frame replay. Do not equate a `.dat` extension, a compressed envelope,
or saved game statistics with general Binary or Wire serialization.

This is a particularly attractive early interoperability target because both
reader and writer exist. Proposed tests: version mismatch; truncated header
and payload; size overflow and configured compressed/inflated size limits;
failed decompression; declared/actual length mismatch; unexpected trailing
bytes under an explicit envelope policy; invalid reflected text; successful
atomic replacement; both external directions with a synthetic nonpersonal
statistics record and an authorized historical sample. Use an optional
compression adapter, not a mandatory core dependency. Compression byte
identity is not necessarily required if the format admits multiple equivalent
compressed streams. This is an additional candidate, not a substitute for
historical image and Wire compatibility.

## 4. Wire — bounded negative search, positive next leads

The inspected FreeRS42 and pinned NuVelocity CMake inventories do not list an
explicitly named recording/replay codec. In the inspected paths:

- `AssetManager::EnumerateAdvertisements` searches a cache advertisement
  directory for `.Frame` names. `Megovision` loads standalone images and cycles
  through them with timed transitions. This establishes a static-image ad
  implementation in the current reimplementation, **not** the behavior of
  original interstitial advertisements. In-arena scoreboard ads and full-screen
  interstitials should not be conflated.
- `SplashScreen` advances through logo/splash frames to the main menu;
  `MainMenuScreen` updates a local playfield and responds to current mouse
  input. Neither inspected path establishes playback of a stored game stream.
- `Game::Update` derives elapsed time from SDL ticks and updates the current
  screen. `Game::HandleEvent` forwards SDL events to `InputManager`, which
  tracks input state and frame events. These inspected entry points establish
  live input, not a persistent recording encoding.

**Conclusion:** no historical Wire reader, writer, stream fixture or byte
layout was located in this bounded source survey. This is not an exhaustive
absence proof. Do not claim that current NuVelocity/FreeRS42 implement all
three original formats, or that the original engine did not implement Wire.
Do not guess that Wire is a varint codec, compressed Text, raw input events,
object snapshots, or a particular packet format. Those remain hypotheses.

Next research, in priority order:

1. Obtain complete pinned checkouts and build inventories, then search all
   code, history, registration definitions, assets and issues for record,
   replay, playback, movie, demo, attract, advertisement, interstitial, wire,
   serialize, stream and related historical class/file names. Review relevant
   call paths, not just matching filenames. Distinguish trial/demo licensing
   from recorded gameplay and video files from simulation streams.
2. Ask upstream maintainers or consult authorized original documentation and
   game assets for the recording filenames, title/build and usage. Inventory
   resource archives and file access during interstitial playback using an
   authorized installation. Hash original executable/archive/fixture inputs;
   do not redistribute proprietary material without permission.
3. With a known recording, identify container framing, versioning, schema or
   implicit field order, object/resource identity, record boundaries, timing,
   bit/byte order, numeric encodings, compression and termination using
   controlled comparisons and an independent playback oracle. Determine
   whether the original records input, state, deltas or some combination.
4. Derive tests and only then implement independent external format hooks.
   Require malformed input and truncation rejection, explicit budgets,
   repeatable playback semantics and roundtrip/reader acceptance where
   available. Keep unknown bits/fields documented rather than silently
   normalizing them away. Respect upstream licensing and contribution rules.

## 5. LO6RS implications and acceptance boundaries

| Workload | Historical target | Present evidence | Required next proof |
|---|---|---|---|
| Ricochet level editing | Text | source schema and text codec | authentic level + independently verified read/write |
| Frame/sequence reconstruction | Binary | pinned reader variants, original-cache lead | original asset fixtures and variant-level oracle |
| Gameplay recording playback | Wire | owner's firsthand recollection | authentic recording, decoded layout and replay oracle |
| Player statistics | mixed envelope | current reimplementation reader/writer | bidirectional fixture test, historical variant validation |

Existing LO6RS `Text`, `Binary`, `Wire`, contextual framing, parameterized
construction, specialized bodies and bounded sections are foundations only.
The external codecs must be independently selectable, share ordinary
reflection and resource identity, and work without a scripting engine.
Maps and image properties remain concrete gaps demonstrated by `CBrickLayout`.
Continue the approved runtime derivative, strict/permissive separation and
recovery milestones; no roadmap items are superseded by this note.

A proposed controlled ALife acceptance workload is recording and playing back
simulation activity with **native LO6RS Wire**. Establish the recording model
explicitly (e.g. versioned initial state and ordered tick inputs/events with
seed or state where needed), run repeated playback, compare meaningful
simulation state, test truncation, ordering, invalid references and rollback.
This exercises generic stream machinery; it must not be described as original
Velocity Wire or force a historical recording model before evidence exists.
A separately named external Wire fixture/oracle remains necessary.

## 6. Source index

URLs below identify directly inspected files; engine raw URLs are pinned.
Line references are approximate zero-based source-view lines. Source statements
above are paraphrases; no external source code has been incorporated.

- [FreeRS42 root and engine gitlink](https://github.com/NuVelocity/FRS42), [submodule configuration](https://raw.githubusercontent.com/NuVelocity/FRS42/master/.gitmodules), [README](https://raw.githubusercontent.com/NuVelocity/FRS42/master/README.md).
- FreeRS42 build inventories: [src](https://raw.githubusercontent.com/NuVelocity/FRS42/master/src/CMakeLists.txt), [game](https://raw.githubusercontent.com/NuVelocity/FRS42/master/src/game/CMakeLists.txt), [screens](https://raw.githubusercontent.com/NuVelocity/FRS42/master/src/screens/CMakeLists.txt).
- [RoundSetManager.cpp](https://raw.githubusercontent.com/NuVelocity/FRS42/master/src/game/RoundSetManager.cpp), 26–88; [BrickLayout.h](https://raw.githubusercontent.com/NuVelocity/FRS42/master/src/game/BrickLayout.h), 14–63.
- [StatsManager.cpp](https://raw.githubusercontent.com/NuVelocity/FRS42/master/src/game/StatsManager.cpp), 53–160; [Stats.cpp](https://raw.githubusercontent.com/NuVelocity/FRS42/master/src/game/Stats.cpp), 17–28; [ArenaScreen.cpp](https://raw.githubusercontent.com/NuVelocity/FRS42/master/src/screens/ArenaScreen.cpp), 274 onward and 497–515.
- [Megovision.cpp](https://raw.githubusercontent.com/NuVelocity/FRS42/master/src/screens/Megovision.cpp), 21–34, 112–174; [Megovision.h](https://raw.githubusercontent.com/NuVelocity/FRS42/master/src/screens/Megovision.h), 58–76; [SplashScreen.cpp](https://raw.githubusercontent.com/NuVelocity/FRS42/master/src/screens/SplashScreen.cpp), 37–85; [MainMenuScreen.cpp](https://raw.githubusercontent.com/NuVelocity/FRS42/master/src/screens/MainMenuScreen.cpp), 185–228; [App.cpp](https://raw.githubusercontent.com/NuVelocity/FRS42/master/src/App.cpp), 19–95.
- Pinned engine build inventories: [src](https://raw.githubusercontent.com/NuVelocity/NuVelocity/814f9c879de343bd57b5d875dc9119eb57496269/src/CMakeLists.txt), [model](https://raw.githubusercontent.com/NuVelocity/NuVelocity/814f9c879de343bd57b5d875dc9119eb57496269/src/model/CMakeLists.txt), [system](https://raw.githubusercontent.com/NuVelocity/NuVelocity/814f9c879de343bd57b5d875dc9119eb57496269/src/system/CMakeLists.txt), [decoders](https://raw.githubusercontent.com/NuVelocity/NuVelocity/814f9c879de343bd57b5d875dc9119eb57496269/src/system/decoders/CMakeLists.txt).
- Pinned [PropertySerializer.h](https://raw.githubusercontent.com/NuVelocity/NuVelocity/814f9c879de343bd57b5d875dc9119eb57496269/src/model/PropertySerializer.h), 40–52, 906 onward; [AssetManager.cpp](https://raw.githubusercontent.com/NuVelocity/NuVelocity/814f9c879de343bd57b5d875dc9119eb57496269/src/system/AssetManager.cpp), 615–669.
- Pinned [FrameLoaderMode3.cpp](https://raw.githubusercontent.com/NuVelocity/NuVelocity/814f9c879de343bd57b5d875dc9119eb57496269/src/system/decoders/FrameLoaderMode3.cpp), [SequenceLoaderMode3.cpp](https://raw.githubusercontent.com/NuVelocity/NuVelocity/814f9c879de343bd57b5d875dc9119eb57496269/src/system/decoders/SequenceLoaderMode3.cpp), [SequenceLoaderMode4.cpp](https://raw.githubusercontent.com/NuVelocity/NuVelocity/814f9c879de343bd57b5d875dc9119eb57496269/src/system/decoders/SequenceLoaderMode4.cpp), [DecodeUtils.cpp](https://raw.githubusercontent.com/NuVelocity/NuVelocity/814f9c879de343bd57b5d875dc9119eb57496269/src/system/decoders/DecodeUtils.cpp).
- Pinned [Game.cpp](https://raw.githubusercontent.com/NuVelocity/NuVelocity/814f9c879de343bd57b5d875dc9119eb57496269/src/system/Game.cpp), 281–340; [InputManager.cpp](https://raw.githubusercontent.com/NuVelocity/NuVelocity/814f9c879de343bd57b5d875dc9119eb57496269/src/system/InputManager.cpp), 23–145.
- Independent third-party lead: [Wine-Assembly Ricochet Xtreme 1.4 build 75 investigation](https://berrry.wine/docs/re-notes/ricochet-xtreme.html), original cache generation and executable provenance. No third-party binaries downloaded.

Cross-references: [original text/property survey](nuvelocity-compatibility-2026-11-27.md), [binary decoder survey](nuvelocity-binary-formats-2026-11-27.md), [dynamic properties and images](nuvelocity-dynamic-properties-and-images.md).
