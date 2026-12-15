/** @file
 * @brief Legacy counted Text grammar, preserved field spelling and scalar encoding.
 */
#pragma once
#include <lo6rs/formats/text_evidence.hpp>
#include <lo6rs/formats/text_sequence.hpp>
#include <locale>

namespace lo6rs::serialization {
// Explicit old counted grammar for consumers that need to import legacy data.
struct CLegacyText {
    static constexpr std::string_view ID = "legacy-text", LABEL = "Legacy counted text";
    static constexpr bool HUMAN_READABLE = true;
    // Generic values can be read at both named-field and sequence-item boundaries.
    static constexpr bool GENERIC_REFERENCE_SCAN = true;
    static void beginWrite(std::ostream& s) {
        detail::literal(s, "{\n");
    }
    static void endWrite(std::ostream& s) {
        detail::literal(s, "}\n");
    }
    static void fieldWrite(std::ostream& s, std::string_view n) {
        detail::literal(s, "  ");
        detail::quoted_write(s, n);
        detail::literal(s, " = ");
    }
    static void fieldEndWrite(std::ostream& s) {
        detail::literal(s, ";\n");
    }
    static void beginRead(std::istream& s) {
        detail::expect(s, '{');
    }
    static void endRead(std::istream& s) {
        detail::expect(s, '}');
    }
    static void fieldRead(std::istream& s, std::string_view n) {
        if (detail::quoted_read(s, 4096) != n)
            throw CError("unexpected field (expected " + std::string(n) + ")");
        detail::expect(s, '=');
    }
    static void fieldEndRead(std::istream& s) {
        detail::expect(s, ';');
    }
    static std::optional<std::string> nextField(std::istream& s, const CContext& c) {
        s >> std::ws;
        if (s.peek() == '}')
            return std::nullopt;
        auto key = detail::quoted_read(s, c.limits().m_maxString);
        if (key.empty())
            throw CError("empty field name");
        detail::expect(s, '=');
        return key;
    }
    // Preserve the lexical key and separator of an opaque field, excluding
    // outer indentation. This consumes only the header, never the value.
    static std::optional<CFieldHeader> nextFieldHeader(std::istream& s, const CContext& c) {
        s >> std::ws;
        if (s.peek() == '}')
            return std::nullopt;
        CFieldHeader result;
        auto take = [&] {
            if (result.m_spelling.size() >= c.limits().m_maxGraphBytes)
                throw CError("field header byte limit exceeded");
            auto ch = detail::get(s);
            result.m_spelling += ch;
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
            std::istringstream key(result.m_spelling);
            result.m_key = detail::quoted_read(key, c.limits().m_maxString);
        }
        if (result.m_key.empty())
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
    static void validatePreservedHeader(std::string_view key, std::string_view spelling,
                                        const CContext& c) {
        // Re-parse before emitting so arbitrary GenericData cannot inject a
        // field or change the identity encoded in the preserved header.
        std::istringstream check{std::string(spelling)};
        auto header = nextFieldHeader(check, c);
        if (!header || header->m_key != key || header->m_spelling != spelling ||
            check.peek() != EOF)
            throw CError("invalid preserved field header");
    }
    static void writePreservedHeader(std::ostream& s, std::string_view key,
                                     std::string_view spelling, const CContext& c) {
        validatePreservedHeader(key, spelling, c);
        detail::literal(s, "  ");
        detail::literal(s, spelling);
    }
    static std::string readLayoutSpace(std::istream& s, std::size_t budget) {
        std::string result;
        auto& facet = std::use_facet<std::ctype<char>>(s.getloc());
        while (s.peek() != EOF && facet.is(std::ctype_base::space, static_cast<char>(s.peek()))) {
            if (result.size() >= budget)
                throw CError("field layout byte limit exceeded");
            result += detail::get(s);
        }
        return result;
    }
    static void writeLayoutSpace(std::ostream& s, std::string_view space, const CContext& c) {
        if (space.size() > c.limits().m_maxGraphBytes)
            throw CError("field layout byte limit exceeded");
        auto& facet = std::use_facet<std::ctype<char>>(s.getloc());
        for (char ch : space)
            if (!facet.is(std::ctype_base::space, ch))
                throw CError("invalid preserved field spacing");
        detail::literal(s, space);
    }
    static const CNamedFieldLayoutCodec& layoutCodec() {
        static const CNamedFieldLayoutCodec codec{
            &readLayoutSpace, [](std::ostream& s) { detail::put(s, '{'); },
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
            [](std::ostream& s) { detail::put(s, ';'); },
            [](std::ostream& s, std::string_view closing, const CContext& c) {
                writeLayoutSpace(s, closing, c);
                endWrite(s);
            }};
        return codec;
    }
    static CGenericValue readGeneric(std::istream& s, const CContext& c) {
        return detail::CGenericParser(s, c).parse();
    }
    static bool completeGenericValue(std::istream& s) {
        if (s.fail())
            return false;
        if (!s.eof())
            s >> std::ws;
        return !s.bad() && s.rdbuf()->sgetc() == EOF;
    }
    static void writeGeneric(std::ostream& s, const CGenericValue& value, const CContext& c) {
        auto text = value.render();
        if (text.size() > c.limits().m_maxString)
            throw CError("opaque value byte limit exceeded");
        std::istringstream check(text + ";");
        (void)readGeneric(check, c);
        fieldEndRead(check);
        if (check.peek() != EOF)
            throw CError("invalid opaque value");
        detail::literal(s, text);
    }
    template <class T> static void scalarWrite(std::ostream& s, T v) {
        if constexpr (std::same_as<T, bool>)
            detail::legacy_result_value(tryWriteTextBoolean(s, v));
        else
            detail::number_write(s, v);
    }
    template <class T> static T scalarRead(std::istream& s) {
        if constexpr (std::same_as<T, bool>)
            return detail::legacy_result_value(tryReadTextBoolean(s));
        else
            return detail::number_read<T>(s);
    }
    static void stringWrite(std::ostream& s, std::string_view v) {
        detail::quoted_write(s, v);
    }
    template <class S> static S stringReadInto(std::istream& s, std::size_t max, S v) {
        return detail::quoted_read_into(s, max, std::move(v));
    }
    static std::string stringRead(std::istream& s, std::size_t max) {
        return stringReadInto(s, max, std::string{});
    }
    static void sequenceBeginWrite(std::ostream& s, std::size_t n) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(detail::CNativeTextSequence<true>::instance().beginWriteImpl(s, n, CContext{}, context));
    }
    static void sequenceItemWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(detail::CNativeTextSequence<true>::instance().itemEndWriteImpl(s, CContext{}, context));
    }
    static void sequenceEndWrite(std::ostream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(detail::CNativeTextSequence<true>::instance().endWriteImpl(s, CContext{}, context));
    }
    static std::size_t sequenceBeginRead(std::istream& s) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(detail::CNativeTextSequence<true>::instance().beginReadImpl(s, CContext{}, context)).value_or(0);
    }
    static void sequenceItemRead(std::istream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(detail::CNativeTextSequence<true>::instance().itemEndReadImpl(s, CContext{}, context));
    }
    static void sequenceEndRead(std::istream& s) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(detail::CNativeTextSequence<true>::instance().endReadImpl(s, CContext{}, context));
    }
};
} // namespace lo6rs::serialization
