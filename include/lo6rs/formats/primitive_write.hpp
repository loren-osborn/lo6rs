/** @file
 * @brief Result-first native byte, integer and string output without reflection.
 */
#pragma once
#include <lo6rs/failure_reporting.hpp>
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
#if LO6RS_HAS_EXCEPTIONS
    try {
        return static_cast<bool>(s.put(c));
    } catch (const std::ios_base::failure&) {
        return false;
    }
#else
    return static_cast<bool>(s.put(c));
#endif
}

/// Write one byte. Anticipated ios_base::failure is translated.
/// Without compiler exceptions, reject a nonempty mask before touching output.
/// A failed write may leave partial output; no rewind or retry is implied.
inline CResult<std::monostate> write_byte_impl(std::ostream& s, char c,
                                               CCallStackDebugContext& context) {
    if (!detail::output_configuration_supported(s) || !detail::write_byte(s, c))
        LO6RS_FAIL(context, output_error(s));
    return std::monostate{};
}
/// Write an exact payload, rejecting lengths that cannot fit streamsize.
inline CResult<std::monostate> write_bytes_impl(std::ostream& s, std::string_view bytes,
                                                CCallStackDebugContext& context) {
    if (!detail::output_configuration_supported(s))
        LO6RS_FAIL(context, output_error(s));
    if (!std::in_range<std::streamsize>(bytes.size()))
        LO6RS_FAIL(context, CError(ErrorCode::OUTPUT_SIZE_EXCEEDED, "output size exceeded"));
    // Preserve the legacy stream state check even for empty payloads.
    bool written = false;
#if LO6RS_HAS_EXCEPTIONS
    try {
        written =
            static_cast<bool>(s.write(bytes.data(), static_cast<std::streamsize>(bytes.size())));
    } catch (const std::ios_base::failure&) {
        // Report at this operation's terminal failure site, outside the catch.
    }
#else
    written = static_cast<bool>(s.write(bytes.data(), static_cast<std::streamsize>(bytes.size())));
#endif
    if (!written)
        LO6RS_FAIL(context, output_error(s));
    return std::monostate{};
}
/// Write the existing little-endian fixed-width unsigned integer encoding.
template <std::unsigned_integral U>
    requires(!std::same_as<U, bool>)
CResult<std::monostate> write_fixed_impl(std::ostream& s, U v, CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"fixed integer output"});
    if (!detail::output_configuration_supported(s))
        LO6RS_FAIL(context, output_error(s));
    for (std::size_t i = 0; i < sizeof(U); ++i) {
        if (!detail::write_byte(s, static_cast<char>(v & 0xffu)))
            LO6RS_FAIL(context, output_error(s));
        if constexpr (sizeof(U) > 1)
            v = static_cast<U>(v >> 8);
    }
    return std::monostate{};
}
/// Write the canonical unsigned Wire varint representation.
template <std::unsigned_integral U>
    requires(!std::same_as<U, bool>)
CResult<std::monostate> write_varint_impl(std::ostream& s, U v, CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"varint output"});
    if (!detail::output_configuration_supported(s))
        LO6RS_FAIL(context, output_error(s));
    while (v >= 128) {
        if (!detail::write_byte(s, static_cast<char>((v & 127) | 128)))
            LO6RS_FAIL(context, output_error(s));
        v = static_cast<U>(v >> 7);
    }
    if (!detail::write_byte(s, static_cast<char>(v)))
        LO6RS_FAIL(context, output_error(s));
    return std::monostate{};
}
} // namespace detail

/// Write one byte; failure may leave partial output.
inline CResult<std::monostate> tryWriteByte(std::ostream& s, char c) {
    CCallStackDebugContext context;
    return detail::write_byte_impl(s, c, context);
}
/// Write an exact payload, with a checked streamsize extent.
inline CResult<std::monostate> tryWriteBytes(std::ostream& s, std::string_view bytes) {
    CCallStackDebugContext context;
    return detail::write_bytes_impl(s, bytes, context);
}
template <std::unsigned_integral U>
    requires(!std::same_as<U, bool>)
CResult<std::monostate> tryWriteFixed(std::ostream& s, U v) {
    CCallStackDebugContext context;
    return detail::write_fixed_impl(s, v, context);
}
template <std::unsigned_integral U>
    requires(!std::same_as<U, bool>)
