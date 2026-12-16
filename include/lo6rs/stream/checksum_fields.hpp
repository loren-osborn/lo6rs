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
class CChecksumField final : public CNativeFieldCodec {
    std::shared_ptr<const CStreamFieldCodec> m_pFrame;
    std::shared_ptr<const CStreamDigest> m_pDigest;
    std::size_t m_digestBytes;
    DigestPlacement m_placement;
    DigestByteOrder m_byteOrder;

    FieldStatus check(const CContext& c, CCallStackDebugContext& ctx) const {
        if (m_digestBytes > c.limits().m_maxGraphBytes)
            LO6RS_FAIL(ctx, CError("checksum field exceeds byte limit"));
        return std::monostate{};
    }
    CResult<std::string> digest(std::string_view bytes, CCallStackDebugContext& ctx) const {
        auto result = m_pDigest->digest(bytes);
        if (result.size() != m_digestBytes)
            LO6RS_FAIL(ctx, CError("checksum digest extent mismatch"));
        if (m_byteOrder == DigestByteOrder::REVERSED)
            std::reverse(result.begin(), result.end());
        return result;
    }
    CResult<std::string> read_checked(std::istream& in, const CContext& c,
                                      CCallStackDebugContext& ctx) const {
        const auto checked = check(c, ctx);
        if (checked.encounteredError())
            return CResult<std::string>::propagateFailure(checked);
        std::string bytes;
        const auto read = read_framed_value_impl(
            *m_pFrame, in, c,
            [&](std::istream& field) -> FieldStatus {
                for (auto ch = field.rdbuf()->sbumpc(); ch != EOF; ch = field.rdbuf()->sbumpc()) {
                    if (bytes.size() == c.limits().m_maxGraphBytes)
                        LO6RS_FAIL(ctx, CError("checksum field exceeds byte limit"));
                    bytes.push_back(static_cast<char>(ch));
                }
                return std::monostate{};
            },
            ctx);
        if (read.encounteredError())
            return CResult<std::string>::propagateFailure(read);
        if (bytes.size() < m_digestBytes)
            LO6RS_FAIL(ctx, CError("truncated checksum field"));
        const auto body_size = bytes.size() - m_digestBytes;
        const std::string_view raw(bytes);
        const auto prefix = m_placement == DigestPlacement::PREFIX;
        const auto body = raw.substr(prefix ? m_digestBytes : 0, body_size);
        const auto evidence = raw.substr(prefix ? 0 : body_size, m_digestBytes);
        const auto calculated = digest(body, ctx);
        if (calculated.encounteredError())
            return calculated;
        if (calculated.value() != evidence)
            LO6RS_FAIL(ctx, CError("checksum field mismatch"));
        return std::string(body);
    }

    CChecksumField(std::shared_ptr<const CStreamFieldCodec> frame_ptr,
                   std::shared_ptr<const CStreamDigest> digest_ptr, std::size_t digest_bytes,
                   DigestPlacement placement, DigestByteOrder byte_order)
        : m_pFrame(std::move(frame_ptr)), m_pDigest(std::move(digest_ptr)),
          m_digestBytes(digest_bytes), m_placement(placement), m_byteOrder(byte_order) {}

public:
    static FrameResult createImpl(std::shared_ptr<const CStreamFieldCodec> frame_ptr,
                                  std::shared_ptr<const CStreamDigest> digest_ptr,
                                  std::size_t digest_bytes, DigestPlacement placement,
                                  DigestByteOrder byte_order, CCallStackDebugContext& ctx) {
        const auto frame = require_payload_frame_impl(frame_ptr, ctx);
        if (frame.encounteredError())
            return FrameResult::propagateFailure(frame);
        if (!digest_ptr || digest_ptr->identity().empty() || !digest_bytes ||
            (placement != DigestPlacement::PREFIX && placement != DigestPlacement::TRAILER) ||
            (byte_order != DigestByteOrder::AS_PRODUCED && byte_order != DigestByteOrder::REVERSED))
            LO6RS_FAIL(ctx, CError("invalid checksum field configuration"));
        return std::shared_ptr<const CStreamFieldCodec>(new CChecksumField(
            std::move(frame_ptr), std::move(digest_ptr), digest_bytes, placement, byte_order));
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
    FieldStatus writeImpl(std::ostream& out, const CContext& c, const FieldWriter& value,
                          CCallStackDebugContext& ctx) const override {
        const auto checked = check(c, ctx);
        if (checked.encounteredError())
            return checked;
        auto bounded = c;
        bounded.limits().m_maxGraphBytes -= m_digestBytes;
        const auto body = stage_payload_impl(bounded, value, ctx);
        if (body.encounteredError())
            return FieldStatus::propagateFailure(body);
        const auto evidence = digest(body.value(), ctx);
        if (evidence.encounteredError())
            return FieldStatus::propagateFailure(evidence);
        return write_framed_value_impl(
            *m_pFrame, out, c,
            [&](std::ostream& payload) -> FieldStatus {
                if (m_placement == DigestPlacement::PREFIX) {
                    const auto prefix = detail::write_bytes_impl(payload, evidence.value(), ctx);
                    if (prefix.encounteredError())
                        return prefix;
                }
                const auto data = detail::write_bytes_impl(payload, body.value(), ctx);
                if (data.encounteredError())
                    return data;
                if (m_placement == DigestPlacement::TRAILER)
                    return detail::write_bytes_impl(payload, evidence.value(), ctx);
                return std::monostate{};
            },
            ctx);
    }
    FieldStatus readImpl(std::istream& in, const CContext& c, const FieldReader& value,
                         CCallStackDebugContext& ctx) const override {
        auto decoded = read_checked(in, c, ctx);
        if (decoded.encounteredError())
            return FieldStatus::propagateFailure(decoded);
        std::istringstream body(lo6rs::detail::take_fresh_success(std::move(decoded)));
        const auto status = value(body);
        if (status.encounteredError())
            return status;
        if (!body || body.rdbuf()->sgetc() != EOF)
            LO6RS_FAIL(ctx, CError("unconsumed checksum field payload"));
        return std::monostate{};
    }
    FieldStatus skipImpl(std::istream& in, const CContext& c,
                         CCallStackDebugContext& ctx) const override {
        const auto decoded = read_checked(in, c, ctx);
        if (decoded.encounteredError())
            return FieldStatus::propagateFailure(decoded);
        return std::monostate{};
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
inline auto tryChecksummedField(std::shared_ptr<const CStreamFieldCodec> frame_ptr,
                                std::shared_ptr<const CStreamDigest> digest_ptr,
                                std::size_t digest_bytes,
                                DigestPlacement placement = DigestPlacement::TRAILER,
                                DigestByteOrder byte_order = DigestByteOrder::AS_PRODUCED) {
    CCallStackDebugContext ctx;
    return stream_detail::CChecksumField::createImpl(std::move(frame_ptr), std::move(digest_ptr),
                                                     digest_bytes, placement, byte_order, ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::shared_ptr<const CStreamFieldCodec>
checksummed_field(std::shared_ptr<const CStreamFieldCodec> frame_ptr,
                  std::shared_ptr<const CStreamDigest> digest_ptr, std::size_t digest_bytes,
                  DigestPlacement placement = DigestPlacement::TRAILER,
                  DigestByteOrder byte_order = DigestByteOrder::AS_PRODUCED) {
    return detail::legacy_result_value(tryChecksummedField(
        std::move(frame_ptr), std::move(digest_ptr), digest_bytes, placement, byte_order));
}
#endif
} // namespace lo6rs::serialization
