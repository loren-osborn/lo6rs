/** @file
 * @brief Result-native physical Text class/address reference grammar.
 */
#pragma once
#include <lo6rs/formats/text_layout.hpp>
#include <lo6rs/formats/identity.hpp>
#include <lo6rs/formats/byte_io.hpp>

namespace lo6rs::serialization::detail {
inline bool merge_space(int ch) {
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '\f' || ch == '\v';
}
inline CResult<std::string> merge_space_read_impl(std::istream& in, std::size_t limit,
                                                  CCallStackDebugContext& ctx) {
    std::string result;
    for (;;) {
        int ch;
        if (!input_configuration_supported(in) || !peek_text_token(in, ch))
            LO6RS_FAIL(ctx, byte_read_error(in));
        if (!merge_space(ch))
            return result;
        if (result.size() >= limit)
            LO6RS_FAIL(ctx, CError("graph whitespace limit exceeded"));
        char byte;
        if (!read_byte(in, byte))
            LO6RS_FAIL(ctx, byte_read_error(in));
        result += byte;
    }
}
inline bool merge_reference_boundary(int ch, const CContext& c) {
    return ch == EOF || merge_space(ch) || ch == text_syntax(c).m_objectOpen || ch == '{' ||
           ch == '}' || ch == ']' || ch == ')' || ch == ';' || ch == ',' ||
           (detail::context_execution(c).m_pTextClassBodies && (ch == '(' || ch == '['));
}
inline CResult<std::string> merge_hex_read_impl(std::istream& in, std::string& spelling,
                                                const CContext& c, CCallStackDebugContext& ctx) {
    std::uint32_t id = 0;
    for (int i = 0; i < 8; ++i) {
        char ch;
        if (!read_byte(in, ch))
            LO6RS_FAIL(ctx, byte_read_error(in));
        spelling += ch;
        unsigned digit;
        if (ch >= '0' && ch <= '9')
            digit = static_cast<unsigned>(ch - '0');
        else if (ch >= 'a' && ch <= 'f')
            digit = static_cast<unsigned>(ch - 'a' + 10);
        else if (ch >= 'A' && ch <= 'F')
            digit = static_cast<unsigned>(ch - 'A' + 10);
        else
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_IDENTITY, "invalid hexadecimal graph identity"));
        id = (id << 4) | digit;
    }
    int next;
    if (!peek_text_token(in, next))
        LO6RS_FAIL(ctx, byte_read_error(in));
    if (!id || !merge_reference_boundary(next, c))
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_IDENTITY, "zero or malformed hexadecimal graph identity"));
    return std::to_string(id);
}
inline CResult<CInlineGraphReference> merge_reference_read_impl(std::istream& in,
    const CContext& c, CCallStackDebugContext& ctx) {
    using Result = CResult<CInlineGraphReference>;
    CCallStackDebugContext::CFrame frame(ctx, {"read Text graph reference"});
    int next;
    if (!skip_text_whitespace(in) || !peek_text_token(in, next))
        LO6RS_FAIL(ctx, byte_read_error(in));
    if (next == 'n') {
        for (char expected : std::string_view("null")) {
            char ch;
            if (!read_byte(in, ch))
                LO6RS_FAIL(ctx, byte_read_error(in));
            if (ch != expected)
                LO6RS_FAIL(ctx, CError("invalid graph null reference"));
        }
        if (!peek_text_token(in, next))
            LO6RS_FAIL(ctx, byte_read_error(in));
        if (!merge_reference_boundary(next, c))
            LO6RS_FAIL(ctx, CError("invalid graph null reference"));
        return CInlineGraphReference{};
    }
    auto name = read_quoted_string_impl(in, c.limits().m_maxString, std::string{}, ctx);
    if (name.encounteredError())
        return Result::propagateFailure(name);
    if (!peek_text_token(in, next))
        LO6RS_FAIL(ctx, byte_read_error(in));
    if (name.value().empty() || !merge_space(next))
        LO6RS_FAIL(ctx, CError("invalid typed graph reference"));
    char zero, prefix;
    if (!skip_text_whitespace(in) || !read_byte(in, zero))
        LO6RS_FAIL(ctx, byte_read_error(in));
    if (zero != '0')
        LO6RS_FAIL(ctx, CError("missing hexadecimal graph identity"));
    if (!read_byte(in, prefix))
        LO6RS_FAIL(ctx, byte_read_error(in));
    if (prefix != 'x' && prefix != 'X')
        LO6RS_FAIL(ctx, CError("missing hexadecimal graph identity"));
    std::string spelling;
    auto id = merge_hex_read_impl(in, spelling, c, ctx);
    if (id.encounteredError())
        return Result::propagateFailure(id);
    return CInlineGraphReference{::lo6rs::detail::take_fresh_success(std::move(name)),
                                 ::lo6rs::detail::take_fresh_success(std::move(id))};
}
inline CResult<std::monostate> merge_reference_write_impl(std::ostream& out,
    const CInlineGraphReference& ref, const CContext& c, CCallStackDebugContext& ctx) {
    using Status = CResult<std::monostate>;
    CCallStackDebugContext::CFrame frame(ctx, {"write Text graph reference"});
    if (ref.m_identity.empty()) {
        if (!ref.m_name.empty())
            LO6RS_FAIL(ctx, CError("class on null graph reference"));
        return write_bytes_impl(out, "null", ctx);
    }
    if (ref.m_name.empty() || ref.m_name.size() > c.limits().m_maxString)
        LO6RS_FAIL(ctx, CError("invalid graph class name"));
    auto id = parse_address_identity_impl(ref.m_identity, ctx);
    if (id.encounteredError())
        return Status::propagateFailure(id);
    auto status = write_quoted_string_impl(out, ref.m_name, ctx);
    if (status.encounteredError())
        return status;
    char token[] = " 0x00000000";
    constexpr char HEX[] = "0123456789ABCDEF";
    for (int i = 0; i < 8; ++i)
        token[3 + i] = HEX[(id.value() >> (28 - 4 * i)) & 15];
    return write_bytes_impl(out, {token, sizeof(token) - 1}, ctx);
}
#if LO6RS_HAS_EXCEPTIONS
// Transitional adapters for the existing inline graph scanner and descriptor.
inline std::string merge_space_read(std::istream& in, std::size_t limit) {
    CCallStackDebugContext ctx;
    return legacy_result_value(merge_space_read_impl(in, limit, ctx));
}
inline std::string merge_hex_read(std::istream& in, std::string& spelling, const CContext& c) {
    CCallStackDebugContext ctx;
    return legacy_result_value(merge_hex_read_impl(in, spelling, c, ctx));
}
inline CInlineGraphReference merge_reference_read(std::istream& in, const CContext& c) {
    CCallStackDebugContext ctx;
    return legacy_result_value(merge_reference_read_impl(in, c, ctx));
}
inline void merge_reference_write(std::ostream& out, const CInlineGraphReference& ref, const CContext& c) {
    CCallStackDebugContext ctx;
    (void)legacy_result_value(merge_reference_write_impl(out, ref, c, ctx));
}
#endif
} // namespace lo6rs::serialization::detail
