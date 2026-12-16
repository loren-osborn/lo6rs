/** @file
 * @brief Native Text names with bare identifier and quoted spellings.
 */
#pragma once
#include <lo6rs/formats/string_read.hpp>
#include <lo6rs/formats/text_write.hpp>
#include <locale>
#include <optional>
#include <type_traits>

namespace lo6rs::serialization {
namespace detail {
inline bool text_name_start(int ch) noexcept {
    return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || ch == '_';
}
inline bool text_name_continue(int ch) noexcept {
    return text_name_start(ch) || (ch >= '0' && ch <= '9');
}
inline bool bare_text_name(std::string_view name) noexcept {
    if (name.empty() || !text_name_start(name.front()))
        return false;
    for (char ch : name)
        if (!text_name_continue(ch))
            return false;
    return true;
}
// Direct streambuf access preserves the name grammar's non-mutating EOF
// lookahead. Translate anticipated I/O exceptions, not arbitrary user exceptions.
inline bool text_name_buffer_read(std::streambuf& buffer, int& ch, bool consume) {
#if LO6RS_HAS_EXCEPTIONS
    try {
        ch = consume ? buffer.sbumpc() : buffer.sgetc();
    } catch (const std::ios_base::failure&) {
        return false;
    }
#else
    ch = consume ? buffer.sbumpc() : buffer.sgetc();
#endif
    return true;
}
inline CResult<int> text_name_lookahead_impl(std::istream& in, CCallStackDebugContext& context) {
    if (!input_configuration_supported(in))
        LO6RS_FAIL(context, byte_read_error(in));
    if (!in || !in.rdbuf())
        LO6RS_FAIL(context, CError(ErrorCode::INPUT_FAILURE, "Text name source is not readable"));
    auto& buffer = *in.rdbuf();
    const auto& facet = std::use_facet<std::ctype<char>>(in.getloc());
    int ch{};
    if (!text_name_buffer_read(buffer, ch, false))
        LO6RS_FAIL(context, CError(ErrorCode::INPUT_FAILURE, "Text name lookahead failed"));
    while (ch != std::char_traits<char>::eof() &&
           facet.is(std::ctype_base::space, static_cast<char>(ch))) {
        if (!text_name_buffer_read(buffer, ch, true) || ch == std::char_traits<char>::eof() ||
            !text_name_buffer_read(buffer, ch, false))
            LO6RS_FAIL(context, CError(ErrorCode::INPUT_FAILURE, "Text name lookahead failed"));
    }
    return ch;
}
// A required name can return the quoted-string result directly on success.
// Optional names distinguish a missing token from a malformed token.
template <bool Required>
using TextNameValue = std::conditional_t<Required, std::string, std::optional<std::string>>;
template <bool Required>
CResult<TextNameValue<Required>> read_text_name(std::istream& in, std::size_t max,
                                                CCallStackDebugContext& context) {
    using Result = CResult<TextNameValue<Required>>;
    CCallStackDebugContext::CFrame frame(context, {"Text name"});
    const auto lookahead = text_name_lookahead_impl(in, context);
    if (lookahead.encounteredError())
        return Result::propagateFailure(lookahead);
    auto ch = lookahead.value();
    if (ch == '"') {
        auto name = read_quoted_string_impl(in, max, std::string{}, context);
        if (name.encounteredError())
            return Result::propagateFailure(name);
        if (name.value().empty())
            LO6RS_FAIL(context, CError(ErrorCode::INVALID_TEXT_NAME, "empty Text name"));
        if constexpr (Required)
            return name;
        else
            return std::optional<std::string>{name.value()};
    }
    if (!text_name_start(ch)) {
        if constexpr (Required)
            LO6RS_FAIL(context, CError(ErrorCode::MISSING_TEXT_NAME, "missing Text name"));
        else
            return std::optional<std::string>{};
    }
    std::string name;
    auto* buffer_ptr = in.rdbuf();
    while (text_name_continue(ch)) {
        if (name.size() >= max || name.size() >= name.max_size()) {
            frame.setBytesConsumed(name.size());
            LO6RS_FAIL(context,
                       CError(ErrorCode::STRING_LIMIT_EXCEEDED, "Text name exceeds string limit"));
        }
        if (!text_name_buffer_read(*buffer_ptr, ch, true) || ch == std::char_traits<char>::eof())
            LO6RS_FAIL(context, CError(ErrorCode::INPUT_FAILURE, "Text name read failed"));
        name.push_back(static_cast<char>(ch));
        if (!text_name_buffer_read(*buffer_ptr, ch, false))
            LO6RS_FAIL(context, CError(ErrorCode::INPUT_FAILURE, "Text name lookahead failed"));
    }
    if constexpr (Required)
        return name;
    else
        return std::optional<std::string>{std::move(name)};
}
} // namespace detail
/// Read an optional bare ASCII identifier or quoted name. A missing token is
/// successful nullopt, leaving the first nonspace byte and EOF flags untouched.
/// Leading locale whitespace is consumed. Empty quoted names are errors.
[[nodiscard]] inline CResult<std::optional<std::string>> tryReadOptionalTextName(std::istream& in,
                                                                                 std::size_t max) {
    CCallStackDebugContext context;
    return detail::read_text_name<false>(in, max, context);
}
/// Read the same lexical grammar, but reject an absent token as an error.
[[nodiscard]] inline CResult<std::string> tryReadRequiredTextName(std::istream& in,
                                                                  std::size_t max) {
    CCallStackDebugContext context;
    return detail::read_text_name<true>(in, max, context);
}
namespace detail {
inline CResult<std::monostate> write_text_name_impl(std::ostream& out, std::string_view name,
                                                    std::size_t max,
                                                    CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"Text name output"});
    if (name.empty() || name.size() > max)
        LO6RS_FAIL(context, CError(name.empty() ? ErrorCode::INVALID_TEXT_NAME
                                                : ErrorCode::STRING_LIMIT_EXCEEDED,
                                   "invalid Text name length"));
    return bare_text_name(name) ? write_bytes_impl(out, name, context)
                                : write_quoted_string_impl(out, name, context);
}
} // namespace detail
/// Emit the canonical bare or quoted spelling. Invalid lengths fail before
/// writing any bytes; an external stream failure may leave a partial prefix.
[[nodiscard]] inline CResult<std::monostate>
tryWriteTextName(std::ostream& out, std::string_view name, std::size_t max) {
    CCallStackDebugContext context;
    return detail::write_text_name_impl(out, name, max, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
inline std::optional<std::string> readOptionalTextName(std::istream& in, std::size_t max) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return ::lo6rs::detail::take_fresh_success(detail::read_text_name<false>(in, max, context));
}
/// @throwingoptin
inline std::string readRequiredTextName(std::istream& in, std::size_t max) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return ::lo6rs::detail::take_fresh_success(detail::read_text_name<true>(in, max, context));
}
/// @throwingoptin
inline void writeTextName(std::ostream& out, std::string_view name, std::size_t max) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = detail::write_text_name_impl(out, name, max, context);
    (void)result.value();
}
#endif
#if LO6RS_HAS_EXCEPTIONS
namespace detail {
// Transitional adapters for the existing throwing object/graph readers.
/// @exceptionsonly
inline int text_name_lookahead(std::istream& in) {
    CCallStackDebugContext context;
    CCallStackDebugContext::CFrame frame(context, {"Text name"});
    return legacy_result_value(text_name_lookahead_impl(in, context));
}
/// @exceptionsonly
inline std::optional<std::string> optional_text_name(std::istream& in, std::size_t max) {
    return legacy_result_value(tryReadOptionalTextName(in, max));
}
/// @exceptionsonly
inline std::string required_text_name(std::istream& in, std::size_t max) {
    return legacy_result_value(tryReadRequiredTextName(in, max));
}
/// @exceptionsonly
inline void text_name_write(std::ostream& out, std::string_view name, std::size_t max) {
    legacy_result_value(tryWriteTextName(out, name, max));
}
} // namespace detail
#endif
} // namespace lo6rs::serialization
