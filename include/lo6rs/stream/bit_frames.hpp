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
    struct CUnchecked {};
    CBitLengthFrame(CUnchecked, std::shared_ptr<const CStreamIndexCodec> length_ptr,
                    StreamBitOrder order, StreamPaddingBit padding)
        : m_pLength(std::move(length_ptr)), m_order(order), m_padding(padding) {}

    static CResult<std::size_t> byteCount(std::size_t bits, const CContext& c,
                                          CCallStackDebugContext& ctx) {
        const auto count = bits / 8 + (bits % 8 != 0 ? 1u : 0u);
        if (count > c.limits().m_maxGraphBytes)
            LO6RS_FAIL(ctx, CError("bit frame payload byte limit exceeded"));
        return count;
    }
    CResult<std::size_t> readLength(std::istream& in, CCallStackDebugContext& ctx) const {
        const auto bits = m_pLength->readImpl(in, ctx);
        if (bits.encounteredError())
            return bits;
        if (!in)
            LO6RS_FAIL(ctx, CError("invalid bit frame length"));
        return bits;
    }
    FieldStatus checkPadding(char final_byte, std::size_t bits, CCallStackDebugContext& ctx) const {
        if (bits % 8 != 0) {
            const auto byte = static_cast<std::byte>(static_cast<unsigned char>(final_byte));
            CBitReader reader(std::span(&byte, 1), bits % 8, m_order);
            if (reader.skipBits(bits % 8) != StreamBitError::NONE ||
                reader.verifyFinalPadding(m_padding) != StreamBitError::NONE)
                LO6RS_FAIL(ctx, CError("invalid bit frame final padding"));
        }
        return std::monostate{};
    }
    CResult<std::string> prefixImpl(std::ostream& out, std::size_t bits,
                                    CCallStackDebugContext& ctx) const {
        if (!out || !detail::output_configuration_supported(out))
            LO6RS_FAIL(ctx, detail::output_error(out));
        std::ostringstream prefix;
        const auto status = m_pLength->writeImpl(prefix, bits, ctx);
        if (status.encounteredError())
            return CResult<std::string>::propagateFailure(status);
        if (!prefix)
            LO6RS_FAIL(ctx, CError("invalid bit frame output"));
        return std::move(prefix).str();
    }

