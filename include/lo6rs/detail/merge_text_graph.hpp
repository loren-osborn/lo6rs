#pragma once
// Included by formats/text.hpp after Text's framing contract is declared.
namespace lo6rs::serialization::detail {
inline bool merge_space(int ch) {
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '\f' || ch == '\v';
}
inline std::string merge_space_read(std::istream& in, std::size_t limit) {
    std::string result;
    while (merge_space(in.peek())) {
        if (result.size() >= limit)
            throw CLegacyException("graph whitespace limit exceeded");
        result += get(in);
    }
    return result;
}
inline bool merge_reference_boundary(int ch, const CContext& c) {
    return ch == EOF || merge_space(ch) || ch == text_syntax(c).m_objectOpen || ch == '{' ||
           ch == '}' || ch == ']' || ch == ')' || ch == ';' || ch == ',' ||
           (detail::context_execution(c).m_pTextClassBodies && (ch == '(' || ch == '['));
}
inline std::string merge_hex_read(std::istream& in, std::string& spelling, const CContext& c) {
    std::uint32_t id = 0;
    for (int i = 0; i < 8; ++i) {
        auto ch = get(in);
        spelling += ch;
        unsigned digit;
        if (ch >= '0' && ch <= '9')
            digit = static_cast<unsigned>(ch - '0');
        else if (ch >= 'a' && ch <= 'f')
            digit = static_cast<unsigned>(ch - 'a' + 10);
        else if (ch >= 'A' && ch <= 'F')
            digit = static_cast<unsigned>(ch - 'A' + 10);
        else
            throw CLegacyException("invalid hexadecimal graph identity");
        id = (id << 4) | digit;
    }
    if (!id || !merge_reference_boundary(in.peek(), c))
        throw CLegacyException("zero or malformed hexadecimal graph identity");
    return std::to_string(id);
}
inline CInlineGraphReference merge_reference_read(std::istream& in, const CContext& c) {
    in >> std::ws;
    if (in.peek() == 'n') {
        for (char ch : std::string_view("null"))
            if (get(in) != ch)
                throw CLegacyException("invalid graph null reference");
        if (!merge_reference_boundary(in.peek(), c))
            throw CLegacyException("invalid graph null reference");
        return {};
    }
    auto name = quoted_read(in, c.limits().m_maxString);
    if (name.empty() || !merge_space(in.peek()))
        throw CLegacyException("invalid typed graph reference");
    in >> std::ws;
    if (get(in) != '0')
        throw CLegacyException("missing hexadecimal graph identity");
    auto prefix = get(in);
    if (prefix != 'x' && prefix != 'X')
        throw CLegacyException("missing hexadecimal graph identity");
    std::string spelling;
    return {std::move(name), merge_hex_read(in, spelling, c)};
}
inline void merge_reference_write(std::ostream& out, const CInlineGraphReference& ref,
                                  const CContext& c) {
    if (ref.m_identity.empty()) {
        if (!ref.m_name.empty())
            throw CLegacyException("class on null graph reference");
        literal(out, "null");
        return;
    }
    if (ref.m_name.empty() || ref.m_name.size() > c.limits().m_maxString)
        throw CLegacyException("invalid graph class name");
    quoted_write(out, ref.m_name);
    literal(out, " 0x");
    auto id = address_identity(ref.m_identity);
    constexpr char HEX[] = "0123456789ABCDEF";
    for (int shift = 28; shift >= 0; shift -= 4)
        put(out, HEX[(id >> shift) & 15]);
}
// This is the physical format's structural discovery pass, not a reflected
// property parser. Typed class/address pairs are reserved grammar. Quoted
// strings and balanced ordinary values retain their lexical bytes.
class CMergeGraphScanner {
    std::istream& m_in;
    const CContext& m_context;
    memory::Vector<CInlineGraphRecord> m_records;
    memory::UnorderedMap<std::string, std::string> m_names;
    memory::UnorderedMap<std::string, std::size_t> m_definitions;
    bool m_bReading;
    std::string quotedSpelling() {
        std::string raw;
        auto take = [&] {
            if (raw.size() >= m_context.limits().m_maxGraphBytes)
                throw CLegacyException("graph quoted token limit exceeded");
            auto ch = get(m_in);
            raw += ch;
            return ch;
        };
        if (take() != '"')
            throw CLegacyException("expected quoted graph token");
        for (;;) {
            auto ch = take();
            if (ch == '"')
                return raw;
            if (ch == '\\')
                take();
        }
    }
    void note(const CInlineGraphReference& ref) {
        if (ref.m_name.empty() || ref.m_identity.empty())
            throw CLegacyException("invalid graph reference");
        auto [it, inserted] = m_names.emplace(ref.m_identity, ref.m_name);
        if (!inserted && it->second != ref.m_name)
            throw CLegacyException("conflicting class labels for graph identity");
        if (m_names.size() > m_context.limits().m_maxCollection)
            throw CLegacyException("graph identity limit exceeded");
    }
    bool definitionOpen(int ch) const noexcept {
        return ch == text_syntax(m_context).m_objectOpen ||
               (detail::context_execution(m_context).m_pTextClassBodies &&
                (ch == '(' || ch == '['));
    }
    // Only the opt-in grammar permits a specialized primary body followed by
    // a typed metadata suffix. Capture the entire definition before factories.
    // Non-consuming lookahead leaves a following graph or parent delimiter intact.
    void captureExtension(std::ostream& body, std::size_t depth) {
        auto* buffer_ptr = m_in.rdbuf();
        std::string space;
        while (merge_space(buffer_ptr->sgetc())) {
            if (space.size() >= m_context.limits().m_maxGraphBytes)
                throw CLegacyException("graph extension whitespace limit exceeded");
            space += get(m_in);
        }
        if (buffer_ptr->sgetc() != '+')
            return;
        literal(body, space);
        put(body, get(m_in));
        while (merge_space(buffer_ptr->sgetc()))
            put(body, get(m_in));
        if (get(m_in) != '{')
            throw CLegacyException("expected graph dynamic extension body");
        put(body, '{');
        walk(body, '}', depth);
    }
    void definition(const CInlineGraphReference& ref, std::size_t depth) {
        note(ref);
        if (m_records.size() >= m_context.limits().m_maxCollection ||
            m_definitions.contains(ref.m_identity))
            throw CLegacyException("duplicate graph definition or node limit exceeded");
        auto index = m_records.size();
        m_definitions.emplace(ref.m_identity, index);
        m_records.push_back({ref, {}});
        std::ostringstream body;
        const auto open = get(m_in);
        if (!definitionOpen(open))
            throw CLegacyException("expected graph object body");
        put(body, open);
        const auto close = open == '(' ? ')' : open == '[' ? ']' : '}';
        walk(body,
             detail::context_execution(m_context).m_pTextClassBodies
                 ? close
                 : text_syntax(m_context).m_objectClose,
             depth);
        if (detail::context_execution(m_context).m_pTextClassBodies)
            captureExtension(body, depth);
        m_records[index].m_body = body.str();
    }
    void quoted(std::ostream& out, std::size_t depth) {
        auto raw = quotedSpelling();
        auto space = merge_space_read(m_in, m_context.limits().m_maxGraphBytes);
        if (space.empty() || m_in.peek() != '0') {
            literal(out, raw);
            literal(out, space);
            return;
        }
        auto zero = get(m_in);
        if (m_in.peek() != 'x' && m_in.peek() != 'X') {
            literal(out, raw);
            literal(out, space);
            put(out, zero);
            return;
        }
        raw += space;
        raw += zero;
        raw += get(m_in);
        auto id = merge_hex_read(m_in, raw, m_context);
        std::istringstream name_stream(raw);
        CInlineGraphReference ref{quoted_read(name_stream, m_context.limits().m_maxString),
                                  std::move(id)};
        auto after = merge_space_read(m_in, m_context.limits().m_maxGraphBytes);
        if (m_bReading) {
            note(ref);
            literal(out, raw);
            // Keep the original whitespace preceding a definition in opaque
            // values; a recognized pointer codec ignores it when reading.
            literal(out, after);
            if (definitionOpen(m_in.peek()))
                definition(ref, depth + 1);
        } else {
            if (definitionOpen(m_in.peek()))
                throw CLegacyException("opaque value contains an unstaged graph definition");
            detail::context_execution(m_context).m_writeOpaqueGraphReference(
                out, ref, raw + after, !after.empty(), m_context);
        }
    }
    void walk(std::ostream& out, char close, std::size_t depth) {
        if (depth >= m_context.limits().m_maxDepth)
            throw CLegacyException("graph structural depth limit exceeded");
        for (;;) {
            auto ch = m_in.peek();
            if (ch == EOF) {
                if (close)
                    throw CLegacyException("truncated inline graph body");
                return;
            }
            if (close && ch == close) {
                put(out, get(m_in));
                return;
            }
            if (ch == '}' || ch == ']' || ch == ')')
                throw CLegacyException("mismatched inline graph delimiter");
            if (ch == '"')
                quoted(out, depth);
            else if (ch == '{' || ch == '[' || ch == '(') {
                put(out, get(m_in));
                walk(out, ch == '{' ? '}' : ch == '[' ? ']' : ')', depth + 1);
            } else
                put(out, get(m_in));
        }
    }

public:
    CMergeGraphScanner(std::istream& in, const CContext& c, bool reading_bool)
        : m_in(in), m_context(c), m_bReading(reading_bool) {}
    memory::Vector<CInlineGraphRecord> document() {
        auto root = merge_reference_read(m_in, m_context);
        m_in >> std::ws;
        definition(root, 0);
        for (auto& [id, name] : m_names)
            if (!m_definitions.contains(id))
                throw CLegacyException("unresolved typed graph reference: " + id);
        return std::move(m_records);
    }
    void opaque(std::ostream& out) {
        walk(out, 0, 0);
    }
};
} // namespace lo6rs::serialization::detail
namespace lo6rs::serialization {
inline const CInlineGraphFraming& CText::inlineGraphCodec() {
    static const CInlineGraphFraming codec{
        &detail::merge_reference_write, &detail::merge_reference_read,
        [](std::ostream& out) { detail::put(out, ' '); },
        [](std::istream& in, const CContext& c) {
            return detail::CMergeGraphScanner(in, c, true).document();
        }};
    return codec;
}
inline void CText::writeGeneric(std::ostream& out, const CGenericValue& value, const CContext& c) {
    if (!detail::context_execution(c).m_writeOpaqueGraphReference) {
        CLegacyText::writeGeneric(out, value, c);
        return;
    }
    // Retain existing generic-value validation, then expand only reserved
    // class/address pairs through the graph's identity-aware writer.
    std::ostringstream checked;
    CLegacyText::writeGeneric(checked, value, c);
    std::istringstream in(checked.str());
    detail::CMergeGraphScanner(in, c, false).opaque(out);
}
} // namespace lo6rs::serialization
