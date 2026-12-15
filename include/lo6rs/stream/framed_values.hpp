/** @file
 * @brief Composition of payload framing with string, integer and index codecs.
 */
#pragma once
#include <lo6rs/stream/fields.hpp>
#include <lo6rs/stream/strings.hpp>
#include <lo6rs/stream/integers.hpp>

namespace lo6rs::serialization {
namespace stream_detail {
class CFramedString final : public CLegacyStringCodec {
    std::shared_ptr<const CStreamFieldCodec> m_pFrame;

public:
    explicit CFramedString(std::shared_ptr<const CStreamFieldCodec> frame_ptr)
        : m_pFrame(std::move(frame_ptr)) {
        require_payload_frame(m_pFrame);
    }
    // Raw string bytes require a transforming frame to guarantee text compatibility.
    StreamRepresentation representation() const noexcept override {
        return m_pFrame->payloadRepresentation(StreamRepresentation::BINARY_ONLY);
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return m_pFrame->boundaryContract();
    }
    void write(std::ostream& out, std::string_view v, const CContext& c,
               const CStreamStringServices&) const override {
        auto limit = c;
        limit.limits().m_maxGraphBytes = std::min(
            c.limits().m_maxGraphBytes, m_pFrame->payloadByteBudget(c.limits().m_maxString));
        if (v.size() > std::min(c.limits().m_maxGraphBytes, c.limits().m_maxString))
            throw CLegacyException("stream string limit exceeded");
        write_framed_value(*m_pFrame, out, limit,
                           [&](std::ostream& payload) { detail::literal(payload, v); });
    }
    std::string read(std::istream& in, const CContext& c,
                     const CStreamStringServices&) const override {
        auto limit = c;
        limit.limits().m_maxGraphBytes = std::min(
            c.limits().m_maxGraphBytes, m_pFrame->payloadByteBudget(c.limits().m_maxString));
        const auto decoded_limit = std::min(c.limits().m_maxGraphBytes, c.limits().m_maxString);
        std::string v;
        read_framed_value(*m_pFrame, in, limit, [&](std::istream& payload) {
            for (auto b = payload.rdbuf()->sbumpc(); b != EOF; b = payload.rdbuf()->sbumpc()) {
                if (v.size() >= decoded_limit)
                    throw CLegacyException("stream string limit exceeded");
                v.push_back(static_cast<char>(b));
            }
        });
        return v;
    }
};
class CFramedInteger final : public CLegacyIntegerCodec {
    std::shared_ptr<const CStreamIntegerCodec> m_pInner;
    std::shared_ptr<const CStreamFieldCodec> m_pFrame;
    std::size_t m_maximum;
    CContext context() const {
        CContext c;
        c.limits().m_maxGraphBytes = m_maximum;
        return c;
    }

public:
    CFramedInteger(std::shared_ptr<const CStreamIntegerCodec> inner_ptr,
                   std::shared_ptr<const CStreamFieldCodec> frame_ptr, std::size_t maximum)
        : m_pInner(std::move(inner_ptr)), m_pFrame(std::move(frame_ptr)), m_maximum(maximum) {
        require_payload_frame(m_pFrame);
        if (!m_pInner || !m_maximum)
            throw CLegacyException("invalid framed integer configuration");
        const auto boundary = m_pInner->boundaryContract();
        validate_stream_boundary(boundary);
        if (boundary.m_kind == StreamBoundaryKind::DELEGATED ||
            boundary.m_kind == StreamBoundaryKind::FIXED_BITS)
            throw CLegacyException("missing or incompatible inner integer byte boundary");
    }
    StreamRepresentation representation() const noexcept override {
        return m_pFrame->payloadRepresentation(m_pInner->representation());
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return m_pFrame->boundaryContract();
    }
    void write(std::ostream& out, std::uint64_t bits, CStreamIntegerShape shape) const override {
        write_framed_value(*m_pFrame, out, context(),
                           [&](std::ostream& payload) { m_pInner->write(payload, bits, shape); });
    }
    std::uint64_t read(std::istream& in, CStreamIntegerShape shape) const override {
        std::uint64_t result = 0;
        read_framed_value(*m_pFrame, in, context(),
                          [&](std::istream& payload) { result = m_pInner->read(payload, shape); });
        return result;
    }
};
class CFramedIndex final : public CLegacyIndexCodec {
    std::shared_ptr<const CStreamIndexCodec> m_pInner;
    std::shared_ptr<const CStreamFieldCodec> m_pFrame;
    std::size_t m_maximum;
    CContext context() const {
        CContext c;
        c.limits().m_maxGraphBytes = m_maximum;
        return c;
    }

public:
    CFramedIndex(std::shared_ptr<const CStreamIndexCodec> inner_ptr,
                 std::shared_ptr<const CStreamFieldCodec> frame_ptr, std::size_t maximum)
        : m_pInner(std::move(inner_ptr)), m_pFrame(std::move(frame_ptr)), m_maximum(maximum) {
        require_payload_frame(m_pFrame);
        if (!m_pInner || !m_maximum)
            throw CLegacyException("invalid framed index configuration");
        require_stream_index_boundary(m_pInner->boundaryContract());
        require_stream_index_boundary(m_pFrame->boundaryContract());
    }
    StreamRepresentation representation() const noexcept override {
        return m_pFrame->payloadRepresentation(m_pInner->representation());
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return m_pFrame->boundaryContract();
    }
    void write(std::ostream& out, std::size_t value) const override {
        write_framed_value(*m_pFrame, out, context(),
                           [&](std::ostream& payload) { m_pInner->write(payload, value); });
    }
    std::size_t read(std::istream& in) const override {
        std::size_t result = 0;
        read_framed_value(*m_pFrame, in, context(),
                          [&](std::istream& payload) { result = m_pInner->read(payload); });
        return result;
    }
};
} // namespace stream_detail
inline std::shared_ptr<const CStreamStringCodec>
framed_string(std::shared_ptr<const CStreamFieldCodec> frame_ptr) {
    return std::make_shared<stream_detail::CFramedString>(std::move(frame_ptr));
}
inline std::shared_ptr<const CStreamIntegerCodec>
framed_integer(std::shared_ptr<const CStreamIntegerCodec> inner_ptr,
               std::shared_ptr<const CStreamFieldCodec> frame_ptr,
               std::size_t maximum_encoded_bytes = 4096) {
    return std::make_shared<stream_detail::CFramedInteger>(
        std::move(inner_ptr), std::move(frame_ptr), maximum_encoded_bytes);
}
/** Frame an independently encoded nonnegative index or count.
 * The inner codec retains its numerical range. The outer frame supplies the
 * boundary and determines whether the result is text-compatible. Both must
 * declare independent byte-stream scalar boundaries. The configured budget
 * is passed to the frame as its payload byte limit, excluding framing metadata;
 * transforming frames account for their encoded payload expansion.
 */
inline std::shared_ptr<const CStreamIndexCodec>
framed_index(std::shared_ptr<const CStreamIndexCodec> inner_ptr,
             std::shared_ptr<const CStreamFieldCodec> frame_ptr,
             std::size_t maximum_encoded_bytes = 4096) {
    return std::make_shared<stream_detail::CFramedIndex>(std::move(inner_ptr), std::move(frame_ptr),
                                                         maximum_encoded_bytes);
}
} // namespace lo6rs::serialization
