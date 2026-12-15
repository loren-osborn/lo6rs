/** @file
 * @brief Prepared mixed-bit direct-object transport over the existing value session.
 */
#pragma once
#include <lo6rs/stream/bit_frames.hpp>
#include <lo6rs/stream/numeric.hpp>
#include <lo6rs/stream/values.hpp>

namespace lo6rs::serialization {
/** Direct-object bit transport: consecutive Boolean values share the cursor.
 * Before an ordinary byte operation, align with the selected internal padding.
 * The frame's bit count includes internal but not final padding. The host must
 * select this representation before reading; it is not inferred from bytes.
 */
struct CStreamBitObjectConfiguration {
    CBitBooleanCodec m_booleans{1, StreamValueBitOrder::MOST_SIGNIFICANT_FIRST};
    StreamBitOrder m_order = StreamBitOrder::MOST_SIGNIFICANT_FIRST;
    StreamPaddingBit m_alignment = StreamPaddingBit::ZERO;
    StreamPaddingBit m_finalPadding = StreamPaddingBit::ZERO;
    std::shared_ptr<const CStreamIndexCodec> m_pLength = varuint_index();

    CBitLengthFrame frame() const {
        if (m_alignment != StreamPaddingBit::ZERO && m_alignment != StreamPaddingBit::ONE)
            throw CLegacyException("invalid mixed object alignment padding");
        return CBitLengthFrame(m_pLength, m_order, m_finalPadding);
    }
};
namespace stream_detail {
// No buffering, seeking or putback. Byte codecs continue to use std::ostream;
// bit codecs use the very same cursor, bypassing the byte alignment boundary.
class CMixedObjectOutput final : public std::streambuf {
    CStreamBitWriter& m_writer;
    StreamPaddingBit m_padding;

protected:
    int_type overflow(int_type ch) override {
        if (traits_type::eq_int_type(ch, traits_type::eof()))
            return traits_type::not_eof(ch);
        const auto byte = traits_type::to_char_type(ch);
        return xsputn(&byte, 1) == 1 ? ch : traits_type::eof();
    }
    std::streamsize xsputn(const char* ptr, std::streamsize count) override {
        if (count <= 0)
            return 0;
        if (m_writer.alignToByte(m_padding) != StreamBitError::NONE ||
            m_writer.writeBytes(std::as_bytes(std::span(ptr, static_cast<std::size_t>(count)))) !=
                StreamBitError::NONE)
            return 0;
        return count;
    }

public:
    CMixedObjectOutput(CStreamBitWriter& writer, StreamPaddingBit padding)
        : m_writer(writer), m_padding(padding) {}
};
class CMixedObjectInput final : public std::streambuf {
    CBitReader& m_reader;
    StreamPaddingBit m_padding;

    void align() {
        if (m_reader.alignToByte(m_padding) != StreamBitError::NONE)
            throw CLegacyException("invalid mixed object internal padding");
    }

protected:
    int_type underflow() override {
        align();
        std::span<const std::byte> bytes;
        if (m_reader.peekBytes(1, bytes) != StreamBitError::NONE)
            return traits_type::eof();
        return traits_type::to_int_type(
            static_cast<char>(std::to_integer<unsigned char>(bytes[0])));
    }
    int_type uflow() override {
        const auto ch = underflow();
        if (!traits_type::eq_int_type(ch, traits_type::eof()) &&
            m_reader.skipBits(8) != StreamBitError::NONE)
            throw CLegacyException("mixed object byte read failed");
        return ch;
    }
    std::streamsize xsgetn(char* ptr, std::streamsize count) override {
        if (count <= 0)
            return 0;
        align();
        const auto size = std::min(static_cast<std::size_t>(count), m_reader.remaining() / 8);
        if (m_reader.readBytes(std::as_writable_bytes(std::span(ptr, size))) !=
            StreamBitError::NONE)
            throw CLegacyException("mixed object byte read failed");
        return static_cast<std::streamsize>(size);
    }

public:
    CMixedObjectInput(CBitReader& reader, StreamPaddingBit padding)
        : m_reader(reader), m_padding(padding) {}
};
// Override only the Boolean dispatch; all ordinary value codecs still use
// CStreamValueSession. A child byte frame cannot borrow the parent's bit cursor.
class CMixedObjectValues final : public CStreamValueSession {
    const CBitBooleanCodec& m_booleans;
    const std::ios* m_pStream;
    CStreamBitWriter* m_pWriter = nullptr;
    CBitReader* m_pReader = nullptr;

public:
    CMixedObjectValues(const CCompiledStreamValues& values, const CBitBooleanCodec& booleans,
                       std::ostream& out, CStreamBitWriter& writer)
        : CStreamValueSession(values), m_booleans(booleans), m_pStream(&out), m_pWriter(&writer) {}
    CMixedObjectValues(const CCompiledStreamValues& values, const CBitBooleanCodec& booleans,
                       std::istream& in, CBitReader& reader)
        : CStreamValueSession(values), m_booleans(booleans), m_pStream(&in), m_pReader(&reader) {}
    CResult<bool> writeBooleanImpl(std::ostream& out, bool value,
                                   CCallStackDebugContext& context) const override {
        if (&out != m_pStream || !m_pWriter || !out ||
            m_booleans.write(*m_pWriter, value) != StreamBitError::NONE)
            LO6RS_FAIL(context, CError("mixed object bit Boolean write failed"));
        return true;
    }
    CResult<std::optional<bool>> readBooleanImpl(std::istream& in,
                                                   CCallStackDebugContext& context) const override {
        bool value = false;
        if (&in != m_pStream || !m_pReader || !in ||
            m_booleans.read(*m_pReader, value) != StreamBitError::NONE)
            LO6RS_FAIL(context, CError("mixed object bit Boolean read failed"));
        return std::optional<bool>(value);
    }
};
// Stage a single traversal, since the bit extent is only known after writing.
// The length prefix is independently encoded, outside the shared cursor.
inline std::string stage_mixed_object(const CStreamBitObjectConfiguration& config,
                                      const CContext& c,
                                      const std::function<void(CStreamBitWriter&)>& write) {
    std::ostringstream payload;
    const auto max_bits =
        std::min(c.limits().m_maxGraphBytes, std::numeric_limits<std::size_t>::max() / 8) * 8;
    CStreamBitWriter writer(payload, max_bits, config.m_order);
    write(writer);
    const auto bits = writer.position();
    if (writer.finish(config.m_finalPadding) != StreamBitError::NONE || !payload)
        throw CLegacyException("mixed object final padding failed");
    auto bytes = std::move(payload).str();
    return stage_payload(c, [&](std::ostream& out) {
        config.m_pLength->write(out, bits);
        for (std::size_t offset = 0; offset < bytes.size();) {
            const auto count = std::min(bytes.size() - offset, std::size_t{4096});
            detail::literal(out, std::string_view(bytes).substr(offset, count));
            offset += count;
        }
    });
}
} // namespace stream_detail
} // namespace lo6rs::serialization
