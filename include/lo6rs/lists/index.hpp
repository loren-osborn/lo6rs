/** @file
 * @brief Strongly typed positional list indices and their bare codec.
 */
#pragma once
#include <lo6rs/formats/value_codecs.hpp>
#include <cstdint>

namespace lo6rs {
/// A non-retaining positional identity, distinguished by its tag.
template <class Tag> class CListIndex {
    std::int32_t m_value = -1;

public:
    constexpr CListIndex() = default;
    explicit constexpr CListIndex(std::int32_t v) : m_value(v) {}
    constexpr std::int32_t value() const noexcept {
        return m_value;
    }
    constexpr bool is_null() const noexcept {
        return m_value == -1;
    }
    constexpr bool operator==(const CListIndex&) const noexcept = default;
};
namespace serialization {
// A bare index codec is for explicitly positional data. A list-item descriptor
// overrides it with stable named identity, including when nested in collections.
template <class Tag, class F> struct CCodec<CListIndex<Tag>, F> {
    static void write(std::ostream& s, const CListIndex<Tag>& v, const CContext& c) {
        CCodec<std::int32_t, F>::write(s, v.value(), c);
    }
    static CListIndex<Tag> read(std::istream& s, const CContext& c) {
        return CListIndex<Tag>{CCodec<std::int32_t, F>::read(s, c)};
    }
};
} // namespace serialization
} // namespace lo6rs
