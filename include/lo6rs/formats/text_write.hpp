/** @file
 * @brief Result-first native Text scalar and quoted string output.
 */
#pragma once
#include <lo6rs/formats/primitive_write.hpp>
#include <charconv>

namespace lo6rs::serialization {
namespace detail {
template <class T>
    requires((std::integral<T> && !std::same_as<T, bool>) || std::floating_point<T>)
CResult<std::monostate> write_text_number_impl(std::ostream& s, T value,
                                               CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"Text number output"});
    char buffer[128];
    const auto converted = std::to_chars(buffer, buffer + sizeof(buffer), value);
    if (converted.ec != std::errc{})
        LO6RS_FAIL(context,
                   CError(ErrorCode::TEXT_NUMBER_OUTPUT_FAILED, "numeric conversion failed"));
    return write_bytes_impl(s, {buffer, static_cast<std::size_t>(converted.ptr - buffer)}, context);
}
inline CResult<std::monostate> write_text_boolean_impl(std::ostream& s, bool value_bool,
                                                       CCallStackDebugContext& context) {
    CCallStackDebugContext::CFrame frame(context, {"Text Boolean output"});
    return write_bytes_impl(s, value_bool ? "true" : "false", context);
}
} // namespace detail
/// Write the ordinary shortest round-trip Text number representation. The
/// separate exact-evidence writer is not used by this API.
template <class T>
    requires((std::integral<T> && !std::same_as<T, bool>) || std::floating_point<T>)
CResult<std::monostate> tryWriteTextNumber(std::ostream& s, T value) {
    CCallStackDebugContext context;
    return detail::write_text_number_impl(s, value, context);
}
/// Write the native Text Boolean spelling.
inline CResult<std::monostate> tryWriteTextBoolean(std::ostream& s, bool value_bool) {
    CCallStackDebugContext context;
    return detail::write_text_boolean_impl(s, value_bool, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
template <class T>
    requires((std::integral<T> && !std::same_as<T, bool>) || std::floating_point<T>)
void writeTextNumber(std::ostream& s, T value) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = detail::write_text_number_impl(s, value, context);
    (void)result.value();
}
/// @throwingoptin
inline void writeTextBoolean(std::ostream& s, bool value_bool) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = detail::write_text_boolean_impl(s, value_bool, context);
    (void)result.value();
}
#endif
namespace detail {
inline CResult<std::monostate> write_quoted_string_impl(std::ostream& s, std::string_view value,
                                                        CCallStackDebugContext& context) {
    {
        CCallStackDebugContext::CFrame frame(context, {"quoted string opening output"});
        if (!output_configuration_supported(s) || !write_byte(s, '"'))
            LO6RS_FAIL(context, output_error(s));
    }
    {
        CCallStackDebugContext::CFrame frame(context, {"quoted string body output"});
        // Keep the historical sequence of stream operations, but avoid building a
        // complete result object for each encoded character or escape byte.
        for (char c : value) {
            std::string_view escape;
            switch (c) {
            case '\\':
                escape = "\\\\";
                break;
            case '"':
                escape = "\\\"";
                break;
            case '\n':
                escape = "\\n";
                break;
            case '\r':
                escape = "\\r";
                break;
            case '\t':
                escape = "\\t";
                break;
            default:
                break;
            }
            if (!escape.empty()) {
                auto status = write_bytes_impl(s, escape, context);
                if (status.encounteredError())
                    return status;
            } else {
                const auto u = static_cast<unsigned char>(c);
                if (u < 32 || u == 127) {
                    constexpr char HEX[] = "0123456789abcdef";
                    auto status = write_bytes_impl(s, "\\x", context);
                    if (status.encounteredError())
                        return status;
                    if (!write_byte(s, HEX[u >> 4]) || !write_byte(s, HEX[u & 15]))
                        LO6RS_FAIL(context, output_error(s));
                } else if (!write_byte(s, c))
                    LO6RS_FAIL(context, output_error(s));
            }
        }
    }
    CCallStackDebugContext::CFrame frame(context, {"quoted string closing output"});
    if (!write_byte(s, '"'))
        LO6RS_FAIL(context, output_error(s));
    return std::monostate{};
}
} // namespace detail
/// Write the existing quoted string representation byte-for-byte. The failure
/// stage is reported without claiming an external stream can be rewound.
inline CResult<std::monostate> tryWriteQuotedString(std::ostream& s, std::string_view value) {
    CCallStackDebugContext context;
    return detail::write_quoted_string_impl(s, value, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
inline void writeQuotedString(std::ostream& s, std::string_view value) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    const auto result = detail::write_quoted_string_impl(s, value, context);
    (void)result.value();
}
#endif
} // namespace lo6rs::serialization
