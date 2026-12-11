/** @file
 * @brief Checked inclusive integer ranges on the existing bit cursors.
 */
#pragma once
#include <lo6rs/stream/bit_stream.hpp>
#include <bit>
#include <concepts>
#include <limits>
#include <optional>
#include <type_traits>

namespace lo6rs::serialization {
/// Value significance is always low bits first; cursor packing is independent.
enum class BoundedBitEncoding { FIXED_WIDTH, COMPACT_LOW_PREFIX };
enum class BoundedBitRangePolicy { REJECT, CLAMP };
/// Meaningful bits, never a rounded byte count. Equal endpoints mean fixed extent.
struct CBitExtent {
    unsigned m_minimum;
    unsigned m_maximum;
};

/// A reusable inclusive integral range (including singleton and full-width ranges).
/// No allocations, exceptions, RTTI, prefixes outside the specified encoding,
/// implicit alignment or global policy. Invalid construction is reported by status().
/// A failed read leaves the destination unchanged, but may consume a prefix.
/// A failed compound operation on a stream must not be retried in place.
template <std::integral T>
    requires(!std::same_as<T, bool> && !std::is_const_v<T> && !std::is_volatile_v<T> &&
             std::numeric_limits<std::make_unsigned_t<T>>::digits <= 64)
class CBitBoundedIntegerCodec final {
    T m_minimum;
    T m_maximum;
    BoundedBitEncoding m_encoding;
    BoundedBitRangePolicy m_policy;
    static constexpr auto LOW = StreamValueBitOrder::LEAST_SIGNIFICANT_FIRST;

    // Unsigned arithmetic is modulo 2^64, including signed extrema. The
    // inclusive distance fits uint64_t even when the cardinality does not.
    constexpr std::uint64_t range() const noexcept {
        return static_cast<std::uint64_t>(m_maximum) - static_cast<std::uint64_t>(m_minimum);
    }
    constexpr unsigned width() const noexcept {
        return static_cast<unsigned>(std::bit_width(range()));
    }
    constexpr T valueFromOffset(std::uint64_t offset) const noexcept {
        using U = std::make_unsigned_t<T>;
        return std::bit_cast<T>(static_cast<U>(static_cast<std::uint64_t>(m_minimum) + offset));
    }
    constexpr unsigned encodedWidth(std::uint64_t offset) const noexcept {
        const auto k = width();
        if (!k || m_encoding == BoundedBitEncoding::FIXED_WIDTH)
            return k;
        const auto mask = (std::uint64_t{1} << (k - 1)) - 1;
        return (offset & mask) >= range() - mask ? k - 1 : k;
    }

public:
    constexpr CBitBoundedIntegerCodec(T minimum, T maximum,
                                      BoundedBitEncoding encoding = BoundedBitEncoding::FIXED_WIDTH,
                                      BoundedBitRangePolicy policy = BoundedBitRangePolicy::REJECT) noexcept
        : m_minimum(minimum), m_maximum(maximum), m_encoding(encoding), m_policy(policy) {}
    constexpr StreamBitError status() const noexcept {
        if (m_minimum > m_maximum)
            return StreamBitError::INVALID_RANGE;
        if ((m_encoding != BoundedBitEncoding::FIXED_WIDTH &&
             m_encoding != BoundedBitEncoding::COMPACT_LOW_PREFIX) ||
            (m_policy != BoundedBitRangePolicy::REJECT && m_policy != BoundedBitRangePolicy::CLAMP))
            return StreamBitError::INVALID_POLICY;
        return StreamBitError::NONE;
    }
    /// Invalid ranges/policies have no extent. Full ranges in compact mode are fixed.
    constexpr std::optional<CBitExtent> bitExtent() const noexcept {
        if (status() != StreamBitError::NONE)
            return std::nullopt;
        const auto k = width();
        const bool variable = k && m_encoding == BoundedBitEncoding::COMPACT_LOW_PREFIX &&
                              range() - ((std::uint64_t{1} << (k - 1)) - 1) <
                                  (std::uint64_t{1} << (k - 1));
        return CBitExtent{variable ? k - 1 : k, k};
    }
    template <class Writer>
        requires(std::same_as<Writer, CBitWriter> || std::same_as<Writer, CStreamBitWriter>)
    StreamBitError write(Writer& writer, T value) const {
        if (const auto error = status(); error != StreamBitError::NONE)
            return error;
        if (value < m_minimum || value > m_maximum) {
            if (m_minimum == m_maximum || m_policy == BoundedBitRangePolicy::REJECT)
                return StreamBitError::VALUE_OUT_OF_RANGE;
            value = value < m_minimum ? m_minimum : m_maximum;
        }
        const auto offset = static_cast<std::uint64_t>(value) - static_cast<std::uint64_t>(m_minimum);
        // A single cursor call preflights the complete chosen extent. A short
        // prefix is already the entire offset; it needs no masking or suffix.
        return writer.writeBits(offset, encodedWidth(offset), LOW);
    }
    template <class Reader>
        requires(std::same_as<Reader, CBitReader> || std::same_as<Reader, CStreamBitReader>)
    StreamBitError read(Reader& reader, T& value) const {
        if (const auto error = status(); error != StreamBitError::NONE)
            return error;
        const auto k = width();
        std::uint64_t offset = 0;
        if (k && m_encoding == BoundedBitEncoding::COMPACT_LOW_PREFIX) {
            const auto mask = (std::uint64_t{1} << (k - 1)) - 1;
            if (const auto error = reader.readBits(offset, k - 1, LOW); error != StreamBitError::NONE)
                return error;
            if (offset < range() - mask) {
                std::uint64_t high = 0;
                if (const auto error = reader.readBits(high, 1, LOW); error != StreamBitError::NONE)
                    return error;
                offset |= high << (k - 1);
            }
        } else if (const auto error = reader.readBits(offset, k, LOW); error != StreamBitError::NONE) {
            return error;
        }
        if (offset > range())
            return StreamBitError::VALUE_OUT_OF_RANGE;
        value = valueFromOffset(offset);
        return StreamBitError::NONE;
    }
    /// Decode (and validate) the physical prefix, not the maximum bit width.
    template <class Reader> StreamBitError skip(Reader& reader) const {
        T ignored{};
        return read(reader, ignored);
    }
};
} // namespace lo6rs::serialization
