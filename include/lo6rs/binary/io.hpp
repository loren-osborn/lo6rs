/** @file
 * @brief Shared checked Binary section input helpers.
 */
#pragma once
#include <lo6rs/formats/byte_io.hpp>
#include <lo6rs/formats/context.hpp>
#include <lo6rs/stream/indices.hpp>

namespace lo6rs::serialization::binary_detail {
inline std::size_t read_dictionary_count(std::istream& in, const CStreamIndexCodec& index,
                                         const CContext& c) {
    auto n = index.read(in);
    if (n > c.limits().m_maxCollection)
        throw CError("binary dictionary collection limit exceeded");
    return n;
}
inline std::string bytes_read(std::istream& in, std::size_t n, std::size_t limit) {
    return detail::sized_string_read(in, n, limit, std::string{});
}
inline void require_end(std::istream& in) {
    if (!in || in.rdbuf()->sgetc() != EOF)
        throw CError("trailing or invalid binary section data");
}
} // namespace lo6rs::serialization::binary_detail
