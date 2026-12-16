/** @file
 * @brief Bounded Base64 adaptation of arbitrary framed payloads.
 */
#pragma once
#include <lo6rs/stream/fields.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <string_view>

namespace lo6rs::serialization {
namespace stream_detail {
inline constexpr std::string_view BASE64_ALPHABET =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

inline FieldStatus write_base64_impl(std::ostream& out, std::string_view bytes,
                                     CCallStackDebugContext& ctx) {
    while (!bytes.empty()) {
        const auto count = std::min(bytes.size(), std::size_t{3});
        const auto a = static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[0]));
        const auto b =
            count > 1 ? static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[1])) : 0u;
        const auto c =
            count > 2 ? static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[2])) : 0u;
        const char block[] = {BASE64_ALPHABET[a >> 2], BASE64_ALPHABET[((a & 3u) << 4) | (b >> 4)],
                              count > 1 ? BASE64_ALPHABET[((b & 15u) << 2) | (c >> 6)] : '=',
                              count > 2 ? BASE64_ALPHABET[c & 63u] : '='};
        const auto status = detail::write_bytes_impl(out, std::string_view(block, 4), ctx);
        if (status.encounteredError())
            return status;
        bytes.remove_prefix(count);
    }
    return std::monostate{};
}

inline CResult<unsigned> base64_digit_impl(char ch, CCallStackDebugContext& ctx) {
    const auto index = BASE64_ALPHABET.find(ch);
    if (index == std::string_view::npos)
        LO6RS_FAIL(ctx, CError("invalid Base64 payload digit"));
    return static_cast<unsigned>(index);
}

// Validate a complete framed alphabet before publishing decoded bytes to a
// semantic reader. The sink may discard bytes for independent skipping.
template <class Consume>
FieldStatus scan_base64_impl(std::istream& in, std::size_t remaining, Consume consume,
                             CCallStackDebugContext& ctx) {
    auto* buffer_ptr = in.rdbuf();
    while (buffer_ptr->sgetc() != EOF) {
        if (remaining < 4)
            LO6RS_FAIL(ctx, CError("Base64 payload byte limit exceeded"));
        remaining -= 4;
        std::array<char, 4> block{};
        for (auto& ch : block) {
            const auto byte = detail::read_byte_impl(in, ctx);
            if (byte.encounteredError())
                return FieldStatus::propagateFailure(byte);
            ch = byte.value();
        }
        const auto a_result = base64_digit_impl(block[0], ctx);
        if (a_result.encounteredError())
            return FieldStatus::propagateFailure(a_result);
        const auto a = a_result.value();
        const auto b_result = base64_digit_impl(block[1], ctx);
        if (b_result.encounteredError())
            return FieldStatus::propagateFailure(b_result);
        const auto b = b_result.value();
        if (block[2] == '=') {
            if (block[3] != '=' || (b & 15u) != 0 || buffer_ptr->sgetc() != EOF)
                LO6RS_FAIL(ctx, CError("invalid Base64 payload padding"));
            consume(static_cast<char>((a << 2) | (b >> 4)));
            return std::monostate{};
        }
        const auto c_result = base64_digit_impl(block[2], ctx);
        if (c_result.encounteredError())
            return FieldStatus::propagateFailure(c_result);
        const auto c = c_result.value();
        if (block[3] == '=') {
            if ((c & 3u) != 0 || buffer_ptr->sgetc() != EOF)
                LO6RS_FAIL(ctx, CError("invalid Base64 payload padding"));
            consume(static_cast<char>((a << 2) | (b >> 4)));
            consume(static_cast<char>(((b & 15u) << 4) | (c >> 2)));
            return std::monostate{};
        }
        const auto d_result = base64_digit_impl(block[3], ctx);
        if (d_result.encounteredError())
            return FieldStatus::propagateFailure(d_result);
        const auto d = d_result.value();
        consume(static_cast<char>((a << 2) | (b >> 4)));
        consume(static_cast<char>(((b & 15u) << 4) | (c >> 2)));
        consume(static_cast<char>(((c & 3u) << 6) | d));
    }
    return std::monostate{};
}

class CBase64Field final : public CNativeFieldCodec {
    std::shared_ptr<const CStreamFieldCodec> m_pFrame;

