/** @file
 * @brief Bounded bit and byte cursors over caller-owned storage.
 */
#pragma once
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace lo6rs::serialization {
static_assert(CHAR_BIT == 8, "LO6RS bit cursors require eight-bit bytes");
/// Order in which successive stream bits occupy each physical octet.
enum class StreamBitOrder { MOST_SIGNIFICANT_FIRST, LEAST_SIGNIFICANT_FIRST };
/// Order in which the significant bits of an integer enter the stream.
enum class StreamValueBitOrder { MOST_SIGNIFICANT_FIRST, LEAST_SIGNIFICANT_FIRST };
/// Required value of explicitly written or checked padding bits.
enum class StreamPaddingBit { ZERO, ONE };
/// Structured result of a bounded cursor operation; NONE means success.
enum class StreamBitError {
    NONE,
    INVALID_EXTENT,
    INVALID_ORDER,
    INVALID_WIDTH,
    VALUE_OUT_OF_RANGE,
    OUT_OF_BOUNDS,
    UNALIGNED,
    INVALID_PADDING,
    NOT_AT_END,
    FINISHED,
    IO_FAILURE,
    INVALID_RANGE,
    INVALID_POLICY
};

namespace stream_detail {
// Use division rather than multiplying the span size or rounding a bit count
// by adding seven: either operation could overflow size_t.
class CBitCursorState {
protected:
    std::size_t m_position = 0;
    std::size_t m_limit;
    StreamBitOrder m_order;
    StreamBitError m_error = StreamBitError::NONE;

    CBitCursorState(std::size_t bytes, std::size_t limit, StreamBitOrder order) noexcept
        : m_limit(limit), m_order(order) {
        if (limit / 8 + (limit % 8 != 0 ? 1u : 0u) > bytes)
            m_error = StreamBitError::INVALID_EXTENT;
        else if (order != StreamBitOrder::MOST_SIGNIFICANT_FIRST &&
                 order != StreamBitOrder::LEAST_SIGNIFICANT_FIRST)
            m_error = StreamBitError::INVALID_ORDER;
    }
    CBitCursorState(const CBitCursorState&) = delete;
    CBitCursorState& operator=(const CBitCursorState&) = delete;

    static bool validOrder(StreamValueBitOrder order) noexcept {
        return order == StreamValueBitOrder::MOST_SIGNIFICANT_FIRST ||
               order == StreamValueBitOrder::LEAST_SIGNIFICANT_FIRST;
    }
    static bool validPadding(StreamPaddingBit padding) noexcept {
        return padding == StreamPaddingBit::ZERO || padding == StreamPaddingBit::ONE;
    }
    unsigned physicalShift(std::size_t offset) const noexcept {
        const auto bit = static_cast<unsigned>(offset % 8);
        return m_order == StreamBitOrder::MOST_SIGNIFICANT_FIRST ? 7u - bit : bit;
    }
    static unsigned valueShift(unsigned index, unsigned width, StreamValueBitOrder order) noexcept {
        return order == StreamValueBitOrder::MOST_SIGNIFICANT_FIRST ? width - 1u - index : index;
    }
    unsigned alignmentBits() const noexcept {
        return static_cast<unsigned>((8 - m_position % 8) % 8);
    }
    StreamBitError checkBits(unsigned width, StreamValueBitOrder order) const noexcept {
        if (m_error != StreamBitError::NONE)
            return m_error;
        if (!validOrder(order))
            return StreamBitError::INVALID_ORDER;
        if (width > 64)
            return StreamBitError::INVALID_WIDTH;
        if (width > remaining())
            return StreamBitError::OUT_OF_BOUNDS;
        return StreamBitError::NONE;
    }
    StreamBitError checkBytes(std::size_t count) const noexcept {
        if (m_error != StreamBitError::NONE)
            return m_error;
        if (m_position % 8 != 0)
            return StreamBitError::UNALIGNED;
        if (count > remaining() / 8)
            return StreamBitError::OUT_OF_BOUNDS;
        return StreamBitError::NONE;
    }

public:
    /// Number of meaningful bits consumed or produced, including internal alignment.
    std::size_t position() const noexcept {
        return m_position;
    }
    /// Remaining bit budget; zero for an invalid cursor.
    std::size_t remaining() const noexcept {
        return m_error == StreamBitError::NONE ? m_limit - m_position : 0;
    }
};
} // namespace stream_detail

/** Sequential unsigned bit writer over a mutable, non-owning byte span.
 * The span must outlive the writer; no concurrent mutation is supported.
 * The explicit bit limit is a maximum, not a requirement to fill the span.
 * Invalid construction is reported by subsequent operations. Validation errors
 * leave bytes and position unchanged. New partial bytes are initialized on
 * first use; bytes beyond the written extent are untouched.
 */
class CBitWriter final : private stream_detail::CBitCursorState {
    std::span<std::byte> m_bytes;
    bool m_bFinished = false;

public:
    using stream_detail::CBitCursorState::position;
    using stream_detail::CBitCursorState::remaining;

    CBitWriter(std::span<std::byte> bytes, std::size_t limit, StreamBitOrder order) noexcept
        : CBitCursorState(bytes.size(), limit, order), m_bytes(bytes) {}

    /// Write up to 64 bits, rejecting values which do not fit (including width zero).
    StreamBitError writeBits(std::uint64_t value, unsigned width,
                             StreamValueBitOrder order) noexcept {
        if (m_bFinished)
            return StreamBitError::FINISHED;
        const auto error = checkBits(width, order);
        if (error != StreamBitError::NONE)
            return error;
        if (width < 64 && (value >> width) != 0)
            return StreamBitError::VALUE_OUT_OF_RANGE;
        for (unsigned i = 0; i < width; ++i) {
            auto& byte = m_bytes[m_position / 8];
            if (m_position % 8 == 0)
                byte = std::byte{0};
            const auto bit = static_cast<unsigned>((value >> valueShift(i, width, order)) & 1u);
            byte |= static_cast<std::byte>(bit << physicalShift(m_position));
            ++m_position;
        }
        return StreamBitError::NONE;
    }
    /// Preflight an aligned byte transfer without changing bytes or position.
    StreamBitError byteWriteStatus(std::size_t count) const noexcept {
        return m_bFinished ? StreamBitError::FINISHED : checkBytes(count);
    }
    /// Copy raw octets at a byte boundary, independent of packing order.
    /// Overlapping source and destination are permitted; no implicit padding.
    StreamBitError writeBytes(std::span<const std::byte> bytes) noexcept {
        const auto error = byteWriteStatus(bytes.size());
        if (error != StreamBitError::NONE)
            return error;
        if (!bytes.empty())
            std::memmove(m_bytes.data() + m_position / 8, bytes.data(), bytes.size());
        m_position += bytes.size() * 8;
        return StreamBitError::NONE;
    }
    /// Pad to the next octet boundary within the meaningful bit budget.
    StreamBitError alignToByte(StreamPaddingBit padding) noexcept {
        if (m_bFinished)
            return StreamBitError::FINISHED;
        if (m_error != StreamBitError::NONE)
            return m_error;
        if (!validPadding(padding))
            return StreamBitError::INVALID_PADDING;
        const auto count = alignmentBits();
        const auto value = padding == StreamPaddingBit::ONE ? (std::uint64_t{1} << count) - 1 : 0;
        return writeBits(value, count, StreamValueBitOrder::MOST_SIGNIFICANT_FIRST);
    }
    /** Finalize the last physical octet and prohibit subsequent writes.
     * Final padding is outside the meaningful extent: position() does not change.
     * The caller publishes exactly ceil(position()/8) bytes and retains the bit
     * extent if the enclosing format does not independently determine it.
     * Destruction does not implicitly finalize or publish bytes.
     */
    StreamBitError finish(StreamPaddingBit padding) noexcept {
        if (m_bFinished)
            return StreamBitError::FINISHED;
        if (m_error != StreamBitError::NONE)
            return m_error;
        if (!validPadding(padding))
            return StreamBitError::INVALID_PADDING;
        // The partial byte already exists; use its local offsets to avoid
        // adding final padding to the meaningful position (possibly SIZE_MAX).
        if (m_position % 8 != 0 && padding == StreamPaddingBit::ONE) {
            for (auto bit = m_position % 8; bit < 8; ++bit)
                m_bytes[m_position / 8] |= static_cast<std::byte>(1u << physicalShift(bit));
        }
        m_bFinished = true;
        return StreamBitError::NONE;
    }
};

/** Sequential reader over a non-owning byte span and exact meaningful extent.
 * The span must outlive the reader and remain unchanged except for explicit
 * overlapping byte transfers. Failed validation never consumes input or changes
 * the output. A span may contain additional bytes beyond the bounded payload.
 */
class CBitReader final : private stream_detail::CBitCursorState {
    std::span<const std::byte> m_bytes;

    unsigned bitAt(std::size_t position) const noexcept {
        return (std::to_integer<unsigned>(m_bytes[position / 8]) >> physicalShift(position)) & 1u;
    }

public:
    using stream_detail::CBitCursorState::position;
    using stream_detail::CBitCursorState::remaining;

    CBitReader(std::span<const std::byte> bytes, std::size_t extent, StreamBitOrder order) noexcept
        : CBitCursorState(bytes.size(), extent, order), m_bytes(bytes) {}

    /// Decode up to 64 bits, updating value and position only on success.
    StreamBitError readBits(std::uint64_t& value, unsigned width,
                            StreamValueBitOrder order) noexcept {
        const auto error = checkBits(width, order);
        if (error != StreamBitError::NONE)
            return error;
        std::uint64_t decoded = 0;
        for (unsigned i = 0; i < width; ++i) {
            decoded |= static_cast<std::uint64_t>(bitAt(m_position)) << valueShift(i, width, order);
            ++m_position;
        }
        value = decoded;
        return StreamBitError::NONE;
    }
    /** Borrow an aligned byte window without consuming it.
     * The view shares the backing storage lifetime. On failure, bytes and
     * position and the output view remain unchanged; the view is not an
     * owning snapshot.
     */
    StreamBitError peekBytes(std::size_t count, std::span<const std::byte>& bytes) const noexcept {
        const auto error = checkBytes(count);
        if (error != StreamBitError::NONE)
            return error;
        bytes = m_bytes.subspan(m_position / 8, count);
        return StreamBitError::NONE;
    }
    /// Copy raw octets at a byte boundary, allowing overlapping ranges.
    StreamBitError readBytes(std::span<std::byte> bytes) noexcept {
        const auto error = checkBytes(bytes.size());
        if (error != StreamBitError::NONE)
            return error;
        if (!bytes.empty())
            std::memmove(bytes.data(), m_bytes.data() + m_position / 8, bytes.size());
        m_position += bytes.size() * 8;
        return StreamBitError::NONE;
    }
    /// Skip known meaningful bits without interpreting them or testing padding.
    StreamBitError skipBits(std::size_t count) noexcept {
        if (m_error != StreamBitError::NONE)
            return m_error;
        if (count > remaining())
            return StreamBitError::OUT_OF_BOUNDS;
        m_position += count;
        return StreamBitError::NONE;
    }
    /// Verify and consume padding up to the next octet boundary within the extent.
    StreamBitError alignToByte(StreamPaddingBit padding) noexcept {
        if (m_error != StreamBitError::NONE)
            return m_error;
        if (!validPadding(padding))
            return StreamBitError::INVALID_PADDING;
        const auto count = alignmentBits();
        if (count > remaining())
            return StreamBitError::OUT_OF_BOUNDS;
        const auto expected = padding == StreamPaddingBit::ONE ? 1u : 0u;
        for (unsigned i = 0; i < count; ++i)
            if (bitAt(m_position + i) != expected)
                return StreamBitError::INVALID_PADDING;
        m_position += count;
        return StreamBitError::NONE;
    }
    /// Verify unused bits of the final physical octet after consuming the exact extent.
    /// Does not consume padding or inspect bytes outside the bounded payload.
    StreamBitError verifyFinalPadding(StreamPaddingBit padding) const noexcept {
        if (m_error != StreamBitError::NONE)
            return m_error;
        if (!validPadding(padding))
            return StreamBitError::INVALID_PADDING;
        if (remaining() != 0)
            return StreamBitError::NOT_AT_END;
        if (m_position % 8 != 0) {
            const auto byte = std::to_integer<unsigned>(m_bytes[m_position / 8]);
            const auto expected = padding == StreamPaddingBit::ONE ? 1u : 0u;
            for (auto bit = m_position % 8; bit < 8; ++bit)
                if (((byte >> physicalShift(bit)) & 1u) != expected)
                    return StreamBitError::INVALID_PADDING;
        }
        return StreamBitError::NONE;
    }
};
} // namespace lo6rs::serialization
