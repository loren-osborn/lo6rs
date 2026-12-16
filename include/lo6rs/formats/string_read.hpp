/** @file
 * @brief Bounded, result-first native string decoding.
 */
#pragma once
#include <lo6rs/formats/primitive_read.hpp>
#include <string>
#include <utility>

namespace lo6rs::serialization {
namespace detail {
template <class S>
CResult<S> read_sized_string_impl(std::istream& s, std::size_t n, std::size_t max, S v,
                                  CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"string payload", 0});
    if (!input_configuration_supported(s))
        LO6RS_FAIL(context, byte_read_error(s));
    if (n > max || n > v.max_size() || !std::in_range<std::streamsize>(n))
        LO6RS_FAIL(context, CError(ErrorCode::STRING_LIMIT_EXCEEDED, "string limit exceeded"));
    v.resize(n);
    if (n) {
        bool read = false;
#if LO6RS_HAS_EXCEPTIONS
        try {
            read = static_cast<bool>(s.read(v.data(), static_cast<std::streamsize>(n)));
        } catch (const std::ios_base::failure&) {
            // Report anticipated stream failure after leaving the catch.
        }
#else
        read = static_cast<bool>(s.read(v.data(), static_cast<std::streamsize>(n)));
#endif
        if (!read) {
            frame.setBytesConsumed(static_cast<std::size_t>(s.gcount()));
            LO6RS_FAIL(context, CError(s.eof() && !s.bad() ? ErrorCode::UNEXPECTED_END_OF_INPUT
                                                           : ErrorCode::INPUT_FAILURE,
                                       "truncated string"));
        }
    }
    return v;
}
template <class S, class ReadLength>
CResult<S> read_prefixed_string(std::istream& s, std::size_t max, S v, ReadLength read_length,
                                const char* operation_ptr, CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame outer(context, {operation_ptr});
    std::size_t n{};
    {
        CCallStackDebugContext::CFrame frame(context, {"string length"});
        const auto length = read_length(s, context);
        if (length.encounteredError())
            return CResult<S>::propagateFailure(length);
        if (!std::in_range<std::size_t>(length.value()))
            LO6RS_FAIL(context, CError(ErrorCode::STRING_LIMIT_EXCEEDED, "string limit exceeded"));
        n = static_cast<std::size_t>(length.value());
    }
    return read_sized_string_impl(s, n, max, std::move(v), context);
}
} // namespace detail
/// Read an exact payload using the supplied string's allocator; no partial
/// payload is published on failure, and neither outcome rewinds input.
template <class S = std::string>
[[nodiscard]] CResult<S> tryReadSizedString(std::istream& s, std::size_t n, std::size_t max,
                                            S v = {}) {
    CCallStackDebugContext context;
    return detail::read_sized_string_impl(s, n, max, std::move(v), context);
}
/// Standard Binary string: fixed uint32 little-endian length, then raw bytes.
template <class S = std::string>
[[nodiscard]] CResult<S> tryReadBinaryString(std::istream& s, std::size_t max, S v = {}) {
    CCallStackDebugContext context;
    return detail::read_prefixed_string(
        s, max, std::move(v), detail::read_fixed_impl<std::uint32_t>, "Binary string", context);
}
/// Standard Wire string: canonical uint32 varint length, then raw bytes.
template <class S = std::string>
[[nodiscard]] CResult<S> tryReadWireString(std::istream& s, std::size_t max, S v = {}) {
    CCallStackDebugContext context;
    return detail::read_prefixed_string(
        s, max, std::move(v), detail::read_varint_impl<std::uint32_t>, "Wire string", context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
template <class S = std::string>
S readSizedString(std::istream& s, std::size_t n, std::size_t max, S v = {}) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return ::lo6rs::detail::take_fresh_success(
        detail::read_sized_string_impl(s, n, max, std::move(v), context));
}
/// @throwingoptin
template <class S = std::string> S readBinaryString(std::istream& s, std::size_t max, S v = {}) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return ::lo6rs::detail::take_fresh_success(detail::read_prefixed_string(
        s, max, std::move(v), detail::read_fixed_impl<std::uint32_t>, "Binary string", context));
}
/// @throwingoptin
template <class S = std::string> S readWireString(std::istream& s, std::size_t max, S v = {}) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return ::lo6rs::detail::take_fresh_success(detail::read_prefixed_string(
        s, max, std::move(v), detail::read_varint_impl<std::uint32_t>, "Wire string", context));
}
#endif
namespace detail {
template <class S>
CResult<S> read_quoted_string_impl(std::istream& s, std::size_t max, S v,
                                   CCallStackDebugContext& context) {
    char c{};
    {
        CCallStackDebugContext::CFrame frame(context, {"quoted string opening"});
        if (!skip_text_whitespace(s) || !read_byte(s, c))
            LO6RS_FAIL(context, byte_read_error(s));
        if (c != '"')
            LO6RS_FAIL(context,
                       CError(ErrorCode::INVALID_TEXT_DELIMITER, "unexpected text delimiter"));
    }
    CCallStackDebugContext::CFrame frame(context, {"quoted string body", 0});
    std::size_t consumed = 0;
    auto read = [&] {
        if (!read_byte(s, c))
            return false;
        frame.setBytesConsumed(++consumed);
        return true;
    };
    auto digit = [](char c) -> int {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        return -1;
    };
    for (;;) {
        if (!read())
            LO6RS_FAIL(context, byte_read_error(s));
        if (c == '"')
            return v;
        if (c == '\\') {
            if (!read())
                LO6RS_FAIL(context, byte_read_error(s));
            switch (c) {
            case 'n':
                c = '\n';
                break;
            case 'r':
                c = '\r';
                break;
            case 't':
                c = '\t';
                break;
            case '\\':
            case '"':
                break;
            case 'x': {
                if (!read())
                    LO6RS_FAIL(context, byte_read_error(s));
                int hi = digit(c);
                if (hi < 0)
                    LO6RS_FAIL(context, CError(ErrorCode::INVALID_TEXT_ESCAPE, "bad hex escape"));
                if (!read())
                    LO6RS_FAIL(context, byte_read_error(s));
                int lo = digit(c);
                if (lo < 0)
                    LO6RS_FAIL(context, CError(ErrorCode::INVALID_TEXT_ESCAPE, "bad hex escape"));
                c = static_cast<char>(hi * 16 + lo);
                break;
            }
            default:
                LO6RS_FAIL(context, CError(ErrorCode::INVALID_TEXT_ESCAPE, "unknown escape"));
            }
        } else if (static_cast<unsigned char>(c) < 32)
            LO6RS_FAIL(context, CError(ErrorCode::UNESCAPED_CONTROL_CHARACTER,
                                       "unescaped control character"));
        if (v.size() >= max || v.size() >= v.max_size())
            LO6RS_FAIL(context, CError(ErrorCode::STRING_LIMIT_EXCEEDED, "string limit exceeded"));
        v.push_back(c);
    }
}
} // namespace detail
/// Standard Text quoted string, including the existing escapes. Leading
/// whitespace is skipped; body byte counts exclude it and the opening quote.
/// No malformed escape or length violation is silently repaired.
template <class S = std::string>
[[nodiscard]] CResult<S> tryReadQuotedString(std::istream& s, std::size_t max, S v = {}) {
    CCallStackDebugContext context;
    return detail::read_quoted_string_impl(s, max, std::move(v), context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
template <class S = std::string> S readQuotedString(std::istream& s, std::size_t max, S v = {}) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return ::lo6rs::detail::take_fresh_success(
        detail::read_quoted_string_impl(s, max, std::move(v), context));
}
#endif
} // namespace lo6rs::serialization
