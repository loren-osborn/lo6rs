/** @file
 * @brief Composition of payload framing with string, integer and index codecs.
 */
#pragma once
#include <lo6rs/stream/fields.hpp>
#include <lo6rs/stream/strings.hpp>
#include <lo6rs/stream/integers.hpp>

namespace lo6rs::serialization {
namespace stream_detail {
class CFramedString final : public CStreamStringCodec {
    std::shared_ptr<const CStreamFieldCodec> m_pFrame;
    explicit CFramedString(std::shared_ptr<const CStreamFieldCodec> frame_ptr)
        : m_pFrame(std::move(frame_ptr)) {}

public:
    static CResult<std::shared_ptr<const CStreamStringCodec>>
    createImpl(std::shared_ptr<const CStreamFieldCodec> frame_ptr, CCallStackDebugContext& ctx) {
        const auto valid = require_payload_frame_impl(frame_ptr, ctx);
        if (valid.encounteredError())
            return CResult<std::shared_ptr<const CStreamStringCodec>>::propagateFailure(valid);
        return std::shared_ptr<const CStreamStringCodec>(new CFramedString(std::move(frame_ptr)));
    }
    // Raw string bytes require a transforming frame to guarantee text compatibility.
    StreamRepresentation representation() const noexcept override {
        return m_pFrame->payloadRepresentation(StreamRepresentation::BINARY_ONLY);
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return m_pFrame->boundaryContract();
    }
    FieldStatus writeImpl(std::ostream& out, std::string_view v, const CContext& c,
                          const CStreamStringServices&,
                          CCallStackDebugContext& ctx) const override {
        auto limit = c;
        limit.limits().m_maxGraphBytes = std::min(
            c.limits().m_maxGraphBytes, m_pFrame->payloadByteBudget(c.limits().m_maxString));
        if (v.size() > std::min(c.limits().m_maxGraphBytes, c.limits().m_maxString))
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::STRING_LIMIT_EXCEEDED, "stream string limit exceeded"));
        return write_framed_value_impl(
            *m_pFrame, out, limit,
            [&](std::ostream& payload) { return detail::write_bytes_impl(payload, v, ctx); }, ctx);
    }
    CResult<std::string> readImpl(std::istream& in, const CContext& c, const CStreamStringServices&,
                                  CCallStackDebugContext& ctx) const override {
        auto limit = c;
        limit.limits().m_maxGraphBytes = std::min(
            c.limits().m_maxGraphBytes, m_pFrame->payloadByteBudget(c.limits().m_maxString));
        const auto decoded_limit = std::min(c.limits().m_maxGraphBytes, c.limits().m_maxString);
        std::string v;
        const auto status = read_framed_value_impl(
            *m_pFrame, in, limit,
            [&](std::istream& payload) -> FieldStatus {
                for (auto b = payload.rdbuf()->sbumpc(); b != EOF; b = payload.rdbuf()->sbumpc()) {
                    if (v.size() >= decoded_limit)
                        LO6RS_FAIL(ctx, CError(ErrorCode::STRING_LIMIT_EXCEEDED,
                                               "stream string limit exceeded"));
                    v.push_back(static_cast<char>(b));
                }
                return std::monostate{};
            },
            ctx);
        if (status.encounteredError())
            return CResult<std::string>::propagateFailure(status);
        return v;
    }
};
class CFramedInteger final : public CStreamIntegerCodec {
    std::shared_ptr<const CStreamIntegerCodec> m_pInner;
    std::shared_ptr<const CStreamFieldCodec> m_pFrame;
    std::size_t m_maximum;
    CContext context() const {
        CContext c;
        c.limits().m_maxGraphBytes = m_maximum;
        return c;
    }
    CFramedInteger(std::shared_ptr<const CStreamIntegerCodec> inner_ptr,
                   std::shared_ptr<const CStreamFieldCodec> frame_ptr, std::size_t maximum)
        : m_pInner(std::move(inner_ptr)), m_pFrame(std::move(frame_ptr)), m_maximum(maximum) {}

public:
    static CResult<std::shared_ptr<const CStreamIntegerCodec>>
    createImpl(std::shared_ptr<const CStreamIntegerCodec> inner_ptr,
               std::shared_ptr<const CStreamFieldCodec> frame_ptr, std::size_t maximum,
               CCallStackDebugContext& ctx) {
        using Result = CResult<std::shared_ptr<const CStreamIntegerCodec>>;
        const auto frame = require_payload_frame_impl(frame_ptr, ctx);
        if (frame.encounteredError())
            return Result::propagateFailure(frame);
        if (!inner_ptr || !maximum)
            LO6RS_FAIL(ctx, CError("invalid framed integer configuration"));
        const auto boundary = inner_ptr->boundaryContract();
        const auto valid = validate_boundary_impl(boundary, ctx);
        if (valid.encounteredError())
            return Result::propagateFailure(valid);
        if (boundary.m_kind == StreamBoundaryKind::DELEGATED ||
            boundary.m_kind == StreamBoundaryKind::FIXED_BITS)
            LO6RS_FAIL(ctx, CError("missing or incompatible inner integer byte boundary"));
        return std::shared_ptr<const CStreamIntegerCodec>(
            new CFramedInteger(std::move(inner_ptr), std::move(frame_ptr), maximum));
    }
    StreamRepresentation representation() const noexcept override {
        return m_pFrame->payloadRepresentation(m_pInner->representation());
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return m_pFrame->boundaryContract();
    }
    FieldStatus writeImpl(std::ostream& out, std::uint64_t bits, CStreamIntegerShape shape,
                          CCallStackDebugContext& ctx) const override {
        return write_framed_value_impl(
            *m_pFrame, out, context(),
            [&](std::ostream& payload) { return m_pInner->writeImpl(payload, bits, shape, ctx); },
            ctx);
    }
    CResult<std::uint64_t> readImpl(std::istream& in, CStreamIntegerShape shape,
                                    CCallStackDebugContext& ctx) const override {
        std::uint64_t result = 0;
        const auto status = read_framed_value_impl(
            *m_pFrame, in, context(),
            [&](std::istream& payload) -> FieldStatus {
                const auto decoded = m_pInner->readImpl(payload, shape, ctx);
                if (decoded.encounteredError())
                    return FieldStatus::propagateFailure(decoded);
                result = decoded.value();
                return std::monostate{};
            },
            ctx);
        if (status.encounteredError())
            return CResult<std::uint64_t>::propagateFailure(status);
        return result;
    }
};
class CFramedIndex final : public CStreamIndexCodec {
    std::shared_ptr<const CStreamIndexCodec> m_pInner;
    std::shared_ptr<const CStreamFieldCodec> m_pFrame;
    std::size_t m_maximum;
    CContext context() const {
        CContext c;
        c.limits().m_maxGraphBytes = m_maximum;
        return c;
    }
    CFramedIndex(std::shared_ptr<const CStreamIndexCodec> inner_ptr,
                 std::shared_ptr<const CStreamFieldCodec> frame_ptr, std::size_t maximum)
        : m_pInner(std::move(inner_ptr)), m_pFrame(std::move(frame_ptr)), m_maximum(maximum) {}

public:
    static CResult<std::shared_ptr<const CStreamIndexCodec>>
    createImpl(std::shared_ptr<const CStreamIndexCodec> inner_ptr,
               std::shared_ptr<const CStreamFieldCodec> frame_ptr, std::size_t maximum,
               CCallStackDebugContext& ctx) {
        using Result = CResult<std::shared_ptr<const CStreamIndexCodec>>;
        const auto frame = require_payload_frame_impl(frame_ptr, ctx);
        if (frame.encounteredError())
            return Result::propagateFailure(frame);
        if (!inner_ptr || !maximum)
            LO6RS_FAIL(ctx, CError("invalid framed index configuration"));
        for (auto boundary : {inner_ptr->boundaryContract(), frame_ptr->boundaryContract()}) {
            const auto valid = require_index_boundary_impl(boundary, ctx);
            if (valid.encounteredError())
                return Result::propagateFailure(valid);
        }
        return std::shared_ptr<const CStreamIndexCodec>(
            new CFramedIndex(std::move(inner_ptr), std::move(frame_ptr), maximum));
    }
    StreamRepresentation representation() const noexcept override {
        return m_pFrame->payloadRepresentation(m_pInner->representation());
    }
    CStreamBoundary boundaryContract() const noexcept override {
        return m_pFrame->boundaryContract();
    }
    FieldStatus writeImpl(std::ostream& out, std::size_t value,
                          CCallStackDebugContext& ctx) const override {
        return write_framed_value_impl(
            *m_pFrame, out, context(),
            [&](std::ostream& payload) { return m_pInner->writeImpl(payload, value, ctx); }, ctx);
    }
    CResult<std::size_t> readImpl(std::istream& in, CCallStackDebugContext& ctx) const override {
        std::size_t result = 0;
        const auto status = read_framed_value_impl(
            *m_pFrame, in, context(),
            [&](std::istream& payload) -> FieldStatus {
                const auto decoded = m_pInner->readImpl(payload, ctx);
                if (decoded.encounteredError())
                    return FieldStatus::propagateFailure(decoded);
                result = decoded.value();
                return std::monostate{};
            },
            ctx);
        if (status.encounteredError())
            return CResult<std::size_t>::propagateFailure(status);
        return result;
    }
};
} // namespace stream_detail
/// Checked factories for framed codecs. Frame validation occurs before I/O.
inline auto tryFramedString(std::shared_ptr<const CStreamFieldCodec> frame_ptr) {
    CCallStackDebugContext ctx;
    return stream_detail::CFramedString::createImpl(std::move(frame_ptr), ctx);
}
inline auto tryFramedInteger(std::shared_ptr<const CStreamIntegerCodec> inner_ptr,
                             std::shared_ptr<const CStreamFieldCodec> frame_ptr,
                             std::size_t maximum_encoded_bytes = 4096) {
    CCallStackDebugContext ctx;
    return stream_detail::CFramedInteger::createImpl(std::move(inner_ptr), std::move(frame_ptr),
                                                     maximum_encoded_bytes, ctx);
}
/** Frame an independently encoded nonnegative index or count. The inner codec
 * retains its range, the outer frame determines extent and representation.
 * The budget bounds payload bytes, excluding framing metadata.
 */
