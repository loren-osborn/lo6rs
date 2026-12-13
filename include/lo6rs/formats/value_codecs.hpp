/** @file
 * @brief Native scalar, string and enum Codec specializations.
 */
#pragma once
#include <lo6rs/formats/text.hpp>
#include <lo6rs/formats/binary.hpp>

namespace lo6rs::serialization {
template <class F>
inline constexpr bool stream_value_format =
    std::same_as<F, CText> || std::same_as<F, CBinary> || std::same_as<F, CWire>;
/// Native value codec customization point. A specialization supplies static
/// write(stream, value, context) and read(stream, context) operations.
/// A value codec must not perform independent object-graph discovery.
template <class T, class F> struct CCodec;
/// Nonnull only for storage types whose bare native reader must always reject.
/// A semantic descriptor supplies the missing serialization contract. The
/// native reader rejects without instantiating a continuation after a throw.
template <class T> inline constexpr const char* native_codec_descriptor_error = nullptr;
template <class T, class F>
    requires((std::integral<T> && sizeof(T) <= 8) ||
             (std::floating_point<T> && (sizeof(T) == 4 || sizeof(T) == 8)))
struct CCodec<T, F> {
    static void write(std::ostream& s, const T& v, const CContext& c) {
        if constexpr (stream_value_format<F> && std::same_as<T, bool>) {
            if (detail::context_execution(c).m_pStreamValues &&
                detail::context_execution(c).m_pStreamValues->writeBoolean(s, v))
                return;
        }
        if constexpr (stream_value_format<F> && std::integral<T> && !std::same_as<T, bool>) {
            if (detail::context_execution(c).m_pStreamValues) {
                using U = std::make_unsigned_t<T>;
                detail::context_execution(c).m_pStreamValues->writeInteger(
                    s, static_cast<U>(v),
                    {sizeof(T), std::is_signed_v<T> ? StreamSignedness::SIGNED_VALUE
                                                    : StreamSignedness::UNSIGNED_VALUE});
                return;
            }
        }
        if constexpr (stream_value_format<F> && std::floating_point<T>) {
            static_assert(std::numeric_limits<T>::is_iec559);
            using U = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
            if (detail::context_execution(c).m_pStreamValues &&
                detail::context_execution(c).m_pStreamValues->writeFloatingBits(
                    s, std::bit_cast<U>(v), sizeof(T)))
                return;
        }
        if constexpr (std::same_as<F, CBinary>)
            if (detail::context_execution(c).m_pBinaryDocument &&
                detail::context_execution(c).m_pBinaryDocument->integerEncoding() ==
                    BinaryIntegerEncoding::ZIGZAG_VARUINT) {
                CWire::template scalarWrite<T>(s, v);
                return;
            }
        F::template scalarWrite<T>(s, v);
    }
    static T read(std::istream& s, const CContext& c) {
        if constexpr (stream_value_format<F> && std::same_as<T, bool>) {
            if (detail::context_execution(c).m_pStreamValues) {
                const auto value = detail::context_execution(c).m_pStreamValues->readBoolean(s);
                if (value.has_value())
                    return *value;
            }
        }
        if constexpr (stream_value_format<F> && std::integral<T> && !std::same_as<T, bool>) {
            if (detail::context_execution(c).m_pStreamValues) {
                using U = std::make_unsigned_t<T>;
                auto bits = detail::context_execution(c).m_pStreamValues->readInteger(
                    s, {sizeof(T), std::is_signed_v<T> ? StreamSignedness::SIGNED_VALUE
                                                       : StreamSignedness::UNSIGNED_VALUE});
                if (bits > std::numeric_limits<U>::max())
                    throw CError("stream integer width exceeded");
                return std::bit_cast<T>(static_cast<U>(bits));
            }
        }
        if constexpr (stream_value_format<F> && std::floating_point<T>) {
            static_assert(std::numeric_limits<T>::is_iec559);
            using U = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
            if (detail::context_execution(c).m_pStreamValues) {
                const auto bits =
                    detail::context_execution(c).m_pStreamValues->readFloatingBits(s, sizeof(T));
                if (bits) {
                    if (*bits > std::numeric_limits<U>::max())
                        throw CError("stream floating bit width exceeded");
                    return std::bit_cast<T>(static_cast<U>(*bits));
                }
            }
        }
        if constexpr (std::same_as<T, bool> &&
                      (std::same_as<F, CBinary> || std::same_as<F, CWire>)) {
            return detail::legacy_result_value(tryReadBinaryBoolean(
                s, c.policy().m_resolveInvalidBinaryBoolean, c.field().m_name));
        } else {
            if constexpr (std::same_as<F, CBinary>)
                if (detail::context_execution(c).m_pBinaryDocument &&
                    detail::context_execution(c).m_pBinaryDocument->integerEncoding() ==
                        BinaryIntegerEncoding::ZIGZAG_VARUINT)
                    return CWire::template scalarRead<T>(s);
            return F::template scalarRead<T>(s);
        }
    }
};
template <class F> struct CCodec<std::string, F> {
    static void write(std::ostream& s, const std::string& v, const CContext& c) {
        if (v.size() > c.limits().m_maxString)
            throw CError("string limit exceeded");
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
            throw CError("string limit exceeded");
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
                throw CError("string limit exceeded");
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
    requires std::is_enum_v<T> && SerializableIn<std::underlying_type_t<T>, F>
struct CCodec<T, F> {
    using U = std::underlying_type_t<T>;
    static void write(std::ostream& s, const T& v, const CContext& c) {
        CCodec<U, F>::write(s, static_cast<U>(v), c);
    }
    static T read(std::istream& s, const CContext& c) {
        return static_cast<T>(CCodec<U, F>::read(s, c));
    }
};
} // namespace lo6rs::serialization
