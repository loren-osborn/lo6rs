# Packed heterogeneous records

Use this opt-in composition when fields share bits within an octet, when a
physical selector chooses a body, or when an external description determines a
field's width. It is independent of the default Text, Binary and Wire document
formats. The core provides reusable components, not a catalog of external formats.

## A complete reflected example

Choose the packing order, bit value codec and explicit alignment separately.
The operation's immutable facts are selected by the application. The same
layout and checked factory execute in both directions. This example uses a
three-byte terminated label after a compact two-bit slot and a one-bit marker.
It retains ordinary reflected property validation and transactional publication.

<!-- lo6rs-example: packed_reflected_record -->

```cpp
#include <lo6rs/serialization/record_layout.hpp>
#include <lo6rs/serialization/modes.hpp>
#include <cassert>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()
using namespace lo6rs;
using namespace lo6rs::serialization;

struct CSample : CObject {
    int m_slot = 2, m_marker = 1;
    std::string m_label = "xy";
    LO6RS_DECLARE_CLASS(CSample, CObject);
};
LO6RS_BEGIN_CLASS(CSample, "Sample")
LO6RS_PROPERTY(m_slot, "Slot", integer_type<int>(0, 20));
LO6RS_PROPERTY(m_marker, "Marker", integer_type<int>(0, 1));
LO6RS_PROPERTY(m_label, "Label", string_type());
LO6RS_END_CLASS()

struct CSourceFacts {
    int m_count;
    BoundedBitEncoding m_encoding;
};

int main() {
    constexpr auto zero = StreamPaddingBit::ZERO;
    auto slot = bit_bounded_integer_from<int>([](const CContext& c) {
        const auto* facts_ptr = memory::any_cast<CSourceFacts>(&c.formatState());
        if (!facts_ptr || facts_ptr->m_count < 1 || facts_ptr->m_count > 21)
            throw CError("missing or invalid historical count");
        return CBitBoundedIntegerCodec<int>(0, facts_ptr->m_count - 1,
                                            facts_ptr->m_encoding);
    });
    auto layout = CReflectedRecordLayout::forClass<CSample>();
    layout.bitFields(StreamBitOrder::LEAST_SIGNIFICANT_FIRST, zero,
        bit_field("m_slot", slot),
        bit_field("m_marker", bit_bounded_integer(CBitBoundedIntegerCodec<int>(0, 1))),
        bit_field("m_label", bit_aligned_value(record_string(terminated_string()), zero)));
    const auto plan_ptr = layout.prepare();
    CSerializationOptions compact, fixed;
    compact.formatState() = CSourceFacts{6, BoundedBitEncoding::COMPACT_LOW_PREFIX};
    fixed.formatState() = CSourceFacts{6, BoundedBitEncoding::FIXED_WIDTH};
    CSample source, target;
    const std::string compact_bytes("\x06xy\0", 4), fixed_bytes("\x0axy\0", 4);
    assert(plan_ptr->encodeObject(source, compact) == compact_bytes);
    assert(plan_ptr->encodeObject(source, fixed) == fixed_bytes);
    std::istringstream input(compact_bytes + "!");
    plan_ptr->readObject(input, compact_bytes.size(), target, compact);
    assert(target.m_slot == 2 && target.m_label == "xy" && input.get() == '!');
    target.m_slot = 3;
    assert(plan_ptr->encodeObject(target, compact) == std::string("\x07xy\0", 4));
    for (std::size_t n = 0; n < compact_bytes.size(); ++n) {
        std::istringstream truncated(compact_bytes.substr(0, n));
        bool rejected_bool = false;
        try { plan_ptr->readObject(truncated, compact_bytes.size(), target, compact); }
        catch (const CLegacyException&) { rejected_bool = true; }
        assert(rejected_bool && target.m_slot == 3 && target.m_label == "xy");
    }
    bool rejected_bool = false;
    try { (void)plan_ptr->encodeObject(source); }
    catch (const CLegacyException&) { rejected_bool = true; }
    assert(rejected_bool);
}
```

The first octet is `06` in compact mode (chronological bits `01`, `1`, then
zero padding) and `0A` in fixed mode (`010`, `1`, then zero padding). The same
semantic label occupies `78 79 00` in both. A prepared contextual layout can
instead be built with `forContextualClass<T>(options)` and binding names from
that selected definition; the effective-profile check remains authoritative.