    explicit CBase64Field(std::shared_ptr<const CStreamFieldCodec> frame_ptr)
        : m_pFrame(std::move(frame_ptr)) {}

public:
    static FrameResult createImpl(std::shared_ptr<const CStreamFieldCodec> frame_ptr,
                                  CCallStackDebugContext& ctx) {
        const auto frame = require_payload_frame_impl(frame_ptr, ctx);
        if (frame.encounteredError())
            return FrameResult::propagateFailure(frame);
        const auto representation = require_representation_impl(frame_ptr->representation(),
                                                                StreamDocumentKind::BINARY, ctx);
        if (representation.encounteredError())
            return FrameResult::propagateFailure(representation);
        return std::shared_ptr<const CStreamFieldCodec>(new CBase64Field(std::move(frame_ptr)));
    }
    StreamRepresentation representation() const noexcept override {
        return m_pFrame->payloadRepresentation(StreamRepresentation::TEXT_COMPATIBLE);
    }
    StreamRepresentation payloadRepresentation(StreamRepresentation) const noexcept override {
        return representation();
    }
    std::size_t payloadByteBudget(std::size_t decoded_limit) const noexcept override {
        const auto groups = decoded_limit / 3 + (decoded_limit % 3 != 0 ? 1u : 0u);
        constexpr auto MAXIMUM = std::numeric_limits<std::size_t>::max();
        if (groups > MAXIMUM / 4)
            return MAXIMUM;
        return m_pFrame->payloadByteBudget(groups * 4);
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return m_pFrame->boundaryContract();
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::SUPPORTED;
    }
    FieldStatus writeImpl(std::ostream& out, const CContext& c, const FieldWriter& value,
                          CCallStackDebugContext& ctx) const override {
        auto limit = c;
        // Four encoded bytes carry at most three raw bytes.
        limit.limits().m_maxGraphBytes = (c.limits().m_maxGraphBytes / 4) * 3;
        const auto bytes = stage_payload_impl(limit, value, ctx);
        if (bytes.encounteredError())
            return FieldStatus::propagateFailure(bytes);
        return write_framed_value_impl(
            *m_pFrame, out, c,
            [&](std::ostream& encoded) { return write_base64_impl(encoded, bytes.value(), ctx); },
            ctx);
    }
    FieldStatus readImpl(std::istream& in, const CContext& c, const FieldReader& value,
                         CCallStackDebugContext& ctx) const override {
        std::string bytes;
        const auto scanned = read_framed_value_impl(
            *m_pFrame, in, c,
            [&](std::istream& encoded) {
                return scan_base64_impl(
                    encoded, c.limits().m_maxGraphBytes, [&](char ch) { bytes.push_back(ch); },
                    ctx);
            },
            ctx);
        if (scanned.encounteredError())
            return scanned;
        std::istringstream raw(std::move(bytes));
        const auto status = value(raw);
        if (status.encounteredError())
            return status;
        if (!raw || raw.rdbuf()->sgetc() != EOF)
            LO6RS_FAIL(ctx, CError("unconsumed or invalid Base64 payload"));
        return std::monostate{};
    }
    FieldStatus skipImpl(std::istream& in, const CContext& c,
                         CCallStackDebugContext& ctx) const override {
        return read_framed_value_impl(
            *m_pFrame, in, c,
            [&](std::istream& encoded) {
                return scan_base64_impl(encoded, c.limits().m_maxGraphBytes, [](char) {}, ctx);
            },
            ctx);
    }
};
} // namespace stream_detail

/** Adapt arbitrary payload bytes to canonical padded RFC 4648 Base64.
 * The supplied outer frame determines the boundary and framing representation;
 * it must be independently bounded and skippable. No semantic decoder runs
 * until the complete encoded payload has been validated. The decoded reader
 * must consume the entire payload. Skipping validates Base64 without decoding
 * semantic values. The context byte limit bounds both the raw and encoded
 * payloads (excluding outer framing overhead); no whitespace or noncanonical
 * padding is accepted inside the encoded payload.
 */
inline auto tryBase64Field(std::shared_ptr<const CStreamFieldCodec> frame_ptr) {
    CCallStackDebugContext ctx;
    return stream_detail::CBase64Field::createImpl(std::move(frame_ptr), ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::shared_ptr<const CStreamFieldCodec>
base64_field(std::shared_ptr<const CStreamFieldCodec> frame_ptr) {
    return detail::legacy_result_value(tryBase64Field(std::move(frame_ptr)));
}
#endif
} // namespace lo6rs::serialization
