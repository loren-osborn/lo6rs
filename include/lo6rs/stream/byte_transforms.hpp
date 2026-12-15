/** @file
 * @brief Independently bounded, reversible whole-buffer byte transformations.
 */
#pragma once
#include <lo6rs/stream/fields.hpp>
#include <limits>
#include <string_view>

namespace lo6rs::serialization {
/** Trusted, immutable whole-buffer transform. Implementations write only to
 * the supplied bounded output, return the number of input bytes consumed,
 * and reject invalid representations. All state belongs to the invocation.
 * No input/output reference may escape the call. This contract is for
 * reversible byte representations, not lossy semantic conversions.
 */
class CByteTransform {
public:
    virtual ~CByteTransform() = default;
    virtual std::size_t encode(std::string_view, std::ostream&) const = 0;
    virtual std::size_t decode(std::string_view, std::ostream&) const = 0;
};

/** A stage specifies the transform and the maximum size of its encoded
 * representation (also the next stage's input limit).
 */
struct CByteTransformStage {
    std::shared_ptr<const CByteTransform> m_pTransform;
    std::size_t m_maxEncodedBytes;
};

/** Prepared reversible pipeline. Forward order on encode, reverse on decode.
 * Each representation is bounded independently and additionally by the
 * operation byte limit. At most two adjacent buffers are retained internally.
 * A failure produces no returned output; custom transforms must honor the
 * consumption contract and must not suppress output errors.
 */
class CByteTransformPipeline {
    std::size_t m_maxDecodedBytes;
    memory::Vector<CByteTransformStage> m_stages;

    std::size_t limit(std::size_t index, const CContext& c) const {
        return std::min(c.limits().m_maxGraphBytes,
                        index ? m_stages[index - 1].m_maxEncodedBytes : m_maxDecodedBytes);
    }
    std::string apply(std::string_view bytes, const CContext& c, bool forward) const {
        const auto count = m_stages.size();
        if (bytes.size() > limit(forward ? 0 : count, c))
            throw CLegacyException("transform input byte limit exceeded");
        std::string current(bytes);
        for (std::size_t i = 0; i < count; ++i) {
            const auto stage = forward ? i : count - 1 - i;
            auto bounded = c;
            bounded.limits().m_maxGraphBytes = limit(forward ? stage + 1 : stage, c);
            auto next = stream_detail::stage_payload(bounded, [&](std::ostream& out) {
                const auto& transform = *m_stages[stage].m_pTransform;
                const auto consumed =
                    forward ? transform.encode(current, out) : transform.decode(current, out);
                if (consumed != current.size())
                    throw CLegacyException("transform did not consume complete input");
            });
            current = std::move(next);
        }
        return current;
    }

public:
    CByteTransformPipeline(std::size_t max_decoded_bytes,
                           memory::Vector<CByteTransformStage> stages)
        : m_maxDecodedBytes(max_decoded_bytes), m_stages(std::move(stages)) {
        for (const auto& stage : m_stages)
            if (!stage.m_pTransform)
                throw CLegacyException("missing byte transform");
    }
    std::size_t decodedLimit() const noexcept {
        return m_maxDecodedBytes;
    }
    std::size_t encodedLimit() const noexcept {
        return m_stages.empty() ? m_maxDecodedBytes : m_stages.back().m_maxEncodedBytes;
    }
    std::string encode(std::string_view bytes, const CContext& c) const {
        return apply(bytes, c, true);
    }
    std::string decode(std::string_view bytes, const CContext& c) const {
        return apply(bytes, c, false);
    }
};

namespace stream_detail {
class CModularByteDelta final : public CByteTransform {
    memory::Vector<std::size_t> m_resets;

