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
    CResult<char> take(CCallStackDebugContext& context) {
        if (m_bytes >= m_context.limits().m_maxString)
            LO6RS_FAIL(context, CError("opaque value byte limit exceeded"));
        auto result = read_byte_impl(m_in, context);
        if (result.hasValue())
            ++m_bytes;
        return result;
    }
    CResult<CGenericValue> node(CGenericValue::Kind kind, CCallStackDebugContext& context) {
        if (m_nodes >= m_context.limits().m_maxCollection)
            LO6RS_FAIL(context, CError("opaque value node limit exceeded"));
        ++m_nodes;
        return CGenericValue{kind, {}, {}};
    }
    CResult<CGenericValue> group(CGenericValue::Kind kind, char close, std::size_t depth,
                                CCallStackDebugContext& context) {
        using Result = CResult<CGenericValue>;
        if (depth >= m_context.limits().m_maxDepth)
            LO6RS_FAIL(context, CError("opaque value depth limit exceeded"));
        auto created = node(kind, context);
        if (created.encounteredError())
            return created;
        auto result = ::lo6rs::detail::take_fresh_success(std::move(created));
        while (true) {
            int ch{};
            if (!peek_text_token(m_in, ch))
                LO6RS_FAIL(context, byte_read_error(m_in));
            if (ch == EOF)
                LO6RS_FAIL(context, CError("truncated opaque value"));
            if (ch == close) {
                if (close != ';') {
                    auto consumed = take(context);
                    if (consumed.encounteredError())
                        return Result::propagateFailure(consumed);
                }
                return result;
            }
            if (ch == '}' || ch == ']' || ch == ')')
                LO6RS_FAIL(context, CError("mismatched opaque delimiter"));
            if (ch == '{' || ch == '[' || ch == '(') {
                auto consumed = take(context);
                if (consumed.encounteredError())
                    return Result::propagateFailure(consumed);
                auto child = group(ch == '{'   ? CGenericValue::Kind::OBJECT
                                   : ch == '[' ? CGenericValue::Kind::SEQUENCE
                                               : CGenericValue::Kind::GROUP,
                                   ch == '{' ? '}' : ch == '[' ? ']' : ')', depth + 1, context);
                if (child.encounteredError())
                    return child;
                result.m_children.push_back(::lo6rs::detail::take_fresh_success(std::move(child)));
            } else {
                auto child = node(ch == '"' ? CGenericValue::Kind::QUOTED
                                            : CGenericValue::Kind::FRAGMENT, context);
                if (child.encounteredError())
                    return child;
                auto text = ::lo6rs::detail::take_fresh_success(std::move(child));
                auto append = [&]() -> CResult<char> {
                    auto consumed = take(context);
                    if (consumed.hasValue())
                        text.m_spelling += consumed.value();
                    return consumed;
                };
                if (ch == '"') {
                    auto opening = append();
                    if (opening.encounteredError())
                        return Result::propagateFailure(opening);
                    for (;;) {
                        auto c = append();
                        if (c.encounteredError())
                            return Result::propagateFailure(c);
                        if (c.value() == '"')
                            break;
                        if (c.value() == '\\') {
                            auto escaped = append();
                            if (escaped.encounteredError())
                                return Result::propagateFailure(escaped);
                        }
                    }
                } else {
                    do {
                        auto c = append();
                        if (c.encounteredError())
                            return Result::propagateFailure(c);
                        if (!peek_text_token(m_in, ch))
                            LO6RS_FAIL(context, byte_read_error(m_in));
                    } while (ch != EOF && ch != close && ch != '{' && ch != '[' && ch != '(' &&
                             ch != '}' && ch != ']' && ch != ')' && ch != '"');
                }
                result.m_children.push_back(std::move(text));
            }
        }
    }

public:
    CGenericParser(std::istream& in, const CContext& context) : m_in(in), m_context(context) {}
    /// Capture one opaque value without consuming its terminating semicolon.
    /// No partial token tree is published; input is not rewound on failure.
    CResult<CGenericValue> parseImpl(CCallStackDebugContext& context) {
        CCallStackDebugContext::CFrame frame(context, {"opaque Text value"});
        if (!skip_text_whitespace(m_in))
            LO6RS_FAIL(context, byte_read_error(m_in));
        auto v = group(CGenericValue::Kind::VALUE, ';', 0, context);
        if (v.encounteredError())
            return v;
        if (v.value().m_children.empty())
            LO6RS_FAIL(context, CError("empty opaque value"));
        return v;
    }
    [[nodiscard]] CResult<CGenericValue> tryParse() {
        CCallStackDebugContext context;
        return parseImpl(context);
    }
#if LO6RS_HAS_EXCEPTIONS
    // Temporary adapter for the legacy type-erased format contract.
    CGenericValue parse() { return legacy_result_value(tryParse()); }
#endif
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
inline CResult<std::string_view> next_evidence_token_impl(std::string_view& text,
                                                         CCallStackDebugContext& context) {
    while (!text.empty() && evidence_space(text.front()))
        text.remove_prefix(1);
    if (text.empty())
        return std::string_view{};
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
        LO6RS_FAIL(context, CError("unterminated candidate evidence string"));
    }
    if (!evidence_delimiter(text.front()))
        while (end < text.size() && !evidence_space(text[end]) && !evidence_delimiter(text[end]) &&
               text[end] != '"')
            ++end;
    auto token = text.substr(0, end);
    text.remove_prefix(end);
    return token;
}
/// Exact token/value comparison; a mismatch is a successful false result.
/// Unterminated tokens and failed quoted decoding are diagnostic failures.
inline CResult<bool> text_candidate_equivalent_impl(std::string_view original,
                                                   std::string_view witness, const CContext& c,
                                                   CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"compare Text evidence"});
    for (;;) {
        auto left_token = next_evidence_token_impl(original, context);
        if (left_token.encounteredError())
            return CResult<bool>::propagateFailure(left_token);
        auto right_token = next_evidence_token_impl(witness, context);
        if (right_token.encounteredError())
            return CResult<bool>::propagateFailure(right_token);
        auto a = left_token.value(), b = right_token.value();
        if (a.empty() || b.empty())
            return a.empty() && b.empty();
        if (a == b)
            continue;
        if (a.front() == '"' && b.front() == '"') {
            std::istringstream left{std::string(a)}, right{std::string(b)};
            auto x = read_quoted_string_impl(left, c.limits().m_maxString, std::string{}, context);
            if (x.encounteredError())
                return CResult<bool>::propagateFailure(x);
            auto y = read_quoted_string_impl(right, c.limits().m_maxString, std::string{}, context);
            if (y.encounteredError())
                return CResult<bool>::propagateFailure(y);
            if (x.value() == y.value())
                continue;
        } else {
            auto x = decimal_evidence(a), y = decimal_evidence(b);
            if (x && y && *x == *y)
                continue;
        }
        return false;
    }
}
#if LO6RS_HAS_EXCEPTIONS
inline bool text_candidate_equivalent(const CRuntimeValue&, std::string_view original,
                                      std::string_view witness, const CContext& c) {
    CCallStackDebugContext context;
    return legacy_result_value(text_candidate_equivalent_impl(original, witness, c, context));
}
#endif
} // namespace lo6rs::serialization::detail
