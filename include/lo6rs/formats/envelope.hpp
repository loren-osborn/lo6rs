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
        if (c.m_pBinaryDocument) {
            c.m_pBinaryDocument->write_reference(s, id, c);
            return;
        }
    if constexpr (requires { F::graph_reference_write(s, std::string_view(id), c); }) {
        F::graph_reference_write(s, std::string_view(id), c);
    } else if (c.m_objectIdentity == ObjectIdentityEncoding::ADDRESS32)
        CCodec<std::uint32_t, F>::write(s, address_identity(id), c);
    else
        CCodec<std::string, F>::write(s, id, c);
}
template <class F> std::string read_object_identity(std::istream& s, const CContext& c) {
    if constexpr (std::same_as<F, CBinary>)
        if (c.m_pBinaryDocument)
            return c.m_pBinaryDocument->read_reference(s, c);
    if constexpr (requires { F::graph_reference_read(s, c); })
        return F::graph_reference_read(s, c);
    else if (c.m_objectIdentity == ObjectIdentityEncoding::ADDRESS32) {
        auto n = CCodec<std::uint32_t, F>::read(s, c);
        return n ? std::to_string(n) : std::string{};
    } else
        return CCodec<std::string, F>::read(s, c);
}
} // namespace detail
namespace detail {
inline bool tree_headers(const CFormat& f) {
    return (f.m_pTreeClassContextWrite && f.m_pTreeClassContextRead) ||
           (f.tree_class_write && f.tree_class_read);
}
inline void tree_header_write(std::ostream& out, const CFormat& f, std::string_view name,
                              const CClassInfo* pDeclared, const CContext& c) {
    if (f.type == typeid(CBinary) && c.m_pBinaryDocument)
        c.m_pBinaryDocument->writeClass(out, name, c);
    else if (f.m_pTreeClassContextWrite)
        f.m_pTreeClassContextWrite(out, name, pDeclared, c);
    else
        f.tree_class_write(out, name, c);
}
inline std::string tree_header_read(std::istream& in, const CFormat& f, const CClassInfo* pDeclared,
                                    const CContext& c) {
    if (f.type == typeid(CBinary) && c.m_pBinaryDocument)
        return c.m_pBinaryDocument->readClass(in, c);
    if (f.m_pTreeClassContextRead)
        return f.m_pTreeClassContextRead(in, pDeclared, c);
    return f.tree_class_read(in, c);
}
inline void table_count_write(std::ostream& out, const CFormat& f, std::size_t count,
                              const CContext& c) {
    if (f.type == typeid(CBinary) && c.m_pBinaryDocument)
        c.m_pBinaryDocument->writeCount(out, count);
    else
        f.sequence_begin_write(out, count);
}
inline std::size_t table_count_read(std::istream& in, const CFormat& f, const CContext& c) {
    return f.type == typeid(CBinary) && c.m_pBinaryDocument ? c.m_pBinaryDocument->readCount(in)
                                                         : f.sequence_begin_read(in);
}
} // namespace detail
} // namespace lo6rs::serialization
