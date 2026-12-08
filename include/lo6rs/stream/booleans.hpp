/** @file
 * @brief Independent Boolean representation codecs.
 */
#pragma once
#include <lo6rs/stream/integers.hpp>

namespace lo6rs::serialization {
/// Encode a Boolean independently of the ordinary integer binding.
class CStreamBooleanCodec {
public:
    virtual ~CStreamBooleanCodec() = default;
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual CStreamBoundary boundaryContract() const noexcept = 0;
    virtual void write(std::ostream&, bool) const = 0;
    virtual bool read(std::istream&) const = 0;
};
namespace stream_detail {
class CIntegerBooleanCodec final : public CStreamBooleanCodec {
    std::shared_ptr<const CStreamIntegerCodec> m_pCodec;
    CStreamIntegerShape m_shape;
    std::uint64_t m_falseBits;
    std::uint64_t m_trueBits;

public:
    CIntegerBooleanCodec(std::shared_ptr<const CStreamIntegerCodec> codec_ptr, unsigned bytes,
                         std::uint64_t false_bits, std::uint64_t true_bits)
        : m_pCodec(std::move(codec_ptr)), m_shape{bytes, StreamSignedness::UNSIGNED_VALUE},
          m_falseBits(false_bits), m_trueBits(true_bits) {
        const auto maximum = integer_max(m_shape);
        if (!m_pCodec || false_bits == true_bits || false_bits > maximum || true_bits > maximum)
            throw CError("invalid Boolean integer representation");
    }
    StreamRepresentation representation() const noexcept override {
        return m_pCodec->representation();
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return m_pCodec->boundaryContract();
    }
    void write(std::ostream& out, bool value) const override {
        m_pCodec->write(out, value ? m_trueBits : m_falseBits, m_shape);
        if (!out)
            throw CError("stream Boolean write failed");
    }
    bool read(std::istream& in) const override {
        const auto bits = m_pCodec->read(in, m_shape);
        if (!in || (bits != m_falseBits && bits != m_trueBits))
            throw CError("invalid stream Boolean pattern");
        return bits == m_trueBits;
    }
};
} // namespace stream_detail
/// Map false and true to distinct unsigned patterns of a selected semantic width.
/// The child codec determines the physical width and framing; no truncation is permitted.
inline std::shared_ptr<const CStreamBooleanCodec>
integer_boolean(std::shared_ptr<const CStreamIntegerCodec> codec_ptr, unsigned bytes,
                std::uint64_t false_bits, std::uint64_t true_bits) {
    return std::make_shared<stream_detail::CIntegerBooleanCodec>(std::move(codec_ptr), bytes,
                                                                 false_bits, true_bits);
}
} // namespace lo6rs::serialization
