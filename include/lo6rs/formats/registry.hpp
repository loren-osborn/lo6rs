/** @file
 * @brief Configured format inventory and native codec dispatch.
 */
#pragma once
#include <lo6rs/formats/associative.hpp>
#include <lo6rs/formats/envelope.hpp>
#include <tuple>

// Optional header must define lo6rs::serialization::ConfiguredFormats as a tuple of format types.
#ifdef LO6RS_FORMAT_CONFIG
#include LO6RS_FORMAT_CONFIG
#else
namespace lo6rs::serialization {
using ConfiguredFormats = std::tuple<CText, CBinary, CWire>;
}
#endif
namespace lo6rs::serialization {
template <class T, class... F> consteval bool supports(std::tuple<F...>*) {
    return (SerializableIn<T, F> && ...);
}
template <class T>
concept FullySerializable = supports<T>(static_cast<ConfiguredFormats*>(nullptr));
template <class... F> auto make_formats(std::tuple<F...>*) {
    return std::array<const CFormat*, sizeof...(F)>{&format<F>()...};
}
inline const auto& formats() {
    static const auto f = make_formats(static_cast<ConfiguredFormats*>(nullptr));
    return f;
}
namespace detail {
inline void check_format(const CFormat& f) {
    for (auto format_ptr : formats())
        if (format_ptr == &f)
            return;
    throw CLegacyException("format not configured");
}
} // namespace detail
template <class T, class... F>
void write_dispatch(std::tuple<F...>*, const CFormat& f, std::ostream& s, const T& v,
                    const CContext& c) {
    bool matched_bool =
        ((f.m_type == ilcpl::type_id<F>() ? (CCodec<T, F>::write(s, v, c), true) : false) || ...);
    if (!matched_bool)
        throw CLegacyException("format not configured");
}
template <class T, class... F>
T read_dispatch(std::tuple<F...>*, const CFormat& f, std::istream& s, const CContext& c) {
    // Direct return via a temporary optional avoids requiring a default constructor.
    std::optional<T> result;
    bool matched_bool =
        ((f.m_type == ilcpl::type_id<F>() ? (result.emplace(CCodec<T, F>::read(s, c)), true)
                                          : false) ||
         ...);
    if (!matched_bool)
        throw CLegacyException("format not configured");
    return std::move(*result);
}
} // namespace lo6rs::serialization
