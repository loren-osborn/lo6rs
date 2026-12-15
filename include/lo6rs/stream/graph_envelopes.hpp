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
    void write(std::ostream& out, std::span<const CInlineGraphRecord> records, const CFormat& f,
               const CContext& c) const override {
        detail::write_graph_table(out, records, f, c);
    }
    memory::Vector<CInlineGraphRecord> read(std::istream& in, const CFormat& f,
                                            const CContext& c) const override {
        return detail::read_graph_table(in, f, c);
    }
    void finishBody(std::istream& in, const CFormat& f, const CContext& c) const override {
        detail::finish_graph_table_body(in, f, c);
    }
    void finish(std::istream& in, const CFormat& f, const CContext& c) const override {
        detail::finish_graph_table(in, f, c);
    }
};
class CFramedGraphEnvelope final : public CStreamGraphEnvelopeCodec {
    std::shared_ptr<const CStreamIndexCodec> m_pCount;
    std::shared_ptr<const CStreamFieldCodec> m_pBody;

public:
    CFramedGraphEnvelope(std::shared_ptr<const CStreamIndexCodec> count_ptr,
                         std::shared_ptr<const CStreamFieldCodec> body_ptr)
        : m_pCount(std::move(count_ptr)), m_pBody(std::move(body_ptr)) {
        if (!m_pCount)
            throw CLegacyException("missing graph record count codec");
        require_stream_index_boundary(m_pCount->boundaryContract());
        require_payload_frame(m_pBody);
    }
    // Class and identity representations come from the enclosing profile,
    // and record bodies may contain arbitrary bytes.
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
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
    memory::Vector<CInlineGraphRecord> read(std::istream& in, const CFormat& f,
                                            const CContext& c) const override {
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
};
} // namespace stream_detail
inline std::shared_ptr<const CStreamGraphEnvelopeCodec> table_graph_envelope() {
    static const auto table_ptr = std::make_shared<stream_detail::CTableGraphEnvelope>();
    return table_ptr;
}
inline std::shared_ptr<const CStreamGraphEnvelopeCodec>
framed_graph_envelope(std::shared_ptr<const CStreamIndexCodec> count_ptr,
                      std::shared_ptr<const CStreamFieldCodec> body_ptr) {
    return std::make_shared<stream_detail::CFramedGraphEnvelope>(std::move(count_ptr),
                                                                 std::move(body_ptr));
}
} // namespace lo6rs::serialization
