/** @file
 * @brief Bounded opaque text parsing and lossless candidate comparison.
 */
#pragma once
#include <lo6rs/formats/context.hpp>
#include <lo6rs/formats/numbers.hpp>
#include <sstream>

namespace lo6rs::serialization::detail {
class CGenericParser {
    std::istream& m_in;
    const CContext& m_context;
    std::size_t m_bytes{}, m_nodes{};
    char take() {
        if (m_bytes >= m_context.limits().m_maxString)
            throw CError("opaque value byte limit exceeded");
        ++m_bytes;
        return get(m_in);
    }
    CGenericValue node(CGenericValue::Kind kind) {
        if (m_nodes >= m_context.limits().m_maxCollection)
            throw CError("opaque value node limit exceeded");
        ++m_nodes;
        return {kind, {}, {}};
    }
    CGenericValue group(CGenericValue::Kind kind, char close, std::size_t depth) {
        if (depth >= m_context.limits().m_maxDepth)
            throw CError("opaque value depth limit exceeded");
        auto result = node(kind);
        while (true) {
            int ch = m_in.peek();
            if (ch == EOF)
                throw CError("truncated opaque value");
            if (ch == close) {
                if (close != ';')
                    take();
                return result;
            }
            if (ch == '}' || ch == ']' || ch == ')')
                throw CError("mismatched opaque delimiter");
            if (ch == '{' || ch == '[' || ch == '(') {
                take();
                result.m_children.push_back(group(ch == '{'   ? CGenericValue::Kind::OBJECT
                                                  : ch == '[' ? CGenericValue::Kind::SEQUENCE
                                                              : CGenericValue::Kind::GROUP,
                                                  ch == '{'   ? '}'
                                                  : ch == '[' ? ']'
                                                              : ')',
                                                  depth + 1));
            } else if (ch == '"') {
                auto q = node(CGenericValue::Kind::QUOTED);
                q.m_spelling += take();
                for (;;) {
                    auto c = take();
                    q.m_spelling += c;
                    if (c == '"')
                        break;
                    if (c == '\\')
                        q.m_spelling += take();
                }
                result.m_children.push_back(std::move(q));
            } else {
                auto text = node(CGenericValue::Kind::FRAGMENT);
                do {
                    text.m_spelling += take();
                    ch = m_in.peek();
                } while (ch != EOF && ch != close && ch != '{' && ch != '[' && ch != '(' &&
                         ch != '}' && ch != ']' && ch != ')' && ch != '"');
                result.m_children.push_back(std::move(text));
            }
        }
    }

public:
    CGenericParser(std::istream& in, const CContext& context) : m_in(in), m_context(context) {}
    CGenericValue parse() {
        m_in >> std::ws;
        auto v = group(CGenericValue::Kind::VALUE, ';', 0);
        if (v.m_children.empty())
            throw CError("empty opaque value");
        return v;
    }
};
// Compare the *values* of decimal tokens without parsing them as floats.
// Normalize sign, significant digits and base-ten exponent. Negative zero
// is kept distinct because a floating candidate can preserve that evidence.
struct CDecimalEvidence {
    bool m_bNegative{};
    memory::String m_digits;
    std::int64_t m_exponent{};
    bool operator==(const CDecimalEvidence&) const = default;
};
inline std::optional<CDecimalEvidence> decimal_evidence(std::string_view token) {
    CDecimalEvidence result;
    if (token.empty())
        return std::nullopt;
    if (token.front() == '-' || token.front() == '+') {
        result.m_bNegative = token.front() == '-';
        token.remove_prefix(1);
    }
    bool point_bool = false;
    std::int64_t fraction = 0;
    // Keep exponent arithmetic bounded even for consumer-supplied large limits.
    constexpr std::int64_t BOUND = 1000000000;
    if (token.size() > static_cast<std::size_t>(BOUND))
        return std::nullopt;
    while (!token.empty()) {
        char ch = token.front();
        if (ch >= '0' && ch <= '9') {
            result.m_digits.push_back(ch);
            if (point_bool)
                ++fraction;
        } else if (ch == '.' && !point_bool) {
            point_bool = true;
        } else {
            break;
        }
        token.remove_prefix(1);
    }
    if (result.m_digits.empty())
        return std::nullopt;
    if (!token.empty()) {
        if (token.front() != 'e' && token.front() != 'E')
            return std::nullopt;
        token.remove_prefix(1);
        if (!token.empty() && token.front() == '+') {
            token.remove_prefix(1);
            if (token.empty() || token.front() < '0' || token.front() > '9')
                return std::nullopt;
        }
        if (token.empty())
            return std::nullopt;
        auto end_ptr = token.data() + token.size();
        auto r = std::from_chars(token.data(), end_ptr, result.m_exponent);
        if (r.ec != std::errc{} || r.ptr != end_ptr || result.m_exponent < -BOUND ||
            result.m_exponent > BOUND)
            return std::nullopt;
    }
    auto first = result.m_digits.find_first_not_of('0');
    if (first == memory::String::npos) {
        result.m_digits = "0";
        result.m_exponent = 0;
        return result;
    }
    auto last = result.m_digits.find_last_not_of('0');
    result.m_exponent += static_cast<std::int64_t>(result.m_digits.size() - 1 - last) - fraction;
    result.m_digits.erase(last + 1);
    result.m_digits.erase(0, first);
    return result;
}
inline bool evidence_space(char ch) {
    return std::string_view(" \t\r\n\v\f").find(ch) != std::string_view::npos;
}
inline bool evidence_delimiter(char ch) {
    return std::string_view("{}[]();,=").find(ch) != std::string_view::npos;
}
inline std::string_view next_evidence_token(std::string_view& text) {
    while (!text.empty() && evidence_space(text.front()))
        text.remove_prefix(1);
    if (text.empty())
        return {};
    std::size_t end = 1;
    if (text.front() == '"') {
        while (end < text.size()) {
            auto ch = text[end++];
            if (ch == '"') {
                auto token = text.substr(0, end);
                text.remove_prefix(end);
                return token;
            }
            if (ch == '\\' && end < text.size())
                ++end;
        }
        throw CError("unterminated candidate evidence string");
    }
    if (!evidence_delimiter(text.front()))
        while (end < text.size() && !evidence_space(text[end]) && !evidence_delimiter(text[end]) &&
               text[end] != '"')
            ++end;
    auto token = text.substr(0, end);
    text.remove_prefix(end);
    return token;
}
inline bool text_candidate_equivalent(const CRuntimeValue&, std::string_view original,
                                      std::string_view witness, const CContext& c) {
    for (;;) {
        auto a = next_evidence_token(original), b = next_evidence_token(witness);
        if (a.empty() || b.empty())
            return a.empty() && b.empty();
        if (a == b)
            continue;
        if (a.front() == '"' && b.front() == '"') {
            std::istringstream left{std::string(a)}, right{std::string(b)};
            if (quoted_read(left, c.limits().m_maxString) ==
                quoted_read(right, c.limits().m_maxString))
                continue;
        } else {
            auto x = decimal_evidence(a), y = decimal_evidence(b);
            if (x && y && *x == *y)
                continue;
        }
        return false;
    }
}
} // namespace lo6rs::serialization::detail
