# Bounded byte transformations and computed framing (experimental)

The ordinary stream and record codecs describe the semantic value and its
physical encoding. These opt-in components compose reversible transformations
of that physical byte representation. No native default format changes, and
none of these headers requires a compression SDK except the explicitly
included `lo6rs/stream/deflate_transform.hpp`.

## A complete composition

Start with a core-only record: three samples followed by an unrelated tail
byte. Delta encoding transforms the sample bytes `01 03 06` into `01 02 03`;
Base64 then produces `AQID`. A variable-width length prefix counts the four
Base64 characters, **not** the three decoded bytes. The following tail byte
is outside that frame. No zlib or reflected class definition is needed.

<!-- lo6rs-example: framed_byte_record -->

```cpp
#include <lo6rs/metadata_contract.hpp>
#include <lo6rs/stream/base64.hpp>
#include <lo6rs/stream/byte_transforms.hpp>
#include <lo6rs/stream/record_layout.hpp>
#include <cassert>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()
using namespace lo6rs::serialization;

struct CPacket {
    std::vector<std::uint8_t> m_samples;
    std::uint8_t m_tail{};
    bool operator==(const CPacket&) const = default;
};

int main() {
    const CByteTransformPipeline pipeline(3, {{modular_byte_delta(), 3}});
    const auto frame = transformed_field(
        pipeline, base64_field(length_framed_field(varuint_index())));
    const auto byte = record_integer<std::uint8_t>(little_endian_integer());
    const auto samples = record_extent_sequence<std::vector<std::uint8_t>>(3, byte);
    CStreamRecordLayout<CPacket> layout;
    layout.value("samples", &CPacket::m_samples, record_framed(samples, frame, 3))
          .value("tail", &CPacket::m_tail, byte);

    const CPacket source{{1, 3, 6}, 42};
    const std::string expected("\x04" "AQID" "\x2a", 6);
    assert(layout.encode(source) == expected);
    assert(layout.decode(expected) == source);
    std::istringstream input(expected + "!");
    assert(layout.readPrefix(input) == source && input.get() == '!');

    const auto rejects = [](auto operation) {
        bool rejected = false;
        try {
            operation();
        } catch (const CLegacyException&) {
            rejected = true;
        }
        assert(rejected);
    };
    for (std::size_t n = 0; n < expected.size(); ++n)
        rejects([&] { (void)layout.decode(expected.substr(0, n)); });
    auto malformed = expected;
    malformed[1] = '%'; // not a Base64 character
    rejects([&] { (void)layout.decode(malformed); });
    const std::string too_short("\x04" "AQI=" "\x2a", 6);
    rejects([&] { (void)layout.decode(too_short); });
    const std::string too_long("\x08" "AQIDBA==" "\x2a", 10);
    rejects([&] { (void)layout.decode(too_long); });
    rejects([&] { (void)layout.encode(CPacket{{1, 3}, 42}); });
    rejects([&] { (void)layout.decode(expected + "!"); });

    const CPacket edited{{1, 3, 7}, 42};
    const std::string changed("\x04" "AQIE" "\x2a", 6);
    assert(layout.encode(edited) == changed);
    assert(layout.decode(changed) == edited);
}
```

The inner value has an exact three-element extent. The transform's decoded
and encoded limits are both three bytes; the outer Base64 representation is
four bytes, with a separate prefix and tail. `record_framed()` also supplies
an explicit decoded-payload maximum. These are distinct limits. A short or
oversized decoded payload cannot be interpreted as the tail or the next record.
The complete program is compiled by the `lo6rs_doc_framed_byte_record` target.

### Add an optional compression stage

The optional DEFLATE adapter needs the consumer's zlib headers and library.
For a CMake consumer, `find_package(ZLIB REQUIRED)` and link `ZLIB::ZLIB` to
that consumer executable in addition to its usual LO6RS target. The core
library and installed package do not link or discover zlib. The project's
optional adapter regression can be enabled with `-DLO6RS_TEST_ZLIB_ADAPTER=ON`;
this test option is OFF by default. No alternative wrapper is silently selected.

```cpp
#include <lo6rs/stream/deflate_transform.hpp>
#include <lo6rs/stream/base64.hpp>
#include <lo6rs/stream/record_layout.hpp>

using namespace lo6rs::serialization;

struct CPacket {
    std::vector<std::uint8_t> m_samples;
    std::uint8_t m_tail{};
};

CStreamRecordLayout<CPacket> packet_layout() {
    const CByteTransformPipeline pipeline(
        128, {{modular_byte_delta(), 128},
              {deflate_transform(DeflateWrapper::ZLIB, 9), 256}});
    auto frame = transformed_field(
        pipeline, base64_field(length_framed_field(varuint_index())));
    auto element = record_integer<std::uint8_t>(little_endian_integer());
    CStreamRecordLayout<CPacket> layout;
    layout.value("samples", &CPacket::m_samples,
                 record_framed(record_extent_sequence<std::vector<std::uint8_t>>(
                                   9, element), frame, 9))
        .integer("tail", &CPacket::m_tail, little_endian_integer());
    return layout;
}
```

