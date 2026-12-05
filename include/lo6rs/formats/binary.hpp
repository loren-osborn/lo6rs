/** @file
 * @brief Native packed Binary and compact Wire format policies.
 */
#pragma once
#include <lo6rs/formats/context.hpp>
#include <lo6rs/formats/numbers.hpp>
#include <bit>
#include <cstdint>
#include <type_traits>

namespace lo6rs::serialization {
struct CBinary {
    static constexpr std::string_view id = "binary", label = "Packed Binary";
    static constexpr bool human_readable = false;
    // Semantic enumeration names, not native ordinal values, are persistent.
    static constexpr bool named_enumerations = true;
    static constexpr bool self_describing_tree = true;
    static void beginWrite(std::ostream&) {}
    static void endWrite(std::ostream&) {}
    static void fieldWrite(std::ostream&, std::string_view) {}
    static void fieldEndWrite(std::ostream&) {}
    static void beginRead(std::istream&) {}
    static void endRead(std::istream&) {}
    static void fieldRead(std::istream&, std::string_view) {}
    static void fieldEndRead(std::istream&) {}
    template <class T> static void scalar_write(std::ostream& s, T v) {
        if constexpr (std::same_as<T, bool>)
            detail::put(s, v ? 1 : 0);
        else if constexpr (std::integral<T>)
            detail::fixed_write(s, std::bit_cast<std::make_unsigned_t<T>>(v));
        else if constexpr (sizeof(T) == 4) {
            static_assert(std::numeric_limits<T>::is_iec559);
            detail::fixed_write(s, std::bit_cast<std::uint32_t>(v));
        } else {
            static_assert(sizeof(T) == 8 && std::numeric_limits<T>::is_iec559);
            detail::fixed_write(s, std::bit_cast<std::uint64_t>(v));
        }
    }
    template <class T> static T scalar_read(std::istream& s) {
        if constexpr (std::same_as<T, bool>) {
            auto b = detail::get(s);
            if (b != 0 && b != 1)
                throw CError("invalid boolean");
            return b != 0;
        } else if constexpr (std::integral<T>)
            return std::bit_cast<T>(detail::fixed_read<std::make_unsigned_t<T>>(s));
        else if constexpr (sizeof(T) == 4)
            return std::bit_cast<T>(detail::fixed_read<std::uint32_t>(s));
        else
            return std::bit_cast<T>(detail::fixed_read<std::uint64_t>(s));
    }
    static void sequenceBeginWrite(std::ostream& s, std::size_t n) {
        if (n > UINT32_MAX)
            throw CError("sequence too large");
        scalar_write(s, static_cast<std::uint32_t>(n));
    }
    static std::size_t sequenceBeginRead(std::istream& s) {
        return scalar_read<std::uint32_t>(s);
    }
    static void sequenceItemWrite(std::ostream&) {}
    static void sequenceEndWrite(std::ostream&) {}
    static void sequenceItemRead(std::istream&) {}
    static void sequenceEndRead(std::istream&) {}
    static void stringWrite(std::ostream& s, std::string_view v) {
        sequenceBeginWrite(s, v.size());
        detail::literal(s, v);
    }
    template <class S> static S string_read_into(std::istream& s, std::size_t max, S v) {
        return detail::sized_string_read(s, sequenceBeginRead(s), max, std::move(v));
    }
    static std::string stringRead(std::istream& s, std::size_t max) {
        return string_read_into(s, max, std::string{});
    }
};
struct CWire : CBinary {
    static constexpr std::string_view id = "wire", label = "Network Wire";
    template <class T> static void scalar_write(std::ostream& s, T v) {
        if constexpr (std::integral<T> && !std::same_as<T, bool>) {
            using U = std::make_unsigned_t<T>;
            U u = static_cast<U>(v);
            if constexpr (std::is_signed_v<T>)
                u = static_cast<U>(static_cast<U>(u << 1) ^
                                   static_cast<U>(v < 0 ? std::numeric_limits<U>::max() : 0));
            detail::var_write(s, u);
        } else
            CBinary::scalar_write(s, v);
    }
    template <class T> static T scalar_read(std::istream& s) {
        if constexpr (std::integral<T> && !std::same_as<T, bool>) {
            using U = std::make_unsigned_t<T>;
            U u = detail::var_read<U>(s);
            if constexpr (std::is_signed_v<T>)
                u = static_cast<U>((u >> 1) ^
                                   static_cast<U>(u & 1 ? std::numeric_limits<U>::max() : 0));
            return std::bit_cast<T>(u);
        } else
            return CBinary::scalar_read<T>(s);
    }
    static void sequenceBeginWrite(std::ostream& s, std::size_t n) {
        if (n > UINT32_MAX)
            throw CError("sequence too large");
        scalar_write(s, static_cast<std::uint32_t>(n));
    }
    static std::size_t sequenceBeginRead(std::istream& s) {
        return scalar_read<std::uint32_t>(s);
    }
    static void stringWrite(std::ostream& s, std::string_view v) {
        sequenceBeginWrite(s, v.size());
        detail::literal(s, v);
    }
    template <class S> static S string_read_into(std::istream& s, std::size_t max, S v) {
        return detail::sized_string_read(s, sequenceBeginRead(s), max, std::move(v));
    }
    static std::string stringRead(std::istream& s, std::size_t max) {
        return string_read_into(s, max, std::string{});
    }
};
} // namespace lo6rs::serialization
