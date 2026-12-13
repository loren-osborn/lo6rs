/** @file
 * @brief Text numbers, exact inference witnesses, little-endian and varint primitives.
 */
#pragma once
#include <lo6rs/formats/byte_io.hpp>
#include <lo6rs/formats/text_scalar_read.hpp>
#include <lo6rs/memory.hpp>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <concepts>
#include <limits>

namespace lo6rs::serialization::detail {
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
    return legacy_result_value(tryReadTextNumber<T>(s));
}
template <std::unsigned_integral U> void fixed_write(std::ostream& s, U u) {
    for (std::size_t i = 0; i < sizeof(U); ++i) {
        put(s, static_cast<char>(u & 0xffu));
        if constexpr (sizeof(U) > 1)
            u = static_cast<U>(u >> 8);
    }
}
template <std::unsigned_integral U> U fixed_read(std::istream& s) {
    return legacy_result_value(tryReadFixed<U>(s));
}
template <std::unsigned_integral U> void var_write(std::ostream& s, U v) {
    while (v >= 128) {
        put(s, static_cast<char>((v & 127) | 128));
        v = static_cast<U>(v >> 7);
    }
    put(s, static_cast<char>(v));
}
template <std::unsigned_integral U> U var_read(std::istream& s) {
    return legacy_result_value(tryReadVarint<U>(s));
}
} // namespace lo6rs::serialization::detail
