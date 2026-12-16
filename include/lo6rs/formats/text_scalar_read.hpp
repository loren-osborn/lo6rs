/** @file
 * @brief Bounded result-first Text scalar decoding without reflection.
 */
#pragma once
#include <lo6rs/formats/primitive_read.hpp>
#include <array>
#include <charconv>
#include <string_view>

namespace lo6rs::serialization {
namespace detail {
// A prepared Text body can supply additional numeric/boolean token boundaries.
// Signs and exponent characters are not boundaries; a hyphen separator needs
// preceding whitespace after a scalar. Nested grammars restore the old scope.
inline int text_token_boundary_slot() {
    static const int slot = std::ios_base::xalloc();
    return slot;
}
class CTextTokenBoundary {
    std::ios_base& m_stream;
    long m_previous;

public:
    CTextTokenBoundary(std::ios_base& stream, char closing, char separator = 0)
        : m_stream(stream), m_previous(stream.iword(text_token_boundary_slot())) {
        m_stream.iword(text_token_boundary_slot()) =
            static_cast<unsigned char>(closing) |
            (static_cast<long>(static_cast<unsigned char>(separator)) << 8);
    }
    CTextTokenBoundary(const CTextTokenBoundary&) = delete;
    CTextTokenBoundary& operator=(const CTextTokenBoundary&) = delete;
    ~CTextTokenBoundary() {
        m_stream.iword(text_token_boundary_slot()) = m_previous;
    }
};
// Numeric and Boolean tokens are limited to 128 bytes by the existing Text
// grammar. Keep their successful parsing on the stack, without a string allocation.
struct CTextScalarToken {
    std::array<char, 128> m_bytes{};
    std::size_t m_size{};
    std::string_view view() const noexcept {
        return {m_bytes.data(), m_size};
    }
};
inline CResult<std::monostate> read_text_scalar_token(std::istream& s, CTextScalarToken& token,
                                                      CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"Text scalar token", 0});
    if (!skip_text_whitespace(s))
        LO6RS_FAIL(context, byte_read_error(s));
    const long boundary = s.iword(text_token_boundary_slot());
    while (true) {
        int c{};
        if (!peek_text_token(s, c))
            LO6RS_FAIL(context, byte_read_error(s));
        if (c == EOF || c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ';' || c == '}' ||
            c == ']' || c == ',' ||
            (boundary && (c == (boundary & 255) || ((boundary >> 8) && c == (boundary >> 8)))))
            break;
        if (token.m_size == token.m_bytes.size())
            LO6RS_FAIL(context,
                       CError(ErrorCode::TEXT_TOKEN_LIMIT_EXCEEDED, "numeric token too long"));
        char next{};
        if (!read_byte(s, next))
            LO6RS_FAIL(context, byte_read_error(s));
        token.m_bytes[token.m_size++] = next;
        frame.setBytesConsumed(token.m_size);
    }
    if (!token.m_size)
        LO6RS_FAIL(context, CError(ErrorCode::MISSING_TEXT_TOKEN, "missing numeric token"));
    return std::monostate{};
}

template <class T>
    requires((std::integral<T> && !std::same_as<T, bool>) || std::floating_point<T>)
CResult<T> read_text_number_impl(std::istream& s, CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"Text number"});
    CTextScalarToken token;
    auto status = read_text_scalar_token(s, token, context);
    if (status.encounteredError())
        return CResult<T>::propagateFailure(status);
    const auto text = token.view();
    frame.setBytesConsumed(text.size());
    T value{};
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size())
        LO6RS_FAIL(context, CError(ErrorCode::INVALID_TEXT_NUMBER, "invalid numeric value"));
    return value;
}

inline CResult<bool> read_text_boolean_impl(std::istream& s, CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"Text Boolean"});
    CTextScalarToken token;
    auto status = read_text_scalar_token(s, token, context);
    if (status.encounteredError())
        return CResult<bool>::propagateFailure(status);
    const auto text = token.view();
    if (text == "true")
        return true;
    if (text == "false")
        return false;
    frame.setBytesConsumed(text.size());
    LO6RS_FAIL(context, CError(ErrorCode::INVALID_BOOLEAN, "invalid boolean"));
}
} // namespace detail

/// Read a bounded numeric token with the existing Text grammar. Delimiters
/// remain unread. Ordinary malformed values are returned as structured errors.
template <class T>
    requires((std::integral<T> && !std::same_as<T, bool>) || std::floating_point<T>)
[[nodiscard]] CResult<T> tryReadTextNumber(std::istream& s) {
    CCallStackDebugContext context;
    return detail::read_text_number_impl<T>(s, context);
}
/// Strict Text Boolean spelling. An invalid or incomplete token is not repaired.
[[nodiscard]] inline CResult<bool> tryReadTextBoolean(std::istream& s) {
    CCallStackDebugContext context;
    return detail::read_text_boolean_impl(s, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// Same grammar as tryReadTextNumber; report a terminal failure at its source.
/// @throwingoptin
template <class T>
    requires((std::integral<T> && !std::same_as<T, bool>) || std::floating_point<T>)
T readTextNumber(std::istream& s) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = detail::read_text_number_impl<T>(s, context);
    return result.value();
}
/// @throwingoptin
inline bool readTextBoolean(std::istream& s) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = detail::read_text_boolean_impl(s, context);
    return result.value();
}
#endif
} // namespace lo6rs::serialization
