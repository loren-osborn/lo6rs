/** @file
 * @brief Legacy counted Text grammar, preserved field spelling and scalar encoding.
 */
#pragma once
#include <lo6rs/formats/text_evidence.hpp>
#include <locale>

namespace lo6rs::serialization {
// Explicit old counted grammar for consumers that need to import legacy data.
struct CLegacyText {
    static constexpr std::string_view id = "legacy-text", label = "Legacy counted text";
    static constexpr bool human_readable = true;
    // Generic values can be read at both named-field and sequence-item boundaries.
    static constexpr bool generic_reference_scan = true;
    static void begin_write(std::ostream& s) {
        detail::literal(s, "{\n");
    }
    static void end_write(std::ostream& s) {
        detail::literal(s, "}\n");
    }
    static void field_write(std::ostream& s, std::string_view n) {
        detail::literal(s, "  ");
        detail::quoted_write(s, n);
        detail::literal(s, " = ");
    }
    static void field_end_write(std::ostream& s) {
        detail::literal(s, ";\n");
    }
    static void begin_read(std::istream& s) {
        detail::expect(s, '{');
    }
    static void end_read(std::istream& s) {
        detail::expect(s, '}');
    }
    static void field_read(std::istream& s, std::string_view n) {
        if (detail::quoted_read(s, 4096) != n)
            throw CError("unexpected field (expected " + std::string(n) + ")");
        detail::expect(s, '=');
    }
    static void field_end_read(std::istream& s) {
        detail::expect(s, ';');
    }
    static std::optional<std::string> next_field(std::istream& s, const CContext& c) {
        s >> std::ws;
        if (s.peek() == '}')
            return std::nullopt;
        auto key = detail::quoted_read(s, c.max_string);
        if (key.empty())
            throw CError("empty field name");
        detail::expect(s, '=');
        return key;
    }
    // Preserve the lexical key and separator of an opaque field, excluding
    // outer indentation. This consumes only the header, never the value.
    static std::optional<CFieldHeader> next_field_header(std::istream& s, const CContext& c) {
        s >> std::ws;
        if (s.peek() == '}')
            return std::nullopt;
        CFieldHeader result;
        auto take = [&] {
            if (result.spelling.size() >= c.max_graph_bytes)
                throw CError("field header byte limit exceeded");
            auto ch = detail::get(s);
            result.spelling += ch;
            return ch;
        };
        if (take() != '"')
            throw CError("expected quoted field name");
        for (;;) {
            auto ch = take();
            if (ch == '"')
                break;
            if (ch == '\\')
                take();
        }
        {
            std::istringstream key(result.spelling);
            result.key = detail::quoted_read(key, c.max_string);
        }
        if (result.key.empty())
            throw CError("empty field name");
        auto whitespace = [&] {
            while (s.peek() != EOF && std::use_facet<std::ctype<char>>(s.getloc())
                                          .is(std::ctype_base::space, static_cast<char>(s.peek())))
                take();
        };
        whitespace();
        if (take() != '=')
            throw CError("unexpected field separator");
        whitespace();
        return result;
    }
    static void validate_preserved_header(std::string_view key, std::string_view spelling,
                                          const CContext& c) {
        // Re-parse before emitting so arbitrary GenericData cannot inject a
        // field or change the identity encoded in the preserved header.
        std::istringstream check{std::string(spelling)};
        auto header = next_field_header(check, c);
        if (!header || header->key != key || header->spelling != spelling || check.peek() != EOF)
            throw CError("invalid preserved field header");
    }
    static void write_preserved_header(std::ostream& s, std::string_view key,
                                       std::string_view spelling, const CContext& c) {
        validate_preserved_header(key, spelling, c);
        detail::literal(s, "  ");
        detail::literal(s, spelling);
    }
    static std::string read_layout_space(std::istream& s, std::size_t budget) {
        std::string result;
        auto& facet = std::use_facet<std::ctype<char>>(s.getloc());
        while (s.peek() != EOF && facet.is(std::ctype_base::space, static_cast<char>(s.peek()))) {
            if (result.size() >= budget)
                throw CError("field layout byte limit exceeded");
            result += detail::get(s);
        }
        return result;
    }
    static void write_layout_space(std::ostream& s, std::string_view space, const CContext& c) {
        if (space.size() > c.max_graph_bytes)
            throw CError("field layout byte limit exceeded");
        auto& facet = std::use_facet<std::ctype<char>>(s.getloc());
        for (char ch : space)
            if (!facet.is(std::ctype_base::space, ch))
                throw CError("invalid preserved field spacing");
        detail::literal(s, space);
    }
    static const CNamedFieldLayoutCodec& layout_codec() {
        static const CNamedFieldLayoutCodec codec{
            &read_layout_space, [](std::ostream& s) { detail::put(s, '{'); },
            [](std::ostream& s, std::string_view key, std::string_view prefix,
               std::string_view spelling, const CContext& c) {
                write_layout_space(s, prefix, c);
                if (spelling.empty()) {
                    detail::quoted_write(s, key);
                    detail::literal(s, " = ");
                } else {
                    validate_preserved_header(key, spelling, c);
                    detail::literal(s, spelling);
                }
            },
            [](std::ostream& s) { detail::put(s, ';'); },
            [](std::ostream& s, std::string_view closing, const CContext& c) {
                write_layout_space(s, closing, c);
                end_write(s);
            }};
        return codec;
    }
    static CGenericValue read_generic(std::istream& s, const CContext& c) {
        return detail::CGenericParser(s, c).parse();
    }
    static bool complete_generic_value(std::istream& s) {
        if (s.fail())
            return false;
        if (!s.eof())
            s >> std::ws;
        return !s.bad() && s.rdbuf()->sgetc() == EOF;
    }
    static void write_generic(std::ostream& s, const CGenericValue& value, const CContext& c) {
        auto text = value.render();
        if (text.size() > c.max_string)
            throw CError("opaque value byte limit exceeded");
        std::istringstream check(text + ";");
        (void)read_generic(check, c);
        field_end_read(check);
        if (check.peek() != EOF)
            throw CError("invalid opaque value");
        detail::literal(s, text);
    }
    template <class T> static void scalar_write(std::ostream& s, T v) {
        if constexpr (std::same_as<T, bool>)
            detail::literal(s, v ? "true" : "false");
        else
            detail::number_write(s, v);
    }
    template <class T> static T scalar_read(std::istream& s) {
        if constexpr (std::same_as<T, bool>) {
            auto v = detail::token(s);
            if (v == "true")
                return true;
            if (v == "false")
                return false;
            throw CError("invalid boolean");
        } else
            return detail::number_read<T>(s);
    }
    static void string_write(std::ostream& s, std::string_view v) {
        detail::quoted_write(s, v);
    }
    template <class S> static S string_read_into(std::istream& s, std::size_t max, S v) {
        return detail::quoted_read_into(s, max, std::move(v));
    }
    static std::string string_read(std::istream& s, std::size_t max) {
        return string_read_into(s, max, std::string{});
    }
    static void sequence_begin_write(std::ostream& s, std::size_t n) {
        detail::put(s, '[');
        detail::number_write(s, n);
        detail::put(s, ';');
    }
    static void sequence_item_write(std::ostream& s) {
        detail::put(s, ';');
    }
    static void sequence_end_write(std::ostream& s) {
        detail::put(s, ']');
    }
    static std::size_t sequence_begin_read(std::istream& s) {
        detail::expect(s, '[');
        auto n = detail::number_read<std::size_t>(s);
        detail::expect(s, ';');
        return n;
    }
    static void sequence_item_read(std::istream& s) {
        detail::expect(s, ';');
    }
    static void sequence_end_read(std::istream& s) {
        detail::expect(s, ']');
    }
};
} // namespace lo6rs::serialization
