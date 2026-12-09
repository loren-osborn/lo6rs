/** @file
 * @brief Native Text names with bare identifier and quoted spellings.
 */
#pragma once
#include <lo6rs/formats/byte_io.hpp>
#include <locale>
#include <optional>

namespace lo6rs::serialization::detail {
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
inline int text_name_lookahead(std::istream& in) {
    if (!in)
        throw CError("Text name source is not readable");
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
inline std::optional<std::string> optional_text_name(std::istream& in, std::size_t max) {
    auto ch = text_name_lookahead(in);
    if (ch == '"') {
        auto name = quoted_read(in, max);
        if (name.empty())
            throw CError("empty Text name");
        return name;
    }
    if (!text_name_start(ch))
        return std::nullopt;
    std::string name;
    auto* buffer_ptr = in.rdbuf();
    while (text_name_continue(ch)) {
        if (name.size() == max)
            throw CError("Text name exceeds string limit");
        name.push_back(static_cast<char>(buffer_ptr->sbumpc()));
        ch = buffer_ptr->sgetc();
    }
    return name;
}
inline std::string required_text_name(std::istream& in, std::size_t max) {
    auto name = optional_text_name(in, max);
    if (!name)
        throw CError("missing Text name");
    return std::move(*name);
}
inline void text_name_write(std::ostream& out, std::string_view name, std::size_t max) {
    if (name.empty() || name.size() > max)
        throw CError("invalid Text name length");
    if (bare_text_name(name))
        literal(out, name);
    else
        quoted_write(out, name);
}
} // namespace lo6rs::serialization::detail