inline auto tryFramedIndex(std::shared_ptr<const CStreamIndexCodec> inner_ptr,
                           std::shared_ptr<const CStreamFieldCodec> frame_ptr,
                           std::size_t maximum_encoded_bytes = 4096) {
    CCallStackDebugContext ctx;
    return stream_detail::CFramedIndex::createImpl(std::move(inner_ptr), std::move(frame_ptr),
                                                   maximum_encoded_bytes, ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::shared_ptr<const CStreamStringCodec>
framed_string(std::shared_ptr<const CStreamFieldCodec> frame_ptr) {
    return detail::legacy_result_value(tryFramedString(std::move(frame_ptr)));
}
/// @exceptionsonly
inline std::shared_ptr<const CStreamIntegerCodec>
framed_integer(std::shared_ptr<const CStreamIntegerCodec> inner_ptr,
               std::shared_ptr<const CStreamFieldCodec> frame_ptr,
               std::size_t maximum_encoded_bytes = 4096) {
    return detail::legacy_result_value(
        tryFramedInteger(std::move(inner_ptr), std::move(frame_ptr), maximum_encoded_bytes));
}
/// @exceptionsonly
inline std::shared_ptr<const CStreamIndexCodec>
framed_index(std::shared_ptr<const CStreamIndexCodec> inner_ptr,
             std::shared_ptr<const CStreamFieldCodec> frame_ptr,
             std::size_t maximum_encoded_bytes = 4096) {
    return detail::legacy_result_value(
        tryFramedIndex(std::move(inner_ptr), std::move(frame_ptr), maximum_encoded_bytes));
}
#endif
} // namespace lo6rs::serialization
