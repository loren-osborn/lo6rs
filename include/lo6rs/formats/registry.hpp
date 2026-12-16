/** @file
 * @brief Configured format inventory and native codec dispatch.
 */
#pragma once
#include <lo6rs/formats/associative.hpp>
#include <lo6rs/formats/envelope.hpp>
#include <lo6rs/formats/result_dispatch.hpp>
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
inline CResult<std::monostate> check_format_impl(const CFormat& f, CCallStackDebugContext& ctx) {
    for (auto format_ptr : formats())
        if (format_ptr == &f)
            return std::monostate{};
    LO6RS_FAIL(ctx, CError("format not configured"));
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline void check_format(const CFormat& f) {
    CCallStackDebugContext ctx;
    (void)legacy_result_value(check_format_impl(f, ctx));
}
#endif
} // namespace detail
/// Result-native raw value dispatch through the configured format inventory.
template <class T>
CResult<std::monostate> write_dispatch_impl(const CFormat& f, std::ostream& out, const T& value,
                                            const CContext& c, CCallStackDebugContext& ctx) {
    auto checked = detail::check_format_impl(f, ctx);
    if (checked.encounteredError())
        return checked;
    return detail::write_result_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, out, value, c,
                                         ctx);
}
template <class T>
CResult<T> read_dispatch_impl(const CFormat& f, std::istream& in, const CContext& c,
                              CCallStackDebugContext& ctx) {
    auto checked = detail::check_format_impl(f, ctx);
    if (checked.encounteredError())
        return CResult<T>::propagateFailure(checked);
    return detail::read_result_dispatch<T>(static_cast<ConfiguredFormats*>(nullptr), f, in, c, ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class T, class... F>
void write_dispatch(std::tuple<F...>*, const CFormat& f, std::ostream& s, const T& v,
                    const CContext& c) {
    bool matched_bool =
        ((f.m_type == ilcpl::type_id<F>() ? (CCodec<T, F>::write(s, v, c), true) : false) || ...);
    if (!matched_bool)
        throw CLegacyException("format not configured");
}
/// @exceptionsonly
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
#endif // LO6RS_HAS_EXCEPTIONS
} // namespace lo6rs::serialization
