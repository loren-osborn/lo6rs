/** @file
 * @brief Bounded, result-first native string decoding.
 */
#pragma once
#include <lo6rs/formats/primitive_read.hpp>
#include <string>
#include <utility>

namespace lo6rs::serialization {
/// Read an exact payload using the supplied string's allocator. The string is
/// owned locally, and a partial payload is never returned as a success.
/// Neither a failure nor a successful read rewinds the input.
template <class S = std::string>
[[nodiscard]] CResult<S> tryReadSizedString(std::istream& s, std::size_t n, std::size_t max,
                                            S v = {}) {
    if (!detail::input_configuration_supported(s))
        return detail::byte_read_error(s).withContext({"string payload", 0});
    if (n > max || n > v.max_size() || !std::in_range<std::streamsize>(n))
        return CError(ErrorCode::STRING_LIMIT_EXCEEDED, "string limit exceeded")
            .withContext({"string payload", 0});
    v.resize(n);
    if (n && !s.read(v.data(), static_cast<std::streamsize>(n)))
        return CError(s.eof() && !s.bad() ? ErrorCode::UNEXPECTED_END_OF_INPUT
                                         : ErrorCode::INPUT_FAILURE,
                      "truncated string")
            .withContext({"string payload", static_cast<std::size_t>(s.gcount())});
    return v;
}
namespace detail {
// Keep length and payload errors distinct without discarding their cause.
// The supplied reader always returns a fresh, non-valueless result.
template <class S, class ReadLength>
CResult<S> read_prefixed_string(std::istream& s, std::size_t max, S v,
                                 ReadLength read_length, const char* operation_ptr) {
    auto length = read_length(s);
    if (const auto* error_ptr = std::get_if<CError>(&length))
        return error_ptr->withContext({"string length"}).withContext({operation_ptr});
    const auto n = *std::get_if<std::uint32_t>(&length);
    if (!std::in_range<std::size_t>(n))
        return CError(ErrorCode::STRING_LIMIT_EXCEEDED, "string limit exceeded")
            .withContext({"string length"}).withContext({operation_ptr});
    auto result = tryReadSizedString(s, static_cast<std::size_t>(n), max, std::move(v));
    if (const auto* error_ptr = std::get_if<CError>(&result))
        return error_ptr->withContext({operation_ptr});
    return result;
}
} // namespace detail
/// Standard Binary string: fixed uint32 little-endian length, then raw bytes.
template <class S = std::string>
[[nodiscard]] CResult<S> tryReadBinaryString(std::istream& s, std::size_t max, S v = {}) {
    return detail::read_prefixed_string(s, max, std::move(v), tryReadFixed<std::uint32_t>,
                                        "Binary string");
}
/// Standard Wire string: canonical uint32 varint length, then raw bytes.
template <class S = std::string>
[[nodiscard]] CResult<S> tryReadWireString(std::istream& s, std::size_t max, S v = {}) {
    return detail::read_prefixed_string(s, max, std::move(v), tryReadVarint<std::uint32_t>,
                                        "Wire string");
}
/// Standard Text quoted string, including the existing escapes. Leading
/// whitespace is skipped; body byte counts exclude it and the opening quote.
/// No malformed escape or length violation is silently repaired.
template <class S = std::string>
[[nodiscard]] CResult<S> tryReadQuotedString(std::istream& s, std::size_t max, S v = {}) {
    if (!detail::input_configuration_supported(s))
        return detail::byte_read_error(s).withContext({"quoted string opening"});
    s >> std::ws;
    char c{};
    if (!detail::read_byte(s, c))
        return detail::byte_read_error(s).withContext({"quoted string opening"});
    if (c != '"')
        return CError(ErrorCode::INVALID_TEXT_DELIMITER, "unexpected text delimiter")
            .withContext({"quoted string opening"});
    std::size_t consumed = 0;
    auto read = [&] {
        if (!detail::read_byte(s, c))
            return false;
        ++consumed;
        return true;
    };
    auto body_error = [&](const CError& error) {
        return error.withContext({"quoted string body", consumed});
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
            return body_error(detail::byte_read_error(s));
        if (c == '"')
            return v;
        if (c == '\\') {
            if (!read())
                return body_error(detail::byte_read_error(s));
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
                    return body_error(detail::byte_read_error(s));
                int hi = digit(c);
                if (hi < 0)
                    return body_error(CError(ErrorCode::INVALID_TEXT_ESCAPE, "bad hex escape"));
                if (!read())
                    return body_error(detail::byte_read_error(s));
                int lo = digit(c);
                if (lo < 0)
                    return body_error(CError(ErrorCode::INVALID_TEXT_ESCAPE, "bad hex escape"));
                c = static_cast<char>(hi * 16 + lo);
                break;
            }
            default:
                return body_error(CError(ErrorCode::INVALID_TEXT_ESCAPE, "unknown escape"));
            }
        } else if (static_cast<unsigned char>(c) < 32)
            return body_error(CError(ErrorCode::UNESCAPED_CONTROL_CHARACTER,
                                     "unescaped control character"));
        if (v.size() >= max || v.size() >= v.max_size())
            return body_error(CError(ErrorCode::STRING_LIMIT_EXCEEDED, "string limit exceeded"));
        v.push_back(c);
    }
}
} // namespace lo6rs::serialization
