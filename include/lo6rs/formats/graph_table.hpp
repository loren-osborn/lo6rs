/** @file
 * @brief Physical positional graph table and configured identity I/O.
 * Native graph reconstruction owns objects and consumes streamed bodies.
 */
#pragma once
#include <lo6rs/formats/registry.hpp>

namespace lo6rs::serialization::detail {
inline void graph_string(std::ostream& s, const std::string& str, const CFormat& f,
                         const CContext& c) {
    write_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, s, str, c);
}
inline std::string graph_string(std::istream& s, const CFormat& f, const CContext& c) {
    return read_dispatch<std::string>(static_cast<ConfiguredFormats*>(nullptr), f, s, c);
}
inline std::string graph_id(std::size_t i) {
    return std::to_string(i + 1);
}
inline void graph_identity_write(std::ostream& s, const std::string& id, const CFormat& f,
                                 const CContext& c) {
    if (c.m_objectIdentity == ObjectIdentityEncoding::ADDRESS32)
        write_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, s, address_identity(id), c);
    else
        graph_string(s, id, f, c);
}
inline std::string graph_identity_read(std::istream& s, const CFormat& f, const CContext& c) {
    if (c.m_readGraphReference)
        return c.m_readGraphReference(s, c);
    if (f.m_pGraphReferenceRead)
        return f.m_pGraphReferenceRead(s, c);
    if (c.m_objectIdentity == ObjectIdentityEncoding::ADDRESS32) {
        auto n = read_dispatch<std::uint32_t>(static_cast<ConfiguredFormats*>(nullptr), f, s, c);
        return n ? std::to_string(n) : std::string{};
    }
    return graph_string(s, f, c);
}
// The positional table envelope is shared by the legacy and composed
// profiles. Bodies are consumed by the reflected engine, not guessed here.
inline void write_graph_table(std::ostream& out, std::span<const CInlineGraphRecord> records,
                              const CFormat& f, const CContext& c) {
    f.begin_write(out);
    f.field_write(out, "Classes");
    table_count_write(out, f, records.size(), c);
    for (const auto& record : records) {
        if (f.type == typeid(CBinary) && c.m_pBinaryDocument)
            c.m_pBinaryDocument->writeClass(out, record.reference.name, c);
        else
            graph_string(out, record.reference.name, f, c);
        f.sequence_item_write(out);
    }
    f.sequence_end_write(out);
    f.field_end_write(out);
    if (c.m_objectIdentity == ObjectIdentityEncoding::ADDRESS32) {
        f.field_write(out, "Identities");
        table_count_write(out, f, records.size(), c);
        for (const auto& record : records) {
            graph_identity_write(out, record.reference.identity, f, c);
            f.sequence_item_write(out);
        }
        f.sequence_end_write(out);
        f.field_end_write(out);
    }
    f.field_write(out, "Objects");
    table_count_write(out, f, records.size(), c);
    for (const auto& record : records) {
        literal(out, record.body);
        f.sequence_item_write(out);
    }
    f.sequence_end_write(out);
    f.field_end_write(out);
    f.end_write(out);
}
/// Read record headers only, leaving the stream at the first reflected body.
/// The caller consumes every body and its item delimiter, then finishes the table.
inline memory::Vector<CInlineGraphRecord> read_graph_table(std::istream& in, const CFormat& f,
                                                          const CContext& c) {
    f.begin_read(in);
    f.field_read(in, "Classes");
    const auto n = table_count_read(in, f, c);
    if (!n || n > c.m_maxCollection)
        throw CError("invalid graph node count");
    memory::Vector<CInlineGraphRecord> records(n);
    for (auto& record : records) {
        record.reference.name = f.type == typeid(CBinary) && c.m_pBinaryDocument
                                    ? c.m_pBinaryDocument->readClass(in, c)
                                    : graph_string(in, f, c);
        f.sequence_item_read(in);
    }
    f.sequence_end_read(in);
    f.field_end_read(in);
    if (c.m_objectIdentity == ObjectIdentityEncoding::ADDRESS32) {
        f.field_read(in, "Identities");
        if (table_count_read(in, f, c) != n)
            throw CError("graph identity count mismatch");
        for (auto& record : records) {
            record.reference.identity = graph_identity_read(in, f, c);
            f.sequence_item_read(in);
        }
        f.sequence_end_read(in);
        f.field_end_read(in);
    } else
        for (std::size_t i = 0; i < n; ++i)
            records[i].reference.identity = graph_id(i);
    f.field_read(in, "Objects");
    if (table_count_read(in, f, c) != n)
        throw CError("graph body count mismatch");
    return records;
}
inline void finish_graph_table(std::istream& in, const CFormat& f) {
    f.sequence_end_read(in);
    f.field_end_read(in);
    f.end_read(in);
}
} // namespace lo6rs::serialization::detail
