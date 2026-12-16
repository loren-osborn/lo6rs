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
#if LO6RS_HAS_EXCEPTIONS
    // Transitional adapters for legacy application-defined transforms.
    /// @exceptionsonly
    virtual std::size_t encode(std::string_view, std::ostream&) const = 0;
    /// @exceptionsonly
    virtual std::size_t decode(std::string_view, std::ostream&) const = 0;
    /// @exceptionsonly
    virtual CResult<std::size_t> encodeImpl(std::string_view bytes, std::ostream& out,
                                            CCallStackDebugContext& ctx) const {
        try {
            return encode(bytes, out);
        } catch (const CLegacyException& error) {
            LO6RS_FAIL(ctx, error.diagnostic());
        }
    }
    /// @exceptionsonly
    virtual CResult<std::size_t> decodeImpl(std::string_view bytes, std::ostream& out,
                                            CCallStackDebugContext& ctx) const {
        try {
            return decode(bytes, out);
        } catch (const CLegacyException& error) {
            LO6RS_FAIL(ctx, error.diagnostic());
        }
    }
#else
    virtual CResult<std::size_t> encodeImpl(std::string_view, std::ostream&,
                                            CCallStackDebugContext&) const = 0;
    virtual CResult<std::size_t> decodeImpl(std::string_view, std::ostream&,
                                            CCallStackDebugContext&) const = 0;
#endif
};
/// Result-native transform: the consumed extent is independent of output size.
class CNativeByteTransform : public CByteTransform {
public:
    virtual CResult<std::size_t> encodeImpl(std::string_view, std::ostream&,
                                            CCallStackDebugContext&) const override = 0;
    virtual CResult<std::size_t> decodeImpl(std::string_view, std::ostream&,
                                            CCallStackDebugContext&) const override = 0;
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    std::size_t encode(std::string_view bytes, std::ostream& out) const final {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(encodeImpl(bytes, out, ctx));
    }
    /// @exceptionsonly
    std::size_t decode(std::string_view bytes, std::ostream& out) const final {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(decodeImpl(bytes, out, ctx));
    }
#endif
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
    CResult<std::string> apply(std::string_view bytes, const CContext& c, bool forward,
                               CCallStackDebugContext& ctx) const {
        const auto count = m_stages.size();
        if (bytes.size() > limit(forward ? 0 : count, c))
            LO6RS_FAIL(ctx, CError("transform input byte limit exceeded"));
        std::string current(bytes);
        for (std::size_t i = 0; i < count; ++i) {
            const auto stage = forward ? i : count - 1 - i;
            auto bounded = c;
            bounded.limits().m_maxGraphBytes = limit(forward ? stage + 1 : stage, c);
            auto next = stream_detail::stage_payload_impl(
                bounded,
                [&](std::ostream& out) -> FieldStatus {
                    const auto& transform = *m_stages[stage].m_pTransform;
                    const auto consumed = forward ? transform.encodeImpl(current, out, ctx)
                                                  : transform.decodeImpl(current, out, ctx);
                    if (consumed.encounteredError())
                        return FieldStatus::propagateFailure(consumed);
                    if (consumed.value() != current.size())
                        LO6RS_FAIL(ctx, CError("transform did not consume complete input"));
                    return std::monostate{};
                },
                ctx);
            if (next.encounteredError())
                return next;
            current = lo6rs::detail::take_fresh_success(std::move(next));
        }
        return current;
    }

