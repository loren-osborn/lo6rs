/** @file
 * @brief Result-first primitive reads without reflection or compiler RTTI.
 */
#pragma once
#include <lo6rs/result.hpp>
#include <lo6rs/formats/read_resolution.hpp>
#include <concepts>
#include <cstdint>
#include <istream>
#include <limits>

namespace lo6rs::serialization {
namespace detail {
// Shared byte operation for the result readers. Do not construct a full
// result for every byte of a multi-byte value; allocate diagnostics only on
// failure. The stream state is inspected before any recovery decision.
inline bool input_configuration_supported(const std::istream& s) noexcept {
#if LO6RS_HAS_EXCEPTIONS
    (void)s;
    return true;
#else
    return s.exceptions() == std::ios_base::goodbit;
#endif
}
inline bool read_byte(std::istream& s, char& c) {
    return input_configuration_supported(s) && static_cast<bool>(s.get(c));
}
inline std::unique_ptr<CError> byte_read_error(const std::istream& s) {
#if !LO6RS_HAS_EXCEPTIONS
    if (s.exceptions() != std::ios_base::goodbit)
        return std::make_unique<CError>(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                        "input stream exception mask requires compiler exceptions");
#endif
    return std::make_unique<CError>(s.eof() && !s.bad() ? ErrorCode::UNEXPECTED_END_OF_INPUT
                                                        : ErrorCode::INPUT_FAILURE,
                                    "unexpected end of input");
}
} // namespace detail

/// Read one byte, reporting ordinary stream failure as a value.
/// Use streams with exceptions disabled for result-based error handling. When
/// compiler exceptions are enabled, exceptions explicitly requested by the
/// stream (or thrown by external components) retain their ordinary behavior.
/// Without compiler exceptions, a nonempty exception mask is rejected before I/O.
[[nodiscard]] inline CResult<char> tryReadByte(std::istream& s) {
    char c{};
    if (!detail::read_byte(s, c))
        return CResult<char>::failure(detail::byte_read_error(s));
    return c;
}

/// Read the existing little-endian, fixed-width unsigned representation.
/// Failure consumes at most sizeof(U) bytes; stream state is not rolled back.
template <std::unsigned_integral U>
    requires(!std::same_as<U, bool>)
[[nodiscard]] CResult<U> tryReadFixed(std::istream& s) {
    U v{};
    for (std::size_t i = 0; i < sizeof(U); ++i) {
        char c{};
        if (!detail::read_byte(s, c))
            return CResult<U>::failure(detail::byte_read_error(s), {"fixed integer", i});
        const auto b = static_cast<unsigned char>(c);
        v = static_cast<U>(v | (static_cast<U>(b) << (8 * i)));
    }
    return v;
}

/// Read the existing canonical unsigned Wire varint. Truncation, overflow and
/// noncanonical encodings are hard failures, never delegated to a resolver.
template <std::unsigned_integral U>
    requires(!std::same_as<U, bool>)
[[nodiscard]] CResult<U> tryReadVarint(std::istream& s) {
    U v{};
    constexpr unsigned BITS = std::numeric_limits<U>::digits;
    for (unsigned shift = 0; shift < BITS; shift += 7) {
        char c{};
        if (!detail::read_byte(s, c))
            return CResult<U>::failure(detail::byte_read_error(s), {"varint", shift / 7});
        auto b = static_cast<unsigned char>(c);
        auto chunk = static_cast<U>(b & 127);
        if (chunk > (std::numeric_limits<U>::max() >> shift))
            return CResult<U>::failure(
                std::make_unique<CError>(ErrorCode::VARINT_OVERFLOW, "varint overflow"),
                {"varint", shift / 7 + 1});
        v = static_cast<U>(v | (chunk << shift));
        if (!(b & 128)) {
            if (shift && !chunk)
                return CResult<U>::failure(
                    std::make_unique<CError>(ErrorCode::NONCANONICAL_VARINT, "noncanonical varint"),
                    {"varint", shift / 7 + 1});
            return v;
        }
    }
    return CResult<U>::failure(
        std::make_unique<CError>(ErrorCode::VARINT_OVERFLOW, "varint overflow"),
        {"varint", (BITS + 6) / 7});
}

/// Read the Binary/Wire Boolean representation. Only a complete invalid byte
/// may be recovered; the resolver is never called for a valid byte or failed I/O.
/// The resolver cannot change the input extent. Recovery is explicit and local
/// to this operation; it does not change any compatibility policy.
[[nodiscard]] inline CResult<bool> tryReadBinaryBoolean(std::istream& s,
                                                        const BooleanResolver& resolver = {},
                                                        std::string_view field_name = {}) {
    char c{};
    if (!detail::read_byte(s, c))
        return CResult<bool>::failure(detail::byte_read_error(s),
                                      {"Boolean", 0, std::string(field_name)});
    auto b = static_cast<unsigned char>(c);
    if (b <= 1)
        return b != 0;
    if (resolver) {
        auto replacement = resolver({b, field_name});
        if (replacement.has_value())
            return *replacement;
    }
    return CResult<bool>::failure(
        std::make_unique<CError>(ErrorCode::INVALID_BOOLEAN, "invalid boolean"),
        {"Boolean", 1, std::string(field_name)});
}
} // namespace lo6rs::serialization
