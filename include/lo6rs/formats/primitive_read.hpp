/** @file
 * @brief Result-first primitive reads without reflection or compiler RTTI.
 */
#pragma once
#include <lo6rs/failure_reporting.hpp>
#include <lo6rs/formats/read_resolution.hpp>
#include <concepts>
#include <cstdint>
#include <istream>
#include <limits>

namespace lo6rs::serialization {
/// Structured evidence for a complete invalid Binary/Wire Boolean byte.
struct CInvalidBooleanError : CError {
    unsigned char m_stored;
    using Lo6rsParent = CError;
    LO6RS_DECLARE_NATIVE_CAST(CInvalidBooleanError, CError);
    static const CClassInfo& GetStaticClassInfo() {
        return ::lo6rs::detail::error_class<CInvalidBooleanError>();
    }
    const CClassInfo& GetClassInfo() const override {
        return GetStaticClassInfo();
    }
    CInvalidBooleanError() : CInvalidBooleanError(2) {}
    explicit CInvalidBooleanError(unsigned char stored)
        : CError(ErrorCode::INVALID_BOOLEAN, "invalid boolean"), m_stored(stored) {}
};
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
    if (!input_configuration_supported(s))
        return false;
#if LO6RS_HAS_EXCEPTIONS
    try {
        return static_cast<bool>(s.get(c));
    } catch (const std::ios_base::failure&) {
        return false;
    }
#else
    return static_cast<bool>(s.get(c));
#endif
}
// EOF alone is a valid outcome of whitespace and token lookahead. Catch only
// the anticipated stream exception, without changing the caller's mask.
inline bool skip_text_whitespace(std::istream& s) {
    if (!input_configuration_supported(s))
        return false;
#if LO6RS_HAS_EXCEPTIONS
    try {
        s >> std::ws;
    } catch (const std::ios_base::failure&) {
        return s.eof() && !s.bad() && !s.fail();
    }
#else
    s >> std::ws;
#endif
    return !s.bad() && !s.fail();
}
inline bool peek_text_token(std::istream& s, int& c) {
    if (s.eof() && !s.bad() && !s.fail()) {
        c = std::char_traits<char>::eof();
        return true;
    }
#if LO6RS_HAS_EXCEPTIONS
    try {
        c = s.peek();
    } catch (const std::ios_base::failure&) {
        c = std::char_traits<char>::eof();
        return s.eof() && !s.bad() && !s.fail();
    }
#else
    c = s.peek();
#endif
    return !s.bad() && !s.fail();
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

/// Read one byte, reporting ordinary stream failure as a value.
/// Anticipated ios_base::failure is translated; other external exceptions
/// retain their ordinary behavior.
/// Without compiler exceptions, a nonempty exception mask is rejected before I/O.
[[nodiscard]] inline CResult<char> read_byte_impl(std::istream& s,
                                                  CCallStackDebugContext& context) {
    char c{};
    if (!detail::read_byte(s, c))
        LO6RS_FAIL(context, byte_read_error(s));
    return c;
}

/// Read the existing little-endian, fixed-width unsigned representation.
/// Failure consumes at most sizeof(U) bytes; stream state is not rolled back.
template <std::unsigned_integral U>
    requires(!std::same_as<U, bool>)
[[nodiscard]] CResult<U> read_fixed_impl(std::istream& s, CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"fixed integer", 0});
    U v{};
    for (std::size_t i = 0; i < sizeof(U); ++i) {
        char c{};
        if (!detail::read_byte(s, c))
            LO6RS_FAIL(context, byte_read_error(s));
        frame.setBytesConsumed(i + 1);
        const auto b = static_cast<unsigned char>(c);
        v = static_cast<U>(v | (static_cast<U>(b) << (8 * i)));
    }
    return v;
}

/// Read the existing canonical unsigned Wire varint. Truncation, overflow and
/// noncanonical encodings are hard failures, never delegated to a resolver.
template <std::unsigned_integral U>
    requires(!std::same_as<U, bool>)
[[nodiscard]] CResult<U> read_varint_impl(std::istream& s, CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"varint", 0});
    U v{};
    constexpr unsigned BITS = std::numeric_limits<U>::digits;
    for (unsigned shift = 0; shift < BITS; shift += 7) {
        char c{};
        if (!detail::read_byte(s, c))
            LO6RS_FAIL(context, byte_read_error(s));
        frame.setBytesConsumed(shift / 7 + 1);
        auto b = static_cast<unsigned char>(c);
        auto chunk = static_cast<U>(b & 127);
        if (chunk > (std::numeric_limits<U>::max() >> shift))
            LO6RS_FAIL(context, CError(ErrorCode::VARINT_OVERFLOW, "varint overflow"));
        v = static_cast<U>(v | (chunk << shift));
        if (!(b & 128)) {
            if (shift && !chunk)
                LO6RS_FAIL(context, CError(ErrorCode::NONCANONICAL_VARINT, "noncanonical varint"));
            return v;
        }
    }
    LO6RS_FAIL(context, CError(ErrorCode::VARINT_OVERFLOW, "varint overflow"));
}

