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
// Non-consuming lookahead at the first non-space character. Unlike istream
// peek at a bounded EOF, this does not set flags on successful absent tokens.
inline CResult<int> try_text_name_lookahead(std::istream& in) {
    if (!input_configuration_supported(in))
        return CResult<int>::failure(byte_read_error(in), {"Text name"});
    if (!in)
        return CResult<int>::failure(
            std::make_unique<CError>(ErrorCode::INPUT_FAILURE, "Text name source is not readable"),
            {"Text name"});
    auto* buffer_ptr = in.rdbuf();
    const auto& facet = std::use_facet<std::ctype<char>>(in.getloc());
    auto ch = buffer_ptr->sgetc();
    while (ch != std::char_traits<char>::eof() &&
           facet.is(std::ctype_base::space, static_cast<char>(ch))) {
        buffer_ptr->sbumpc();
        ch = buffer_ptr->sgetc();
    }
    return ch;
}
// A required name can return the quoted-string result directly on success.
// Optional names distinguish a missing token from a malformed token.
template <bool Required>
using TextNameValue = std::conditional_t<Required, std::string, std::optional<std::string>>;
template <bool Required>
CResult<TextNameValue<Required>> read_text_name(std::istream& in, std::size_t max) {
    using Result = CResult<TextNameValue<Required>>;
    const auto lookahead = try_text_name_lookahead(in);
    if (lookahead.encounteredError())
        return Result::propagateFailure(lookahead);
    auto ch = lookahead.value();
    if (ch == '"') {
        auto name = tryReadQuotedString(in, max);
        if (name.encounteredError())
            return Result::propagateFailure(name, {"Text name"});
        if (name.value().empty())
            return Result::failure(
                std::make_unique<CError>(ErrorCode::INVALID_TEXT_NAME, "empty Text name"),
                {"Text name"});
        if constexpr (Required)
            return name;
        else
            return std::optional<std::string>{name.value()};
    }
    if (!text_name_start(ch)) {
        if constexpr (Required)
            return Result::failure(
                std::make_unique<CError>(ErrorCode::MISSING_TEXT_NAME, "missing Text name"),
                {"Text name"});
        else
            return std::optional<std::string>{};
    }
    std::string name;
    auto* buffer_ptr = in.rdbuf();
    while (text_name_continue(ch)) {
        if (name.size() >= max || name.size() >= name.max_size())
            return Result::failure(
                std::make_unique<CError>(ErrorCode::STRING_LIMIT_EXCEEDED,
                                         "Text name exceeds string limit"),
                {"Text name", name.size()});
        name.push_back(static_cast<char>(buffer_ptr->sbumpc()));
        ch = buffer_ptr->sgetc();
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
[[nodiscard]] inline CResult<std::optional<std::string>>
tryReadOptionalTextName(std::istream& in, std::size_t max) {
    return detail::read_text_name<false>(in, max);
}
/// Read the same lexical grammar, but reject an absent token as an error.
[[nodiscard]] inline CResult<std::string> tryReadRequiredTextName(std::istream& in, std::size_t max) {
    return detail::read_text_name<true>(in, max);
}
/// Emit the canonical bare or quoted spelling. Invalid lengths fail before
/// writing any bytes; an external stream failure may leave a partial prefix.
[[nodiscard]] inline CResult<std::monostate> tryWriteTextName(std::ostream& out,
                                                            std::string_view name,
                                                            std::size_t max) {
    using Result = CResult<std::monostate>;
    if (name.empty() || name.size() > max)
        return Result::failure(
            std::make_unique<CError>(name.empty() ? ErrorCode::INVALID_TEXT_NAME
                                                 : ErrorCode::STRING_LIMIT_EXCEEDED,
                                     "invalid Text name length"),
            {"Text name output"});
    auto result = detail::bare_text_name(name) ? tryWriteBytes(out, name)
                                              : tryWriteQuotedString(out, name);
    if (result.encounteredError())
        return Result::propagateFailure(result, {"Text name output"});
    return result;
}
#if LO6RS_HAS_EXCEPTIONS
namespace detail {
// Transitional adapters for the existing throwing object/graph readers.
inline int text_name_lookahead(std::istream& in) {
    return legacy_result_value(try_text_name_lookahead(in));
}
inline std::optional<std::string> optional_text_name(std::istream& in, std::size_t max) {
    return legacy_result_value(tryReadOptionalTextName(in, max));
}
inline std::string required_text_name(std::istream& in, std::size_t max) {
    return legacy_result_value(tryReadRequiredTextName(in, max));
}
inline void text_name_write(std::ostream& out, std::string_view name, std::size_t max) {
    legacy_result_value(tryWriteTextName(out, name, max));
}
} // namespace detail
#endif
} // namespace lo6rs::serialization
