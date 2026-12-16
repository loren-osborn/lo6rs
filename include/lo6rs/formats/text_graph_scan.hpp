/** @file
 * @brief Result-native structural discovery and opaque replay for inline Text graphs.
 */
#pragma once
#include <lo6rs/formats/text_graph_reference.hpp>
#include <sstream>

namespace lo6rs::serialization::detail {
// This is the physical format's structural discovery pass, not a reflected
// property parser. Typed class/address pairs are reserved grammar. Quoted
// strings and balanced ordinary values retain their lexical bytes.
class CMergeGraphScanner {
    using Status = CResult<std::monostate>;
    using Records = CResult<memory::Vector<CInlineGraphRecord>>;
    std::istream& m_in;
    const CContext& m_context;
    memory::Vector<CInlineGraphRecord> m_records;
    memory::UnorderedMap<std::string, std::string> m_names;
    memory::UnorderedMap<std::string, std::size_t> m_definitions;
    bool m_bReading;

    CResult<int> peek(CCallStackDebugContext& ctx) {
        int ch;
        if (!input_configuration_supported(m_in) || !peek_text_token(m_in, ch))
            LO6RS_FAIL(ctx, byte_read_error(m_in));
        return ch;
    }
    Status copyByte(std::ostream& out, CCallStackDebugContext& ctx) {
        char ch;
        if (!read_byte(m_in, ch))
            LO6RS_FAIL(ctx, byte_read_error(m_in));
        return write_byte_impl(out, ch, ctx);
    }
    CResult<std::string> quotedSpelling(CCallStackDebugContext& ctx) {
        std::string raw;
        auto take = [&]() -> CResult<char> {
            if (raw.size() >= m_context.limits().m_maxGraphBytes)
                LO6RS_FAIL(ctx, CError("graph quoted token limit exceeded"));
            char ch;
            if (!read_byte(m_in, ch))
                LO6RS_FAIL(ctx, byte_read_error(m_in));
            raw += ch;
            return ch;
        };
        auto open = take();
        if (open.encounteredError())
            return CResult<std::string>::propagateFailure(open);
        if (open.value() != '"')
            LO6RS_FAIL(ctx, CError("expected quoted graph token"));
        for (;;) {
            auto ch = take();
            if (ch.encounteredError())
                return CResult<std::string>::propagateFailure(ch);
            if (ch.value() == '"')
                return raw;
            if (ch.value() == '\\') {
                auto escaped = take();
                if (escaped.encounteredError())
                    return CResult<std::string>::propagateFailure(escaped);
            }
        }
    }
    Status note(const CInlineGraphReference& ref, CCallStackDebugContext& ctx) {
        if (ref.m_name.empty() || ref.m_identity.empty())
            LO6RS_FAIL(ctx, CError("invalid graph reference"));
        auto [it, inserted] = m_names.emplace(ref.m_identity, ref.m_name);
        if (!inserted && it->second != ref.m_name)
            LO6RS_FAIL(ctx, CError("conflicting class labels for graph identity"));
        if (m_names.size() > m_context.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("graph identity limit exceeded"));
        return std::monostate{};
    }
    bool definitionOpen(int ch) const noexcept {
        return ch == text_syntax(m_context).m_objectOpen ||
               (context_execution(m_context).m_pTextClassBodies && (ch == '(' || ch == '['));
    }
    // Only the opt-in grammar permits a specialized primary body followed by
    // a typed metadata suffix. Capture the entire definition before factories.
    Status captureExtension(std::ostream& body, std::size_t depth, CCallStackDebugContext& ctx) {
        auto space = merge_space_read_impl(m_in, m_context.limits().m_maxGraphBytes, ctx);
        if (space.encounteredError())
            return Status::propagateFailure(space);
        auto following = peek(ctx);
        if (following.encounteredError())
            return Status::propagateFailure(following);
        if (following.value() != '+')
            return std::monostate{};
        auto status = write_bytes_impl(body, space.value(), ctx);
        if (status.encounteredError())
            return status;
        auto plus = copyByte(body, ctx);
        if (plus.encounteredError())
            return plus;
        for (;;) {
            auto ch = peek(ctx);
            if (ch.encounteredError())
                return Status::propagateFailure(ch);
            if (!merge_space(ch.value()))
                break;
            auto space_byte = copyByte(body, ctx);
            if (space_byte.encounteredError())
                return space_byte;
        }
        char open;
        if (!read_byte(m_in, open))
            LO6RS_FAIL(ctx, byte_read_error(m_in));
        if (open != '{')
            LO6RS_FAIL(ctx, CError("expected graph dynamic extension body"));
        auto opening = write_byte_impl(body, open, ctx);
        if (opening.encounteredError())
            return opening;
        return walk(body, '}', depth, ctx);
    }
    Status definition(const CInlineGraphReference& ref, std::size_t depth,
                      CCallStackDebugContext& ctx) {
        CCallStackDebugContext::CFrame frame(
            ctx, {"discover Text graph definition", {}, {}, ref.m_name});
        auto status = note(ref, ctx);
        if (status.encounteredError())
            return status;
        if (m_records.size() >= m_context.limits().m_maxCollection ||
            m_definitions.contains(ref.m_identity))
            LO6RS_FAIL(ctx, CError("duplicate graph definition or node limit exceeded"));
        auto index = m_records.size();
        m_definitions.emplace(ref.m_identity, index);
        m_records.push_back({ref, {}});
        std::ostringstream body;
        char open;
        if (!read_byte(m_in, open))
            LO6RS_FAIL(ctx, byte_read_error(m_in));
        if (!definitionOpen(open))
            LO6RS_FAIL(ctx, CError("expected graph object body"));
        auto opening = write_byte_impl(body, open, ctx);
        if (opening.encounteredError())
            return opening;
        const auto close = open == '(' ? ')' : open == '[' ? ']' : '}';
        auto body_status = walk(body,
                                context_execution(m_context).m_pTextClassBodies
                                    ? close
                                    : text_syntax(m_context).m_objectClose,
                                depth, ctx);
        if (body_status.encounteredError())
            return body_status;
        if (context_execution(m_context).m_pTextClassBodies) {
            auto extension = captureExtension(body, depth, ctx);
            if (extension.encounteredError())
                return extension;
        }
        m_records[index].m_body = body.str();
        return std::monostate{};
    }
    Status quoted(std::ostream& out, std::size_t depth, CCallStackDebugContext& ctx) {
        auto spelling = quotedSpelling(ctx);
        if (spelling.encounteredError())
            return Status::propagateFailure(spelling);
        auto raw = ::lo6rs::detail::take_fresh_success(std::move(spelling));
        auto space = merge_space_read_impl(m_in, m_context.limits().m_maxGraphBytes, ctx);
        if (space.encounteredError())
            return Status::propagateFailure(space);
        auto next = peek(ctx);
        if (next.encounteredError())
            return Status::propagateFailure(next);
        if (space.value().empty() || next.value() != '0') {
            auto written = write_bytes_impl(out, raw, ctx);
            if (written.encounteredError())
                return written;
            return write_bytes_impl(out, space.value(), ctx);
        }
        char zero;
        if (!read_byte(m_in, zero))
            LO6RS_FAIL(ctx, byte_read_error(m_in));
        auto following = peek(ctx);
        if (following.encounteredError())
            return Status::propagateFailure(following);
        if (following.value() != 'x' && following.value() != 'X') {
            auto written = write_bytes_impl(out, raw, ctx);
            if (written.encounteredError())
                return written;
            auto spacing = write_bytes_impl(out, space.value(), ctx);
            if (spacing.encounteredError())
                return spacing;
            return write_byte_impl(out, zero, ctx);
        }
        raw += space.value();
        raw += zero;
        char prefix;
        if (!read_byte(m_in, prefix))
            LO6RS_FAIL(ctx, byte_read_error(m_in));
        raw += prefix;
        auto id = merge_hex_read_impl(m_in, raw, m_context, ctx);
        if (id.encounteredError())
            return Status::propagateFailure(id);
        std::istringstream name_stream(raw);
        auto name = read_quoted_string_impl(name_stream, m_context.limits().m_maxString,
                                            std::string{}, ctx);
        if (name.encounteredError())
            return Status::propagateFailure(name);
        CInlineGraphReference ref{::lo6rs::detail::take_fresh_success(std::move(name)),
                                  ::lo6rs::detail::take_fresh_success(std::move(id))};
        auto after = merge_space_read_impl(m_in, m_context.limits().m_maxGraphBytes, ctx);
        if (after.encounteredError())
            return Status::propagateFailure(after);
        auto following_ref = peek(ctx);
        if (following_ref.encounteredError())
            return Status::propagateFailure(following_ref);
        if (m_bReading) {
            auto status = note(ref, ctx);
            if (status.encounteredError())
                return status;
            auto written = write_bytes_impl(out, raw, ctx);
            if (written.encounteredError())
                return written;
            // Keep the original whitespace preceding a definition in opaque values.
            auto spacing = write_bytes_impl(out, after.value(), ctx);
            if (spacing.encounteredError())
                return spacing;
            if (definitionOpen(following_ref.value()))
                return definition(ref, depth + 1, ctx);
        } else {
            if (definitionOpen(following_ref.value()))
                LO6RS_FAIL(ctx, CError("opaque value contains an unstaged graph definition"));
            const auto& write = context_execution(m_context).m_writeOpaqueGraphReference;
            if (!write)
                LO6RS_FAIL(ctx, CError("missing opaque graph reference writer"));
            return write(out, ref, raw + after.value(), !after.value().empty(), m_context, ctx);
        }
        return std::monostate{};
    }
    Status walk(std::ostream& out, char close, std::size_t depth, CCallStackDebugContext& ctx) {
        if (depth >= m_context.limits().m_maxDepth)
            LO6RS_FAIL(ctx, CError("graph structural depth limit exceeded"));
        for (;;) {
            auto next = peek(ctx);
            if (next.encounteredError())
                return Status::propagateFailure(next);
            auto ch = next.value();
            if (ch == EOF) {
                if (close)
                    LO6RS_FAIL(ctx, CError("truncated inline graph body"));
                return std::monostate{};
            }
            if (close && ch == close)
                return copyByte(out, ctx);
            if (ch == '}' || ch == ']' || ch == ')')
                LO6RS_FAIL(ctx, CError("mismatched inline graph delimiter"));
            if (ch == '"') {
                auto status = quoted(out, depth, ctx);
                if (status.encounteredError())
                    return status;
            } else if (ch == '{' || ch == '[' || ch == '(') {
                auto status = copyByte(out, ctx);
                if (status.encounteredError())
                    return status;
                auto nested = walk(out, ch == '{' ? '}' : ch == '[' ? ']' : ')', depth + 1, ctx);
                if (nested.encounteredError())
                    return nested;
            } else {
                auto status = copyByte(out, ctx);
                if (status.encounteredError())
                    return status;
            }
        }
    }

public:
    CMergeGraphScanner(std::istream& in, const CContext& c, bool reading_bool)
        : m_in(in), m_context(c), m_bReading(reading_bool) {}
    Records documentImpl(CCallStackDebugContext& ctx) {
        CCallStackDebugContext::CFrame frame(ctx, {"discover Text graph document"});
        auto root = merge_reference_read_impl(m_in, m_context, ctx);
        if (root.encounteredError())
            return Records::propagateFailure(root);
        if (!skip_text_whitespace(m_in))
            LO6RS_FAIL(ctx, byte_read_error(m_in));
        auto status = definition(root.value(), 0, ctx);
        if (status.encounteredError())
            return Records::propagateFailure(status);
        for (auto& [id, name] : m_names)
            if (!m_definitions.contains(id))
                LO6RS_FAIL(ctx, CError("unresolved typed graph reference: " + id));
        return std::move(m_records);
    }
    Status opaqueImpl(std::ostream& out, CCallStackDebugContext& ctx) {
        CCallStackDebugContext::CFrame frame(ctx, {"replay opaque Text graph value"});
        return walk(out, 0, 0, ctx);
    }
};
} // namespace lo6rs::serialization::detail
