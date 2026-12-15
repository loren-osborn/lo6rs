/** @file
 * @brief Result-native Text object and preserved field framing.
 */
#pragma once
#include <lo6rs/formats/text_evidence.hpp>
#include <lo6rs/formats/text_layout.hpp>
#include <locale>

namespace lo6rs::serialization::detail {
// Shared by the native field table and the temporary static format facades.
// LegacyText has fixed tokens; Text can use a configured lexical vocabulary.
template <bool Legacy> struct CNativeTextFields {
    using Status = CResult<std::monostate>;
    using Header = CResult<std::optional<CFieldHeader>>;
    using Key = CResult<std::optional<std::string>>;
    static const CTextSyntax& syntax(const CContext& c) {
        if constexpr (Legacy) {
            static const CTextSyntax native;
            return native;
        } else
            return text_syntax(c);
    }
    static Status beginWrite(std::ostream& out, const CContext& c, CCallStackDebugContext& ctx) {
        if constexpr (Legacy)
            return write_bytes_impl(out, "{\n", ctx);
        else {
            auto depth = out.iword(text_depth_slot());
            if (depth < 0 || depth == std::numeric_limits<long>::max())
                LO6RS_FAIL(ctx, CError("invalid Text indentation depth"));
            auto result = write_byte_impl(out, syntax(c).m_objectOpen, ctx);
            if (result.hasValue())
                out.iword(text_depth_slot()) = depth + 1;
            return result;
        }
    }
    static Status prefix(std::ostream& out, const CContext& c, CCallStackDebugContext& ctx) {
        if constexpr (Legacy)
            return write_bytes_impl(out, "  ", ctx);
        else
            return text_line_impl(out, syntax(c).m_indentation, out.iword(text_depth_slot()), ctx);
    }
    static Status keyWrite(std::ostream& out, std::string_view name, const CContext& c,
                           CCallStackDebugContext& ctx) {
        auto result = write_quoted_string_impl(out, name, ctx);
        if (result.encounteredError())
            return result;
        const char separator[] = {' ', syntax(c).m_assignment, ' '};
        return write_bytes_impl(out, {separator, sizeof(separator)}, ctx);
    }
    static Status fieldWrite(std::ostream& out, std::string_view name, const CContext& c,
                             CCallStackDebugContext& ctx) {
        auto result = prefix(out, c, ctx);
        if (result.encounteredError())
            return result;
        return keyWrite(out, name, c, ctx);
    }
    static Status fieldEndWrite(std::ostream& out, const CContext& c, CCallStackDebugContext& ctx) {
        if constexpr (Legacy)
            return write_bytes_impl(out, ";\n", ctx);
        else
            return write_byte_impl(out, syntax(c).m_separator, ctx);
    }
    static Status endWrite(std::ostream& out, const CContext& c, CCallStackDebugContext& ctx) {
        if constexpr (Legacy)
            return write_bytes_impl(out, "}\n", ctx);
        else {
            auto depth = out.iword(text_depth_slot());
            if (depth <= 0)
                LO6RS_FAIL(ctx, CError("invalid Text indentation depth"));
            auto result = text_line_impl(out, syntax(c).m_indentation, depth - 1, ctx);
            if (result.encounteredError())
                return result;
            auto closing = write_byte_impl(out, syntax(c).m_objectClose, ctx);
            if (closing.hasValue())
                out.iword(text_depth_slot()) = depth - 1;
            return closing;
        }
    }
    static Status beginRead(std::istream& in, const CContext& c, CCallStackDebugContext& ctx) {
        return expect_delimiter_impl(in, syntax(c).m_objectOpen, ctx);
    }
    static Status endRead(std::istream& in, const CContext& c, CCallStackDebugContext& ctx) {
        return expect_delimiter_impl(in, syntax(c).m_objectClose, ctx);
    }
    static Status fieldEndRead(std::istream& in, const CContext& c, CCallStackDebugContext& ctx) {
        return expect_delimiter_impl(in, syntax(c).m_separator, ctx);
    }
    static Status fieldRead(std::istream& in, std::string_view name, const CContext& c,
                            CCallStackDebugContext& ctx) {
        auto key = read_quoted_string_impl(in, std::size_t{4096}, std::string{}, ctx);
        if (key.encounteredError())
            return Status::propagateFailure(key);
        if (key.value() != name)
            LO6RS_FAIL(ctx, CError("unexpected field (expected " + std::string(name) + ")"));
        return expect_delimiter_impl(in, syntax(c).m_assignment, ctx);
    }
    static Key nextField(std::istream& in, const CContext& c, CCallStackDebugContext& ctx) {
        int ch{};
        if (!skip_text_whitespace(in) || !peek_text_token(in, ch))
            LO6RS_FAIL(ctx, byte_read_error(in));
        if (ch == syntax(c).m_objectClose)
            return std::optional<std::string>{};
        auto key = read_quoted_string_impl(in, c.limits().m_maxString, std::string{}, ctx);
        if (key.encounteredError())
            return Key::propagateFailure(key);
        if (key.value().empty())
            LO6RS_FAIL(ctx, CError("empty field name"));
        auto status = expect_delimiter_impl(in, syntax(c).m_assignment, ctx);
        if (status.encounteredError())
            return Key::propagateFailure(status);
        return std::optional{::lo6rs::detail::take_fresh_success(std::move(key))};
    }
    static Header nextHeader(std::istream& in, const CContext& c, CCallStackDebugContext& ctx) {
        CCallStackDebugContext::CFrame frame(ctx, {"Text field header"});
        if (!syntax(c).nativeGrammar()) {
            auto key = nextField(in, c, ctx);
            if (key.encounteredError())
                return Header::propagateFailure(key);
            if (!key.value())
                return std::optional<CFieldHeader>{};
            return std::optional{CFieldHeader{*key.value(), {}}};
        }
        int ch{};
        if (!skip_text_whitespace(in) || !peek_text_token(in, ch))
            LO6RS_FAIL(ctx, byte_read_error(in));
        if (ch == '}')
            return std::optional<CFieldHeader>{};
        CFieldHeader header;
        auto take = [&]() -> CResult<char> {
            if (header.m_spelling.size() >= c.limits().m_maxGraphBytes)
                LO6RS_FAIL(ctx, CError("field header byte limit exceeded"));
            auto result = read_byte_impl(in, ctx);
            if (result.hasValue()) {
                header.m_spelling += result.value();
                frame.setBytesConsumed(header.m_spelling.size());
            }
            return result;
        };
        auto opening = take();
        if (opening.encounteredError())
            return Header::propagateFailure(opening);
        if (opening.value() != '"')
            LO6RS_FAIL(ctx, CError("expected quoted field name"));
        for (;;) {
            auto next = take();
            if (next.encounteredError())
                return Header::propagateFailure(next);
            if (next.value() == '"')
                break;
            if (next.value() == '\\') {
                auto escaped = take();
                if (escaped.encounteredError())
                    return Header::propagateFailure(escaped);
            }
        }
        std::istringstream key_stream(header.m_spelling);
        auto key = read_quoted_string_impl(key_stream, c.limits().m_maxString, std::string{}, ctx);
        if (key.encounteredError())
            return Header::propagateFailure(key);
        header.m_key = ::lo6rs::detail::take_fresh_success(std::move(key));
        if (header.m_key.empty())
            LO6RS_FAIL(ctx, CError("empty field name"));
        auto whitespace = [&]() -> Status {
            const auto& facet = std::use_facet<std::ctype<char>>(in.getloc());
            for (;;) {
                int byte{};
                if (!peek_text_token(in, byte))
                    LO6RS_FAIL(ctx, byte_read_error(in));
                if (byte == EOF || !facet.is(std::ctype_base::space, static_cast<char>(byte)))
                    return std::monostate{};
                auto result = take();
                if (result.encounteredError())
                    return Status::propagateFailure(result);
            }
        };
        auto space = whitespace();
        if (space.encounteredError())
            return Header::propagateFailure(space);
        auto separator = take();
        if (separator.encounteredError())
            return Header::propagateFailure(separator);
        if (separator.value() != '=')
            LO6RS_FAIL(ctx, CError("unexpected field separator"));
        auto trailing = whitespace();
        if (trailing.encounteredError())
            return Header::propagateFailure(trailing);
        return std::optional{std::move(header)};
    }
    static Status validateHeader(std::string_view key, std::string_view spelling,
                                 const CContext& c, CCallStackDebugContext& ctx) {
        std::istringstream check{std::string(spelling)};
        // Preserved spelling is a native grammar capability, not a custom token grammar.
        auto header = CNativeTextFields<true>::nextHeader(check, c, ctx);
        if (header.encounteredError())
            return Status::propagateFailure(header);
        if (!header.value() || header.value()->m_key != key ||
            header.value()->m_spelling != spelling || check.rdbuf()->sgetc() != EOF)
            LO6RS_FAIL(ctx, CError("invalid preserved field header"));
        return std::monostate{};
    }
    static Status writeHeader(std::ostream& out, std::string_view key, std::string_view spelling,
                              const CContext& c, CCallStackDebugContext& ctx) {
        auto status = validateHeader(key, spelling, c, ctx);
        if (status.encounteredError())
            return status;
        auto leading = prefix(out, CContext{}, ctx);
        if (leading.encounteredError())
            return leading;
        return write_bytes_impl(out, spelling, ctx);
    }
    static CResult<std::string> readSpace(std::istream& in, std::size_t budget,
                                          CCallStackDebugContext& ctx) {
        std::string result;
        const auto& facet = std::use_facet<std::ctype<char>>(in.getloc());
        if (!input_configuration_supported(in))
            LO6RS_FAIL(ctx, byte_read_error(in));
        for (;;) {
            int byte{};
            if (!peek_text_token(in, byte))
                LO6RS_FAIL(ctx, byte_read_error(in));
            if (byte == EOF || !facet.is(std::ctype_base::space, static_cast<char>(byte)))
                return result;
            if (result.size() >= budget)
                LO6RS_FAIL(ctx, CError("field layout byte limit exceeded"));
            auto next = read_byte_impl(in, ctx);
            if (next.encounteredError())
                return CResult<std::string>::propagateFailure(next);
            result += next.value();
        }
    }
    static Status writeSpace(std::ostream& out, std::string_view space, const CContext& c,
                             CCallStackDebugContext& ctx) {
        if (space.size() > c.limits().m_maxGraphBytes)
            LO6RS_FAIL(ctx, CError("field layout byte limit exceeded"));
        const auto& facet = std::use_facet<std::ctype<char>>(out.getloc());
        for (char ch : space)
            if (!facet.is(std::ctype_base::space, ch))
                LO6RS_FAIL(ctx, CError("invalid preserved field spacing"));
        return write_bytes_impl(out, space, ctx);
    }
    // Layout replay is fixed native grammar, even when a surrounding context
    // also supplies a lexical vocabulary. The captured layout owns its tokens.
    static Status layoutBegin(std::ostream& out, CCallStackDebugContext& ctx) {
        if constexpr (Legacy)
            return write_byte_impl(out, '{', ctx);
        else
            return beginWrite(out, CContext{}, ctx);
    }
    static Status layoutField(std::ostream& out, std::string_view name, std::string_view space,
                              std::string_view spelling, const CContext& c,
                              CCallStackDebugContext& ctx) {
        if (!spelling.empty()) {
            auto valid = validateHeader(name, spelling, c, ctx);
            if (valid.encounteredError())
                return valid;
        }
        auto leading = writeSpace(out, space, c, ctx);
        if (leading.encounteredError())
            return leading;
        if (spelling.empty())
            return keyWrite(out, name, CContext{}, ctx);
        return write_bytes_impl(out, spelling, ctx);
    }
    static Status layoutFieldEnd(std::ostream& out, CCallStackDebugContext& ctx) {
        return write_byte_impl(out, ';', ctx);
    }
    static Status layoutEnd(std::ostream& out, std::string_view closing, const CContext& c,
                            CCallStackDebugContext& ctx) {
        if constexpr (!Legacy) {
            if (out.iword(text_depth_slot()) <= 0)
                LO6RS_FAIL(ctx, CError("invalid Text indentation depth"));
        }
        auto space = writeSpace(out, closing, c, ctx);
        if (space.encounteredError())
            return space;
        if constexpr (Legacy)
            return write_bytes_impl(out, "}\n", ctx);
        else {
            auto end = write_byte_impl(out, '}', ctx);
            if (end.hasValue())
                --out.iword(text_depth_slot());
            return end;
        }
    }
    static Status layoutNewField(std::ostream& out, std::string_view name,
                                 CCallStackDebugContext& ctx) {
        return fieldWrite(out, name, CContext{}, ctx);
    }

};
} // namespace lo6rs::serialization::detail