    struct CChecked {};
    CByteTransformPipeline(CChecked, std::size_t max_decoded_bytes,
                           memory::Vector<CByteTransformStage> stages)
        : m_maxDecodedBytes(max_decoded_bytes), m_stages(std::move(stages)) {}

public:
    static CResult<CByteTransformPipeline> createImpl(std::size_t max_decoded_bytes,
                                                      memory::Vector<CByteTransformStage> stages,
                                                      CCallStackDebugContext& ctx) {
        for (const auto& stage : stages)
            if (!stage.m_pTransform)
                LO6RS_FAIL(ctx, CError("missing byte transform"));
        return CByteTransformPipeline(CChecked{}, max_decoded_bytes, std::move(stages));
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CByteTransformPipeline(std::size_t max_decoded_bytes,
                           memory::Vector<CByteTransformStage> stages)
        : CByteTransformPipeline([&] {
              CCallStackDebugContext ctx;
              return detail::legacy_result_value(
                  createImpl(max_decoded_bytes, std::move(stages), ctx));
          }()) {}
#endif
    std::size_t decodedLimit() const noexcept {
        return m_maxDecodedBytes;
    }
    std::size_t encodedLimit() const noexcept {
        return m_stages.empty() ? m_maxDecodedBytes : m_stages.back().m_maxEncodedBytes;
    }
    CResult<std::string> encodeImpl(std::string_view bytes, const CContext& c,
                                    CCallStackDebugContext& ctx) const {
        return apply(bytes, c, true, ctx);
    }
    CResult<std::string> decodeImpl(std::string_view bytes, const CContext& c,
                                    CCallStackDebugContext& ctx) const {
        return apply(bytes, c, false, ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    std::string encode(std::string_view bytes, const CContext& c) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(encodeImpl(bytes, c, ctx));
    }
    /// @exceptionsonly
    std::string decode(std::string_view bytes, const CContext& c) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(decodeImpl(bytes, c, ctx));
    }
#endif
};

namespace stream_detail {
class CModularByteDelta final : public CNativeByteTransform {
    memory::Vector<std::size_t> m_resets;

    CResult<std::size_t> apply(std::string_view bytes, std::ostream& out, bool forward,
                               CCallStackDebugContext& ctx) const {
        if (!m_resets.empty() && m_resets.back() >= bytes.size())
            LO6RS_FAIL(ctx, CError("delta reset outside input extent"));
        unsigned previous = 0;
        std::size_t reset = 0;
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            if (reset < m_resets.size() && m_resets[reset] == i) {
                previous = 0;
                ++reset;
            }
            const auto input = static_cast<unsigned char>(bytes[i]);
            const auto result = (forward ? input - previous : input + previous) & 255u;
            const char byte = static_cast<char>(result);
            const auto written = detail::write_bytes_impl(out, std::string_view(&byte, 1), ctx);
            if (written.encounteredError())
                return CResult<std::size_t>::propagateFailure(written);
            previous = forward ? input : result;
        }
        return bytes.size();
    }

    explicit CModularByteDelta(memory::Vector<std::size_t> resets) : m_resets(std::move(resets)) {}

public:
    static CResult<std::shared_ptr<const CByteTransform>>
    createImpl(memory::Vector<std::size_t> resets, CCallStackDebugContext& ctx) {
        std::size_t previous = 0;
        for (auto reset : resets) {
            if (reset <= previous)
                LO6RS_FAIL(ctx,
                           CError("delta resets must be strictly increasing positive offsets"));
            previous = reset;
        }
        return std::shared_ptr<const CByteTransform>(new CModularByteDelta(std::move(resets)));
    }
    CResult<std::size_t> encodeImpl(std::string_view bytes, std::ostream& out,
                                    CCallStackDebugContext& ctx) const override {
        return apply(bytes, out, true, ctx);
    }
    CResult<std::size_t> decodeImpl(std::string_view bytes, std::ostream& out,
                                    CCallStackDebugContext& ctx) const override {
        return apply(bytes, out, false, ctx);
    }
};

class CTransformedField final : public CNativeFieldCodec {
    CByteTransformPipeline m_pipeline;
    std::shared_ptr<const CStreamFieldCodec> m_pFrame;

    CResult<std::string> decode(std::istream& in, const CContext& c,
                                CCallStackDebugContext& ctx) const {
        std::string bytes;
        const auto maximum = std::min(c.limits().m_maxGraphBytes, m_pipeline.encodedLimit());
        const auto status = read_framed_value_impl(
            *m_pFrame, in, c,
            [&](std::istream& payload) -> FieldStatus {
                for (auto ch = payload.rdbuf()->sbumpc(); ch != EOF;
                     ch = payload.rdbuf()->sbumpc()) {
                    if (bytes.size() == maximum)
                        LO6RS_FAIL(ctx, CError("transformed field encoded byte limit exceeded"));
                    bytes.push_back(static_cast<char>(ch));
                }
                return std::monostate{};
            },
            ctx);
        if (status.encounteredError())
            return CResult<std::string>::propagateFailure(status);
        return m_pipeline.decodeImpl(bytes, c, ctx);
    }

