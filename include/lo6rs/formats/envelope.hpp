/** @file
 * @brief Class headers, object identity and table cardinality dispatch.
 */
#pragma once
#include <lo6rs/formats/identity.hpp>
#include <lo6rs/formats/descriptor.hpp>
#include <lo6rs/formats/value_codecs.hpp>

namespace lo6rs::serialization {
namespace detail {
template <class F>
void write_object_identity(std::ostream& s, const std::string& id, const CContext& c) {
    if constexpr (std::same_as<F, CBinary>)
        if (detail::context_execution(c).m_pBinaryDocument) {
            detail::context_execution(c).m_pBinaryDocument->writeReference(s, id, c);
            return;
        }
    if constexpr (requires { F::graphReferenceWrite(s, std::string_view(id), c); }) {
        F::graphReferenceWrite(s, std::string_view(id), c);
    } else if (c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32)
        CCodec<std::uint32_t, F>::write(s, address_identity(id), c);
    else
        CCodec<std::string, F>::write(s, id, c);
}
template <class F> std::string read_object_identity(std::istream& s, const CContext& c) {
    if constexpr (std::same_as<F, CBinary>)
        if (detail::context_execution(c).m_pBinaryDocument)
            return detail::context_execution(c).m_pBinaryDocument->readReference(s, c);
    if constexpr (requires { F::graphReferenceRead(s, c); })
        return F::graphReferenceRead(s, c);
    else if (c.identityEncoding() == ObjectIdentityEncoding::ADDRESS32) {
        auto n = CCodec<std::uint32_t, F>::read(s, c);
        return n ? std::to_string(n) : std::string{};
    } else
        return CCodec<std::string, F>::read(s, c);
}
} // namespace detail
namespace detail {
inline bool tree_headers(const CFormat& f) {
    return (f.m_pTreeClassContextWrite && f.m_pTreeClassContextRead) ||
           (f.m_pTreeClassWrite && f.m_pTreeClassRead);
}
inline void tree_header_write(std::ostream& out, const CFormat& f, std::string_view name,
                              const CClassInfo* declared_ptr, const CContext& c) {
    if (f.m_type == ilcpl::type_id<CBinary>() && detail::context_execution(c).m_pBinaryDocument)
        detail::context_execution(c).m_pBinaryDocument->writeClass(out, name, c);
    else if (f.m_pTreeClassContextWrite)
        f.m_pTreeClassContextWrite(out, name, declared_ptr, c);
    else
        f.m_pTreeClassWrite(out, name, c);
}
inline std::string tree_header_read(std::istream& in, const CFormat& f,
                                    const CClassInfo* declared_ptr, const CContext& c) {
    if (f.m_type == ilcpl::type_id<CBinary>() && detail::context_execution(c).m_pBinaryDocument)
        return detail::context_execution(c).m_pBinaryDocument->readClass(in, c);
    if (f.m_pTreeClassContextRead)
        return f.m_pTreeClassContextRead(in, declared_ptr, c);
    return f.m_pTreeClassRead(in, c);
}
inline void table_count_write(std::ostream& out, const CFormat& f, std::size_t count,
                              const CContext& c) {
    if (f.m_type == ilcpl::type_id<CBinary>() && detail::context_execution(c).m_pBinaryDocument)
        detail::context_execution(c).m_pBinaryDocument->writeCount(out, count);
    else
        f.m_pSequenceBeginWrite(out, count);
}
inline std::size_t table_count_read(std::istream& in, const CFormat& f, const CContext& c) {
    return f.m_type == ilcpl::type_id<CBinary>() && detail::context_execution(c).m_pBinaryDocument ? detail::context_execution(c).m_pBinaryDocument->readCount(in)
                                                              : f.m_pSequenceBeginRead(in);
}
} // namespace detail
} // namespace lo6rs::serialization
