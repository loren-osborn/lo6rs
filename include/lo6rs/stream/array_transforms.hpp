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
class CPlanarByteTransform final : public CNativeByteTransform {
    CPlanarArrayShape m_shape;
    std::size_t m_denseRow, m_stride, m_planeBytes, m_sampleBytes, m_extent;
    memory::Vector<std::size_t> m_inverseOrder;

    static CResult<std::size_t> product(std::size_t a, std::size_t b, CCallStackDebugContext& ctx) {
        if (a && b > std::numeric_limits<std::size_t>::max() / a)
            LO6RS_FAIL(ctx, CError("array transform extent overflow"));
        return a * b;
    }
    static FieldStatus emit(std::ostream& out, std::string_view bytes, std::size_t offset,
                            std::size_t count, CCallStackDebugContext& ctx) {
        if (count)
            return detail::write_bytes_impl(out, bytes.substr(offset, count), ctx);
        return std::monostate{};
    }
    explicit CPlanarByteTransform(CPlanarArrayShape shape)
        : m_shape(std::move(shape)), m_denseRow(0), m_stride(0), m_planeBytes(0), m_sampleBytes(0),
          m_extent(0) {}

public:
    static CResult<std::shared_ptr<const CByteTransform>> createImpl(CPlanarArrayShape shape,
                                                                     CCallStackDebugContext& ctx) {
        using Result = CResult<std::shared_ptr<const CByteTransform>>;
        if (!shape.m_columns || !shape.m_channels || !shape.m_elementBytes)
            LO6RS_FAIL(ctx, CError("invalid array transform shape"));
        const auto channel_row = product(shape.m_columns, shape.m_elementBytes, ctx);
        if (channel_row.encounteredError())
            return Result::propagateFailure(channel_row);
        const auto dense_row = product(channel_row.value(), shape.m_channels, ctx);
        if (dense_row.encounteredError())
            return Result::propagateFailure(dense_row);
        const auto stride = shape.m_rowStrideBytes.value_or(dense_row.value());
        if (stride < dense_row.value())
            LO6RS_FAIL(ctx, CError("array transform stride smaller than row"));
        const auto extent = product(shape.m_rows, stride, ctx);
        if (extent.encounteredError())
            return Result::propagateFailure(extent);
        const auto plane_bytes = product(shape.m_rows, channel_row.value(), ctx);
        if (plane_bytes.encounteredError())
            return Result::propagateFailure(plane_bytes);
        const auto sample_bytes = product(plane_bytes.value(), shape.m_channels, ctx);
        if (sample_bytes.encounteredError())
            return Result::propagateFailure(sample_bytes);
        memory::Vector<std::size_t> inverse_order;
        if (!shape.m_planeOrder.empty()) {
            if (shape.m_planeOrder.size() != shape.m_channels ||
                shape.m_channels > inverse_order.max_size())
                LO6RS_FAIL(ctx, CError("invalid plane permutation size"));
            inverse_order.resize(shape.m_channels, shape.m_channels);
            for (std::size_t i = 0; i < shape.m_channels; ++i) {
                const auto channel = shape.m_planeOrder[i];
                if (channel >= shape.m_channels || inverse_order[channel] != shape.m_channels)
                    LO6RS_FAIL(ctx, CError("invalid plane permutation"));
                inverse_order[channel] = i;
            }
        }
        auto transform =
            std::unique_ptr<CPlanarByteTransform>(new CPlanarByteTransform(std::move(shape)));
        transform->m_denseRow = dense_row.value();
        transform->m_stride = stride;
        transform->m_extent = extent.value();
        transform->m_planeBytes = plane_bytes.value();
        transform->m_sampleBytes = sample_bytes.value();
        transform->m_inverseOrder = std::move(inverse_order);
        return std::shared_ptr<const CByteTransform>(std::move(transform));
    }
    CResult<std::size_t> encodeImpl(std::string_view bytes, std::ostream& out,
                                    CCallStackDebugContext& ctx) const override {
        if (bytes.size() != m_extent)
            LO6RS_FAIL(ctx, CError("array transform extent mismatch"));
        if (!m_extent)
            return 0;
        for (std::size_t plane = 0; plane < m_shape.m_channels; ++plane) {
            const auto channel = m_shape.m_planeOrder.empty() ? plane : m_shape.m_planeOrder[plane];
            for (std::size_t row = 0; row < m_shape.m_rows; ++row)
                for (std::size_t col = 0; col < m_shape.m_columns; ++col) {
                    const auto status = emit(out, bytes,
                                             row * m_stride + (col * m_shape.m_channels + channel) *
                                                                  m_shape.m_elementBytes,
                                             m_shape.m_elementBytes, ctx);
                    if (status.encounteredError())
                        return CResult<std::size_t>::propagateFailure(status);
                }
        }
        for (std::size_t row = 0; row < m_shape.m_rows; ++row) {
            const auto status =
                emit(out, bytes, row * m_stride + m_denseRow, m_stride - m_denseRow, ctx);
            if (status.encounteredError())
                return CResult<std::size_t>::propagateFailure(status);
        }
        return bytes.size();
    }
    CResult<std::size_t> decodeImpl(std::string_view bytes, std::ostream& out,
                                    CCallStackDebugContext& ctx) const override {
        if (bytes.size() != m_extent)
            LO6RS_FAIL(ctx, CError("array transform extent mismatch"));
        if (!m_extent)
            return 0;
        for (std::size_t row = 0; row < m_shape.m_rows; ++row) {
            for (std::size_t col = 0; col < m_shape.m_columns; ++col)
                for (std::size_t channel = 0; channel < m_shape.m_channels; ++channel) {
                    const auto plane = m_inverseOrder.empty() ? channel : m_inverseOrder[channel];
                    const auto status =
                        emit(out, bytes,
                             plane * m_planeBytes +
                                 (row * m_shape.m_columns + col) * m_shape.m_elementBytes,
                             m_shape.m_elementBytes, ctx);
                    if (status.encounteredError())
                        return CResult<std::size_t>::propagateFailure(status);
                }
            const auto status = emit(out, bytes, m_sampleBytes + row * (m_stride - m_denseRow),
                                     m_stride - m_denseRow, ctx);
            if (status.encounteredError())
                return CResult<std::size_t>::propagateFailure(status);
        }
        return bytes.size();
    }
};
} // namespace stream_detail

/// Interleaved rows to contiguous planes and back; element byte order is
/// unchanged. Padding is retained verbatim after all planes, never interpreted
/// as a sample. Requires exact shape-derived byte extent in both directions.
inline auto tryPlanarByteTransform(CPlanarArrayShape shape) {
    CCallStackDebugContext ctx;
    return stream_detail::CPlanarByteTransform::createImpl(std::move(shape), ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::shared_ptr<const CByteTransform> planar_byte_transform(CPlanarArrayShape shape) {
    return detail::legacy_result_value(tryPlanarByteTransform(std::move(shape)));
}
#endif
} // namespace lo6rs::serialization
