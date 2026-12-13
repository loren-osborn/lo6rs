/** @file
 * @brief Result-first native byte, integer and string output without reflection.
 */
#pragma once
#include <lo6rs/result.hpp>
#include <concepts>
#include <cstdint>
#include <ostream>
#include <string_view>
#include <utility>

namespace lo6rs::serialization {
namespace detail {
inline bool output_configuration_supported(const std::ostream& s) noexcept {
#if LO6RS_HAS_EXCEPTIONS
    (void)s;
    return true;
#else
    return s.exceptions() == std::ios_base::goodbit;
#endif
}
inline std::unique_ptr<CError> output_error(const std::ostream& s) {
    if (!output_configuration_supported(s))
        return std::make_unique<CError>(
            ErrorCode::INVALID_STREAM_CONFIGURATION,
            "output stream exception mask requires compiler exceptions");
    return std::make_unique<CError>(ErrorCode::OUTPUT_FAILURE, "write failed");
}
// Avoid a result allocation or construction for each byte of a compound write.
inline bool write_byte(std::ostream& s, char c) {
    return static_cast<bool>(s.put(c));
}
} // namespace detail

/// Write one byte. Result-oriented callers should use a stream with its
/// exception mask cleared. As for reads, external exceptions are not caught.
/// Without compiler exceptions, reject a nonempty mask before touching output.
/// A failed write may leave partial output; no rewind or retry is implied.
inline CResult<std::monostate> tryWriteByte(std::ostream& s, char c) {
    if (!detail::output_configuration_supported(s) || !detail::write_byte(s, c))
        return CResult<std::monostate>::failure(detail::output_error(s));
    return std::monostate{};
}
/// Write an exact payload, rejecting lengths that cannot fit streamsize.
inline CResult<std::monostate> tryWriteBytes(std::ostream& s, std::string_view bytes) {
    if (!detail::output_configuration_supported(s))
        return CResult<std::monostate>::failure(detail::output_error(s));
    if (!std::in_range<std::streamsize>(bytes.size()))
        return CResult<std::monostate>::failure(
            std::make_unique<CError>(ErrorCode::OUTPUT_SIZE_EXCEEDED, "output size exceeded"));
    // Preserve the legacy stream state check even for empty payloads.
    if (!s.write(bytes.data(), static_cast<std::streamsize>(bytes.size())))
        return CResult<std::monostate>::failure(detail::output_error(s));
    return std::monostate{};
}
/// Write the existing little-endian fixed-width unsigned integer encoding.
template <std::unsigned_integral U>
    requires(!std::same_as<U, bool>)
CResult<std::monostate> tryWriteFixed(std::ostream& s, U v) {
    if (!detail::output_configuration_supported(s))
        return CResult<std::monostate>::failure(detail::output_error(s), {"fixed integer output"});
    for (std::size_t i = 0; i < sizeof(U); ++i) {
        if (!detail::write_byte(s, static_cast<char>(v & 0xffu)))
            return CResult<std::monostate>::failure(detail::output_error(s),
                                                    {"fixed integer output"});
        if constexpr (sizeof(U) > 1)
            v = static_cast<U>(v >> 8);
    }
    return std::monostate{};
}
/// Write the canonical unsigned Wire varint representation.
template <std::unsigned_integral U>
    requires(!std::same_as<U, bool>)
CResult<std::monostate> tryWriteVarint(std::ostream& s, U v) {
    if (!detail::output_configuration_supported(s))
        return CResult<std::monostate>::failure(detail::output_error(s), {"varint output"});
    while (v >= 128) {
        if (!detail::write_byte(s, static_cast<char>((v & 127) | 128)))
            return CResult<std::monostate>::failure(detail::output_error(s), {"varint output"});
        v = static_cast<U>(v >> 7);
    }
    if (!detail::write_byte(s, static_cast<char>(v)))
        return CResult<std::monostate>::failure(detail::output_error(s), {"varint output"});
    return std::monostate{};
}
namespace detail {
template <class WriteLength>
CResult<std::monostate> write_native_length(std::ostream& s, std::size_t n,
                                            WriteLength write_length) {
    if (!std::in_range<std::uint32_t>(n))
        return CResult<std::monostate>::failure(
            std::make_unique<CError>(ErrorCode::OUTPUT_SIZE_EXCEEDED, "sequence too large"));
    return write_length(s, static_cast<std::uint32_t>(n));
}
template <class WriteLength>
CResult<std::monostate> write_prefixed_string(std::ostream& s, std::string_view v,
                                              WriteLength write_length, const char* operation_ptr) {
    // Validate both representational limits before writing a prefix.
    if (!std::in_range<std::streamsize>(v.size()))
        return CResult<std::monostate>::failure(
            std::make_unique<CError>(ErrorCode::OUTPUT_SIZE_EXCEEDED, "output size exceeded"),
            {operation_ptr});
    auto length = write_native_length(s, v.size(), write_length);
    if (length.encounteredError()) {
        auto contextual =
            CResult<std::monostate>::propagateFailure(length, {"string length output"});
        return CResult<std::monostate>::propagateFailure(contextual, {operation_ptr});
    }
    auto payload = tryWriteBytes(s, v);
    if (payload.encounteredError()) {
        auto contextual =
            CResult<std::monostate>::propagateFailure(payload, {"string payload output"});
        return CResult<std::monostate>::propagateFailure(contextual, {operation_ptr});
    }
    return std::monostate{};
}
} // namespace detail
/// Standard Binary count/length prefix; reject oversized values before output.
inline CResult<std::monostate> tryWriteBinaryLength(std::ostream& s, std::size_t n) {
    return detail::write_native_length(s, n, tryWriteFixed<std::uint32_t>);
}
/// Standard Wire count/length prefix; reject oversized values before output.
inline CResult<std::monostate> tryWriteWireLength(std::ostream& s, std::size_t n) {
    return detail::write_native_length(s, n, tryWriteVarint<std::uint32_t>);
}
/// Standard Binary string: fixed uint32 length and raw payload.
inline CResult<std::monostate> tryWriteBinaryString(std::ostream& s, std::string_view v) {
    return detail::write_prefixed_string(s, v, tryWriteFixed<std::uint32_t>,
                                         "Binary string output");
}
/// Standard Wire string: canonical uint32 varint length and raw payload.
inline CResult<std::monostate> tryWriteWireString(std::ostream& s, std::string_view v) {
    return detail::write_prefixed_string(s, v, tryWriteVarint<std::uint32_t>, "Wire string output");
}
} // namespace lo6rs::serialization