public:
    /// The prefix must be an independently delimited byte-stream index codec.
    static CResult<CBitLengthFrame> createImpl(std::shared_ptr<const CStreamIndexCodec> length_ptr,
                                               StreamBitOrder order, StreamPaddingBit padding,
                                               CCallStackDebugContext& ctx) {
        if (!length_ptr)
            LO6RS_FAIL(ctx, CError("missing bit frame length codec"));
        const auto boundary =
            stream_detail::require_index_boundary_impl(length_ptr->boundaryContract(), ctx);
        if (boundary.encounteredError())
            return CResult<CBitLengthFrame>::propagateFailure(boundary);
        const auto representation = stream_detail::require_representation_impl(
            length_ptr->representation(), StreamDocumentKind::BINARY, ctx);
        if (representation.encounteredError())
            return CResult<CBitLengthFrame>::propagateFailure(representation);
        if (order != StreamBitOrder::MOST_SIGNIFICANT_FIRST &&
            order != StreamBitOrder::LEAST_SIGNIFICANT_FIRST)
            LO6RS_FAIL(ctx, CError("invalid bit frame packing order"));
        if (padding != StreamPaddingBit::ZERO && padding != StreamPaddingBit::ONE)
            LO6RS_FAIL(ctx, CError("invalid bit frame padding"));
        return CBitLengthFrame(CUnchecked{}, std::move(length_ptr), order, padding);
    }
    [[nodiscard]] static CResult<CBitLengthFrame>
    tryCreate(std::shared_ptr<const CStreamIndexCodec> length_ptr, StreamBitOrder order,
              StreamPaddingBit padding) {
        CCallStackDebugContext ctx;
        return createImpl(std::move(length_ptr), order, padding, ctx);
    }
    StreamRepresentation representation() const noexcept {
        return StreamRepresentation::BINARY_ONLY;
    }
    CStreamBoundary boundaryContract() const noexcept {
        return {StreamBoundaryKind::BIT_LENGTH_PREFIX};
    }
    /** Stage the prefix and exactly bits meaningful payload bits before output.
     * The continuation checks cursor results and never finalizes or retains
     * the cursor. Validation and callback failure emit nothing; transport
     * failure after publication begins may be partial.
     */
    FieldStatus writeImpl(std::ostream& out, const CContext& c, std::size_t bits,
                          const std::function<FieldStatus(CBitWriter&)>& value,
                          CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"write bounded bit frame"});
        const auto count = byteCount(bits, c, ctx);
        if (count.encounteredError())
            return FieldStatus::propagateFailure(count);
        if (count.value() > std::string{}.max_size())
            LO6RS_FAIL(ctx, CError("bit frame storage limit exceeded"));
        const auto prefix = prefixImpl(out, bits, ctx);
        if (prefix.encounteredError())
            return FieldStatus::propagateFailure(prefix);
        std::string bytes(count.value(), '\0');
        CBitWriter writer(std::as_writable_bytes(std::span(bytes)), bits, m_order);
        const auto status = value(writer);
        if (status.encounteredError())
            return status;
        if (writer.position() != bits || writer.finish(m_padding) != StreamBitError::NONE)
            LO6RS_FAIL(ctx, CError("bit frame payload extent mismatch"));
        const auto written = detail::write_bytes_impl(out, prefix.value(), ctx);
        if (written.encounteredError())
            return written;
        for (std::size_t offset = 0; offset < bytes.size();) {
            const auto chunk = std::min(bytes.size() - offset, std::size_t{4096});
            const auto part =
                detail::write_bytes_impl(out, std::string_view(bytes).substr(offset, chunk), ctx);
            if (part.encounteredError())
                return part;
            offset += chunk;
        }
        return std::monostate{};
    }
    /** Validate the complete physical payload before invoking the reader.
     * The outer stream is not rewound; semantic effects require their own transaction.
     */
    FieldStatus readImpl(std::istream& in, const CContext& c,
                         const std::function<FieldStatus(CBitReader&)>& value,
                         CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"read bounded bit frame"});
        const auto bits = readLength(in, ctx);
        if (bits.encounteredError())
            return FieldStatus::propagateFailure(bits);
        const auto count = byteCount(bits.value(), c, ctx);
        if (count.encounteredError())
            return FieldStatus::propagateFailure(count);
        const auto bytes = detail::read_sized_string_impl(
            in, count.value(), c.limits().m_maxGraphBytes, std::string{}, ctx);
        if (bytes.encounteredError())
            return FieldStatus::propagateFailure(bytes);
        if (!bytes.value().empty()) {
            const auto padding = checkPadding(bytes.value().back(), bits.value(), ctx);
            if (padding.encounteredError())
                return padding;
        }
        CBitReader reader(std::as_bytes(std::span(bytes.value())), bits.value(), m_order);
        const auto status = value(reader);
        if (status.encounteredError())
            return status;
        if (reader.remaining() != 0)
            LO6RS_FAIL(ctx, CError("unconsumed bit frame payload"));
        return std::monostate{};
    }
    /** Publish a known-length frame without allocating a payload-sized buffer.
     * The prefix and completed octets may already be emitted on failure.
     */
    FieldStatus writeStreamingImpl(std::ostream& out, const CContext& c, std::size_t bits,
                                   const std::function<FieldStatus(CStreamBitWriter&)>& value,
                                   CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"write streaming bit frame"});
        const auto count = byteCount(bits, c, ctx);
        if (count.encounteredError())
            return FieldStatus::propagateFailure(count);
        const auto prefix = prefixImpl(out, bits, ctx);
        if (prefix.encounteredError())
            return FieldStatus::propagateFailure(prefix);
        const auto written = detail::write_bytes_impl(out, prefix.value(), ctx);
        if (written.encounteredError())
            return written;
        CStreamBitWriter writer(out, bits, m_order);
        const auto status = value(writer);
        if (status.encounteredError())
            return status;
        if (writer.position() != bits || writer.finish(m_padding) != StreamBitError::NONE)
            LO6RS_FAIL(ctx, CError("bit frame payload extent mismatch"));
        return std::monostate{};
    }
    /** Decode directly from a bounded stream and validate padding afterward.
     * Failed reads are not rewound/drained. Stage callback effects until success.
     */
    FieldStatus readStreamingImpl(std::istream& in, const CContext& c,
                                  const std::function<FieldStatus(CStreamBitReader&)>& value,
                                  CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"read streaming bit frame"});
        const auto bits = readLength(in, ctx);
        if (bits.encounteredError())
            return FieldStatus::propagateFailure(bits);
        const auto count = byteCount(bits.value(), c, ctx);
        if (count.encounteredError())
            return FieldStatus::propagateFailure(count);
        CStreamBitReader reader(in, bits.value(), m_order);
        const auto status = value(reader);
        if (status.encounteredError())
            return status;
        if (reader.verifyFinalPadding(m_padding) != StreamBitError::NONE)
            LO6RS_FAIL(ctx, CError("invalid or unconsumed streaming bit frame payload"));
        return std::monostate{};
    }
    /// Skip with bounded scratch space, checking length, truncation and padding.
    FieldStatus skipImpl(std::istream& in, const CContext& c, CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"skip bounded bit frame"});
        const auto bits = readLength(in, ctx);
        if (bits.encounteredError())
            return FieldStatus::propagateFailure(bits);
        const auto count = byteCount(bits.value(), c, ctx);
        if (count.encounteredError())
            return FieldStatus::propagateFailure(count);
        if (bits.value() % 8 == 0)
            return stream_detail::skip_payload_impl(in, count.value(), ctx);
        const auto skipped = stream_detail::skip_payload_impl(in, count.value() - 1, ctx);
        if (skipped.encounteredError())
            return skipped;
        const auto final_byte = detail::read_byte_impl(in, ctx);
        if (final_byte.encounteredError())
            return FieldStatus::propagateFailure(final_byte);
        return checkPadding(final_byte.value(), bits.value(), ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CBitLengthFrame(std::shared_ptr<const CStreamIndexCodec> length_ptr, StreamBitOrder order,
                    StreamPaddingBit padding)
        : CBitLengthFrame(
              detail::legacy_result_value(tryCreate(std::move(length_ptr), order, padding))) {}
    // Transitional adapters for existing void-continuation callers.
    /// @exceptionsonly
    void write(std::ostream& out, const CContext& c, std::size_t bits,
               const std::function<void(CBitWriter&)>& value) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(writeImpl(
            out, c, bits,
            [&](CBitWriter& writer) -> FieldStatus {
                value(writer);
                return std::monostate{};
            },
            ctx));
    }
    /// @exceptionsonly
    void read(std::istream& in, const CContext& c,
              const std::function<void(CBitReader&)>& value) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(readImpl(
            in, c,
            [&](CBitReader& reader) -> FieldStatus {
                value(reader);
                return std::monostate{};
            },
            ctx));
    }
    /// @exceptionsonly
    void writeStreaming(std::ostream& out, const CContext& c, std::size_t bits,
                        const std::function<void(CStreamBitWriter&)>& value) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(writeStreamingImpl(
            out, c, bits,
            [&](CStreamBitWriter& writer) -> FieldStatus {
                value(writer);
                return std::monostate{};
            },
            ctx));
    }
    /// @exceptionsonly
    void readStreaming(std::istream& in, const CContext& c,
                       const std::function<void(CStreamBitReader&)>& value) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(readStreamingImpl(
            in, c,
            [&](CStreamBitReader& reader) -> FieldStatus {
                value(reader);
                return std::monostate{};
            },
            ctx));
    }
    /// @exceptionsonly
    void skip(std::istream& in, const CContext& c) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(skipImpl(in, c, ctx));
    }
#endif
};
} // namespace lo6rs::serialization
