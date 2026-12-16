/** @file
 * @brief Fixed-width bit codecs and bounded bridges to existing byte codecs.
 */
#pragma once
#include <lo6rs/stream/bit_stream.hpp>
#include <lo6rs/stream/fields.hpp>
#include <functional>
#include <sstream>
#include <string>

namespace lo6rs::serialization {
/** Immutable unsigned integer encoding with an independent fixed-bit extent.
 * The value significance order belongs to the codec; physical packing order
 * belongs to the shared cursor. This is not a std::istream index codec.
 */
class CBitUnsignedCodec final {
    unsigned m_width;
    StreamValueBitOrder m_order;

    struct CUnchecked {};
    CBitUnsignedCodec(CUnchecked, unsigned width, StreamValueBitOrder order) noexcept
        : m_width(width), m_order(order) {}

public:
    static CResult<CBitUnsignedCodec> createImpl(unsigned width, StreamValueBitOrder order,
                                                 CCallStackDebugContext& ctx) {
        if (!width || width > 64)
            LO6RS_FAIL(ctx, CError("invalid fixed bit integer width"));
        if (order != StreamValueBitOrder::MOST_SIGNIFICANT_FIRST &&
            order != StreamValueBitOrder::LEAST_SIGNIFICANT_FIRST)
            LO6RS_FAIL(ctx, CError("invalid fixed bit integer order"));
        return CBitUnsignedCodec(CUnchecked{}, width, order);
    }
    [[nodiscard]] static CResult<CBitUnsignedCodec> tryCreate(unsigned width,
                                                              StreamValueBitOrder order) {
        CCallStackDebugContext ctx;
        return createImpl(width, order, ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CBitUnsignedCodec(unsigned width, StreamValueBitOrder order)
        : CBitUnsignedCodec(detail::legacy_result_value(tryCreate(width, order))) {}
#endif
    StreamRepresentation representation() const noexcept {
        return StreamRepresentation::BINARY_ONLY;
    }
    CStreamBoundary boundaryContract() const noexcept {
        return {StreamBoundaryKind::FIXED_BITS, {}, m_width};
    }
    StreamBitError write(CBitWriter& writer, std::uint64_t value) const noexcept {
        return writer.writeBits(value, m_width, m_order);
    }
    StreamBitError read(CBitReader& reader, std::uint64_t& value) const noexcept {
        return reader.readBits(value, m_width, m_order);
    }
    /// Skip exactly the known extent without decoding its value.
    StreamBitError skip(CBitReader& reader) const noexcept {
        return reader.skipBits(m_width);
    }
    /// Same physical encoding on a nonseekable bounded stream.
    StreamBitError write(CStreamBitWriter& writer, std::uint64_t value) const {
        return writer.writeBits(value, m_width, m_order);
    }
    StreamBitError read(CStreamBitReader& reader, std::uint64_t& value) const {
        return reader.readBits(value, m_width, m_order);
    }
    StreamBitError skip(CStreamBitReader& reader) const {
        return reader.skipBits(m_width);
    }
};

/** Stage exactly byte_count bytes before publishing to an aligned cursor.
 * No implicit alignment, padding or prefix. On callback or validation failure,
 * cursor and bytes are unchanged. Transport failure on a stream may be partial.
 */
template <class Writer>
    requires(std::same_as<Writer, CBitWriter> || std::same_as<Writer, CStreamBitWriter>)
FieldStatus write_aligned_payload_impl(Writer& writer, std::size_t byte_count,
                                       const FieldWriter& write, CCallStackDebugContext& ctx) {
    CCallStackDebugContext::CFrame frame(ctx, {"aligned bit payload write"});
    if (writer.byteWriteStatus(byte_count) != StreamBitError::NONE)
        LO6RS_FAIL(ctx, CError("invalid aligned byte write extent"));
    CContext limit;
    limit.limits().m_maxGraphBytes = byte_count;
    const auto bytes = stream_detail::stage_payload_impl(limit, write, ctx);
    if (bytes.encounteredError())
        return FieldStatus::propagateFailure(bytes);
    if (bytes.value().size() != byte_count)
        LO6RS_FAIL(ctx, CError("aligned byte write extent mismatch"));
    if (writer.writeBytes(std::as_bytes(std::span(bytes.value()))) != StreamBitError::NONE)
        LO6RS_FAIL(ctx, CError("aligned byte write failed"));
    return std::monostate{};
}

/** Memory cursor: peek without consuming, then advance only after the decoder
 * succeeds and consumes the complete extent. Semantic effects are the caller's
 * transaction. The continuation must not reenter or retain the cursor/stream.
 */
inline FieldStatus read_aligned_payload_impl(CBitReader& reader, std::size_t byte_count,
                                             const FieldReader& read, CCallStackDebugContext& ctx) {
    CCallStackDebugContext::CFrame frame(ctx, {"aligned bit payload read"});
    std::span<const std::byte> bytes;
    if (reader.peekBytes(byte_count, bytes) != StreamBitError::NONE)
        LO6RS_FAIL(ctx, CError("invalid aligned byte read extent"));
    std::string staged;
    if (!bytes.empty())
        staged.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    std::istringstream input(std::move(staged));
    const auto result = stream_detail::read_payload_impl(input, byte_count, read, ctx);
    if (result.encounteredError())
        return result;
    if (reader.skipBits(byte_count * 8) != StreamBitError::NONE)
        LO6RS_FAIL(ctx, CError("aligned byte read failed"));
    return std::monostate{};
}
/** Sequential cursor: consume the bounded extent before invoking the decoder.
 * Callback failure cannot rewind the stream. Abandon the enclosing operation.
 */
inline FieldStatus read_aligned_payload_impl(CStreamBitReader& reader, std::size_t byte_count,
                                             const FieldReader& read, CCallStackDebugContext& ctx) {
    CCallStackDebugContext::CFrame frame(ctx, {"aligned streaming payload read"});
    if (reader.byteReadStatus(byte_count) != StreamBitError::NONE ||
        byte_count > std::string{}.max_size())
        LO6RS_FAIL(ctx, CError("invalid aligned byte read extent"));
    std::string staged(byte_count, '\0');
    if (reader.readBytes(std::as_writable_bytes(std::span(staged))) != StreamBitError::NONE)
        LO6RS_FAIL(ctx, CError("aligned byte read failed"));
    std::istringstream input(std::move(staged));
    return stream_detail::read_payload_impl(input, byte_count, read, ctx);
}
#if LO6RS_HAS_EXCEPTIONS
// Temporary adapters for callbacks that still return void. Both cursor kinds
// use the same staged implementation as their result-native counterparts.
/// @exceptionsonly
template <class Writer>
    requires(std::same_as<Writer, CBitWriter> || std::same_as<Writer, CStreamBitWriter>)
void write_aligned_payload(Writer& writer, std::size_t byte_count,
                           const std::function<void(std::ostream&)>& write) {
    CCallStackDebugContext ctx;
    (void)detail::legacy_result_value(write_aligned_payload_impl(
        writer, byte_count,
        [&](std::ostream& out) -> FieldStatus {
            write(out);
            return std::monostate{};
        },
        ctx));
}
/// @exceptionsonly
template <class Reader>
    requires(std::same_as<Reader, CBitReader> || std::same_as<Reader, CStreamBitReader>)
void read_aligned_payload(Reader& reader, std::size_t byte_count,
                          const std::function<void(std::istream&)>& read) {
    CCallStackDebugContext ctx;
    (void)detail::legacy_result_value(read_aligned_payload_impl(
        reader, byte_count,
        [&](std::istream& in) -> FieldStatus {
            read(in);
            return std::monostate{};
        },
        ctx));
}
#endif
} // namespace lo6rs::serialization
