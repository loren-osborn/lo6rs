/** @file
 * @brief Bounded sequential bit/byte cursors over ordinary streams.
 */
#pragma once
#include <lo6rs/stream/bit_cursor.hpp>
#include <lo6rs/config.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <algorithm>
#include <istream>
#include <ostream>

namespace lo6rs::serialization {
/** Stream-backed bit writer with one pending octet and a maximum bit extent.
 * The stream must outlive the cursor and must not be accessed independently
 * until finish(). No seeking, implicit alignment or destructor publication.
 * Validation errors do not change state. I/O failure is terminal: previously
 * emitted bytes cannot be rolled back, and position is not a retry offset.
 * Anticipated ios_base::failure at cursor I/O is reported as IO_FAILURE;
 * unrelated application exceptions are not intercepted. finish() emits final
 * padding but does not flush the host stream.
 */
class CStreamBitWriter final : private stream_detail::CBitCursorState {
    std::ostream& m_out;
    unsigned m_octet = 0;
    bool m_bFinished = false;

    StreamBitError emit() {
        m_error = StreamBitError::IO_FAILURE;
#if LO6RS_HAS_EXCEPTIONS
        try {
            m_out.put(static_cast<char>(m_octet));
        } catch (const std::ios_base::failure&) {
            return m_error;
        }
#else
        m_out.put(static_cast<char>(m_octet));
#endif
        if (m_out) {
            m_octet = 0;
            m_error = StreamBitError::NONE;
        }
        return m_error;
    }

public:
    using stream_detail::CBitCursorState::position;
    using stream_detail::CBitCursorState::remaining;
    CStreamBitWriter(std::ostream& out, std::size_t limit, StreamBitOrder order) noexcept
        : CBitCursorState(limit / 8 + (limit % 8 != 0 ? 1u : 0u), limit, order), m_out(out) {
#if !LO6RS_HAS_EXCEPTIONS
        if (m_out.exceptions() != std::ios_base::goodbit)
            m_error = StreamBitError::IO_FAILURE;
#endif
    }

