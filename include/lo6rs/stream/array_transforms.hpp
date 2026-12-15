/** @file
 * @brief Reversible byte rearrangement for fixed-width array elements.
 */
#pragma once
#include <lo6rs/stream/byte_transforms.hpp>

namespace lo6rs::serialization {
/** Array shape in element units except element size and row stride, which
 * are bytes. Rows may be zero; all other dimensions must be positive.
 * An absent row stride denotes dense interleaved storage. The permutation
 * gives the interleaved channel index for each physical plane; empty is
 * identity. Original row padding follows the planes, in row order.
 */
struct CPlanarArrayShape {
    std::size_t m_rows, m_columns, m_channels, m_elementBytes;
    std::optional<std::size_t> m_rowStrideBytes = std::nullopt;
    memory::Vector<std::size_t> m_planeOrder = {};
};

namespace stream_detail {
class CPlanarByteTransform final : public CByteTransform {
    CPlanarArrayShape m_shape;
    std::size_t m_denseRow, m_stride, m_planeBytes, m_sampleBytes, m_extent;
    memory::Vector<std::size_t> m_inverseOrder;

    static std::size_t product(std::size_t a, std::size_t b) {
        if (a && b > std::numeric_limits<std::size_t>::max() / a)
            throw CLegacyException("array transform extent overflow");
        return a * b;
    }
    void check(std::string_view bytes) const {
        if (bytes.size() != m_extent)
            throw CLegacyException("array transform extent mismatch");
    }
    static void emit(std::ostream& out, std::string_view bytes, std::size_t offset,
                     std::size_t count) {
        if (count)
            detail::literal(out, bytes.substr(offset, count));
    }

public:
    explicit CPlanarByteTransform(CPlanarArrayShape shape) : m_shape(std::move(shape)) {
        if (!m_shape.m_columns || !m_shape.m_channels || !m_shape.m_elementBytes)
            throw CLegacyException("invalid array transform shape");
        const auto channel_row = product(m_shape.m_columns, m_shape.m_elementBytes);
        m_denseRow = product(channel_row, m_shape.m_channels);
        m_stride = m_shape.m_rowStrideBytes.value_or(m_denseRow);
        if (m_stride < m_denseRow)
            throw CLegacyException("array transform stride smaller than row");
        m_extent = product(m_shape.m_rows, m_stride);
        m_planeBytes = product(m_shape.m_rows, channel_row);
        m_sampleBytes = product(m_planeBytes, m_shape.m_channels);
        if (!m_shape.m_planeOrder.empty()) {
            if (m_shape.m_planeOrder.size() != m_shape.m_channels)
                throw CLegacyException("invalid plane permutation size");
            m_inverseOrder.resize(m_shape.m_channels, m_shape.m_channels);
            for (std::size_t i = 0; i < m_shape.m_channels; ++i) {
                const auto channel = m_shape.m_planeOrder[i];
                if (channel >= m_shape.m_channels || m_inverseOrder[channel] != m_shape.m_channels)
                    throw CLegacyException("invalid plane permutation");
                m_inverseOrder[channel] = i;
            }
        }
    }
    std::size_t encode(std::string_view bytes, std::ostream& out) const override {
        check(bytes);
        if (!m_extent)
            return 0;
        for (std::size_t plane = 0; plane < m_shape.m_channels; ++plane) {
            const auto channel = m_shape.m_planeOrder.empty() ? plane : m_shape.m_planeOrder[plane];
            for (std::size_t row = 0; row < m_shape.m_rows; ++row)
                for (std::size_t col = 0; col < m_shape.m_columns; ++col)
                    emit(out, bytes,
                         row * m_stride +
                             (col * m_shape.m_channels + channel) * m_shape.m_elementBytes,
                         m_shape.m_elementBytes);
        }
        for (std::size_t row = 0; row < m_shape.m_rows; ++row)
            emit(out, bytes, row * m_stride + m_denseRow, m_stride - m_denseRow);
        return bytes.size();
    }
    std::size_t decode(std::string_view bytes, std::ostream& out) const override {
        check(bytes);
        if (!m_extent)
            return 0;
        for (std::size_t row = 0; row < m_shape.m_rows; ++row) {
            for (std::size_t col = 0; col < m_shape.m_columns; ++col)
                for (std::size_t channel = 0; channel < m_shape.m_channels; ++channel) {
                    const auto plane = m_inverseOrder.empty() ? channel : m_inverseOrder[channel];
                    emit(out, bytes,
                         plane * m_planeBytes +
                             (row * m_shape.m_columns + col) * m_shape.m_elementBytes,
                         m_shape.m_elementBytes);
                }
            emit(out, bytes, m_sampleBytes + row * (m_stride - m_denseRow), m_stride - m_denseRow);
        }
        return bytes.size();
    }
};
} // namespace stream_detail

/// Interleaved rows to contiguous planes and back; element byte order is
/// unchanged. Padding is retained verbatim after all planes, never interpreted
/// as a sample. Requires exact shape-derived byte extent in both directions.
inline std::shared_ptr<const CByteTransform> planar_byte_transform(CPlanarArrayShape shape) {
    return std::make_shared<stream_detail::CPlanarByteTransform>(std::move(shape));
}
} // namespace lo6rs::serialization
