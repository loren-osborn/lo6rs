/** @file
 * @brief Class headers, object identity and table cardinality dispatch.
 */
#pragma once
#include <lo6rs/formats/identity.hpp>
#include <lo6rs/formats/descriptor.hpp>
#include <lo6rs/formats/value_codecs.hpp>

namespace lo6rs::serialization {
namespace detail {
// Built-in formats share the native identity path. Custom graph hooks keep
// their original contract until custom-format dispatch is migrated.
template <class F>
    requires native_scalar_format<F>
CResult<std::monostate> write_object_identity_impl(std::ostream& s, const std::string& id,
                                                   const CContext& c,
                                                   CCallStackDebugContext& context) {
    if constexpr (std::same_as<F, CBinary>)
        if (context_execution(c).m_pBinaryDocument)
            return context_execution(c).m_pBinaryDocument->writeReferenceImpl(s, id, c, context);
    if (c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32) {
        const auto n = parse_address_identity_impl(id, context);
        if (n.encounteredError())
            return CResult<std::monostate>::propagateFailure(n);
        return CCodec<std::uint32_t, F>::writeImpl(s, n.value(), c, context);
    }
    return CCodec<std::string, F>::writeImpl(s, id, c, context);
}
template <class F>
    requires native_scalar_format<F>
CResult<std::string> read_object_identity_impl(std::istream& s, const CContext& c,
                                               CCallStackDebugContext& context) {
    if constexpr (std::same_as<F, CBinary>)
        if (context_execution(c).m_pBinaryDocument)
            return context_execution(c).m_pBinaryDocument->readReferenceImpl(s, c, context);
    if (c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32) {
        const auto n = CCodec<std::uint32_t, F>::readImpl(s, c, context);
        if (n.encounteredError())
            return CResult<std::string>::propagateFailure(n);
        return n.value() ? std::to_string(n.value()) : std::string{};
    }
    return CCodec<std::string, F>::readImpl(s, c, context);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class F>
void write_object_identity(std::ostream& s, const std::string& id, const CContext& c) {
    if constexpr (native_scalar_format<F>) {
        CCallStackDebugContext context;
        (void)legacy_result_value(write_object_identity_impl<F>(s, id, c, context));
    } else if constexpr (requires { F::graphReferenceWrite(s, std::string_view(id), c); }) {
        F::graphReferenceWrite(s, std::string_view(id), c);
    } else if (c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32)
        CCodec<std::uint32_t, F>::write(s, address_identity(id), c);
    else
        CCodec<std::string, F>::write(s, id, c);
}
/// @exceptionsonly
template <class F> std::string read_object_identity(std::istream& s, const CContext& c) {
    if constexpr (native_scalar_format<F>) {
        CCallStackDebugContext context;
        return legacy_result_value(read_object_identity_impl<F>(s, c, context));
    } else if constexpr (requires { F::graphReferenceRead(s, c); })
        return F::graphReferenceRead(s, c);
    else if (c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32) {
        auto n = CCodec<std::uint32_t, F>::read(s, c);
        return n ? std::to_string(n) : std::string{};
    } else
        return CCodec<std::string, F>::read(s, c);
}
#endif
} // namespace detail
namespace detail {
inline CResult<std::monostate> table_count_write_impl(std::ostream& out, const CFormat& f,
                                                      std::size_t count, const CContext& c,
                                                      CCallStackDebugContext& ctx) {
    CCallStackDebugContext::CFrame frame(ctx, {"write envelope table count"});
    if (f.m_type == ilcpl::type_id<CBinary>() && context_execution(c).m_pBinaryDocument)
        return context_execution(c).m_pBinaryDocument->writeCountImpl(out, count, ctx);
    if (f.m_pResultTableCount)
        return f.m_pResultTableCount->m_pWrite(out, count, ctx);
    LO6RS_FAIL(ctx, CError("format has no result-native envelope table count"));
}
inline CResult<std::size_t> table_count_read_impl(std::istream& in, const CFormat& f,
                                                  const CContext& c, CCallStackDebugContext& ctx) {
    CCallStackDebugContext::CFrame frame(ctx, {"read envelope table count"});
    if (f.m_type == ilcpl::type_id<CBinary>() && context_execution(c).m_pBinaryDocument)
        return context_execution(c).m_pBinaryDocument->readCountImpl(in, ctx);
    if (f.m_pResultTableCount)
        return f.m_pResultTableCount->m_pRead(in, ctx);
    LO6RS_FAIL(ctx, CError("format has no result-native envelope table count"));
}
#if LO6RS_HAS_EXCEPTIONS

/// @exceptionsonly
inline bool tree_headers(const CFormat& f) {
    return (f.m_pTreeClassContextWrite && f.m_pTreeClassContextRead) ||
           (f.m_pTreeClassWrite && f.m_pTreeClassRead);
}
/// @exceptionsonly
inline void tree_header_write(std::ostream& out, const CFormat& f, std::string_view name,
                              const CClassInfo* declared_ptr, const CContext& c) {
    if (f.m_type == ilcpl::type_id<CBinary>() && detail::context_execution(c).m_pBinaryDocument)
        detail::context_execution(c).m_pBinaryDocument->writeClass(out, name, c);
    else if (f.m_pTreeClassContextWrite)
        f.m_pTreeClassContextWrite(out, name, declared_ptr, c);
    else
        f.m_pTreeClassWrite(out, name, c);
}
/// @exceptionsonly
inline std::string tree_header_read(std::istream& in, const CFormat& f,
                                    const CClassInfo* declared_ptr, const CContext& c) {
    if (f.m_type == ilcpl::type_id<CBinary>() && detail::context_execution(c).m_pBinaryDocument)
        return detail::context_execution(c).m_pBinaryDocument->readClass(in, c);
    if (f.m_pTreeClassContextRead)
        return f.m_pTreeClassContextRead(in, declared_ptr, c);
    return f.m_pTreeClassRead(in, c);
}
/// @exceptionsonly
inline void table_count_write(std::ostream& out, const CFormat& f, std::size_t count,
                              const CContext& c) {
    if (f.m_pResultTableCount ||
        (f.m_type == ilcpl::type_id<CBinary>() && context_execution(c).m_pBinaryDocument)) {
        CCallStackDebugContext ctx;
        (void)legacy_result_value(table_count_write_impl(out, f, count, c, ctx));
    } else
        f.m_pSequenceBeginWrite(out, count);
}
/// @exceptionsonly
inline std::size_t table_count_read(std::istream& in, const CFormat& f, const CContext& c) {
    if (f.m_pResultTableCount ||
        (f.m_type == ilcpl::type_id<CBinary>() && context_execution(c).m_pBinaryDocument)) {
        CCallStackDebugContext ctx;
        return legacy_result_value(table_count_read_impl(in, f, c, ctx));
    }
    return f.m_pSequenceBeginRead(in);
}
#endif // LO6RS_HAS_EXCEPTIONS
} // namespace detail
} // namespace lo6rs::serialization
