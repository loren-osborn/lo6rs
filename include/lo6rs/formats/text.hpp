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
    static constexpr std::string_view ID = "text", LABEL = "Readable Text";
    static constexpr bool NAMED_ENUMERATIONS = true;
    static constexpr bool GENERIC_REFERENCE_SCAN = true;
    static int depthSlot() {
        static const int slot = std::ios_base::xalloc();
        return slot;
    }
    static int emptySlot() {
        static const int slot = std::ios_base::xalloc();
        return slot;
    }
    static void line(std::ostream& s) {
        detail::put(s, '\n');
        for (long i = 0; i < s.iword(depthSlot()); ++i)
            detail::literal(s, "    ");
    }
    static void beginWrite(std::ostream& s) {
        detail::put(s, '{');
        ++s.iword(depthSlot());
    }
    static void endWrite(std::ostream& s) {
        --s.iword(depthSlot());
        line(s);
        detail::put(s, '}');
    }
    static void fieldWrite(std::ostream& s, std::string_view name) {
        line(s);
        detail::quoted_write(s, name);
        detail::literal(s, " = ");
    }
    static void fieldEndWrite(std::ostream& s) {
        detail::put(s, ';');
    }
    static void writePreservedHeader(std::ostream& s, std::string_view key,
                                     std::string_view spelling, const CContext& c) {
        validatePreservedHeader(key, spelling, c);
        line(s);
        detail::literal(s, spelling);
    }
    static const CNamedFieldLayoutCodec& layoutCodec() {
        static const CNamedFieldLayoutCodec codec{
            &readLayoutSpace,
            &beginWrite,
            [](std::ostream& s, std::string_view key, std::string_view prefix,
               std::string_view spelling, const CContext& c) {
                writeLayoutSpace(s, prefix, c);
                if (spelling.empty()) {
                    detail::quoted_write(s, key);
                    detail::literal(s, " = ");
                } else {
                    validatePreservedHeader(key, spelling, c);
                    detail::literal(s, spelling);
                }
            },
            &fieldEndWrite,
            [](std::ostream& s, std::string_view closing, const CContext& c) {
                --s.iword(depthSlot());
                writeLayoutSpace(s, closing, c);
                detail::put(s, '}');
            },
            &fieldWrite};
        return codec;
    }
    static void sequenceBeginWrite(std::ostream& s, std::size_t) {
        detail::put(s, '[');
        ++s.iword(depthSlot());
        s.iword(emptySlot()) = 1;
    }
    static void sequenceItemBeginWrite(std::ostream& s) {
        s.iword(emptySlot()) = 0;
        line(s);
    }
    static void sequenceItemWrite(std::ostream& s) {
        s.iword(emptySlot()) = 0;
        detail::put(s, ';');
    }
    static void sequenceEndWrite(std::ostream& s) {
        --s.iword(depthSlot());
        if (!s.iword(emptySlot()))
            line(s);
        detail::put(s, ']');
        s.iword(emptySlot()) = 0;
    }
    // The count is unused whenever sequence_has_item is present.
    static std::size_t sequenceBeginRead(std::istream& s) {
        detail::expect(s, '[');
        return 0;
    }
    static bool sequenceHasItem(std::istream& s) {
        s >> std::ws;
        if (s.peek() == EOF)
            throw CError("truncated sequence");
        return s.peek() != ']';
    }
    static void treeClassWrite(std::ostream& s, std::string_view name, const CContext& c) {
        if (name.size() > c.limits().m_maxString)
            throw CError("tree class name limit exceeded");
        stringWrite(s, name);
        if (!name.empty())
            detail::put(s, ' ');
    }
    static std::string treeClassRead(std::istream& s, const CContext& c) {
        return stringRead(s, c.limits().m_maxString);
    }
    static void treeFinishWrite(std::ostream& s) {
        detail::put(s, '\n');
    }
    static void treeSectionSeparatorRead(std::istream& s) {
        s >> std::ws;
    }
    static const CInlineGraphFraming& inlineGraphCodec();
    static void writeGeneric(std::ostream&, const CGenericValue&, const CContext&);
};
namespace detail {
inline const CTextSyntax& text_syntax(const CContext& c) {
    static const CTextSyntax native;
    return detail::context_execution(c).m_pStreamTextSyntax
               ? *detail::context_execution(c).m_pStreamTextSyntax
               : native;
}
inline void text_line(std::ostream& s, const CContext& c) {
    put(s, '\n');
    const auto& syntax = text_syntax(c);
    for (long i = 0; i < s.iword(CText::depthSlot()); ++i)
        literal(s, syntax.m_indentation);
}
inline void text_object_begin(std::ostream& s, const CContext& c) {
    put(s, text_syntax(c).m_objectOpen);
    ++s.iword(CText::depthSlot());
}
inline void text_object_end(std::ostream& s, const CContext& c) {
    --s.iword(CText::depthSlot());
    text_line(s, c);
    put(s, text_syntax(c).m_objectClose);
}
inline void text_object_field(std::ostream& s, std::string_view name, const CContext& c) {
    text_line(s, c);
    quoted_write(s, name);
    put(s, ' ');
    put(s, text_syntax(c).m_assignment);
    put(s, ' ');
}
inline std::optional<CFieldHeader> text_object_header(std::istream& in, const CContext& c) {
    const auto& syntax = text_syntax(c);
    if (syntax.nativeGrammar())
        return CText::nextFieldHeader(in, c);
    in >> std::ws;
    if (in.peek() == syntax.m_objectClose)
        return std::nullopt;
    auto name = quoted_read(in, c.limits().m_maxString);
    if (name.empty())
        throw CError("empty field name");
    expect(in, syntax.m_assignment);
    return CFieldHeader{std::move(name), {}};
}
} // namespace detail
} // namespace lo6rs::serialization

#include <lo6rs/detail/merge_text_graph.hpp>
