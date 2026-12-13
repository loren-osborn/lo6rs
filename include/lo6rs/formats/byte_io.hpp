/** @file
 * @brief Checked byte I/O and string escaping/length decoding.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
#include <lo6rs/formats/string_read.hpp>
#include <istream>
#include <ostream>
#include <string>
#include <string_view>

namespace lo6rs::serialization::detail {
inline void put(std::ostream& s, char c) {
    s.put(c);
    if (!s)
        throw CError("write failed");
}
inline char get(std::istream& s) {
    return legacy_result_value(tryReadByte(s));
}
inline void literal(std::ostream& s, std::string_view x) {
    s.write(x.data(), static_cast<std::streamsize>(x.size()));
    if (!s)
        throw CError("write failed");
}
inline void expect(std::istream& s, char c) {
    s >> std::ws;
    if (get(s) != c)
        throw CError("unexpected text delimiter");
}
inline void quoted_write(std::ostream& s, std::string_view v) {
    put(s, '"');
    for (char c : v) {
        switch (c) {
        case '\\':
            literal(s, "\\\\");
            break;
        case '"':
            literal(s, "\\\"");
            break;
        case '\n':
            literal(s, "\\n");
            break;
        case '\r':
            literal(s, "\\r");
            break;
        case '\t':
            literal(s, "\\t");
            break;
        default: {
            auto u = static_cast<unsigned char>(c);
            if (u < 32 || u == 127) {
                constexpr char HEX[] = "0123456789abcdef";
                literal(s, "\\x");
                put(s, HEX[u >> 4]);
                put(s, HEX[u & 15]);
            } else
                put(s, c);
        }
        }
    }
    put(s, '"');
}
template <class S> S quoted_read_into(std::istream& s, std::size_t max, S v) {
    return legacy_result_value(tryReadQuotedString(s, max, std::move(v)));
}
inline std::string quoted_read(std::istream& s, std::size_t max) {
    return quoted_read_into(s, max, std::string{});
}
// Allocate the actual character buffer with the caller's allocator.
template <class S> S sized_string_read(std::istream& s, std::size_t n, std::size_t max, S v) {
    return legacy_result_value(tryReadSizedString(s, n, max, std::move(v)));
}
} // namespace lo6rs::serialization::detail
