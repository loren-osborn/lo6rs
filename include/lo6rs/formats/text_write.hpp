/** @file
 * @brief Result-first native Text scalar and quoted string output.
 */
#pragma once
#include <lo6rs/formats/primitive_write.hpp>
#include <charconv>

namespace lo6rs::serialization {
/// Write the ordinary shortest round-trip Text number representation. The
/// separate exact-evidence writer is not used by this API.
template <class T>
    requires ((std::integral<T> && !std::same_as<T, bool>) || std::floating_point<T>)
CResult<std::monostate> tryWriteTextNumber(std::ostream& s, T value) {
    char buffer[128];
    const auto converted = std::to_chars(buffer, buffer + sizeof(buffer), value);
    if (converted.ec != std::errc{})
        return CResult<std::monostate>::failure(
            std::make_unique<CError>(ErrorCode::TEXT_NUMBER_OUTPUT_FAILED,
                                     "numeric conversion failed"),
            {"Text number output"});
    auto result = tryWriteBytes(s, {buffer, static_cast<std::size_t>(converted.ptr - buffer)});
    if (result.encounteredError())
        return CResult<std::monostate>::propagateFailure(result, {"Text number output"});
    return result;
}
/// Write the native Text Boolean spelling.
inline CResult<std::monostate> tryWriteTextBoolean(std::ostream& s, bool value_bool) {
    auto result = tryWriteBytes(s, value_bool ? "true" : "false");
    if (result.encounteredError())
        return CResult<std::monostate>::propagateFailure(result, {"Text Boolean output"});
    return result;
}
/// Write the existing quoted string representation byte-for-byte. The failure
/// stage is reported without claiming an external stream can be rewound.
inline CResult<std::monostate> tryWriteQuotedString(std::ostream& s, std::string_view value) {
    auto failure = [&](const char* operation_ptr) {
        return CResult<std::monostate>::failure(detail::output_error(s), {operation_ptr});
    };
    if (!detail::output_configuration_supported(s) || !detail::write_byte(s, '"'))
        return failure("quoted string opening output");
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
            if (!s.write(escape.data(), static_cast<std::streamsize>(escape.size())))
                return failure("quoted string body output");
        } else {
            const auto u = static_cast<unsigned char>(c);
            if (u < 32 || u == 127) {
                constexpr char HEX[] = "0123456789abcdef";
                if (!s.write("\\x", 2) || !detail::write_byte(s, HEX[u >> 4]) ||
                    !detail::write_byte(s, HEX[u & 15]))
                    return failure("quoted string body output");
            } else if (!detail::write_byte(s, c))
                return failure("quoted string body output");
        }
    }
    if (!detail::write_byte(s, '"'))
        return failure("quoted string closing output");
    return std::monostate{};
}
} // namespace lo6rs::serialization