The consumer's ordinary memory provider is still required. This example
uses an exact nine-byte semantic record value, with delta encoding, a zlib
stream, Base64 and a variable-width length prefix. `layout.encode(packet)`
and `layout.decode(bytes)` use the same composition. The trailing field is
not included in the compressed payload. The equivalent executable regression
is in `tests/deflate_transform.cpp`; it also edits a sample and checks the
regenerated record. The zlib wrapper is deliberately not raw DEFLATE or gzip.

## Pipeline contract

`CByteTransform` is a trusted extension point with `encode` and `decode`
methods. Each takes the complete borrowed input byte view and an output
stream, writes its output, and returns the number of bytes consumed. The
implementation must reject invalid input and propagate output failure; neither
reference may escape the call. It should keep mutable state local to that
invocation. No RTTI, hidden global predictor, or executable schema dispatch
is added. The contract is reversible bytes, not lossy semantic conversion.

`CByteTransformPipeline(max_decoded_bytes, stages)` takes ordered immutable
transform selections. Each stage supplies a maximum encoded byte count, which
is also the next stage's decoded input limit. Encode executes in declaration
order and decode reverses it. Each representation is checked against the
smaller of its configured limit and `CSerializationLimits::m_maxGraphBytes`. Every output
is staged through the existing limited stream buffer before moving to the next
stage. Empty pipelines are identity, with the same extent limit. Zero limits
permit only empty representations. There is no requirement that transforms
preserve size. Logical byte limits do not describe exact heap capacity, backend
workspace, or CPU usage; only trusted transform implementations may be installed.

`transformed_field(pipeline, frame)` supplies the existing field interface.
The independently bounded outer frame (which can itself transform, e.g.
Base64) is required. Its byte budget and framing rules still apply. The
framed representation has no general inferred compression bound, so the
field's `payloadByteBudget()` is conservative and relies on the operation
and explicit per-stage limits. The existing `record_framed()` also checks its
own decoded semantic budget and remaining record budget. For large expansion,
configure the enclosing operation budget to allow intermediate representations
as well as wire bytes. These are bounded whole-buffer operations, not an
incremental streaming transform interface. Skip validates by decoding without
calling the semantic reader; it is not a promise of cheap random access.

Transform failures occur before the outer writer is invoked, or before the
semantic reader is called. A semantic reader must consume the complete decoded
payload. Existing reflected/native record transactions govern publication of
objects. Arbitrary callback effects and already-consumed input or partially
written external streams are not rolled back by this layer. A custom backend
must not catch and suppress transform or continuation failures.

## Built-in transformations

- `modular_byte_delta({reset_offsets...})`: first sample unchanged, following
  differences and inverse cumulative addition modulo 256. Reset offsets are
  positive, strictly increasing, and must lie inside the actual input. No reset
  is implied at a row boundary. Offset zero is already the initial reset.
- `planar_byte_transform(CPlanarArrayShape{rows, columns, channels,
  element_bytes, optional_row_stride_bytes, plane_order})`: fixed-width byte
  blocks are rearranged without altering their byte order. Empty permutation
  means identity; an explicit permutation names the source channel for each
  plane. The interleaved row padding is appended after all planes, in row order,
  and restored on inverse transformation. Zero rows are allowed; columns,
  channel count and element width must be positive. The total extent is
  checked before indexing. The transform requires the exact shape-derived
  byte extent in both directions. It does not choose semantics for channels or
  claim zero-copy views. A layout with a different padding convention must
  select another transformation.
- `deflate_transform(DeflateWrapper::RAW/ZLIB/GZIP, level, optional_exact_size)`:
  optional zlib 1.x adapter. Levels -1 (backend default) and 0–9 are accepted.
  All three wrappers are explicitly distinct. The current strict single-stream
  policy rejects truncation, invalid wrapper/trailer, unused bytes, concatenated
  members and unexpected decoded length. Preset dictionaries and application-
  authorized concatenated-member policies are not implemented. The backend
  uses its own default allocation/workspace; logical byte limits are enforced
  by the surrounding pipeline. New output is losslessly reconstructable but
  compressor-version-independent byte identity is not promised. Retaining the
  original encoded fragments requires the separate preservation mechanism.

For a 2x2 four-channel example, `planar_byte_transform({2,2,4,1})` maps
`aA1!bB2@cC3#dD4$` to `abcdABCD1234!@#$`. A subsequent delta stage can use
reset offsets `{4,8,12}` to reset on each plane. No image-specific type is needed.

