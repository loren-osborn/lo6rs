/** @file
 * @brief Checked byte I/O and string escaping/length decoding.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
#include <lo6rs/formats/string_read.hpp>
#include <lo6rs/formats/text_write.hpp>
#include <istream>
#include <ostream>
#include <string>
#include <string_view>

namespace lo6rs::serialization::detail {
inline void put(std::ostream& s, char c) {
    legacy_result_value(tryWriteByte(s, c));
}
inline char get(std::istream& s) {
    return legacy_result_value(tryReadByte(s));
}
inline void literal(std::ostream& s, std::string_view x) {
    legacy_result_value(tryWriteBytes(s, x));
}
inline void expect(std::istream& s, char c) {
    s >> std::ws;
    if (get(s) != c)
        throw CError("unexpected text delimiter");
}
inline void quoted_write(std::ostream& s, std::string_view v) {
    legacy_result_value(tryWriteQuotedString(s, v));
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
