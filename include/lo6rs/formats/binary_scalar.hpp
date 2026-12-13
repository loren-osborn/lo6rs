/** @file
 * @brief Result-first native Binary and Wire scalar representations.
 */
#pragma once
#include <lo6rs/formats/primitive_read.hpp>
#include <lo6rs/formats/primitive_write.hpp>
#include <bit>
#include <limits>
#include <type_traits>

namespace lo6rs::serialization {
namespace detail {
template <class T>
concept NativeBinaryScalar = std::same_as<T, std::remove_cv_t<T>> &&
                             ((std::integral<T> && sizeof(T) <= 8) ||
                              (std::floating_point<T> && (sizeof(T) == 4 || sizeof(T) == 8) &&
                               std::numeric_limits<T>::is_iec559));

// A representation conversion cannot fail after a successful primitive read.
// Keep the original immutable error and its context on failure.
template <class T, class U> CResult<T> scalar_from_bits(const CResult<U>& bits) {
    if (bits.encounteredError())
        return CResult<T>::propagateFailure(bits);
    return std::bit_cast<T>(bits.value());
}
} // namespace detail

/// Read a native Binary Boolean, fixed-width integer or IEEE floating value.
/// Floating values preserve their bit representation (including signed zero
/// and NaN payloads). No context-specific physical override is applied.
template <detail::NativeBinaryScalar T>
[[nodiscard]] CResult<T> tryReadBinaryScalar(std::istream& s) {
    if constexpr (std::same_as<T, bool>)
        return tryReadBinaryBoolean(s);
    else if constexpr (std::integral<T>) {
        using U = std::make_unsigned_t<T>;
        if constexpr (std::same_as<T, U>)
            return tryReadFixed<U>(s);
        else
            return detail::scalar_from_bits<T>(tryReadFixed<U>(s));
    } else if constexpr (sizeof(T) == 4)
        return detail::scalar_from_bits<T>(tryReadFixed<std::uint32_t>(s));
    else
        return detail::scalar_from_bits<T>(tryReadFixed<std::uint64_t>(s));
}

/// Write a native Binary scalar using the existing little-endian representation.
/// On failure an already emitted prefix is retained; no retry or rewind occurs.
template <detail::NativeBinaryScalar T>
[[nodiscard]] CResult<std::monostate> tryWriteBinaryScalar(std::ostream& s, T value) {
    if constexpr (std::same_as<T, bool>)
        return tryWriteByte(s, value ? 1 : 0);
    else if constexpr (std::integral<T>)
        return tryWriteFixed(s, std::bit_cast<std::make_unsigned_t<T>>(value));
    else if constexpr (sizeof(T) == 4)
        return tryWriteFixed(s, std::bit_cast<std::uint32_t>(value));
    else
        return tryWriteFixed(s, std::bit_cast<std::uint64_t>(value));
}

/// Read a native Wire scalar. Integers use canonical varints, with zigzag for
/// signed values; Boolean and floating representations match native Binary.
template <detail::NativeBinaryScalar T>
[[nodiscard]] CResult<T> tryReadWireScalar(std::istream& s) {
    if constexpr (std::integral<T> && !std::same_as<T, bool>) {
        using U = std::make_unsigned_t<T>;
        if constexpr (std::same_as<T, U>)
            return tryReadVarint<U>(s);
        else {
            const auto bits = tryReadVarint<U>(s);
            if (bits.encounteredError())
                return CResult<T>::propagateFailure(bits);
            U u = bits.value();
            if constexpr (std::is_signed_v<T>)
                u = static_cast<U>((u >> 1) ^
                                   static_cast<U>(u & 1 ? std::numeric_limits<U>::max() : 0));
            return std::bit_cast<T>(u);
        }
    } else
        return tryReadBinaryScalar<T>(s);
}

/// Write a native Wire scalar using the same canonical representations as read.
template <detail::NativeBinaryScalar T>
[[nodiscard]] CResult<std::monostate> tryWriteWireScalar(std::ostream& s, T value) {
    if constexpr (std::integral<T> && !std::same_as<T, bool>) {
        using U = std::make_unsigned_t<T>;
        U u = static_cast<U>(value);
        if constexpr (std::is_signed_v<T>)
            u = static_cast<U>(static_cast<U>(u << 1) ^
                               static_cast<U>(value < 0 ? std::numeric_limits<U>::max() : 0));
        return tryWriteVarint(s, u);
    } else
        return tryWriteBinaryScalar(s, value);
}
} // namespace lo6rs::serialization
