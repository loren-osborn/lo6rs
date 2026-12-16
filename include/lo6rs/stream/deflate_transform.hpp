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
class CDeflateTransform final : public CNativeByteTransform {
    int m_windowBits, m_level;
    std::optional<std::size_t> m_expectedDecodedBytes;

    static CResult<int> window_bits(DeflateWrapper wrapper, CCallStackDebugContext& ctx) {
        switch (wrapper) {
        case DeflateWrapper::RAW:
            return -MAX_WBITS;
        case DeflateWrapper::ZLIB:
            return MAX_WBITS;
        case DeflateWrapper::GZIP:
            return MAX_WBITS + 16;
        }
        LO6RS_FAIL(ctx, CError("invalid DEFLATE wrapper"));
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
    CResult<std::size_t> apply(std::string_view bytes, std::ostream& out, bool forward,
                               CCallStackDebugContext& ctx) const {
        if (forward && m_expectedDecodedBytes && bytes.size() != *m_expectedDecodedBytes)
            LO6RS_FAIL(ctx, CError("DEFLATE decoded extent mismatch"));
        z_stream stream{};
        const auto initialized = forward ? deflateInit2(&stream, m_level, Z_DEFLATED, m_windowBits,
                                                        8, Z_DEFAULT_STRATEGY)
                                         : inflateInit2(&stream, m_windowBits);
        if (initialized != Z_OK)
            LO6RS_FAIL(ctx, CError("DEFLATE initialization failed"));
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
                LO6RS_FAIL(ctx, CError("invalid or incomplete DEFLATE stream"));
            if (count > std::numeric_limits<std::size_t>::max() - produced ||
                (!forward && m_expectedDecodedBytes && count > *m_expectedDecodedBytes - produced))
                LO6RS_FAIL(ctx, CError("DEFLATE decoded extent exceeded"));
            produced += count;
            const auto written = detail::write_bytes_impl(
                out, std::string_view(reinterpret_cast<const char*>(buffer.data()), count), ctx);
            if (written.encounteredError())
                return CResult<std::size_t>::propagateFailure(written);
            if (status == Z_STREAM_END) {
                if (assigned != bytes.size() || stream.avail_in)
                    LO6RS_FAIL(ctx, CError("trailing bytes after DEFLATE stream"));
                if (!forward && m_expectedDecodedBytes && produced != *m_expectedDecodedBytes)
                    LO6RS_FAIL(ctx, CError("DEFLATE decoded extent mismatch"));
                return bytes.size();
            }
            if (before == stream.avail_in && !count)
                LO6RS_FAIL(ctx, CError("DEFLATE made no progress"));
        }
    }

    CDeflateTransform(int window, int level, std::optional<std::size_t> expected_decoded_bytes)
        : m_windowBits(window), m_level(level), m_expectedDecodedBytes(expected_decoded_bytes) {}

public:
    static CResult<std::shared_ptr<const CByteTransform>>
    createImpl(DeflateWrapper wrapper, int level, std::optional<std::size_t> expected_decoded_bytes,
               CCallStackDebugContext& ctx) {
        const auto window = window_bits(wrapper, ctx);
        if (window.encounteredError())
            return CResult<std::shared_ptr<const CByteTransform>>::propagateFailure(window);
        if (level < Z_DEFAULT_COMPRESSION || level > Z_BEST_COMPRESSION)
            LO6RS_FAIL(ctx, CError("invalid DEFLATE compression level"));
        return std::shared_ptr<const CByteTransform>(
            new CDeflateTransform(window.value(), level, expected_decoded_bytes));
    }
    CResult<std::size_t> encodeImpl(std::string_view bytes, std::ostream& out,
                                    CCallStackDebugContext& ctx) const override {
        return apply(bytes, out, true, ctx);
    }
    CResult<std::size_t> decodeImpl(std::string_view bytes, std::ostream& out,
                                    CCallStackDebugContext& ctx) const override {
        return apply(bytes, out, false, ctx);
    }
};
} // namespace stream_detail

/** Optional strict single-stream DEFLATE transform. Levels -1 (backend
 * default) or 0 through 9. Preset dictionaries and concatenated gzip members
 * are deliberately unsupported. Encoded bytes need not be reproducible
 * across backend releases. The caller supplies independent pipeline limits.
 */
inline auto tryDeflateTransform(DeflateWrapper wrapper, int level = Z_DEFAULT_COMPRESSION,
                                std::optional<std::size_t> expected_decoded_bytes = std::nullopt) {
    CCallStackDebugContext ctx;
    return stream_detail::CDeflateTransform::createImpl(wrapper, level, expected_decoded_bytes,
                                                        ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::shared_ptr<const CByteTransform>
deflate_transform(DeflateWrapper wrapper, int level = Z_DEFAULT_COMPRESSION,
                  std::optional<std::size_t> expected_decoded_bytes = std::nullopt) {
    return detail::legacy_result_value(tryDeflateTransform(wrapper, level, expected_decoded_bytes));
}
#endif
} // namespace lo6rs::serialization
