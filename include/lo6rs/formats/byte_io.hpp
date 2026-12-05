/** @file
 * @brief Checked byte I/O and string escaping/length decoding.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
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
    char c;
    if (!s.get(c))
        throw CError("unexpected end of input");
    return c;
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
                constexpr char hex[] = "0123456789abcdef";
                literal(s, "\\x");
                put(s, hex[u >> 4]);
                put(s, hex[u & 15]);
            } else
                put(s, c);
        }
        }
    }
    put(s, '"');
}
template <class S> S quoted_read_into(std::istream& s, std::size_t max, S v) {
    expect(s, '"');
    auto digit = [](char c) -> int {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        throw CError("bad hex escape");
    };
    for (;;) {
        char c = get(s);
        if (c == '"')
            return v;
        if (c == '\\') {
            switch (c = get(s)) {
            case 'n':
                c = '\n';
                break;
            case 'r':
                c = '\r';
                break;
            case 't':
                c = '\t';
                break;
            case '\\':
            case '"':
                break;
            case 'x': {
                int hi = digit(get(s));
                c = static_cast<char>(hi * 16 + digit(get(s)));
                break;
            }
            default:
                throw CError("unknown escape");
            }
        } else if (static_cast<unsigned char>(c) < 32)
            throw CError("unescaped control character");
        if (v.size() >= max)
            throw CError("string limit exceeded");
        v.push_back(c);
    }
}
inline std::string quoted_read(std::istream& s, std::size_t max) {
    return quoted_read_into(s, max, std::string{});
}
// Allocate the actual character buffer with the caller's allocator.
template <class S> S sized_string_read(std::istream& s, std::size_t n, std::size_t max, S v) {
    if (n > max)
        throw CError("string limit exceeded");
    v.resize(n);
    if (n && !s.read(v.data(), static_cast<std::streamsize>(n)))
        throw CError("truncated string");
    return v;
}
} // namespace lo6rs::serialization::detail