    std::size_t apply(std::string_view bytes, std::ostream& out, bool forward) const {
        if (!m_resets.empty() && m_resets.back() >= bytes.size())
            throw CLegacyException("delta reset outside input extent");
        unsigned previous = 0;
        std::size_t reset = 0;
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            if (reset < m_resets.size() && m_resets[reset] == i) {
                previous = 0;
                ++reset;
            }
            const auto input = static_cast<unsigned char>(bytes[i]);
            const auto result = (forward ? input - previous : input + previous) & 255u;
            detail::put(out, static_cast<char>(result));
            previous = forward ? input : result;
        }
        return bytes.size();
    }

public:
    explicit CModularByteDelta(memory::Vector<std::size_t> resets) : m_resets(std::move(resets)) {
        std::size_t previous = 0;
        for (auto reset : m_resets) {
            if (reset <= previous)
                throw CLegacyException("delta resets must be strictly increasing positive offsets");
            previous = reset;
        }
    }
    std::size_t encode(std::string_view bytes, std::ostream& out) const override {
        return apply(bytes, out, true);
    }
    std::size_t decode(std::string_view bytes, std::ostream& out) const override {
        return apply(bytes, out, false);
    }
};

class CTransformedField final : public CStreamFieldCodec {
    CByteTransformPipeline m_pipeline;
    std::shared_ptr<const CStreamFieldCodec> m_pFrame;

    std::string decode(std::istream& in, const CContext& c) const {
        std::string bytes;
        const auto maximum = std::min(c.limits().m_maxGraphBytes, m_pipeline.encodedLimit());
        read_framed_value(*m_pFrame, in, c, [&](std::istream& payload) {
            for (auto ch = payload.rdbuf()->sbumpc(); ch != EOF; ch = payload.rdbuf()->sbumpc()) {
                if (bytes.size() == maximum)
                    throw CLegacyException("transformed field encoded byte limit exceeded");
                bytes.push_back(static_cast<char>(ch));
            }
        });
        return m_pipeline.decode(bytes, c);
    }

public:
    CTransformedField(CByteTransformPipeline pipeline,
                      std::shared_ptr<const CStreamFieldCodec> frame_ptr)
        : m_pipeline(std::move(pipeline)), m_pFrame(std::move(frame_ptr)) {
        require_payload_frame(m_pFrame);
    }
    StreamRepresentation representation() const noexcept override {
        return m_pFrame->payloadRepresentation(StreamRepresentation::BINARY_ONLY);
    }
    StreamRepresentation payloadRepresentation(StreamRepresentation) const noexcept override {
        return representation();
    }
    std::size_t payloadByteBudget(std::size_t decoded_limit) const noexcept override {
        // Intermediate stages are also subject to the enclosing operation budget.
        // An arbitrary transform has no size bound inferred from decoded_limit.
        (void)decoded_limit;
        return std::numeric_limits<std::size_t>::max();
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return m_pFrame->boundaryContract();
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::SUPPORTED;
    }
    void write(std::ostream& out, const CContext& c,
               const std::function<void(std::ostream&)>& value) const override {
        auto bounded = c;
        bounded.limits().m_maxGraphBytes =
            std::min(c.limits().m_maxGraphBytes, m_pipeline.decodedLimit());
        const auto raw = stage_payload(bounded, value);
        const auto encoded = m_pipeline.encode(raw, c);
        write_framed_value(*m_pFrame, out, c,
                           [&](std::ostream& payload) { detail::literal(payload, encoded); });
    }
    void read(std::istream& in, const CContext& c,
              const std::function<void(std::istream&)>& value) const override {
        std::istringstream raw(decode(in, c));
        value(raw);
        if (!raw || raw.rdbuf()->sgetc() != EOF)
            throw CLegacyException("unconsumed transformed field payload");
    }
    void skip(std::istream& in, const CContext& c) const override {
        (void)decode(in, c);
    }
};
} // namespace stream_detail

/// Adjacent unsigned-byte delta modulo 256; first byte unchanged. Optional
/// positive byte offsets reset the predictor, each strictly inside the input.
inline std::shared_ptr<const CByteTransform>
modular_byte_delta(memory::Vector<std::size_t> resets = {}) {
    return std::make_shared<stream_detail::CModularByteDelta>(std::move(resets));
}

/// Compose an independently bounded frame (including Base64 if desired) with
/// a whole-buffer pipeline. Skip validates by decoding; it is not a cheap seek.
/// All transforms finish before the semantic reader or outer writer is called.
inline std::shared_ptr<const CStreamFieldCodec>
transformed_field(CByteTransformPipeline pipeline,
                  std::shared_ptr<const CStreamFieldCodec> frame_ptr) {
    return std::make_shared<stream_detail::CTransformedField>(std::move(pipeline),
                                                              std::move(frame_ptr));
}
} // namespace lo6rs::serialization