    /// Write at most 64 significant bits; no implicit padding.
    StreamBitError writeBits(std::uint64_t value, unsigned width, StreamValueBitOrder order) {
        if (m_bFinished)
            return StreamBitError::FINISHED;
        const auto error = checkBits(width, order);
        if (error != StreamBitError::NONE)
            return error;
        if (width < 64 && (value >> width) != 0)
            return StreamBitError::VALUE_OUT_OF_RANGE;
        for (unsigned i = 0; i < width; ++i) {
            const auto bit = static_cast<unsigned>((value >> valueShift(i, width, order)) & 1u);
            m_octet |= bit << physicalShift(m_position);
            ++m_position;
            if (m_position % 8 == 0 && emit() != StreamBitError::NONE)
                return m_error;
        }
        return StreamBitError::NONE;
    }
    /// Preflight a raw aligned byte transfer.
    StreamBitError byteWriteStatus(std::size_t count) const noexcept {
        return m_bFinished ? StreamBitError::FINISHED : checkBytes(count);
    }
    /// Transfer raw octets in bounded chunks, independent of packing order.
    StreamBitError writeBytes(std::span<const std::byte> bytes) {
        const auto error = byteWriteStatus(bytes.size());
        if (error != StreamBitError::NONE)
            return error;
        while (!bytes.empty()) {
            const auto count = std::min(bytes.size(), std::size_t{4096});
            m_error = StreamBitError::IO_FAILURE;
#if LO6RS_HAS_EXCEPTIONS
            try {
                m_out.write(reinterpret_cast<const char*>(bytes.data()),
                            static_cast<std::streamsize>(count));
            } catch (const std::ios_base::failure&) {
                return m_error;
            }
#else
            m_out.write(reinterpret_cast<const char*>(bytes.data()),
                        static_cast<std::streamsize>(count));
#endif
            if (!m_out)
                return m_error;
            m_error = StreamBitError::NONE;
            m_position += count * 8;
            bytes = bytes.subspan(count);
        }
        return StreamBitError::NONE;
    }
    /// Run a synchronous byte writer at an already aligned position, bounded
    /// by both the cursor and maximum_bytes. No prefix or padding is added.
    /// The callback must not retain the stream, reenter this cursor or suppress
    /// I/O failures. Failure is terminal, including a thrown callback.
    template <class Action>
    StreamBitError withAlignedOutput(std::size_t maximum_bytes, Action action) {
        if (const auto error = byteWriteStatus(0); error != StreamBitError::NONE)
            return error;
        const auto budget = std::min(maximum_bytes, remaining() / 8);
        auto remaining_bytes = budget;
        detail::CLimitedOutput bound(m_out.rdbuf(), remaining_bytes);
        std::ostream output(&bound);
        m_error = StreamBitError::IO_FAILURE;
        if (!m_out)
            return m_error;
        action(output);
        if (!output)
            return m_error;
        m_position += (budget - remaining_bytes) * 8;
        m_error = StreamBitError::NONE;
        return m_error;
    }
    /// Write explicit internal padding within the meaningful extent.
    StreamBitError alignToByte(StreamPaddingBit padding) {
        if (m_bFinished)
            return StreamBitError::FINISHED;
        if (m_error != StreamBitError::NONE)
            return m_error;
        if (!validPadding(padding))
            return StreamBitError::INVALID_PADDING;
        const auto count = alignmentBits();
        const auto value = padding == StreamPaddingBit::ONE ? (UINT64_C(1) << count) - 1 : 0;
        return writeBits(value, count, StreamValueBitOrder::MOST_SIGNIFICANT_FIRST);
    }
    /// Publish the final partial octet without increasing the meaningful extent.
    StreamBitError finish(StreamPaddingBit padding) {
        if (m_bFinished)
            return StreamBitError::FINISHED;
        if (m_error != StreamBitError::NONE)
            return m_error;
        if (!validPadding(padding))
            return StreamBitError::INVALID_PADDING;
        if (m_position % 8 != 0) {
            if (padding == StreamPaddingBit::ONE)
                for (auto bit = m_position % 8; bit < 8; ++bit)
                    m_octet |= 1u << physicalShift(bit);
            if (emit() != StreamBitError::NONE)
                return m_error;
        }
        m_bFinished = true;
        return StreamBitError::NONE;
    }
};

/** Sequential reader with one cached octet and an exact meaningful extent.
 * No seeking or read-ahead beyond the current physical octet. Validation
 * failures leave position and output unchanged. Transport failure is terminal;
 * a failed bit read preserves its output value, while an aligned byte transfer
 * may have filled part of the caller's span. Anticipated ios_base::failure
 * at cursor I/O is reported as IO_FAILURE. The host must discard the failed
 * enclosing operation.
 */
class CStreamBitReader final : private stream_detail::CBitCursorState {
    std::istream& m_in;
    unsigned m_octet = 0;

    StreamBitError fetch() {
        m_error = StreamBitError::IO_FAILURE;
        int byte;
#if LO6RS_HAS_EXCEPTIONS
        try {
            byte = m_in.get();
        } catch (const std::ios_base::failure&) {
            return m_error;
        }
#else
        byte = m_in.get();
#endif
        if (m_in) {
            m_octet = static_cast<unsigned char>(byte);
            m_error = StreamBitError::NONE;
        }
        return m_error;
    }
    unsigned bitAt(std::size_t position) const noexcept {
        return (m_octet >> physicalShift(position)) & 1u;
    }

public:
    using stream_detail::CBitCursorState::position;
    using stream_detail::CBitCursorState::remaining;
    CStreamBitReader(std::istream& in, std::size_t extent, StreamBitOrder order) noexcept
        : CBitCursorState(extent / 8 + (extent % 8 != 0 ? 1u : 0u), extent, order), m_in(in) {
#if !LO6RS_HAS_EXCEPTIONS
        if (m_in.exceptions() != std::ios_base::goodbit)
            m_error = StreamBitError::IO_FAILURE;
#endif
    }

