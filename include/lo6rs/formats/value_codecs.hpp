/** @file
 * @brief Native scalar, string and enum Codec specializations.
 */
#pragma once
#include <lo6rs/formats/text.hpp>
#include <lo6rs/formats/native_scalar_codec.hpp>
#include <lo6rs/formats/string_result_dispatch.hpp>

namespace lo6rs::serialization {
/// Nonnull only for storage types whose bare native reader must always reject.
/// A semantic descriptor supplies the missing serialization contract. The
/// native reader rejects without instantiating a continuation after a throw.
template <class T> inline constexpr const char* native_codec_descriptor_error = nullptr;
// Custom formats retain their original format-defined scalar semantics.
template <class T, class F>
    requires(!native_scalar_format<F> &&
             ((std::integral<T> && sizeof(T) <= 8) ||
              (std::floating_point<T> && (sizeof(T) == 4 || sizeof(T) == 8))))
struct CCodec<T, F> {
    static void write(std::ostream& s, const T& v, const CContext&) {
        F::template scalarWrite<T>(s, v);
    }
    static T read(std::istream& s, const CContext&) {
        return F::template scalarRead<T>(s);
    }
};
template <class F> struct CCodec<std::string, F> {
    static CResult<std::monostate> writeImpl(std::ostream& s, const std::string& v,
                                             const CContext& c, CCallStackDebugContext& context)
        requires native_scalar_format<F>
    {
        return detail::write_native_string_result(s, v, ilcpl::type_id<F>(), c, context);
    }
    static CResult<std::string> readImpl(std::istream& s, const CContext& c,
                                         CCallStackDebugContext& context)
        requires native_scalar_format<F>
    {
        return detail::read_native_string_result(s, std::string{}, ilcpl::type_id<F>(), c, context);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    static void write(std::ostream& s, const std::string& v, const CContext& c) {
        if constexpr (native_scalar_format<F>) {
            CCallStackDebugContext context;
            (void)detail::legacy_result_value(writeImpl(s, v, c, context));
        } else {
            if (v.size() > c.limits().m_maxString)
                throw CLegacyException("string limit exceeded");
            F::stringWrite(s, v);
        }
    }
    /// @exceptionsonly
    static std::string read(std::istream& s, const CContext& c) {
        if constexpr (native_scalar_format<F>) {
            CCallStackDebugContext context;
            return detail::legacy_result_value(readImpl(s, c, context));
        } else
            return F::stringRead(s, c.limits().m_maxString);
    }
#endif
};
// Built-ins fill managed storage directly. Custom formats retain their existing
// native string codec, including explicit specializations.
template <class A, class F>
    requires(std::same_as<A, memory::CAllocator<char>> ||
             std::same_as<A, std::pmr::polymorphic_allocator<char>>)
struct CCodec<std::basic_string<char, std::char_traits<char>, A>, F> {
    using S = std::basic_string<char, std::char_traits<char>, A>;
    static S emptyString() {
        if constexpr (std::same_as<A, std::pmr::polymorphic_allocator<char>>)
            return S(memory::resource());
        else
            return S{};
    }
    static CResult<std::monostate> writeImpl(std::ostream& s, const S& v, const CContext& c,
                                             CCallStackDebugContext& context)
        requires native_scalar_format<F>
    {
        return detail::write_native_string_result(s, v, ilcpl::type_id<F>(), c, context);
    }
    static CResult<S> readImpl(std::istream& s, const CContext& c, CCallStackDebugContext& context)
        requires native_scalar_format<F>
    {
        return detail::read_native_string_result(s, emptyString(), ilcpl::type_id<F>(), c, context);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    static void write(std::ostream& s, const S& v, const CContext& c) {
        if constexpr (native_scalar_format<F>) {
            CCallStackDebugContext context;
            (void)detail::legacy_result_value(writeImpl(s, v, c, context));
        } else {
            if (v.size() > c.limits().m_maxString)
                throw CLegacyException("string limit exceeded");
            CCodec<std::string, F>::write(s, std::string(v), c);
        }
    }
    /// @exceptionsonly
    static S read(std::istream& s, const CContext& c) {
        if constexpr (native_scalar_format<F>) {
            CCallStackDebugContext context;
            return detail::legacy_result_value(readImpl(s, c, context));
        } else {
            auto result = emptyString();
            auto native = CCodec<std::string, F>::read(s, c);
            if (native.size() > c.limits().m_maxString)
                throw CLegacyException("string limit exceeded");
            result.assign(native.data(), native.size());
            return result;
        }
    }
#endif
};
template <class T, class F>
concept SerializableIn =
#if LO6RS_HAS_EXCEPTIONS
    requires(std::ostream& o, std::istream& i, const T& t, const CContext& c) {
        { CCodec<T, F>::write(o, t, c) } -> std::same_as<void>;
        { CCodec<T, F>::read(i, c) } -> std::same_as<T>;
    };
#else
    requires(std::ostream& o, std::istream& i, const T& t, const CContext& c,
             CCallStackDebugContext& ctx) {
        { CCodec<T, F>::writeImpl(o, t, c, ctx) } -> std::same_as<CResult<std::monostate>>;
        { CCodec<T, F>::readImpl(i, c, ctx) } -> std::same_as<CResult<T>>;
    };
#endif
template <class T, class F>
    requires std::is_enum_v<T> &&
             (SerializableIn<std::underlying_type_t<T>, F> || native_scalar_format<F>)
struct CCodec<T, F> {
    using U = std::underlying_type_t<T>;
    static CResult<std::monostate> writeImpl(std::ostream& s, const T& v, const CContext& c,
                                             CCallStackDebugContext& ctx)
        requires native_scalar_format<F>
    {
        return CCodec<U, F>::writeImpl(s, static_cast<U>(v), c, ctx);
    }
    static CResult<T> readImpl(std::istream& s, const CContext& c, CCallStackDebugContext& ctx)
        requires native_scalar_format<F>
    {
        const auto value = CCodec<U, F>::readImpl(s, c, ctx);
        if (value.encounteredError())
            return CResult<T>::propagateFailure(value);
        return static_cast<T>(value.value());
    }

#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    static void write(std::ostream& s, const T& v, const CContext& c) {
        CCodec<U, F>::write(s, static_cast<U>(v), c);
    }
    /// @exceptionsonly
    static T read(std::istream& s, const CContext& c) {
        return static_cast<T>(CCodec<U, F>::read(s, c));
    }
#endif
};
} // namespace lo6rs::serialization
