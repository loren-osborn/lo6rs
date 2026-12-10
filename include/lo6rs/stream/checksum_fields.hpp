/** @file
 * @brief Computed digest fields within independently bounded payloads.
 */
#pragma once
#include <lo6rs/stream/checksums.hpp>
#include <lo6rs/stream/fields.hpp>
#include <limits>

namespace lo6rs::serialization {
/// Placement relative to the covered bytes, inside the enclosing frame.
enum class DigestPlacement { PREFIX, TRAILER };
/// Explicit physical byte order; reversing does not change algorithm identity.
enum class DigestByteOrder { AS_PRODUCED, REVERSED };

namespace stream_detail {
class CChecksumField final : public CStreamFieldCodec {
    std::shared_ptr<const CStreamFieldCodec> m_pFrame;
    std::shared_ptr<const CStreamDigest> m_pDigest;
    std::size_t m_digestBytes;
    DigestPlacement m_placement;
    DigestByteOrder m_byteOrder;

    void check(const CContext& c) const {
        if (m_digestBytes > c.m_maxGraphBytes)
            throw CError("checksum field exceeds byte limit");
    }
    std::string digest(std::string_view bytes) const {
        auto result = m_pDigest->digest(bytes);
        if (result.size() != m_digestBytes)
            throw CError("checksum digest extent mismatch");
        if (m_byteOrder == DigestByteOrder::REVERSED)
            std::reverse(result.begin(), result.end());
        return result;
    }
    std::string read_checked(std::istream& in, const CContext& c) const {
        check(c);
        std::string bytes;
        read_framed_value(*m_pFrame, in, c, [&](std::istream& field) {
            for (auto ch = field.rdbuf()->sbumpc(); ch != EOF; ch = field.rdbuf()->sbumpc()) {
                if (bytes.size() == c.m_maxGraphBytes)
                    throw CError("checksum field exceeds byte limit");
                bytes.push_back(static_cast<char>(ch));
            }
        });
        if (bytes.size() < m_digestBytes)
            throw CError("truncated checksum field");
        const auto body_size = bytes.size() - m_digestBytes;
        const std::string_view raw(bytes);
        const auto prefix = m_placement == DigestPlacement::PREFIX;
        const auto body = raw.substr(prefix ? m_digestBytes : 0, body_size);
        const auto evidence = raw.substr(prefix ? 0 : body_size, m_digestBytes);
        if (digest(body) != evidence)
            throw CError("checksum field mismatch");
        return std::string(body);
    }

public:
    CChecksumField(std::shared_ptr<const CStreamFieldCodec> frame_ptr,
                   std::shared_ptr<const CStreamDigest> digest_ptr, std::size_t digest_bytes,
                   DigestPlacement placement, DigestByteOrder byte_order)
        : m_pFrame(std::move(frame_ptr)), m_pDigest(std::move(digest_ptr)),
          m_digestBytes(digest_bytes), m_placement(placement), m_byteOrder(byte_order) {
        require_payload_frame(m_pFrame);
        if (!m_pDigest || m_pDigest->identity().empty() || !m_digestBytes ||
            (placement != DigestPlacement::PREFIX && placement != DigestPlacement::TRAILER) ||
            (byte_order != DigestByteOrder::AS_PRODUCED && byte_order != DigestByteOrder::REVERSED))
            throw CError("invalid checksum field configuration");
    }
    StreamRepresentation representation() const noexcept override {
        return m_pFrame->payloadRepresentation(StreamRepresentation::BINARY_ONLY);
    }
    StreamRepresentation payloadRepresentation(StreamRepresentation) const noexcept override {
        return representation();
    }
    std::size_t payloadByteBudget(std::size_t decoded_limit) const noexcept override {
        constexpr auto MAXIMUM = std::numeric_limits<std::size_t>::max();
        if (decoded_limit > MAXIMUM - m_digestBytes)
            return MAXIMUM;
        return m_pFrame->payloadByteBudget(decoded_limit + m_digestBytes);
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return m_pFrame->boundaryContract();
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::SUPPORTED;
    }
    void write(std::ostream& out, const CContext& c,
               const std::function<void(std::ostream&)>& value) const override {
        check(c);
        auto bounded = c;
        bounded.m_maxGraphBytes -= m_digestBytes;
        const auto body = stage_payload(bounded, value);
        const auto evidence = digest(body);
        write_framed_value(*m_pFrame, out, c, [&](std::ostream& payload) {
            if (m_placement == DigestPlacement::PREFIX)
                detail::literal(payload, evidence);
            detail::literal(payload, body);
            if (m_placement == DigestPlacement::TRAILER)
                detail::literal(payload, evidence);
        });
    }
    void read(std::istream& in, const CContext& c,
              const std::function<void(std::istream&)>& value) const override {
        std::istringstream body(read_checked(in, c));
        value(body);
        if (!body || body.rdbuf()->sgetc() != EOF)
            throw CError("unconsumed checksum field payload");
    }
    void skip(std::istream& in, const CContext& c) const override {
        (void)read_checked(in, c);
    }
};
} // namespace stream_detail

/** Place exact digest bytes before or after all covered payload bytes, inside
 * the supplied independently bounded frame. Read/skip verify before invoking
 * any semantic decoder. Coverage is at this composition stage; an outer
 * transform or inner transform changes which bytes are covered. Framing
 * metadata and the digest itself are not covered. Wire bytes are explicitly
 * as produced by the algorithm or reversed; no implicit numeric conversion.
 */
inline std::shared_ptr<const CStreamFieldCodec>
checksummed_field(std::shared_ptr<const CStreamFieldCodec> frame_ptr,
                  std::shared_ptr<const CStreamDigest> digest_ptr, std::size_t digest_bytes,
                  DigestPlacement placement = DigestPlacement::TRAILER,
                  DigestByteOrder byte_order = DigestByteOrder::AS_PRODUCED) {
    return std::make_shared<stream_detail::CChecksumField>(std::move(frame_ptr),
                                                         std::move(digest_ptr), digest_bytes,
                                                         placement, byte_order);
}
} // namespace lo6rs::serialization
