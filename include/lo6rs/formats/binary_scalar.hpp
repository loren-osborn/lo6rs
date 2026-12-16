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

/// Read a native Binary Boolean, fixed-width integer or IEEE floating value.
/// Floating values preserve their bit representation (including signed zero
/// and NaN payloads). No context-specific physical override is applied.
template <detail::NativeBinaryScalar T>
[[nodiscard]] CResult<T> read_binary_scalar_impl(std::istream& s, CCallStackDebugContext& context) {
    if constexpr (std::same_as<T, bool>)
        return read_binary_boolean_impl(s, {}, {}, context);
    else if constexpr (std::integral<T>) {
        using U = std::make_unsigned_t<T>;
        if constexpr (std::same_as<T, U>)
            return read_fixed_impl<U>(s, context);
        else
            return detail::scalar_from_bits<T>(read_fixed_impl<U>(s, context));
    } else if constexpr (sizeof(T) == 4)
        return detail::scalar_from_bits<T>(read_fixed_impl<std::uint32_t>(s, context));
    else
        return detail::scalar_from_bits<T>(read_fixed_impl<std::uint64_t>(s, context));
}

/// Write a native Binary scalar using the existing little-endian representation.
/// On failure an already emitted prefix is retained; no retry or rewind occurs.
template <detail::NativeBinaryScalar T>
[[nodiscard]] CResult<std::monostate> write_binary_scalar_impl(std::ostream& s, T value,
                                                               CCallStackDebugContext& context) {
    if constexpr (std::same_as<T, bool>)
        return write_byte_impl(s, value ? 1 : 0, context);
    else if constexpr (std::integral<T>)
        return write_fixed_impl(s, std::bit_cast<std::make_unsigned_t<T>>(value), context);
    else if constexpr (sizeof(T) == 4)
        return write_fixed_impl(s, std::bit_cast<std::uint32_t>(value), context);
    else
        return write_fixed_impl(s, std::bit_cast<std::uint64_t>(value), context);
}

/// Read a native Wire scalar. Integers use canonical varints, with zigzag for
/// signed values; Boolean and floating representations match native Binary.
template <detail::NativeBinaryScalar T>
[[nodiscard]] CResult<T> read_wire_scalar_impl(std::istream& s, CCallStackDebugContext& context) {
    if constexpr (std::integral<T> && !std::same_as<T, bool>) {
        using U = std::make_unsigned_t<T>;
        if constexpr (std::same_as<T, U>)
            return read_varint_impl<U>(s, context);
        else {
            const auto bits = read_varint_impl<U>(s, context);
            if (bits.encounteredError())
                return CResult<T>::propagateFailure(bits);
            U u = bits.value();
            if constexpr (std::is_signed_v<T>)
                u = static_cast<U>((u >> 1) ^
                                   static_cast<U>(u & 1 ? std::numeric_limits<U>::max() : 0));
            return std::bit_cast<T>(u);
        }
    } else
        return read_binary_scalar_impl<T>(s, context);
}

/// Write a native Wire scalar using the same canonical representations as read.
template <detail::NativeBinaryScalar T>
[[nodiscard]] CResult<std::monostate> write_wire_scalar_impl(std::ostream& s, T value,
                                                             CCallStackDebugContext& context) {
    if constexpr (std::integral<T> && !std::same_as<T, bool>) {
        using U = std::make_unsigned_t<T>;
        U u = static_cast<U>(value);
        if constexpr (std::is_signed_v<T>)
            u = static_cast<U>(static_cast<U>(u << 1) ^
                               static_cast<U>(value < 0 ? std::numeric_limits<U>::max() : 0));
        return write_varint_impl(s, u, context);
    } else
        return write_binary_scalar_impl(s, value, context);
}
} // namespace detail

/// Native Binary scalar result API; preserves the exact representation.
template <detail::NativeBinaryScalar T>
[[nodiscard]] CResult<T> tryReadBinaryScalar(std::istream& s) {
    CCallStackDebugContext context;
    return detail::read_binary_scalar_impl<T>(s, context);
}
template <detail::NativeBinaryScalar T>
[[nodiscard]] CResult<std::monostate> tryWriteBinaryScalar(std::ostream& s, T value) {
    CCallStackDebugContext context;
    return detail::write_binary_scalar_impl(s, value, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
template <detail::NativeBinaryScalar T> T readBinaryScalar(std::istream& s) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return ::lo6rs::detail::take_fresh_success(detail::read_binary_scalar_impl<T>(s, context));
}
/// @throwingoptin
template <detail::NativeBinaryScalar T> void writeBinaryScalar(std::ostream& s, T value) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    (void)::lo6rs::detail::take_fresh_success(detail::write_binary_scalar_impl(s, value, context));
}
#endif

/// Native Wire scalar result API; preserves the exact representation.
template <detail::NativeBinaryScalar T>
[[nodiscard]] CResult<T> tryReadWireScalar(std::istream& s) {
    CCallStackDebugContext context;
    return detail::read_wire_scalar_impl<T>(s, context);
}
template <detail::NativeBinaryScalar T>
[[nodiscard]] CResult<std::monostate> tryWriteWireScalar(std::ostream& s, T value) {
    CCallStackDebugContext context;
    return detail::write_wire_scalar_impl(s, value, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
template <detail::NativeBinaryScalar T> T readWireScalar(std::istream& s) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return ::lo6rs::detail::take_fresh_success(detail::read_wire_scalar_impl<T>(s, context));
}
/// @throwingoptin
template <detail::NativeBinaryScalar T> void writeWireScalar(std::ostream& s, T value) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    (void)::lo6rs::detail::take_fresh_success(detail::write_wire_scalar_impl(s, value, context));
}
#endif

} // namespace lo6rs::serialization
