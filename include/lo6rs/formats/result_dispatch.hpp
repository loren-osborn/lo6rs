/** @file
 * @brief Result-native typed payload dispatch through a configured format set.
 */
#pragma once
#include <lo6rs/formats/descriptor.hpp>
#include <lo6rs/formats/native_collection_codec.hpp>
#include <tuple>

namespace lo6rs::serialization::detail {
template <class T, class F>
concept ResultSerializableIn = requires(std::ostream& out, std::istream& in, const T& value,
                                        const CContext& c, CCallStackDebugContext& ctx) {
    { CCodec<T, F>::writeImpl(out, value, c, ctx) } -> std::same_as<CResult<std::monostate>>;
    { CCodec<T, F>::readImpl(in, c, ctx) } -> std::same_as<CResult<T>>;
};
template <class T, class... F>
bool supports_result_dispatch(std::tuple<F...>*, const CFormat& f) noexcept {
    return ((f.m_type == ilcpl::type_id<F>() && ResultSerializableIn<T, F>) || ...);
}
template <class T>
CResult<T> read_result_dispatch(std::tuple<>*, const CFormat&, std::istream&, const CContext&,
                                CCallStackDebugContext& ctx) {
    LO6RS_FAIL(ctx, CError("format not configured"));
}
template <class T, class F, class... Rest>
CResult<T> read_result_dispatch(std::tuple<F, Rest...>*, const CFormat& f, std::istream& in,
                                const CContext& c, CCallStackDebugContext& ctx) {
    if (f.m_type == ilcpl::type_id<F>()) {
        if constexpr (ResultSerializableIn<T, F>)
            return CCodec<T, F>::readImpl(in, c, ctx);
        else
            LO6RS_FAIL(ctx, CError("format has no result-native payload codec"));
    }
    return read_result_dispatch<T>(static_cast<std::tuple<Rest...>*>(nullptr), f, in, c, ctx);
}
template <class T>
CResult<std::monostate> write_result_dispatch(std::tuple<>*, const CFormat&, std::ostream&,
                                              const T&, const CContext&,
                                              CCallStackDebugContext& ctx) {
    LO6RS_FAIL(ctx, CError("format not configured"));
}
template <class T, class F, class... Rest>
CResult<std::monostate> write_result_dispatch(std::tuple<F, Rest...>*, const CFormat& f,
                                              std::ostream& out, const T& value, const CContext& c,
                                              CCallStackDebugContext& ctx) {
    if (f.m_type == ilcpl::type_id<F>()) {
        if constexpr (ResultSerializableIn<T, F>)
            return CCodec<T, F>::writeImpl(out, value, c, ctx);
        else
            LO6RS_FAIL(ctx, CError("format has no result-native payload codec"));
    }
    return write_result_dispatch(static_cast<std::tuple<Rest...>*>(nullptr), f, out, value, c, ctx);
}
} // namespace lo6rs::serialization::detail
