/** @file
 * @brief Text numbers, exact inference witnesses, little-endian and varint primitives.
 */
#pragma once
#include <lo6rs/formats/byte_io.hpp>
#include <lo6rs/memory.hpp>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <concepts>
#include <limits>

namespace lo6rs::serialization::detail {
// A prepared Text body can supply additional numeric/boolean token boundaries.
// Signs and exponent characters are not boundaries; a hyphen separator needs
// preceding whitespace after a scalar. Nested grammars restore the old scope.
inline int text_token_boundary_slot() {
    static const int slot = std::ios_base::xalloc();
    return slot;
}
class CTextTokenBoundary {
    std::ios_base& m_stream;
    long m_previous;

public:
    CTextTokenBoundary(std::ios_base& stream, char closing, char separator = 0)
        : m_stream(stream), m_previous(stream.iword(text_token_boundary_slot())) {
        m_stream.iword(text_token_boundary_slot()) =
            static_cast<unsigned char>(closing) |
            (static_cast<long>(static_cast<unsigned char>(separator)) << 8);
    }
    CTextTokenBoundary(const CTextTokenBoundary&) = delete;
    CTextTokenBoundary& operator=(const CTextTokenBoundary&) = delete;
    ~CTextTokenBoundary() {
        m_stream.iword(text_token_boundary_slot()) = m_previous;
    }
};
inline std::string token(std::istream& s) {
    s >> std::ws;
    std::string v;
    const long boundary = s.iword(text_token_boundary_slot());
    while (true) {
        int c = s.peek();
        if (c == EOF || c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ';' || c == '}' ||
            c == ']' || c == ',' ||
            (boundary && (c == (boundary & 255) || ((boundary >> 8) && c == (boundary >> 8)))))
            break;
        if (v.size() == 128)
            throw CError("numeric token too long");
        v.push_back(get(s));
    }
    if (v.empty())
        throw CError("missing numeric token");
    return v;
}
// Only inference witnesses use exact binary-float expansions. Ordinary Text
// writes retain the existing shortest round-trip spelling.
inline int exact_numeric_evidence_slot() {
    static const int slot = std::ios_base::xalloc();
    return slot;
}
template <std::floating_point T> void exact_float_write(std::ostream& s, T value) {
    if (!std::isfinite(value) || std::numeric_limits<T>::radix != 2)
        throw CError("no exact binary floating evidence");
    int exponent = 0;
    (void)std::frexp(value, &exponent);
    // A binary floating value is an integer times a power of two. This
    // many fractional decimal places suffice to express it exactly, even
    // for subnormals; no floating comparison of decimal spellings is needed.
    const int precision = value == T{} ? 0 : std::max(0, std::numeric_limits<T>::digits - exponent);
    memory::Vector<char> buffer(static_cast<std::size_t>(precision) +
                                std::numeric_limits<T>::max_exponent10 + 8);
    auto r = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value,
                           std::chars_format::fixed, precision);
    if (r.ec != std::errc{})
        throw CError("exact numeric conversion failed");
    if (precision) {
        while (r.ptr[-1] == '0')
            --r.ptr;
        if (r.ptr[-1] == '.')
            --r.ptr;
    }
    literal(s, {buffer.data(), static_cast<std::size_t>(r.ptr - buffer.data())});
}
template <class T> void number_write(std::ostream& s, T value) {
    if constexpr (std::floating_point<T>) {
        if (s.iword(exact_numeric_evidence_slot())) {
            exact_float_write(s, value);
            return;
        }
    }
    char b[128];
    auto r = std::to_chars(b, b + sizeof b, value);
    if (r.ec != std::errc{})
        throw CError("numeric conversion failed");
    literal(s, {b, static_cast<std::size_t>(r.ptr - b)});
}
template <class T> T number_read(std::istream& s) {
    auto v = token(s);
    T t{};
    auto r = std::from_chars(v.data(), v.data() + v.size(), t);
    if (r.ec != std::errc{} || r.ptr != v.data() + v.size())
        throw CError("invalid numeric value");
    return t;
}
template <std::unsigned_integral U> void fixed_write(std::ostream& s, U u) {
    for (std::size_t i = 0; i < sizeof(U); ++i) {
        put(s, static_cast<char>(u & 0xffu));
        if constexpr (sizeof(U) > 1)
            u = static_cast<U>(u >> 8);
    }
}
template <std::unsigned_integral U> U fixed_read(std::istream& s) {
    U v{};
    for (std::size_t i = 0; i < sizeof(U); ++i)
        v = static_cast<U>(v | (static_cast<U>(static_cast<unsigned char>(get(s))) << (8 * i)));
    return v;
}
template <std::unsigned_integral U> void var_write(std::ostream& s, U v) {
    while (v >= 128) {
        put(s, static_cast<char>((v & 127) | 128));
        v = static_cast<U>(v >> 7);
    }
    put(s, static_cast<char>(v));
}
template <std::unsigned_integral U> U var_read(std::istream& s) {
    U v{};
    constexpr unsigned BITS = std::numeric_limits<U>::digits;
    for (unsigned shift = 0; shift < BITS; shift += 7) {
        auto b = static_cast<unsigned char>(get(s));
        auto chunk = static_cast<U>(b & 127);
        if (chunk > (std::numeric_limits<U>::max() >> shift))
            throw CError("varint overflow");
        v = static_cast<U>(v | (chunk << shift));
        if (!(b & 128)) {
            if (shift && !chunk)
                throw CError("noncanonical varint");
            return v;
        }
    }
    throw CError("varint overflow");
}
} // namespace lo6rs::serialization::detail
