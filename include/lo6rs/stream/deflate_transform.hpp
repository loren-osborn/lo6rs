/** @file
 * @brief Optional zlib-backed reversible DEFLATE byte transformation.
 * Consumers including this header must link their chosen zlib implementation.
 */
#pragma once
#include <lo6rs/stream/byte_transforms.hpp>
#include <zlib.h>

namespace lo6rs::serialization {
/// Distinct wire encodings; no automatic wrapper detection or fallback.
enum class DeflateWrapper { RAW, ZLIB, GZIP };

namespace stream_detail {
class CDeflateTransform final : public CByteTransform {
    int m_windowBits, m_level;
    std::optional<std::size_t> m_expectedDecodedBytes;

    static int window_bits(DeflateWrapper wrapper) {
        switch (wrapper) {
        case DeflateWrapper::RAW:
            return -MAX_WBITS;
        case DeflateWrapper::ZLIB:
            return MAX_WBITS;
        case DeflateWrapper::GZIP:
            return MAX_WBITS + 16;
        }
        throw CLegacyException("invalid DEFLATE wrapper");
    }
    struct CEnd {
        z_stream& m_stream;
        bool m_encoding;
        ~CEnd() {
            if (m_encoding)
                (void)deflateEnd(&m_stream);
            else
                (void)inflateEnd(&m_stream);
        }
    };
    std::size_t apply(std::string_view bytes, std::ostream& out, bool forward) const {
        if (forward && m_expectedDecodedBytes && bytes.size() != *m_expectedDecodedBytes)
            throw CLegacyException("DEFLATE decoded extent mismatch");
        z_stream stream{};
        const auto initialized = forward ? deflateInit2(&stream, m_level, Z_DEFLATED, m_windowBits,
                                                        8, Z_DEFAULT_STRATEGY)
                                         : inflateInit2(&stream, m_windowBits);
        if (initialized != Z_OK)
            throw CLegacyException("DEFLATE initialization failed");
        const CEnd cleanup{stream, forward};
        std::size_t assigned = 0, produced = 0;
        std::array<Bytef, 4096> buffer{};
        for (;;) {
            if (!stream.avail_in && assigned < bytes.size()) {
                const auto take =
                    std::min(bytes.size() - assigned,
                             static_cast<std::size_t>(std::numeric_limits<uInt>::max()));
                // zlib's historical non-const next_in ABI does not modify input.
                stream.next_in =
                    reinterpret_cast<Bytef*>(const_cast<char*>(bytes.data() + assigned));
                stream.avail_in = static_cast<uInt>(take);
                assigned += take;
            }
            const auto before = stream.avail_in;
            stream.next_out = buffer.data();
            stream.avail_out = static_cast<uInt>(buffer.size());
            const auto status =
                forward ? deflate(&stream, assigned == bytes.size() ? Z_FINISH : Z_NO_FLUSH)
                        : inflate(&stream, Z_NO_FLUSH);
            const auto count = buffer.size() - stream.avail_out;
            if (status != Z_OK && status != Z_STREAM_END)
                throw CLegacyException("invalid or incomplete DEFLATE stream");
            if (count > std::numeric_limits<std::size_t>::max() - produced ||
                (!forward && m_expectedDecodedBytes && count > *m_expectedDecodedBytes - produced))
                throw CLegacyException("DEFLATE decoded extent exceeded");
            produced += count;
            out.write(reinterpret_cast<const char*>(buffer.data()),
                      static_cast<std::streamsize>(count));
            if (!out)
                throw CLegacyException("DEFLATE output budget exceeded");
            if (status == Z_STREAM_END) {
                if (assigned != bytes.size() || stream.avail_in)
                    throw CLegacyException("trailing bytes after DEFLATE stream");
                if (!forward && m_expectedDecodedBytes && produced != *m_expectedDecodedBytes)
                    throw CLegacyException("DEFLATE decoded extent mismatch");
                return bytes.size();
            }
            if (before == stream.avail_in && !count)
                throw CLegacyException("DEFLATE made no progress");
        }
    }

public:
    CDeflateTransform(DeflateWrapper wrapper, int level,
                      std::optional<std::size_t> expected_decoded_bytes)
        : m_windowBits(window_bits(wrapper)), m_level(level),
          m_expectedDecodedBytes(expected_decoded_bytes) {
        if (level < Z_DEFAULT_COMPRESSION || level > Z_BEST_COMPRESSION)
            throw CLegacyException("invalid DEFLATE compression level");
    }
    std::size_t encode(std::string_view bytes, std::ostream& out) const override {
        return apply(bytes, out, true);
    }
    std::size_t decode(std::string_view bytes, std::ostream& out) const override {
        return apply(bytes, out, false);
    }
};
} // namespace stream_detail

/** Optional strict single-stream DEFLATE transform. Levels -1 (backend
 * default) or 0 through 9. Preset dictionaries and concatenated gzip members
 * are deliberately unsupported. Encoded bytes need not be reproducible
 * across backend releases. The caller supplies independent pipeline limits.
 */
inline std::shared_ptr<const CByteTransform>
deflate_transform(DeflateWrapper wrapper, int level = Z_DEFAULT_COMPRESSION,
                  std::optional<std::size_t> expected_decoded_bytes = std::nullopt) {
    return std::make_shared<stream_detail::CDeflateTransform>(wrapper, level,
                                                              expected_decoded_bytes);
}
} // namespace lo6rs::serialization