## The bounded integer codec

Include `<lo6rs/stream/bounded_bits.hpp>` for standalone C++20 code that does
not require reflection, exceptions, RTTI or a format registry. The class
`CBitBoundedIntegerCodec<T>` accepts inclusive bounds, `BoundedBitEncoding`
and an optional `BoundedBitRangePolicy` (default `REJECT`). Check `status()` for
invalid bounds or policies. `bitExtent()` returns an optional pair of minimum
and maximum meaningful bit lengths. It never claims a fixed rounded-byte size.
The existing fixed unsigned codec retains its nonzero-width contract; use a
singleton bounded range for a zero-width constant.

For range distance R, offset v and k = bit_width(R), fixed mode transmits k
low-first bits. Compact mode first transmits k-1 low bits p. Let H = 2^(k-1),
M = H-1, and L = R-M. If p >= L, the prefix itself is the offset. Otherwise
consume one more bit at significance k-1. A singleton consumes no bits. The
implementation avoids R+1 and full-width shifts and uses unsigned arithmetic
for signed extrema. Physical octet packing (LSB/MSB) is independent of value
significance. No implicit padding, policy tag or range description is encoded.

| Value in 0–5 | Fixed chronological bits | Compact chronological bits |
|---:|---|---|
| 0 | 000 | 000 |
| 1 | 100 | 100 |
| 2 | 010 | 01 |
| 3 | 110 | 11 |
| 4 | 001 | 001 |
| 5 | 101 | 101 |

The independent concatenated LSB-octet goldens are fixed `88 C6 02` (18
meaningful bits) and compact `88 B3` (16). `skip()` decodes the prefix and
validates the code; it never advances by the maximum extent blindly. `CLAMP`
is an explicitly lossy writer policy for out-of-range values; a mismatched
singleton always rejects. Unused fixed codes reject. A failed read preserves
the destination, but may have consumed a prefix. A failed compound stream
operation must be discarded, not retried at the current position.

## Compose a group and reuse byte codecs

| Task | Public interface |
|---|---|
| Static bit range | `bit_bounded_integer(codec)` |
| Context-selected range/encoding | `bit_bounded_integer_from<T>(factory)` |
| Earlier reflected property chooses a codec | `bit_field_from<T>(name, factory)`; receives `CValues` and `CContext` |
| Earlier native member chooses a codec | `bit_member_from(name, accessor, factory)`; receives current record and context |
| Existing byte codec at an explicit alignment | `bit_aligned_value(record_value, padding)` |
| Preserve noncanonical padding in an explicit property | `bit_padding_bits()` (uint8_t, low-first) |
| Several reflected fields sharing one cursor | `CReflectedRecordLayout::bitFields(order, final_padding, ...)` |
| Native storage sharing the same group machinery | `record_bit_group<Record>(order, final_padding, bit_member(...), ...)` |
| Custom paired bit operation | `CBitRecordValue<T>(read, write)` |

A group begins at the enclosing byte boundary. There is no alignment between
its bit fields. It explicitly validates/writes final alignment at its end;
`bit_aligned_value` also requests explicit alignment before its byte value.
An aligned value may be variable-length, but its byte codec must have an
independent boundary (e.g. mandatory NUL) and honor the supplied budget.
For lower-level streaming, `CStreamBitReader::withAlignedInput()` and
`CStreamBitWriter::withAlignedOutput()` lend a synchronous nonseekable bounded
byte stream at an already aligned position and account for consumed octets.
Failure is terminal; never reenter the cursor or retain the borrowed stream.
Fixed-size memory cursor bridges remain available. A memory buffer can also be
used as an ordinary stream for the composed record path.

Padding defaults are not inferred. The group requires a zero/one choice. If
noncanonical padding is meaningful fidelity data, bind `bit_padding_bits()`
explicitly before the next alignment or at group end. It must fit the actual
remaining bits in that octet; edits changing the required extent may therefore
reject. No silent discard of arbitrary padding is provided. A dependent
reflected factory may inspect only completed earlier properties during reading;
a forward lookup rejects. The writer observes the complete source and the
same checked decision rule. Native dependent factories must honor ordering
(the native staging record cannot track whether a member has been decoded).