## Framing lengths and checksums

`inclusive_length_framed_field(little_endian_index32())` encodes the byte
count including the fixed-width prefix itself: `07 00 00 00 61 62 63`
for `abc`. The ordinary `length_framed_field()` encodes 3 instead. Inclusive
lengths require a declared fixed-width independent index codec; a variable-width
self-inclusive prefix is rejected at construction. Reads check the prefix
width and subtract only after checking for underflow. The operation payload
limit excludes prefix bytes; the enclosing record limit counts all wire bytes.
The new writer stages and checks its prefix before publication. Header/trailer
coverage beyond the frame, deferred or cyclic derivation, and shared retained
padding are separate work.

`checksummed_field(frame, algorithm, digest_bytes, placement, byte_order)`
places an exact digest before or after its covered payload **inside** the
independent frame. `DigestPlacement::PREFIX` or `TRAILER` selects placement;
`DigestByteOrder::AS_PRODUCED` or `REVERSED` explicitly controls physical byte
order. `crc32_digest()` and `adler32_digest()` yield canonical four-byte
big-endian results. A selected algorithm is trusted and must produce exactly
the declared width. Verification precedes semantic reconstruction and also
applies to skipping. The digest and the outer framing metadata are not covered.
For `123456789` the CRC is `CB F4 39 26` and Adler-32 is `09 1E 01 DE`.

```cpp
#include <lo6rs/stream/checksum_fields.hpp>

auto checked = lo6rs::serialization::checksummed_field(
    lo6rs::serialization::inclusive_length_framed_field(
        lo6rs::serialization::little_endian_index32()),
    lo6rs::serialization::crc32_digest(), 4);
```

This emits a length including the prefix and checksum, followed by body and
CRC. To verify encoded bytes, use the checksum field as the outer frame of
`transformed_field()`. To verify pre-transform bytes, use a transformed frame
as the outer frame of `checksummed_field()`. This selects the coverage stage
explicitly. Variable-length digest encodings and portable plan compilation are
not yet implemented. A checksum match is not authentication or schema authorization.

### Explicit selected-region evidence

`<lo6rs/stream/region_checksums.hpp>` composes the existing digest and checked
region APIs. Supply already available buffers and explicitly ordered regions:

```cpp
const std::array<CByteDigestRegion, 3> regions{{
    {"--456--123--", {7, 3}},
    {"--456--123--", {2, 3}},
    {"x789y", {1, 3}},
}};
const auto algorithm = crc32_digest();
const auto evidence = make_region_digest_evidence(*algorithm, regions);
assert(evidence.m_digest == std::string("\xcb\xf4\x39\x26", 4));
assert(verify_region_digest(*algorithm, evidence, regions) == DigestVerification::MATCH);
```

This digests `123456789`, in supplied order, without implicit separators,
lengths, source identity or deduplication. Overlaps and repeated regions are
included each time; empty regions contribute no bytes. All region units,
bounds and aggregate limits are checked before staging. The count is limited
by `m_maxCollection`; staged coverage is limited by the lesser of
`m_maxGraphBytes` and `m_maxBlobBytes`. Source buffers are borrowed and must
remain alive and unchanged for the entire synchronous operation. Invalid
coverage throws `CError`; an algorithm mismatch reports `WRONG_ALGORITHM`
without inspecting regions, and unequal candidate digest reports `MISMATCH`.
The existing algorithm identity contract is preserved.

This is bounded evidence over available buffers, not an automatic record
range recorder, external provider, checksum field placement, streaming digest,
context selector or proof of schema identity. The application must establish
coverage and verify before publishing reconstructed state. It may use this
helper for explicitly chosen pre/post-transform stages and cross-buffer evidence.

## Indexed regions

`checked_byte_region(containing, CByteRegionSpec{offset, extent,
 offset_unit_bytes, extent_unit_bytes, base_bytes, alignment_bytes})` returns
an exact borrowed `std::string_view`. The caller owns the containing storage's
lifetime. Base and alignment are relative to the containing region. Counts are
nonnegative; unit widths and alignment must be positive. All bounds are checked
before multiplication and addition. Explicit empty regions can begin at the
end. Duplicate, shared, overlapping or nonmonotonic selections are allowed;
selection does not infer lengths from neighboring offsets. Bit units, signed
relative offsets, automatic table traversal, region ownership and coordinated
control/data cursor contracts remain separate work.

See `tests/byte_transforms.cpp`, `tests/transform_framing.cpp`,
`tests/knowledge_checksums.cpp`, and optional `tests/deflate_transform.cpp` for
positive, negative, golden-byte and composition examples. No representation
introduced here is automatically selected for a native class. Existing context
and schema authority applies independently of these physical components.
