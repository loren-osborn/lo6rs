/** @file
 * @brief Default count-free Text grammar and configurable lexical helpers.
 */
#pragma once
#include <lo6rs/formats/identity.hpp>
#include <lo6rs/formats/legacy_text.hpp>

namespace lo6rs::serialization {
// Merge-friendly default text grammar. Count-free sequences
// are an independent capability; consumers can provide their own framing.
struct CText : CLegacyText {
    static constexpr std::string_view id = "text", label = "Readable Text";
    static constexpr bool named_enumerations = true;
    static constexpr bool generic_reference_scan = true;
    static int depth_slot() {
        static const int slot = std::ios_base::xalloc();
        return slot;
    }
    static int empty_slot() {
        static const int slot = std::ios_base::xalloc();
        return slot;
    }
    static void line(std::ostream& s) {
        detail::put(s, '\n');
        for (long i = 0; i < s.iword(depth_slot()); ++i)
            detail::literal(s, "    ");
    }
    static void begin_write(std::ostream& s) {
        detail::put(s, '{');
        ++s.iword(depth_slot());
    }
    static void end_write(std::ostream& s) {
        --s.iword(depth_slot());
        line(s);
        detail::put(s, '}');
    }
    static void field_write(std::ostream& s, std::string_view name) {
        line(s);
        detail::quoted_write(s, name);
        detail::literal(s, " = ");
    }
    static void field_end_write(std::ostream& s) {
        detail::put(s, ';');
    }
    static void write_preserved_header(std::ostream& s, std::string_view key,
                                       std::string_view spelling, const CContext& c) {
        validate_preserved_header(key, spelling, c);
        line(s);
        detail::literal(s, spelling);
    }
    static const CNamedFieldLayoutCodec& layout_codec() {
        static const CNamedFieldLayoutCodec codec{
            &read_layout_space,
            &begin_write,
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
            &field_end_write,
            [](std::ostream& s, std::string_view closing, const CContext& c) {
                --s.iword(depth_slot());
                write_layout_space(s, closing, c);
                detail::put(s, '}');
            },
            &field_write};
        return codec;
    }
    static void sequence_begin_write(std::ostream& s, std::size_t) {
        detail::put(s, '[');
        ++s.iword(depth_slot());
        s.iword(empty_slot()) = 1;
    }
    static void sequence_item_begin_write(std::ostream& s) {
        s.iword(empty_slot()) = 0;
        line(s);
    }
    static void sequence_item_write(std::ostream& s) {
        s.iword(empty_slot()) = 0;
        detail::put(s, ';');
    }
    static void sequence_end_write(std::ostream& s) {
        --s.iword(depth_slot());
        if (!s.iword(empty_slot()))
            line(s);
        detail::put(s, ']');
        s.iword(empty_slot()) = 0;
    }
    // The count is unused whenever sequence_has_item is present.
    static std::size_t sequence_begin_read(std::istream& s) {
        detail::expect(s, '[');
        return 0;
    }
    static bool sequence_has_item(std::istream& s) {
        s >> std::ws;
        if (s.peek() == EOF)
            throw CError("truncated sequence");
        return s.peek() != ']';
    }
    static void tree_class_write(std::ostream& s, std::string_view name, const CContext& c) {
        if (name.size() > c.max_string)
            throw CError("tree class name limit exceeded");
        string_write(s, name);
        if (!name.empty())
            detail::put(s, ' ');
    }
    static std::string tree_class_read(std::istream& s, const CContext& c) {
        return string_read(s, c.max_string);
    }
    static void tree_finish_write(std::ostream& s) {
        detail::put(s, '\n');
    }
    static void tree_section_separator_read(std::istream& s) {
        s >> std::ws;
    }
    static const CInlineGraphFraming& inline_graph_codec();
    static void write_generic(std::ostream&, const CGenericValue&, const CContext&);
};
namespace detail {
inline const CTextSyntax& text_syntax(const CContext& c) {
    static const CTextSyntax native;
    return c.stream_text_syntax ? *c.stream_text_syntax : native;
}
inline void text_line(std::ostream& s, const CContext& c) {
    put(s, '\n');
    const auto& syntax = text_syntax(c);
    for (long i = 0; i < s.iword(CText::depth_slot()); ++i)
        literal(s, syntax.indentation);
}
inline void text_object_begin(std::ostream& s, const CContext& c) {
    put(s, text_syntax(c).object_open);
    ++s.iword(CText::depth_slot());
}
inline void text_object_end(std::ostream& s, const CContext& c) {
    --s.iword(CText::depth_slot());
    text_line(s, c);
    put(s, text_syntax(c).object_close);
}
inline void text_object_field(std::ostream& s, std::string_view name, const CContext& c) {
    text_line(s, c);
    quoted_write(s, name);
    put(s, ' ');
    put(s, text_syntax(c).assignment);
    put(s, ' ');
}
inline std::optional<CFieldHeader> text_object_header(std::istream& in, const CContext& c) {
    const auto& syntax = text_syntax(c);
    if (syntax.native_grammar())
        return CText::next_field_header(in, c);
    in >> std::ws;
    if (in.peek() == syntax.object_close)
        return std::nullopt;
    auto name = quoted_read(in, c.max_string);
    if (name.empty())
        throw CError("empty field name");
    expect(in, syntax.assignment);
    return CFieldHeader{std::move(name), {}};
}
} // namespace detail
// Transitional spelling is a source alias, not a competing format identity.
using MergeText = CText;
} // namespace lo6rs::serialization

#include <lo6rs/detail/merge_text_graph.hpp>