The enclosing ordinary record supplies staging, byte/depth limits and
reflected validation. An exact reflected body rejects trailing bytes and
preserves the destination on failure; nonseekable input cannot be rewound.
The bit group does not independently certify a portable Binary schema:
`binaryDescription()` is unavailable rather than falsely claiming fixed bytes.
Use groups only in an explicitly selected binary structural layout. The
reflected builder rejects native Text framing combined with packed groups.
Native callback composition remains the trusted caller's responsibility. Arbitrary callbacks must honor the existing trusted-code
contracts, including semantic effects and context lifetime.

## Frozen numeric tags and an EOF stream

`bit_variant_case<I, Variant>(tag, body)` maps a physical numeric tag to an
existing `std::variant` alternative. `bit_variant<Variant>(tag_codec, cases)`
freezes the complete table at preparation, rejecting duplicate tags/alternative
ordinals and missing alternatives. The table is independent of class registration
order. Reserve codes by leaving them out. If an alias must survive an exact
round trip, represent it as a distinct alternative (duplicate native types
are permitted). The selected body can consume zero bits. No automatic tag
canonicalization, class name or fallback is supplied. Reflected value-only
variants use the existing `variant_type()` descriptor; object-bearing variant
alternatives are not a qualified binding. Unknown codes reject; independently
bounded unknown-body retention remains future work.

For complete byte-ended independent records, `read_records_to_eof(in, layout,
options)` returns the aggregate only after all records succeed. It probes for
physical EOF only between records, rejects zero-byte records and enforces
aggregate byte/record limits. A truncated body cannot turn into normal EOF.
`encode_record_stream(records, layout, options)` stages the complete output
under the same limits. For per-record publication use `readPrefix()` and the
application's own stream-level budget. These are independent records, not a
shared graph identity namespace. An underlying streambuf that reports transport
errors indistinguishably from EOF cannot be diagnosed by this interface; report
errors through stream state or exceptions. If EOF exceptions are enabled, the
host stream's exception contract applies. No implicit rewind or transport
rollback is promised.

See the complete [twelve-tag fixture](../tests/packed_stream.cpp) for all
alternatives, reserved codes, aliases, zero-body control, terminated strings,
nonseekable input, exact bytes, edits and reflected variant reconstruction.

## Consumer-local lazy references and external facts

The [neutral lazy-reference fixture](../tests/lazy_bit_references.cpp) composes
these APIs with an application-owned session. It is deliberately test-side
code, not an installed historical dictionary. It establishes independent
namespaces, optional fixed external sizes, first-use size and index/name
bindings, repeated index-only use, explicit reset, and external slot counts of
1/3/21. Source index, size and name are distinct from the resolved local ID.
The application decides alias/name validity, source-size limits and resolution.
Two independent local resource orders produce the same physical bytes after
resolution; conflicting writes and unknown/stale facts reject. No global
registration order or new context is involved.

Keep facts immutable during an operation, distinguish historical facts from
native resource metadata, and supply version/provenance checks where needed.
The core cannot infer that an otherwise plausible supplied historical count is
stale when the source has no independent evidence. In the fixture, the caller
supplies an expected source revision. `formatState()` may hold a shared mutable
session, but copying options does not roll that session back. Create a fresh
session for every complete read/write and discard it on failure, as the fixture
does. For reuse of caller-owned state, implement explicit snapshot/commit in
the application; the core cannot roll back arbitrary consumer callbacks.

## Checked biased values

For a ten-bit unsigned offset biased by -190, use the full inclusive range
`CBitBoundedIntegerCodec<int>(-190, 833)` (scale one). This retains the entire
physical range, not merely an intended application subrange. The
[biased float example](../tests/packed_record.cpp) wraps that field in a
`CBitRecordValue<float>` with checked conversions: exact integer-valued floats
only by default, finite values, no overflow or saturation, and an explicitly
selected round-to-nearest mode (ties away from zero). The writer rejects a
rounded result outside the range. Golden endpoints and invalid fractional,
nonfinite and out-of-range edits are tested. This is a consumer-composed
scale-one example, not a general arbitrary-scale conversion library.

## Qualification boundary

The standalone codec and the initial reflected and variant/EOF integrations
are opt-in executable components, not portable profile declarations. Full
structural graph references, arbitrary object-bearing variant alternatives,
unknown tag retention, broader preservation/ignore-padding policies and general
biased/scaled quantization are not completed by this increment. No default
format or installed historical application adapter changes. See the
[requirements assessment](development/packed-stream-assessment.md) for exact
acceptance scope and remaining gates.
