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

public:
    CBitUnsignedCodec(unsigned width, StreamValueBitOrder order) : m_width(width), m_order(order) {
        if (!width || width > 64)
            throw CLegacyException("invalid fixed bit integer width");
        if (order != StreamValueBitOrder::MOST_SIGNIFICANT_FIRST &&
            order != StreamValueBitOrder::LEAST_SIGNIFICANT_FIRST)
            throw CLegacyException("invalid fixed bit integer order");
    }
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

/** Run an existing byte writer within an explicitly known aligned byte extent.
 * Stage exactly byte_count bytes before publishing them to the cursor. No
 * implicit alignment, rounding, padding or length prefix is added. Reject
 * invalid cursor state before calling the continuation. On failure, cursor
 * and bytes are unchanged. The synchronous continuation must not reenter the
 * cursor, mutate its backing storage, retain the stream or suppress I/O errors.
 */
inline void write_aligned_payload(CBitWriter& writer, std::size_t byte_count,
                                  const std::function<void(std::ostream&)>& write) {
    if (writer.byteWriteStatus(byte_count) != StreamBitError::NONE)
        throw CLegacyException("invalid aligned byte write extent");
    CContext limit;
    limit.limits().m_maxGraphBytes = byte_count;
    const auto bytes = stream_detail::stage_payload(limit, write);
    if (bytes.size() != byte_count)
        throw CLegacyException("aligned byte write extent mismatch");
    if (writer.writeBytes(std::as_bytes(std::span(bytes))) != StreamBitError::NONE)
        throw CLegacyException("aligned byte write failed");
}

/** Run an existing byte reader within an explicitly known aligned byte extent.
 * Stage the bounded bytes without consuming them; advance the cursor only if
 * the continuation succeeds and consumes the complete extent. The continuation
 * must not reenter the cursor, mutate backing storage, retain the stream or
 * suppress I/O errors. It must stage its own semantic effects if rollback of
 * those effects is required. No padding or length prefix is consumed here.
 */
inline void read_aligned_payload(CBitReader& reader, std::size_t byte_count,
                                 const std::function<void(std::istream&)>& read) {
    std::span<const std::byte> bytes;
    if (reader.peekBytes(byte_count, bytes) != StreamBitError::NONE)
        throw CLegacyException("invalid aligned byte read extent");
    std::string staged;
    if (!bytes.empty())
        staged.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    std::istringstream input(std::move(staged));
    stream_detail::read_payload(input, byte_count, read);
    if (reader.skipBits(byte_count * 8) != StreamBitError::NONE)
        throw CLegacyException("aligned byte read failed");
}
/** Stage an aligned byte codec's bounded field before publishing to a stream.
 * Validation or callback failure emits nothing; a transport failure may be
 * partial and requires abandoning the enclosing operation.
 */
inline void write_aligned_payload(CStreamBitWriter& writer, std::size_t byte_count,
                                  const std::function<void(std::ostream&)>& write) {
    if (writer.byteWriteStatus(byte_count) != StreamBitError::NONE)
        throw CLegacyException("invalid aligned byte write extent");
    CContext limit;
    limit.limits().m_maxGraphBytes = byte_count;
    const auto bytes = stream_detail::stage_payload(limit, write);
    if (bytes.size() != byte_count)
        throw CLegacyException("aligned byte write extent mismatch");
    if (writer.writeBytes(std::as_bytes(std::span(bytes))) != StreamBitError::NONE)
        throw CLegacyException("aligned byte write failed");
}

/** Consume a bounded aligned byte field before invoking an existing byte codec.
 * Unlike the memory cursor bridge, failed callbacks cannot rewind the stream.
 * The caller must abandon or roll back the enclosing semantic operation.
 */
inline void read_aligned_payload(CStreamBitReader& reader, std::size_t byte_count,
                                 const std::function<void(std::istream&)>& read) {
    if (reader.byteReadStatus(byte_count) != StreamBitError::NONE)
        throw CLegacyException("invalid aligned byte read extent");
    std::string staged(byte_count, '\0');
    if (reader.readBytes(std::as_writable_bytes(std::span(staged))) != StreamBitError::NONE)
        throw CLegacyException("aligned byte read failed");
    std::istringstream input(std::move(staged));
    stream_detail::read_payload(input, byte_count, read);
}
} // namespace lo6rs::serialization
