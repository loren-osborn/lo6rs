/** @file
 * @brief Strict Unicode scalar encodings and counted Unicode string representations.
 */
#pragma once
#include <lo6rs/stream/strings.hpp>
#include <cstdint>

namespace lo6rs::serialization {
/// Explicit character encoding; no BOM insertion, removal, or byte-order detection.
enum class StreamCharacterEncoding { UTF8, UTF16_LE, UTF16_BE };
/// Length of the encoded payload, not of the native UTF-8 string or grapheme clusters.
enum class StreamCharacterLengthUnit { BYTES, CODE_UNITS, SCALAR_VALUES };
namespace stream_detail {
inline std::size_t character_unit_bytes(StreamCharacterEncoding encoding) {
    switch (encoding) {
    case StreamCharacterEncoding::UTF8:
        return 1;
    case StreamCharacterEncoding::UTF16_LE:
    case StreamCharacterEncoding::UTF16_BE:
        return 2;
    }
    throw CError("invalid character encoding");
}
inline bool valid_unicode_scalar(std::uint32_t value) noexcept {
    return value <= 0x10ffff && (value < 0xd800 || value > 0xdfff);
}
inline unsigned unicode_byte(std::istream& in, std::size_t& remaining) {
    if (!remaining)
        throw CError("Unicode scalar exceeds byte extent");
    auto byte = static_cast<unsigned char>(detail::get(in));
    --remaining;
    return byte;
}
inline unsigned unicode_word(std::istream& in, StreamCharacterEncoding encoding,
                             std::size_t& remaining) {
    if (remaining < 2)
        throw CError("UTF-16 code unit exceeds byte extent");
    auto first = unicode_byte(in, remaining);
    auto second = unicode_byte(in, remaining);
    return encoding == StreamCharacterEncoding::UTF16_LE ? first | (second << 8)
                                                         : (first << 8) | second;
}
} // namespace stream_detail
/// Read one scalar, decrementing the remaining octet budget as bytes are consumed.
/// Reject overlong UTF-8, surrogate scalars, malformed UTF-16 and truncation.
/// No seeking or rollback on failure; never reads past the supplied budget.
inline char32_t read_unicode_scalar(std::istream& in, StreamCharacterEncoding encoding,
                                    std::size_t& remaining) {
    const auto unit_bytes = stream_detail::character_unit_bytes(encoding);
    std::uint32_t value;
    if (unit_bytes == 1) {
        const auto first = stream_detail::unicode_byte(in, remaining);
        unsigned trailing;
        std::uint32_t minimum;
        if (first <= 0x7f)
            return static_cast<char32_t>(first);
        if (first >= 0xc2 && first <= 0xdf) {
            value = first & 0x1f;
            trailing = 1;
            minimum = 0x80;
        } else if (first >= 0xe0 && first <= 0xef) {
            value = first & 0x0f;
            trailing = 2;
            minimum = 0x800;
        } else if (first >= 0xf0 && first <= 0xf4) {
            value = first & 0x07;
            trailing = 3;
            minimum = 0x10000;
        } else {
            throw CError("invalid UTF-8 leading byte");
        }
        if (trailing > remaining)
            throw CError("UTF-8 scalar exceeds byte extent");
        for (unsigned i = 0; i < trailing; ++i) {
            const auto byte = stream_detail::unicode_byte(in, remaining);
            if ((byte & 0xc0) != 0x80)
                throw CError("invalid UTF-8 continuation byte");
            value = (value << 6) | (byte & 0x3f);
        }
        if (value < minimum)
            throw CError("overlong UTF-8 scalar");
    } else {
        value = stream_detail::unicode_word(in, encoding, remaining);
        if (value >= 0xd800 && value <= 0xdbff) {
            const auto low = stream_detail::unicode_word(in, encoding, remaining);
            if (low < 0xdc00 || low > 0xdfff)
                throw CError("invalid UTF-16 surrogate pair");
            value = 0x10000 + ((value - 0xd800) << 10) + (low - 0xdc00);
        }
    }
    if (!stream_detail::valid_unicode_scalar(value))
        throw CError("invalid Unicode scalar");
    return static_cast<char32_t>(value);
}
/// Write exactly one scalar in the selected encoding. Invalid scalar values are
/// rejected before writing; an underlying I/O failure may publish partial bytes.
inline void write_unicode_scalar(std::ostream& out, StreamCharacterEncoding encoding,
                                 char32_t scalar) {
    const auto unit_bytes = stream_detail::character_unit_bytes(encoding);
    auto value = static_cast<std::uint32_t>(scalar);
    if (!stream_detail::valid_unicode_scalar(value))
        throw CError("invalid Unicode scalar");
    const auto byte = [&](std::uint32_t b) { detail::put(out, static_cast<char>(b)); };
    if (unit_bytes == 1) {
        if (value <= 0x7f) {
            byte(value);
        } else if (value <= 0x7ff) {
            byte(0xc0 | (value >> 6));
            byte(0x80 | (value & 0x3f));
        } else if (value <= 0xffff) {
            byte(0xe0 | (value >> 12));
            byte(0x80 | ((value >> 6) & 0x3f));
            byte(0x80 | (value & 0x3f));
        } else {
            byte(0xf0 | (value >> 18));
            byte(0x80 | ((value >> 12) & 0x3f));
            byte(0x80 | ((value >> 6) & 0x3f));
            byte(0x80 | (value & 0x3f));
        }
    } else {
        const auto word = [&](std::uint32_t w) {
            if (encoding == StreamCharacterEncoding::UTF16_LE) {
                byte(w & 0xff);
                byte(w >> 8);
            } else {
                byte(w >> 8);
                byte(w & 0xff);
            }
        };
        if (value <= 0xffff) {
            word(value);
        } else {
            value -= 0x10000;
            word(0xd800 | (value >> 10));
            word(0xdc00 | (value & 0x3ff));
        }
    }
}
namespace stream_detail {
class CUnicodeLengthString final : public CStreamStringCodec {
    std::shared_ptr<const CStreamIndexCodec> m_pLength;
    StreamCharacterEncoding m_encoding;
    StreamCharacterLengthUnit m_unit;
    std::size_t m_unitBytes;

public:
    CUnicodeLengthString(std::shared_ptr<const CStreamIndexCodec> length_ptr,
                         StreamCharacterEncoding encoding, StreamCharacterLengthUnit unit)
        : m_pLength(std::move(length_ptr)), m_encoding(encoding), m_unit(unit),
          m_unitBytes(character_unit_bytes(encoding)) {
        if (!m_pLength)
            throw CError("missing Unicode length codec");
        require_stream_index_boundary(m_pLength->boundaryContract());
        if (unit != StreamCharacterLengthUnit::BYTES &&
            unit != StreamCharacterLengthUnit::CODE_UNITS &&
            unit != StreamCharacterLengthUnit::SCALAR_VALUES)
            throw CError("invalid Unicode length unit");
    }
    StreamRepresentation representation() const noexcept override {
        // Valid Unicode alone does not guarantee compatibility with a text grammar.
        return StreamRepresentation::BINARY_ONLY;
    }
    CStreamBoundary boundaryContract() const noexcept override {
        switch (m_unit) {
        case StreamCharacterLengthUnit::BYTES:
            return {StreamBoundaryKind::BYTE_LENGTH_PREFIX};
        case StreamCharacterLengthUnit::CODE_UNITS:
            return {StreamBoundaryKind::CODE_UNIT_COUNT};
        case StreamCharacterLengthUnit::SCALAR_VALUES:
            return {StreamBoundaryKind::SCALAR_VALUE_COUNT};
        }
        return {};
    }
    void write(std::ostream& out, std::string_view value, const CContext& c,
               const CStreamStringServices&) const override {
        if (value.size() > c.limits().m_maxString)
            throw CError("Unicode string limit exceeded");
        std::istringstream source{std::string(value)};
        std::stringbuf buffer;
        auto budget = c.limits().m_maxGraphBytes;
        detail::CLimitedOutput bounded(&buffer, budget);
        std::ostream payload(&bounded);
        auto remaining = value.size();
        std::size_t scalars = 0;
        while (remaining) {
            const auto scalar =
                read_unicode_scalar(source, StreamCharacterEncoding::UTF8, remaining);
            write_unicode_scalar(payload, m_encoding, scalar);
            ++scalars;
        }
        const auto bytes = buffer.view().size();
        const auto count = m_unit == StreamCharacterLengthUnit::BYTES        ? bytes
                           : m_unit == StreamCharacterLengthUnit::CODE_UNITS ? bytes / m_unitBytes
                                                                             : scalars;
        m_pLength->write(out, count);
        detail::literal(out, buffer.view());
    }
    std::string read(std::istream& in, const CContext& c,
                     const CStreamStringServices&) const override {
        const auto count = m_pLength->read(in);
        auto remaining = c.limits().m_maxGraphBytes;
        const bool scalar_count = m_unit == StreamCharacterLengthUnit::SCALAR_VALUES;
        if (scalar_count) {
            if (count > c.limits().m_maxString || count > remaining / m_unitBytes)
                throw CError("Unicode scalar count exceeds limits");
        } else if (m_unit == StreamCharacterLengthUnit::CODE_UNITS) {
            if (count > remaining / m_unitBytes)
                throw CError("Unicode code unit count exceeds byte budget");
            remaining = count * m_unitBytes;
        } else {
            if (count > remaining || count % m_unitBytes)
                throw CError("invalid Unicode byte extent");
            remaining = count;
        }
        std::stringbuf buffer;
        auto budget = c.limits().m_maxString;
        detail::CLimitedOutput bounded(&buffer, budget);
        std::ostream result(&bounded);
        std::size_t scalars = 0;
        while (scalar_count ? scalars < count : remaining != 0) {
            const auto scalar = read_unicode_scalar(in, m_encoding, remaining);
            write_unicode_scalar(result, StreamCharacterEncoding::UTF8, scalar);
            ++scalars;
        }
        return buffer.str();
    }
};
} // namespace stream_detail
/// A strict UTF-8 semantic string, transcoded to the selected wire encoding and
/// prefixed with the selected length unit. The semantic byte limit is m_maxString;
/// the encoded payload byte budget is m_maxGraphBytes (prefix separately framed).
/// No normalization or BOM handling. Legacy byte-preserving codecs are unchanged.
inline std::shared_ptr<const CStreamStringCodec>
unicode_length_string(std::shared_ptr<const CStreamIndexCodec> length_ptr,
                      StreamCharacterEncoding encoding, StreamCharacterLengthUnit unit) {
    return std::make_shared<stream_detail::CUnicodeLengthString>(std::move(length_ptr), encoding,
                                                                 unit);
}
} // namespace lo6rs::serialization
