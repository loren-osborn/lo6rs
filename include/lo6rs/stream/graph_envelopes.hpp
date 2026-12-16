/** @file
 * @brief Physical graph record layout, separate from graph reconstruction.
 */
#pragma once
#include <lo6rs/formats/graph_table.hpp>
#include <lo6rs/stream/fields.hpp>

namespace lo6rs::serialization {
// Graph table framing is independent of property collection framing. A
// consumer component may provide a different physical order or encoding of
// root-first records. The core still validates identity and reconstructs nodes.
/// Physical root-first graph record layout; graph identity and native object
/// reconstruction remain the responsibility of the graph layer.
class CStreamGraphEnvelopeCodec : public CStreamGraphEnvelopeAccess {
public:
    virtual StreamRepresentation representation() const noexcept = 0;
};
namespace stream_detail {
class CTableGraphEnvelope final : public CStreamGraphEnvelopeCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    StreamGraphBodyMode bodyMode() const noexcept override {
        return StreamGraphBodyMode::STREAMED;
    }
    bool supportsResultRead(const CFormat& f, const CContext& c) const noexcept override {
        return detail::supports_result_graph_table(f, c);
    }
    CResult<memory::Vector<CInlineGraphRecord>>
    readImpl(std::istream& in, const CFormat& f, const CContext& c,
             CCallStackDebugContext& ctx) const override {
        return detail::read_graph_table_impl(in, f, c, ctx);
    }
    CResult<std::monostate> finishBodyImpl(std::istream& in, const CFormat& f, const CContext& c,
                                           CCallStackDebugContext& ctx) const override {
        return detail::finish_graph_table_body_impl(in, f, c, ctx);
    }
    CResult<std::monostate> finishImpl(std::istream& in, const CFormat& f, const CContext& c,
                                       CCallStackDebugContext& ctx) const override {
        return detail::finish_graph_table_impl(in, f, c, ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void write(std::ostream& out, std::span<const CInlineGraphRecord> records, const CFormat& f,
               const CContext& c) const override {
        detail::write_graph_table(out, records, f, c);
    }
    /// @exceptionsonly
    memory::Vector<CInlineGraphRecord> read(std::istream& in, const CFormat& f,
                                            const CContext& c) const override {
        return detail::read_graph_table(in, f, c);
    }
    /// @exceptionsonly
    void finishBody(std::istream& in, const CFormat& f, const CContext& c) const override {
        detail::finish_graph_table_body(in, f, c);
    }
    /// @exceptionsonly
    void finish(std::istream& in, const CFormat& f, const CContext& c) const override {
        detail::finish_graph_table(in, f, c);
    }
#endif
};
class CFramedGraphEnvelope final : public CStreamGraphEnvelopeCodec {
    std::shared_ptr<const CStreamIndexCodec> m_pCount;
    std::shared_ptr<const CStreamFieldCodec> m_pBody;

    CFramedGraphEnvelope(std::shared_ptr<const CStreamIndexCodec> count_ptr,
                         std::shared_ptr<const CStreamFieldCodec> body_ptr)
        : m_pCount(std::move(count_ptr)), m_pBody(std::move(body_ptr)) {}

public:
    static CResult<std::shared_ptr<const CStreamGraphEnvelopeCodec>>
    createImpl(std::shared_ptr<const CStreamIndexCodec> count_ptr,
               std::shared_ptr<const CStreamFieldCodec> body_ptr, CCallStackDebugContext& ctx) {
        using Result = CResult<std::shared_ptr<const CStreamGraphEnvelopeCodec>>;
        if (!count_ptr)
            LO6RS_FAIL(
                ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "missing graph record count codec"));
        const auto count = require_index_boundary_impl(count_ptr->boundaryContract(), ctx);
        if (count.encounteredError())
            return Result::propagateFailure(count);
        const auto body = require_payload_frame_impl(body_ptr, ctx);
        if (body.encounteredError())
            return Result::propagateFailure(body);
        return std::shared_ptr<const CStreamGraphEnvelopeCodec>(
            new CFramedGraphEnvelope(std::move(count_ptr), std::move(body_ptr)));
    }
    // Class and identity representations come from the enclosing profile,
    // and record bodies may contain arbitrary bytes.
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    bool supportsResultRead(const CFormat& f, const CContext& c) const noexcept override {
        return !detail::context_execution(c).m_readGraphReference && !f.m_pGraphReferenceRead &&
               (detail::context_execution(c).m_pBinaryDocument ||
                detail::supports_result_dispatch<std::string>(
                    static_cast<ConfiguredFormats*>(nullptr), f)) &&
               (c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32
                    ? detail::supports_result_dispatch<std::uint32_t>(
                          static_cast<ConfiguredFormats*>(nullptr), f)
                    : detail::supports_result_dispatch<std::string>(
                          static_cast<ConfiguredFormats*>(nullptr), f));
    }
    CResult<memory::Vector<CInlineGraphRecord>>
    readImpl(std::istream& in, const CFormat& f, const CContext& c,
             CCallStackDebugContext& ctx) const override {
        using Result = CResult<memory::Vector<CInlineGraphRecord>>;
        CCallStackDebugContext::CFrame frame(ctx, {"read framed graph envelope"});
        if (!supportsResultRead(f, c))
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "legacy graph envelope grammar"));
        const auto configured = detail::check_format_impl(f, ctx);
        if (configured.encounteredError())
            return Result::propagateFailure(configured);
        const auto count = m_pCount->readImpl(in, ctx);
        if (count.encounteredError())
            return Result::propagateFailure(count);
        memory::Vector<CInlineGraphRecord> records;
        if (!count.value() || count.value() > c.limits().m_maxCollection ||
            count.value() > records.max_size())
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "invalid graph record count"));
        auto remaining = c.limits().m_maxGraphBytes;
        for (std::size_t i = 0; i < count.value(); ++i) {
            CInlineGraphRecord record;
            auto name =
                detail::context_execution(c).m_pBinaryDocument
                    ? detail::context_execution(c).m_pBinaryDocument->readClassImpl(in, c, ctx)
                    : read_dispatch_impl<std::string>(f, in, c, ctx);
            if (name.encounteredError())
                return Result::propagateFailure(name);
            record.m_reference.m_name = ::lo6rs::detail::take_fresh_success(std::move(name));
            auto identity = [&]() -> CResult<std::string> {
                // Envelope identities use the raw format representation, not
                // the configured ordinary property reference codec.
                if (c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32) {
                    const auto id = read_dispatch_impl<std::uint32_t>(f, in, c, ctx);
                    if (id.encounteredError())
                        return CResult<std::string>::propagateFailure(id);
                    return id.value() ? std::to_string(id.value()) : std::string{};
                }
                return read_dispatch_impl<std::string>(f, in, c, ctx);
            }();
            if (identity.encounteredError())
                return Result::propagateFailure(identity);
            record.m_reference.m_identity =
                ::lo6rs::detail::take_fresh_success(std::move(identity));
            for (auto size :
                 {record.m_reference.m_name.size(), record.m_reference.m_identity.size()}) {
                if (size > remaining)
                    LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE,
                                           "graph envelope staging limit exceeded"));
                remaining -= size;
            }
            auto limit = c;
            limit.limits().m_maxGraphBytes = remaining;
            const auto status = read_framed_value_impl(
                *m_pBody, in, limit,
                [&](std::istream& payload) -> FieldStatus {
                    for (auto b = payload.rdbuf()->sbumpc(); b != EOF;
                         b = payload.rdbuf()->sbumpc()) {
                        if (!remaining)
                            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE,
                                                   "graph envelope staging limit exceeded"));
                        --remaining;
                        record.m_body.push_back(static_cast<char>(b));
                    }
                    return std::monostate{};
                },
                ctx);
            if (status.encounteredError())
                return Result::propagateFailure(status);
            records.push_back(std::move(record));
        }
        return records;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void write(std::ostream& out, std::span<const CInlineGraphRecord> records, const CFormat& f,
               const CContext& c) const override {
        if (records.empty() || records.size() > c.limits().m_maxCollection)
            throw CLegacyException("invalid graph record count");
        m_pCount->write(out, records.size());
        for (const auto& record : records) {
            if (detail::context_execution(c).m_pBinaryDocument)
                detail::context_execution(c).m_pBinaryDocument->writeClass(
                    out, record.m_reference.m_name, c);
            else
                detail::graph_string(out, record.m_reference.m_name, f, c);
            detail::graph_identity_write(out, record.m_reference.m_identity, f, c);
            write_framed_value(*m_pBody, out, c, [&](std::ostream& payload) {
                detail::literal(payload, record.m_body);
            });
        }
    }
    /// @exceptionsonly
    memory::Vector<CInlineGraphRecord> read(std::istream& in, const CFormat& f,
                                            const CContext& c) const override {
        if (supportsResultRead(f, c))
            return CStreamGraphEnvelopeAccess::read(in, f, c);
        const auto n = m_pCount->read(in);
        if (!n || n > c.limits().m_maxCollection)
            throw CLegacyException("invalid graph record count");
        memory::Vector<CInlineGraphRecord> records;
        auto remaining = c.limits().m_maxGraphBytes;
        for (std::size_t i = 0; i < n; ++i) {
            CInlineGraphRecord record;
            record.m_reference.m_name =
                detail::context_execution(c).m_pBinaryDocument
                    ? detail::context_execution(c).m_pBinaryDocument->readClass(in, c)
                    : detail::graph_string(in, f, c);
            record.m_reference.m_identity = detail::graph_identity_read(in, f, c);
            for (auto size :
                 {record.m_reference.m_name.size(), record.m_reference.m_identity.size()}) {
                if (size > remaining)
                    throw CLegacyException("graph envelope staging limit exceeded");
                remaining -= size;
            }
            auto limit = c;
            limit.limits().m_maxGraphBytes = remaining;
            read_framed_value(*m_pBody, in, limit, [&](std::istream& payload) {
                for (auto b = payload.rdbuf()->sbumpc(); b != EOF; b = payload.rdbuf()->sbumpc()) {
                    if (!remaining)
                        throw CLegacyException("graph envelope staging limit exceeded");
                    --remaining;
                    record.m_body.push_back(static_cast<char>(b));
                }
            });
            records.push_back(std::move(record));
        }
        return records;
    }
#endif
};
} // namespace stream_detail
inline std::shared_ptr<const CStreamGraphEnvelopeCodec> table_graph_envelope() {
    static const auto table_ptr = std::make_shared<stream_detail::CTableGraphEnvelope>();
    return table_ptr;
}
/// Construct a framed envelope without requiring the exception API.
inline CResult<std::shared_ptr<const CStreamGraphEnvelopeCodec>>
tryFramedGraphEnvelope(std::shared_ptr<const CStreamIndexCodec> count_ptr,
                       std::shared_ptr<const CStreamFieldCodec> body_ptr) {
    CCallStackDebugContext ctx;
    return stream_detail::CFramedGraphEnvelope::createImpl(std::move(count_ptr),
                                                           std::move(body_ptr), ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::shared_ptr<const CStreamGraphEnvelopeCodec>
framed_graph_envelope(std::shared_ptr<const CStreamIndexCodec> count_ptr,
                      std::shared_ptr<const CStreamFieldCodec> body_ptr) {
    return detail::legacy_result_value(
        tryFramedGraphEnvelope(std::move(count_ptr), std::move(body_ptr)));
}
#endif
} // namespace lo6rs::serialization
