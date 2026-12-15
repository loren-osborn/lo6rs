/** @file
 * @brief Independently framed, bounded bit payloads in byte streams.
 */
#pragma once
#include <lo6rs/stream/bit_components.hpp>
#include <algorithm>
#include <functional>
#include <memory>
#include <span>
#include <sstream>
#include <string>

namespace lo6rs::serialization {
/** A byte-stream envelope carrying a meaningful bit count and packed octets.
 * The index codec encodes the count, not the rounded byte length. Packing and
 * final padding are independently configured; internal alignment is part of
 * the meaningful extent. The payload limit is CContext::m_maxGraphBytes,
 * excluding the prefix. This frame is binary-only even with a textual count.
 * It can be nested in an ordinary byte frame or transformation such as Base64.
 * The configuration is fixed for the operation and no seeking is required.
 */
class CBitLengthFrame final {
    std::shared_ptr<const CStreamIndexCodec> m_pLength;
    StreamBitOrder m_order;
    StreamPaddingBit m_padding;

    static std::size_t byteCount(std::size_t bits, const CContext& c) {
        const auto count = bits / 8 + (bits % 8 != 0 ? 1u : 0u);
        if (count > c.limits().m_maxGraphBytes)
            throw CLegacyException("bit frame payload byte limit exceeded");
        return count;
    }
    std::size_t readLength(std::istream& in) const {
        const auto bits = m_pLength->read(in);
        if (!in)
            throw CLegacyException("invalid bit frame length");
        return bits;
    }
    void checkPadding(char final_byte, std::size_t bits) const {
        if (bits % 8 == 0)
            return;
        const auto byte = static_cast<std::byte>(static_cast<unsigned char>(final_byte));
        CBitReader reader(std::span(&byte, 1), bits % 8, m_order);
        if (reader.skipBits(bits % 8) != StreamBitError::NONE ||
            reader.verifyFinalPadding(m_padding) != StreamBitError::NONE)
            throw CLegacyException("invalid bit frame final padding");
    }

public:
    /// The prefix must be an independently delimited byte-stream index codec.
    CBitLengthFrame(std::shared_ptr<const CStreamIndexCodec> length_ptr, StreamBitOrder order,
                    StreamPaddingBit padding)
        : m_pLength(std::move(length_ptr)), m_order(order), m_padding(padding) {
        if (!m_pLength)
            throw CLegacyException("missing bit frame length codec");
        require_stream_index_boundary(m_pLength->boundaryContract());
        require_stream_representation(m_pLength->representation(), StreamDocumentKind::BINARY);
        if (order != StreamBitOrder::MOST_SIGNIFICANT_FIRST &&
            order != StreamBitOrder::LEAST_SIGNIFICANT_FIRST)
            throw CLegacyException("invalid bit frame packing order");
        if (padding != StreamPaddingBit::ZERO && padding != StreamPaddingBit::ONE)
            throw CLegacyException("invalid bit frame padding");
    }
    StreamRepresentation representation() const noexcept {
        return StreamRepresentation::BINARY_ONLY;
    }
    CStreamBoundary boundaryContract() const noexcept {
        return {StreamBoundaryKind::BIT_LENGTH_PREFIX};
    }
    /** Stage the prefix and exactly bits meaningful payload bits before output.
     * The continuation must check cursor operation results, not finalize the
     * cursor, and not retain it. On validation or continuation failure no bytes
     * are emitted; once publication starts, transport failure may be partial.
     */
    void write(std::ostream& out, const CContext& c, std::size_t bits,
               const std::function<void(CBitWriter&)>& value) const {
        const auto count = byteCount(bits, c);
        std::ostringstream prefix;
        m_pLength->write(prefix, bits);
        if (!prefix || !out)
            throw CLegacyException("invalid bit frame output");
        std::string bytes(count, '\0');
        CBitWriter writer(std::as_writable_bytes(std::span(bytes)), bits, m_order);
        value(writer);
        if (writer.position() != bits || writer.finish(m_padding) != StreamBitError::NONE)
            throw CLegacyException("bit frame payload extent mismatch");
        detail::literal(out, std::move(prefix).str());
        // Keep streamsize conversions bounded independently of size_t limits.
        for (std::size_t offset = 0; offset < count;) {
            const auto chunk = std::min(count - offset, std::size_t{4096});
            detail::literal(out, std::string_view(bytes).substr(offset, chunk));
            offset += chunk;
        }
    }
    /** Validate the complete physical payload before invoking the reader.
     * The continuation must consume all meaningful bits, check cursor results,
     * and not retain the cursor. The outer stream is not rewound on failure;
     * arbitrary semantic callback effects require their own transaction.
     */
    void read(std::istream& in, const CContext& c,
              const std::function<void(CBitReader&)>& value) const {
        const auto bits = readLength(in);
        const auto count = byteCount(bits, c);
        std::string bytes(count, '\0');
        for (std::size_t offset = 0; offset < count;) {
            const auto chunk = std::min(count - offset, std::size_t{4096});
            if (!in.read(bytes.data() + offset, static_cast<std::streamsize>(chunk)))
                throw CLegacyException("truncated bit frame payload");
            offset += chunk;
        }
        if (!bytes.empty())
            checkPadding(bytes.back(), bits);
        CBitReader reader(std::as_bytes(std::span(bytes)), bits, m_order);
        value(reader);
        if (reader.remaining() != 0)
            throw CLegacyException("unconsumed bit frame payload");
    }
    /** Publish a known-length bit frame without allocating a payload-sized buffer.
     * The prefix and completed octets may already be emitted on failure. The
     * continuation checks operation results, consumes exactly bits, and never
     * finalizes or retains the cursor. Use write() for staged publication.
     */
    void writeStreaming(std::ostream& out, const CContext& c, std::size_t bits,
                        const std::function<void(CStreamBitWriter&)>& value) const {
        (void)byteCount(bits, c);
        std::ostringstream prefix;
        m_pLength->write(prefix, bits);
        if (!prefix || !out)
            throw CLegacyException("invalid bit frame output");
        detail::literal(out, std::move(prefix).str());
        CStreamBitWriter writer(out, bits, m_order);
        value(writer);
        if (writer.position() != bits || writer.finish(m_padding) != StreamBitError::NONE)
            throw CLegacyException("bit frame payload extent mismatch");
    }
    /** Decode directly from the bounded stream, checking final padding after
     * the callback. Unlike read(), malformed payloads may invoke the callback;
     * its semantic effects must remain staged until this function succeeds.
     * Failed reads are not rewound or drained automatically.
     */
    void readStreaming(std::istream& in, const CContext& c,
                       const std::function<void(CStreamBitReader&)>& value) const {
        const auto bits = readLength(in);
        (void)byteCount(bits, c);
        CStreamBitReader reader(in, bits, m_order);
        value(reader);
        if (reader.verifyFinalPadding(m_padding) != StreamBitError::NONE)
            throw CLegacyException("invalid or unconsumed streaming bit frame payload");
    }
    /// Skip the frame, validating its length, truncation and final padding.
    /// No semantic decoder, seeking or payload-sized allocation is needed.
    void skip(std::istream& in, const CContext& c) const {
        const auto bits = readLength(in);
        const auto count = byteCount(bits, c);
        if (bits % 8 == 0) {
            stream_detail::skip_payload(in, count);
        } else {
            stream_detail::skip_payload(in, count - 1);
            checkPadding(detail::get(in), bits);
        }
    }
};
} // namespace lo6rs::serialization
