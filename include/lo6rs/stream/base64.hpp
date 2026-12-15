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

inline void write_base64(std::ostream& out, std::string_view bytes) {
    while (!bytes.empty()) {
        const auto count = std::min(bytes.size(), std::size_t{3});
        const auto a = static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[0]));
        const auto b =
            count > 1 ? static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[1])) : 0u;
        const auto c =
            count > 2 ? static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[2])) : 0u;
        detail::put(out, BASE64_ALPHABET[a >> 2]);
        detail::put(out, BASE64_ALPHABET[((a & 3u) << 4) | (b >> 4)]);
        detail::put(out, count > 1 ? BASE64_ALPHABET[((b & 15u) << 2) | (c >> 6)] : '=');
        detail::put(out, count > 2 ? BASE64_ALPHABET[c & 63u] : '=');
        bytes.remove_prefix(count);
    }
}

inline unsigned base64_digit(char ch) {
    const auto index = BASE64_ALPHABET.find(ch);
    if (index == std::string_view::npos)
        throw CLegacyException("invalid Base64 payload digit");
    return static_cast<unsigned>(index);
}

// Validate a complete framed alphabet before publishing decoded bytes to a
// semantic reader. The sink may discard bytes for independent skipping.
template <class Consume>
void scan_base64(std::istream& in, std::size_t remaining, Consume consume) {
    auto* buffer_ptr = in.rdbuf();
    while (buffer_ptr->sgetc() != EOF) {
        if (remaining < 4)
            throw CLegacyException("Base64 payload byte limit exceeded");
        remaining -= 4;
        std::array<char, 4> block{};
        for (auto& ch : block)
            ch = detail::get(in);
        const auto a = base64_digit(block[0]);
        const auto b = base64_digit(block[1]);
        if (block[2] == '=') {
            if (block[3] != '=' || (b & 15u) != 0 || buffer_ptr->sgetc() != EOF)
                throw CLegacyException("invalid Base64 payload padding");
            consume(static_cast<char>((a << 2) | (b >> 4)));
            return;
        }
        const auto c = base64_digit(block[2]);
        if (block[3] == '=') {
            if ((c & 3u) != 0 || buffer_ptr->sgetc() != EOF)
                throw CLegacyException("invalid Base64 payload padding");
            consume(static_cast<char>((a << 2) | (b >> 4)));
            consume(static_cast<char>(((b & 15u) << 4) | (c >> 2)));
            return;
        }
        const auto d = base64_digit(block[3]);
        consume(static_cast<char>((a << 2) | (b >> 4)));
        consume(static_cast<char>(((b & 15u) << 4) | (c >> 2)));
        consume(static_cast<char>(((c & 3u) << 6) | d));
    }
}

class CBase64Field final : public CStreamFieldCodec {
    std::shared_ptr<const CStreamFieldCodec> m_pFrame;

public:
    explicit CBase64Field(std::shared_ptr<const CStreamFieldCodec> frame_ptr)
        : m_pFrame(std::move(frame_ptr)) {
        require_payload_frame(m_pFrame);
        require_stream_representation(m_pFrame->representation(), StreamDocumentKind::BINARY);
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
    void write(std::ostream& out, const CContext& c,
               const std::function<void(std::ostream&)>& value) const override {
        auto limit = c;
        // Four encoded bytes carry at most three raw bytes. Division first
        // avoids overflow and ensures that staging never exceeds either budget.
        limit.limits().m_maxGraphBytes = (c.limits().m_maxGraphBytes / 4) * 3;
        auto bytes = stage_payload(limit, value);
        write_framed_value(*m_pFrame, out, c,
                           [&](std::ostream& encoded) { write_base64(encoded, bytes); });
    }
    void read(std::istream& in, const CContext& c,
              const std::function<void(std::istream&)>& value) const override {
        std::string bytes;
        read_framed_value(*m_pFrame, in, c, [&](std::istream& encoded) {
            scan_base64(encoded, c.limits().m_maxGraphBytes, [&](char ch) { bytes.push_back(ch); });
        });
        std::istringstream raw(std::move(bytes));
        value(raw);
        if (!raw || raw.rdbuf()->sgetc() != EOF)
            throw CLegacyException("unconsumed or invalid Base64 payload");
    }
    void skip(std::istream& in, const CContext& c) const override {
        read_framed_value(*m_pFrame, in, c, [&](std::istream& encoded) {
            scan_base64(encoded, c.limits().m_maxGraphBytes, [](char) {});
        });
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
inline std::shared_ptr<const CStreamFieldCodec>
base64_field(std::shared_ptr<const CStreamFieldCodec> frame_ptr) {
    return std::make_shared<stream_detail::CBase64Field>(std::move(frame_ptr));
}
} // namespace lo6rs::serialization
