/** @file
 * @brief Bulk byte-buffer representations for ordered structural values.
 */
#pragma once
#include <lo6rs/byte_buffer.hpp>
#include <lo6rs/stream/record_values.hpp>

namespace lo6rs::serialization {
namespace stream_detail {
inline void require_blob_extent(std::size_t size, std::size_t remaining, const CContext& c) {
    if (size > c.limits().m_maxBlobBytes || size > remaining ||
        size > static_cast<std::size_t>(std::numeric_limits<std::streamsize>::max()))
        throw CLegacyException("record blob exceeds byte budget");
}
} // namespace stream_detail

/// Unprefixed bulk bytes with an externally determined extent. Unlike strings,
/// byte buffers use the blob limit and preserve every byte without text decoding.
inline CStreamRecordValue<CByteBuffer> record_blob(std::size_t size) {
    return {[size](auto& in, CByteBuffer& value, const CContext& c) {
                stream_detail::require_blob_extent(size, in.remaining(), c);
                value.m_bytes.resize(size);
                if (size && !in.m_stream.read(reinterpret_cast<char*>(value.m_bytes.data()),
                                              static_cast<std::streamsize>(size)))
                    throw CLegacyException("truncated record blob");
            },
            [size](auto& out, const CByteBuffer& value, const CContext& c) {
                stream_detail::require_blob_extent(size, out.remaining(), c);
                if (value.m_bytes.size() != size)
                    throw CLegacyException("record blob extent mismatch");
                if (size)
                    out.m_stream.write(reinterpret_cast<const char*>(value.m_bytes.data()),
                                       static_cast<std::streamsize>(size));
            }};
}
/// Bulk bytes preceded by an independently selected count codec.
inline CStreamRecordValue<CByteBuffer>
record_blob(std::shared_ptr<const CStreamIndexCodec> count_ptr) {
    stream_detail::require_record_codec(count_ptr);
    return {[count_ptr](auto& in, CByteBuffer& value, const CContext& c) {
                const auto size = count_ptr->read(in.m_stream);
                record_blob(size).read(in, value, c);
            },
            [count_ptr](auto& out, const CByteBuffer& value, const CContext& c) {
                const auto size = value.m_bytes.size();
                stream_detail::require_blob_extent(size, out.remaining(), c);
                count_ptr->write(out.m_stream, size);
                record_blob(size).write(out, value, c);
            }};
}
} // namespace lo6rs::serialization