/// Read the Binary/Wire Boolean representation. Only a complete invalid byte
/// may be recovered; the resolver is never called for a valid byte or failed I/O.
/// The resolver cannot change the input extent. Recovery is explicit and local
/// to this operation; it does not change any compatibility policy.
[[nodiscard]] inline CResult<bool> read_binary_boolean_impl(std::istream& s,
                                                            const BooleanResolver& resolver,
                                                            std::string_view field_name,
                                                            CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"Boolean", 0, std::string(field_name)});
    char c{};
    if (!detail::read_byte(s, c))
        LO6RS_FAIL(context, byte_read_error(s));
    frame.setBytesConsumed(1);
    auto b = static_cast<unsigned char>(c);
    if (b <= 1)
        return b != 0;
    if (resolver) {
        auto replacement = resolver({b, field_name});
        if (replacement.has_value())
            return *replacement;
    }
    LO6RS_FAIL(context, CInvalidBooleanError(b));
}
inline CResult<std::monostate> expect_delimiter_impl(std::istream& s, char expected,
                                                     CCallStackDebugContext& context) {
    if (!input_configuration_supported(s))
        LO6RS_FAIL(context, byte_read_error(s));
#if LO6RS_HAS_EXCEPTIONS
    bool whitespace_failed = false;
    try {
        s >> std::ws;
    } catch (const std::ios_base::failure&) {
        whitespace_failed = true;
    }
    if (whitespace_failed)
        LO6RS_FAIL(context, byte_read_error(s));
#else
    s >> std::ws;
#endif
    char c{};
    if (!read_byte(s, c))
        LO6RS_FAIL(context, byte_read_error(s));
    if (c != expected)
        LO6RS_FAIL(context, CError(ErrorCode::INVALID_TEXT_DELIMITER, "unexpected text delimiter"));
    return std::monostate{};
}
} // namespace detail

/// Read one byte; ordinary stream failures are returned, not thrown.
[[nodiscard]] inline CResult<char> tryReadByte(std::istream& s) {
    CCallStackDebugContext context;
    return detail::read_byte_impl(s, context);
}
/// Read a fixed-width little-endian unsigned integer.
template <std::unsigned_integral U>
    requires(!std::same_as<U, bool>)
[[nodiscard]] CResult<U> tryReadFixed(std::istream& s) {
    CCallStackDebugContext context;
    return detail::read_fixed_impl<U>(s, context);
}
/// Read a canonical Wire varint.
template <std::unsigned_integral U>
    requires(!std::same_as<U, bool>)
[[nodiscard]] CResult<U> tryReadVarint(std::istream& s) {
    CCallStackDebugContext context;
    return detail::read_varint_impl<U>(s, context);
}
/// Read a Boolean, allowing the resolver to repair a complete invalid byte.
[[nodiscard]] inline CResult<bool> tryReadBinaryBoolean(std::istream& s,
                                                        const BooleanResolver& resolver = {},
                                                        std::string_view field_name = {}) {
    CCallStackDebugContext context;
    return detail::read_binary_boolean_impl(s, resolver, field_name, context);
}
/// Skip whitespace and consume a required delimiter, without rewinding on failure.
[[nodiscard]] inline CResult<std::monostate> tryExpectTextDelimiter(std::istream& s,
                                                                    char expected) {
    CCallStackDebugContext context;
    return detail::expect_delimiter_impl(s, expected, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
inline char readByte(std::istream& s) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = detail::read_byte_impl(s, context);
    return result.value();
}
/// @throwingoptin
template <std::unsigned_integral U>
    requires(!std::same_as<U, bool>)
U readFixed(std::istream& s) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = detail::read_fixed_impl<U>(s, context);
    return result.value();
}
/// @throwingoptin
template <std::unsigned_integral U>
    requires(!std::same_as<U, bool>)
U readVarint(std::istream& s) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = detail::read_varint_impl<U>(s, context);
    return result.value();
}
/// @throwingoptin
inline bool readBinaryBoolean(std::istream& s, const BooleanResolver& resolver = {},
                              std::string_view field_name = {}) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = detail::read_binary_boolean_impl(s, resolver, field_name, context);
    return result.value();
}
/// @throwingoptin
inline void expectTextDelimiter(std::istream& s, char expected) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = detail::expect_delimiter_impl(s, expected, context);
    (void)result.value();
}
#endif
} // namespace lo6rs::serialization
