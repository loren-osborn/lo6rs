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
    virtual CResult<std::monostate> writeImpl(std::ostream&, bool,
                                              CCallStackDebugContext&) const = 0;
    virtual CResult<bool> readImpl(std::istream&, CCallStackDebugContext&) const = 0;
    [[nodiscard]] CResult<std::monostate> tryWrite(std::ostream& out, bool value) const {
        CCallStackDebugContext context;
        return writeImpl(out, value, context);
    }
    [[nodiscard]] CResult<bool> tryRead(std::istream& in) const {
        CCallStackDebugContext context;
        return readImpl(in, context);
    }
#if LO6RS_HAS_EXCEPTIONS
    // Temporary adapters for legacy consumers of the old CError convention.
    /// @exceptionsonly
    void write(std::ostream& out, bool value) const {
        (void)detail::legacy_result_value(tryWrite(out, value));
    }
    /// @exceptionsonly
    bool read(std::istream& in) const {
        return detail::legacy_result_value(tryRead(in));
    }
#endif
};
namespace stream_detail {
class CIntegerBooleanCodec final : public CStreamBooleanCodec {
    std::shared_ptr<const CStreamIntegerCodec> m_pCodec;
    CStreamIntegerShape m_shape;
    std::uint64_t m_falseBits;
    std::uint64_t m_trueBits;

    CIntegerBooleanCodec(std::shared_ptr<const CStreamIntegerCodec> codec_ptr, unsigned bytes,
                         std::uint64_t false_bits, std::uint64_t true_bits)
        : m_pCodec(std::move(codec_ptr)), m_shape{bytes, StreamSignedness::UNSIGNED_VALUE},
          m_falseBits(false_bits), m_trueBits(true_bits) {}

public:
    static CResult<std::shared_ptr<const CStreamBooleanCodec>>
    createImpl(std::shared_ptr<const CStreamIntegerCodec> codec_ptr, unsigned bytes,
               std::uint64_t false_bits, std::uint64_t true_bits, CCallStackDebugContext& context) {
        const auto maximum = integer_max_impl({bytes, StreamSignedness::UNSIGNED_VALUE}, context);
        if (maximum.encounteredError())
            return CResult<std::shared_ptr<const CStreamBooleanCodec>>::propagateFailure(maximum);
        if (!codec_ptr || false_bits == true_bits || false_bits > maximum.value() ||
            true_bits > maximum.value())
            LO6RS_FAIL(context, CError("invalid Boolean integer representation"));
        return std::shared_ptr<const CStreamBooleanCodec>(
            new CIntegerBooleanCodec(std::move(codec_ptr), bytes, false_bits, true_bits));
    }
    StreamRepresentation representation() const noexcept override {
        return m_pCodec->representation();
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return m_pCodec->boundaryContract();
    }
    CResult<std::monostate> writeImpl(std::ostream& out, bool value,
                                      CCallStackDebugContext& context) const override {
        CCallStackDebugContext::CFrame frame(context, {"stream Boolean output"});
        const auto status =
            m_pCodec->writeImpl(out, value ? m_trueBits : m_falseBits, m_shape, context);
        if (status.encounteredError())
            return status;
        if (!out)
            LO6RS_FAIL(context, CError(ErrorCode::OUTPUT_FAILURE, "stream Boolean write failed"));
        return std::monostate{};
    }
    CResult<bool> readImpl(std::istream& in, CCallStackDebugContext& context) const override {
        CCallStackDebugContext::CFrame frame(context, {"stream Boolean"});
        const auto bits = m_pCodec->readImpl(in, m_shape, context);
        if (bits.encounteredError())
            return CResult<bool>::propagateFailure(bits);
        if (!in || (bits.value() != m_falseBits && bits.value() != m_trueBits))
            LO6RS_FAIL(context,
                       CError(ErrorCode::INVALID_BOOLEAN, "invalid stream Boolean pattern"));
        return bits.value() == m_trueBits;
    }
};
} // namespace stream_detail
/// Map false and true to distinct unsigned patterns of a selected semantic width.
/// The child codec determines the physical width and framing; no truncation is permitted.
[[nodiscard]] inline CResult<std::shared_ptr<const CStreamBooleanCodec>>
tryCreateIntegerBoolean(std::shared_ptr<const CStreamIntegerCodec> codec_ptr, unsigned bytes,
                        std::uint64_t false_bits, std::uint64_t true_bits) {
    CCallStackDebugContext context;
    return stream_detail::CIntegerBooleanCodec::createImpl(std::move(codec_ptr), bytes, false_bits,
                                                           true_bits, context);
}
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
inline std::shared_ptr<const CStreamBooleanCodec>
createIntegerBoolean(std::shared_ptr<const CStreamIntegerCodec> codec_ptr, unsigned bytes,
                     std::uint64_t false_bits, std::uint64_t true_bits) {
    CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
    return lo6rs::detail::take_fresh_success(stream_detail::CIntegerBooleanCodec::createImpl(
        std::move(codec_ptr), bytes, false_bits, true_bits, context));
}
#endif
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::shared_ptr<const CStreamBooleanCodec>
integer_boolean(std::shared_ptr<const CStreamIntegerCodec> codec_ptr, unsigned bytes,
                std::uint64_t false_bits, std::uint64_t true_bits) {
    return detail::legacy_result_value(
        tryCreateIntegerBoolean(std::move(codec_ptr), bytes, false_bits, true_bits));
}
#endif
} // namespace lo6rs::serialization