    /// Decode at most 64 bits; publish the result only on success.
    StreamBitError readBits(std::uint64_t& value, unsigned width, StreamValueBitOrder order) {
        const auto error = checkBits(width, order);
        if (error != StreamBitError::NONE)
            return error;
        std::uint64_t decoded = 0;
        for (unsigned i = 0; i < width; ++i) {
            if (m_position % 8 == 0 && fetch() != StreamBitError::NONE)
                return m_error;
            decoded |= static_cast<std::uint64_t>(bitAt(m_position)) << valueShift(i, width, order);
            ++m_position;
        }
        value = decoded;
        return StreamBitError::NONE;
    }
    /// Preflight an aligned byte read without accessing the stream.
    StreamBitError byteReadStatus(std::size_t count) const noexcept {
        return checkBytes(count);
    }
    /// Transfer aligned octets directly into the caller's span.
    StreamBitError readBytes(std::span<std::byte> bytes) {
        const auto error = byteReadStatus(bytes.size());
        if (error != StreamBitError::NONE)
            return error;
        while (!bytes.empty()) {
            const auto count = std::min(bytes.size(), std::size_t{4096});
            m_error = StreamBitError::IO_FAILURE;
#if LO6RS_HAS_EXCEPTIONS
            try {
                m_in.read(reinterpret_cast<char*>(bytes.data()),
                          static_cast<std::streamsize>(count));
            } catch (const std::ios_base::failure&) {
                return m_error;
            }
#else
            m_in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(count));
#endif
            if (!m_in)
                return m_error;
            m_error = StreamBitError::NONE;
            m_position += count * 8;
            bytes = bytes.subspan(count);
        }
        return StreamBitError::NONE;
    }
    /// Run a synchronous byte reader at an already aligned position. The
    /// callback determines the actual extent within maximum_bytes, using a
    /// nonseekable bounded view. No read-ahead or implicit padding. Failure is
    /// terminal; semantic effects must be staged by the enclosing operation.
    template <class Action>
    StreamBitError withAlignedInput(std::size_t maximum_bytes, Action action) {
        if (const auto error = byteReadStatus(0); error != StreamBitError::NONE)
            return error;
        const auto budget = std::min(maximum_bytes, remaining() / 8);
        detail::CLimitedInput bound(m_in.rdbuf(), budget);
        std::istream input(&bound);
        m_error = StreamBitError::IO_FAILURE;
        if (!m_in)
            return m_error;
        action(input);
        if (!input)
            return m_error;
        m_position += (budget - bound.remaining()) * 8;
        m_error = StreamBitError::NONE;
        return m_error;
    }
    /// Consume uninterpreted bits, without seeking or inspecting padding.
    StreamBitError skipBits(std::size_t count) {
        if (m_error != StreamBitError::NONE)
            return m_error;
        if (count > remaining())
            return StreamBitError::OUT_OF_BOUNDS;
        while (count != 0) {
            const auto width = static_cast<unsigned>(std::min(count, std::size_t{64}));
            std::uint64_t ignored = 0;
            if (readBits(ignored, width, StreamValueBitOrder::MOST_SIGNIFICANT_FIRST) !=
                StreamBitError::NONE)
                return m_error;
            count -= width;
        }
        return StreamBitError::NONE;
    }
    /// Check buffered internal padding without consuming it on mismatch.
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
    /// Check unused final bits without reading another octet.
    StreamBitError verifyFinalPadding(StreamPaddingBit padding) const noexcept {
        if (m_error != StreamBitError::NONE)
            return m_error;
        if (!validPadding(padding))
            return StreamBitError::INVALID_PADDING;
        if (remaining() != 0)
            return StreamBitError::NOT_AT_END;
        if (m_position % 8 != 0) {
            const auto expected = padding == StreamPaddingBit::ONE ? 1u : 0u;
            for (auto bit = m_position % 8; bit < 8; ++bit)
                if (bitAt(bit) != expected)
                    return StreamBitError::INVALID_PADDING;
        }
        return StreamBitError::NONE;
    }
};
} // namespace lo6rs::serialization
