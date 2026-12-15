/** @file
 * @brief Native scalar, string and enum Codec specializations.
 */
#pragma once
#include <lo6rs/formats/text.hpp>
#include <lo6rs/formats/native_scalar_codec.hpp>

namespace lo6rs::serialization {
/// Nonnull only for storage types whose bare native reader must always reject.
/// A semantic descriptor supplies the missing serialization contract. The
/// native reader rejects without instantiating a continuation after a throw.
template <class T> inline constexpr const char* native_codec_descriptor_error = nullptr;
// Custom formats retain their original format-defined scalar semantics.
template <class T, class F>
    requires(!native_scalar_format<F> && ((std::integral<T> && sizeof(T) <= 8) ||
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
    static void write(std::ostream& s, const std::string& v, const CContext& c) {
        if (v.size() > c.limits().m_maxString)
            throw CLegacyException("string limit exceeded");
        if constexpr (stream_value_format<F>)
            if (detail::context_execution(c).m_pStreamValues) {
                detail::context_execution(c).m_pStreamValues->writeString(s, v, c);
                return;
            }
        if constexpr (std::same_as<F, CBinary>)
            if (detail::context_execution(c).m_pBinaryDocument) {
                detail::context_execution(c).m_pBinaryDocument->writeString(s, v, c);
                return;
            }
        F::stringWrite(s, v);
    }
    static std::string read(std::istream& s, const CContext& c) {
        if constexpr (stream_value_format<F>)
            if (detail::context_execution(c).m_pStreamValues)
                return detail::context_execution(c).m_pStreamValues->readString(s, c);
        if constexpr (std::same_as<F, CBinary>)
            if (detail::context_execution(c).m_pBinaryDocument)
                return detail::context_execution(c).m_pBinaryDocument->readString(s, c);
        return F::stringRead(s, c.limits().m_maxString);
    }
};
// Built-ins fill managed storage directly. Custom formats retain their existing
// native string codec, including explicit specializations.
template <class A, class F>
    requires(std::same_as<A, memory::CAllocator<char>> ||
             std::same_as<A, std::pmr::polymorphic_allocator<char>>)
struct CCodec<std::basic_string<char, std::char_traits<char>, A>, F> {
    using S = std::basic_string<char, std::char_traits<char>, A>;
    static constexpr bool BUILTIN = std::same_as<F, CText> || std::same_as<F, CLegacyText> ||
                                    std::same_as<F, CBinary> || std::same_as<F, CWire>;
    static void write(std::ostream& s, const S& v, const CContext& c) {
        if (v.size() > c.limits().m_maxString)
            throw CLegacyException("string limit exceeded");
        if constexpr (stream_value_format<F>)
            if (detail::context_execution(c).m_pStreamValues) {
                detail::context_execution(c).m_pStreamValues->writeString(s, v, c);
                return;
            }
        if constexpr (std::same_as<F, CBinary>)
            if (detail::context_execution(c).m_pBinaryDocument) {
                detail::context_execution(c).m_pBinaryDocument->writeString(s, v, c);
                return;
            }
        if constexpr (BUILTIN)
            F::stringWrite(s, v);
        else
            CCodec<std::string, F>::write(s, std::string(v), c);
    }
    static S read(std::istream& s, const CContext& c) {
        S result = [] {
            if constexpr (std::same_as<A, std::pmr::polymorphic_allocator<char>>)
                return S(memory::resource());
            else
                return S{};
        }();
        if constexpr (stream_value_format<F>)
            if (detail::context_execution(c).m_pStreamValues) {
                auto v = detail::context_execution(c).m_pStreamValues->readString(s, c);
                result.assign(v.data(), v.size());
                return result;
            }
        if constexpr (std::same_as<F, CBinary>)
            if (detail::context_execution(c).m_pBinaryDocument) {
                auto v = detail::context_execution(c).m_pBinaryDocument->readString(s, c);
                result.assign(v.data(), v.size());
                return result;
            }
        if constexpr (BUILTIN)
            return F::stringReadInto(s, c.limits().m_maxString, std::move(result));
        else {
            auto native = CCodec<std::string, F>::read(s, c);
            if (native.size() > c.limits().m_maxString)
                throw CLegacyException("string limit exceeded");
            result.assign(native.data(), native.size());
            return result;
        }
    }
};
template <class T, class F>
concept SerializableIn = requires(std::ostream& o, std::istream& i, const T& t, const CContext& c) {
    { CCodec<T, F>::write(o, t, c) } -> std::same_as<void>;
    { CCodec<T, F>::read(i, c) } -> std::same_as<T>;
};
template <class T, class F>
    requires std::is_enum_v<T> && (SerializableIn<std::underlying_type_t<T>, F> || native_scalar_format<F>)
struct CCodec<T, F> {
    using U = std::underlying_type_t<T>;
    static CResult<std::monostate> writeImpl(std::ostream& s, const T& v, const CContext& c,
                                            CCallStackDebugContext& ctx) requires native_scalar_format<F> {
        return CCodec<U, F>::writeImpl(s, static_cast<U>(v), c, ctx);
    }
    static CResult<T> readImpl(std::istream& s, const CContext& c,
                               CCallStackDebugContext& ctx) requires native_scalar_format<F> {
        const auto value = CCodec<U, F>::readImpl(s, c, ctx);
        if (value.encounteredError())
            return CResult<T>::propagateFailure(value);
        return static_cast<T>(value.value());
    }

    static void write(std::ostream& s, const T& v, const CContext& c) {
        CCodec<U, F>::write(s, static_cast<U>(v), c);
    }
    static T read(std::istream& s, const CContext& c) {
        return static_cast<T>(CCodec<U, F>::read(s, c));
    }
};
} // namespace lo6rs::serialization
