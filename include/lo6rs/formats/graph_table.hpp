/** @file
 * @brief Physical positional graph table and configured identity I/O.
 * Native graph reconstruction owns objects and consumes streamed bodies.
 */
#pragma once
#include <lo6rs/formats/registry.hpp>

namespace lo6rs::serialization::detail {
inline std::string graph_id(std::size_t i) {
    return std::to_string(i + 1);
}
/// Native table framing is opt-in for custom formats. Legacy identity overrides
/// are not silently bypassed, even when ordinary scalar dispatch is available.
inline bool supports_result_graph_table(const CFormat& f, const CContext& c) noexcept {
    const auto* table = f.m_pResultTableCount;
    const auto* fields = f.m_pResultFields;
    return table && table->m_pRead && table->m_pItemRead && table->m_pEndRead && fields &&
           fields->m_pBeginRead && fields->m_pFieldRead && fields->m_pFieldEndRead &&
           fields->m_pEndRead &&
           ((f.m_type == ilcpl::type_id<CBinary>() && context_execution(c).m_pBinaryDocument) ||
            supports_result_dispatch<std::string>(static_cast<ConfiguredFormats*>(nullptr), f)) &&
           (c.identityEncoding() != ObjectIdentityEncoding::ADDRESS32 ||
            (!context_execution(c).m_readGraphReference && !f.m_pGraphReferenceRead &&
             supports_result_dispatch<std::uint32_t>(static_cast<ConfiguredFormats*>(nullptr), f)));
}
/// Acquire physical class/identity headers, leaving the first body unread.
/// No partial record vector escapes, but input consumption is not reversible.
inline CResult<memory::Vector<CInlineGraphRecord>>
read_graph_table_impl(std::istream& in, const CFormat& f, const CContext& c,
                      CCallStackDebugContext& ctx) {
    using Result = CResult<memory::Vector<CInlineGraphRecord>>;
    CCallStackDebugContext::CFrame frame(ctx, {"read positional graph table"});
    if (!supports_result_graph_table(f, c))
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "missing native graph table grammar"));
    const auto configured = check_format_impl(f, ctx);
    if (configured.encounteredError())
        return Result::propagateFailure(configured);
    const auto& fields = *f.m_pResultFields;
    const auto& table = *f.m_pResultTableCount;
    if (const auto status = fields.m_pBeginRead(in, c, ctx); status.encounteredError())
        return Result::propagateFailure(status);
    if (const auto status = fields.m_pFieldRead(in, "Classes", c, ctx); status.encounteredError())
        return Result::propagateFailure(status);
    const auto count = table_count_read_impl(in, f, c, ctx);
    if (count.encounteredError())
        return Result::propagateFailure(count);
    const auto n = count.value();
    memory::Vector<CInlineGraphRecord> records;
    if (!n || n > c.limits().m_maxCollection || n > records.max_size())
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "invalid graph node count"));
    records.resize(n);
    for (auto& record : records) {
        auto name = f.m_type == ilcpl::type_id<CBinary>() && context_execution(c).m_pBinaryDocument
                        ? context_execution(c).m_pBinaryDocument->readClassImpl(in, c, ctx)
                        : read_dispatch_impl<std::string>(f, in, c, ctx);
        if (name.encounteredError())
            return Result::propagateFailure(name);
        record.m_reference.m_name = name.value();
        if (const auto status = table.m_pItemRead(in, ctx); status.encounteredError())
            return Result::propagateFailure(status);
    }
    const auto endField = [&]() -> CResult<std::monostate> {
        const auto end = table.m_pEndRead(in, ctx);
        if (end.encounteredError())
            return end;
        return fields.m_pFieldEndRead(in, c, ctx);
    };
    if (const auto status = endField(); status.encounteredError())
        return Result::propagateFailure(status);
    if (c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32) {
        if (const auto status = fields.m_pFieldRead(in, "Identities", c, ctx);
            status.encounteredError())
            return Result::propagateFailure(status);
        const auto identities = table_count_read_impl(in, f, c, ctx);
        if (identities.encounteredError())
            return Result::propagateFailure(identities);
        if (identities.value() != n)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "graph identity count mismatch"));
        for (auto& record : records) {
            // Positional address tables encode uint32 directly, not the
            // configured ordinary object-reference representation.
            const auto id = read_dispatch_impl<std::uint32_t>(f, in, c, ctx);
            if (id.encounteredError())
                return Result::propagateFailure(id);
            record.m_reference.m_identity = id.value() ? std::to_string(id.value()) : std::string{};
            if (const auto status = table.m_pItemRead(in, ctx); status.encounteredError())
                return Result::propagateFailure(status);
        }
        if (const auto status = endField(); status.encounteredError())
            return Result::propagateFailure(status);
    } else {
        for (std::size_t i = 0; i < n; ++i)
            records[i].m_reference.m_identity = graph_id(i);
    }
    if (const auto status = fields.m_pFieldRead(in, "Objects", c, ctx); status.encounteredError())
        return Result::propagateFailure(status);
    const auto bodies = table_count_read_impl(in, f, c, ctx);
    if (bodies.encounteredError())
        return Result::propagateFailure(bodies);
    if (bodies.value() != n)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "graph body count mismatch"));
    if (!in)
        LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE, "graph table read failed"));
    return records;
}
inline CResult<std::monostate> finish_graph_table_body_impl(std::istream& in, const CFormat& f,
                                                            const CContext& c,
                                                            CCallStackDebugContext& ctx) {
    if (!supports_result_graph_table(f, c))
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "missing native graph table grammar"));
    return f.m_pResultTableCount->m_pItemRead(in, ctx);
}
inline CResult<std::monostate> finish_graph_table_impl(std::istream& in, const CFormat& f,
                                                       const CContext& c,
                                                       CCallStackDebugContext& ctx) {
    if (!supports_result_graph_table(f, c))
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "missing native graph table grammar"));
    if (const auto status = f.m_pResultTableCount->m_pEndRead(in, ctx); status.encounteredError())
        return status;
    if (const auto status = f.m_pResultFields->m_pFieldEndRead(in, c, ctx);
        status.encounteredError())
        return status;
    return f.m_pResultFields->m_pEndRead(in, c, ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline void graph_string(std::ostream& s, const std::string& str, const CFormat& f,
                         const CContext& c) {
    write_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, s, str, c);
}
/// @exceptionsonly
inline std::string graph_string(std::istream& s, const CFormat& f, const CContext& c) {
    return read_dispatch<std::string>(static_cast<ConfiguredFormats*>(nullptr), f, s, c);
}
/// @exceptionsonly
inline void graph_identity_write(std::ostream& s, const std::string& id, const CFormat& f,
                                 const CContext& c) {
    if (c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32)
        write_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, s, address_identity(id), c);
    else
        graph_string(s, id, f, c);
}
/// @exceptionsonly
inline std::string graph_identity_read(std::istream& s, const CFormat& f, const CContext& c) {
    if (detail::context_execution(c).m_readGraphReference)
        return detail::context_execution(c).m_readGraphReference(s, c);
    if (f.m_pGraphReferenceRead)
        return f.m_pGraphReferenceRead(s, c);
    if (c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32) {
        auto n = read_dispatch<std::uint32_t>(static_cast<ConfiguredFormats*>(nullptr), f, s, c);
        return n ? std::to_string(n) : std::string{};
    }
    return graph_string(s, f, c);
}
// The positional table envelope is shared by the legacy and composed
// profiles. Bodies are consumed by the reflected engine, not guessed here.
/// @exceptionsonly
inline void write_graph_table(std::ostream& out, std::span<const CInlineGraphRecord> records,
                              const CFormat& f, const CContext& c) {
    f.m_pBeginWrite(out);
    f.m_pFieldWrite(out, "Classes");
    table_count_write(out, f, records.size(), c);
    for (const auto& record : records) {
        if (f.m_type == ilcpl::type_id<CBinary>() && detail::context_execution(c).m_pBinaryDocument)
            detail::context_execution(c).m_pBinaryDocument->writeClass(
                out, record.m_reference.m_name, c);
        else
            graph_string(out, record.m_reference.m_name, f, c);
        f.m_pSequenceItemWrite(out);
    }
    f.m_pSequenceEndWrite(out);
    f.m_pFieldEndWrite(out);
    if (c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32) {
        f.m_pFieldWrite(out, "Identities");
        table_count_write(out, f, records.size(), c);
        for (const auto& record : records) {
            graph_identity_write(out, record.m_reference.m_identity, f, c);
            f.m_pSequenceItemWrite(out);
        }
        f.m_pSequenceEndWrite(out);
        f.m_pFieldEndWrite(out);
    }
    f.m_pFieldWrite(out, "Objects");
    table_count_write(out, f, records.size(), c);
    for (const auto& record : records) {
        literal(out, record.m_body);
        f.m_pSequenceItemWrite(out);
    }
    f.m_pSequenceEndWrite(out);
    f.m_pFieldEndWrite(out);
    f.m_pEndWrite(out);
}
/// Read record headers only, leaving the stream at the first reflected body.
/// The caller consumes every body and its item delimiter, then finishes the table.
/// @exceptionsonly
inline memory::Vector<CInlineGraphRecord> read_graph_table(std::istream& in, const CFormat& f,
                                                           const CContext& c) {
    if (supports_result_graph_table(f, c)) {
        CCallStackDebugContext ctx;
        return legacy_result_value(read_graph_table_impl(in, f, c, ctx));
    }
    f.m_pBeginRead(in);
    f.m_pFieldRead(in, "Classes");
    const auto n = table_count_read(in, f, c);
    if (!n || n > c.limits().m_maxCollection)
        throw CLegacyException("invalid graph node count");
    memory::Vector<CInlineGraphRecord> records(n);
    for (auto& record : records) {
        record.m_reference.m_name =
            f.m_type == ilcpl::type_id<CBinary>() && detail::context_execution(c).m_pBinaryDocument
                ? detail::context_execution(c).m_pBinaryDocument->readClass(in, c)
                : graph_string(in, f, c);
        f.m_pSequenceItemRead(in);
    }
    f.m_pSequenceEndRead(in);
    f.m_pFieldEndRead(in);
    if (c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32) {
        f.m_pFieldRead(in, "Identities");
        if (table_count_read(in, f, c) != n)
            throw CLegacyException("graph identity count mismatch");
        for (auto& record : records) {
            record.m_reference.m_identity = graph_identity_read(in, f, c);
            f.m_pSequenceItemRead(in);
        }
        f.m_pSequenceEndRead(in);
        f.m_pFieldEndRead(in);
    } else
        for (std::size_t i = 0; i < n; ++i)
            records[i].m_reference.m_identity = graph_id(i);
    f.m_pFieldRead(in, "Objects");
    if (table_count_read(in, f, c) != n)
        throw CLegacyException("graph body count mismatch");
    return records;
}
/// @exceptionsonly
inline void finish_graph_table_body(std::istream& in, const CFormat& f, const CContext& c) {
    if (supports_result_graph_table(f, c)) {
        CCallStackDebugContext ctx;
        (void)legacy_result_value(finish_graph_table_body_impl(in, f, c, ctx));
    } else
        f.m_pSequenceItemRead(in);
}
/// @exceptionsonly
inline void finish_graph_table(std::istream& in, const CFormat& f, const CContext& c) {
    if (supports_result_graph_table(f, c)) {
        CCallStackDebugContext ctx;
        (void)legacy_result_value(finish_graph_table_impl(in, f, c, ctx));
        return;
    }
    f.m_pSequenceEndRead(in);
    f.m_pFieldEndRead(in);
    f.m_pEndRead(in);
}
#endif
} // namespace lo6rs::serialization::detail