CResult<std::monostate> tryWriteVarint(std::ostream& s, U v) {
    CCallStackDebugContext context;
    return detail::write_varint_impl(s, v, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
inline void writeByte(std::ostream& s, char c) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = detail::write_byte_impl(s, c, context);
    (void)result.value();
}
/// @throwingoptin
inline void writeBytes(std::ostream& s, std::string_view bytes) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = detail::write_bytes_impl(s, bytes, context);
    (void)result.value();
}
/// @throwingoptin
template <std::unsigned_integral U>
    requires(!std::same_as<U, bool>)
void writeFixed(std::ostream& s, U v) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = detail::write_fixed_impl(s, v, context);
    (void)result.value();
}
/// @throwingoptin
template <std::unsigned_integral U>
    requires(!std::same_as<U, bool>)
void writeVarint(std::ostream& s, U v) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = detail::write_varint_impl(s, v, context);
    (void)result.value();
}
#endif
namespace detail {
template <class WriteLength>
CResult<std::monostate> write_native_length(std::ostream& s, std::size_t n,
                                            WriteLength write_length,
                                            CCallStackDebugContext& context) {
    if (!std::in_range<std::uint32_t>(n))
        LO6RS_FAIL(context, CError(ErrorCode::OUTPUT_SIZE_EXCEEDED, "sequence too large"));
    return write_length(s, static_cast<std::uint32_t>(n), context);
}
template <class WriteLength>
CResult<std::monostate> write_prefixed_string(std::ostream& s, std::string_view v,
                                              WriteLength write_length, const char* operation_ptr,
                                              CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame outer(context, {operation_ptr});
    if (!std::in_range<std::streamsize>(v.size()))
        LO6RS_FAIL(context, CError(ErrorCode::OUTPUT_SIZE_EXCEEDED, "output size exceeded"));
    {
        CCallStackDebugContext::CFrame frame(context, {"string length output"});
        auto length = write_native_length(s, v.size(), write_length, context);
        if (length.encounteredError())
            return length;
    }
    CCallStackDebugContext::CFrame frame(context, {"string payload output"});
    return write_bytes_impl(s, v, context);
}
} // namespace detail
/// Standard Binary count/length prefix; reject oversized values before output.
inline CResult<std::monostate> tryWriteBinaryLength(std::ostream& s, std::size_t n) {
    CCallStackDebugContext context;
    return detail::write_native_length(s, n, detail::write_fixed_impl<std::uint32_t>, context);
}
/// Standard Wire count/length prefix; reject oversized values before output.
inline CResult<std::monostate> tryWriteWireLength(std::ostream& s, std::size_t n) {
    CCallStackDebugContext context;
    return detail::write_native_length(s, n, detail::write_varint_impl<std::uint32_t>, context);
}
/// Standard Binary string: fixed uint32 length and raw payload.
inline CResult<std::monostate> tryWriteBinaryString(std::ostream& s, std::string_view v) {
    CCallStackDebugContext context;
    return detail::write_prefixed_string(s, v, detail::write_fixed_impl<std::uint32_t>,
                                         "Binary string output", context);
}
/// Standard Wire string: canonical uint32 varint length and raw payload.
inline CResult<std::monostate> tryWriteWireString(std::ostream& s, std::string_view v) {
    CCallStackDebugContext context;
    return detail::write_prefixed_string(s, v, detail::write_varint_impl<std::uint32_t>,
                                         "Wire string output", context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
inline void writeBinaryLength(std::ostream& s, std::size_t n) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result =
        detail::write_native_length(s, n, detail::write_fixed_impl<std::uint32_t>, context);
    (void)result.value();
}
/// @throwingoptin
inline void writeWireLength(std::ostream& s, std::size_t n) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result =
        detail::write_native_length(s, n, detail::write_varint_impl<std::uint32_t>, context);
    (void)result.value();
}
/// @throwingoptin
inline void writeBinaryString(std::ostream& s, std::string_view v) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = detail::write_prefixed_string(s, v, detail::write_fixed_impl<std::uint32_t>,
                                                      "Binary string output", context);
    (void)result.value();
}
/// @throwingoptin
inline void writeWireString(std::ostream& s, std::string_view v) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = detail::write_prefixed_string(
        s, v, detail::write_varint_impl<std::uint32_t>, "Wire string output", context);
    (void)result.value();
}
#endif
} // namespace lo6rs::serialization