    CTransformedField(CByteTransformPipeline pipeline,
                      std::shared_ptr<const CStreamFieldCodec> frame_ptr)
        : m_pipeline(std::move(pipeline)), m_pFrame(std::move(frame_ptr)) {}

public:
    static FrameResult createImpl(CByteTransformPipeline pipeline,
                                  std::shared_ptr<const CStreamFieldCodec> frame_ptr,
                                  CCallStackDebugContext& ctx) {
        const auto valid = require_payload_frame_impl(frame_ptr, ctx);
        if (valid.encounteredError())
            return FrameResult::propagateFailure(valid);
        return std::shared_ptr<const CStreamFieldCodec>(
            new CTransformedField(std::move(pipeline), std::move(frame_ptr)));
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
    FieldStatus writeImpl(std::ostream& out, const CContext& c, const FieldWriter& value,
                          CCallStackDebugContext& ctx) const override {
        auto bounded = c;
        bounded.limits().m_maxGraphBytes =
            std::min(c.limits().m_maxGraphBytes, m_pipeline.decodedLimit());
        const auto raw = stage_payload_impl(bounded, value, ctx);
        if (raw.encounteredError())
            return FieldStatus::propagateFailure(raw);
        const auto encoded = m_pipeline.encodeImpl(raw.value(), c, ctx);
        if (encoded.encounteredError())
            return FieldStatus::propagateFailure(encoded);
        return write_framed_value_impl(
            *m_pFrame, out, c,
            [&](std::ostream& payload) {
                return detail::write_bytes_impl(payload, encoded.value(), ctx);
            },
            ctx);
    }
    FieldStatus readImpl(std::istream& in, const CContext& c, const FieldReader& value,
                         CCallStackDebugContext& ctx) const override {
        auto decoded = decode(in, c, ctx);
        if (decoded.encounteredError())
            return FieldStatus::propagateFailure(decoded);
        std::istringstream raw(lo6rs::detail::take_fresh_success(std::move(decoded)));
        const auto status = value(raw);
        if (status.encounteredError())
            return status;
        if (!raw || raw.rdbuf()->sgetc() != EOF)
            LO6RS_FAIL(ctx, CError("unconsumed transformed field payload"));
        return std::monostate{};
    }
    FieldStatus skipImpl(std::istream& in, const CContext& c,
                         CCallStackDebugContext& ctx) const override {
        const auto decoded = decode(in, c, ctx);
        if (decoded.encounteredError())
            return FieldStatus::propagateFailure(decoded);
        return std::monostate{};
    }
};
} // namespace stream_detail

/// Adjacent unsigned-byte delta modulo 256; first byte unchanged. Optional
/// positive byte offsets reset the predictor, each strictly inside the input.
inline auto tryModularByteDelta(memory::Vector<std::size_t> resets = {}) {
    CCallStackDebugContext ctx;
    return stream_detail::CModularByteDelta::createImpl(std::move(resets), ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::shared_ptr<const CByteTransform>
modular_byte_delta(memory::Vector<std::size_t> resets = {}) {
    return detail::legacy_result_value(tryModularByteDelta(std::move(resets)));
}
#endif

/// Compose an independently bounded frame (including Base64 if desired) with
/// a whole-buffer pipeline. Skip validates by decoding; it is not a cheap seek.
/// All transforms finish before the semantic reader or outer writer is called.
inline auto tryTransformedField(CByteTransformPipeline pipeline,
                                std::shared_ptr<const CStreamFieldCodec> frame_ptr) {
    CCallStackDebugContext ctx;
    return stream_detail::CTransformedField::createImpl(std::move(pipeline), std::move(frame_ptr),
                                                        ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::shared_ptr<const CStreamFieldCodec>
transformed_field(CByteTransformPipeline pipeline,
                  std::shared_ptr<const CStreamFieldCodec> frame_ptr) {
    return detail::legacy_result_value(
        tryTransformedField(std::move(pipeline), std::move(frame_ptr)));
}
#endif
} // namespace lo6rs::serialization
