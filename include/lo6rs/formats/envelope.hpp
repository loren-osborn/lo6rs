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
void write_object_identity(std::ostream& s, const std::string& id, const Context& c) {
    if constexpr (std::same_as<F, Binary>)
        if (c.binary_document) {
            c.binary_document->write_reference(s, id, c);
            return;
        }
    if constexpr (requires { F::graph_reference_write(s, std::string_view(id), c); }) {
        F::graph_reference_write(s, std::string_view(id), c);
        return;
    }
    if (c.object_identity == ObjectIdentityEncoding::address32)
        Codec<std::uint32_t, F>::write(s, address_identity(id), c);
    else
        Codec<std::string, F>::write(s, id, c);
}
template <class F> std::string read_object_identity(std::istream& s, const Context& c) {
    if constexpr (std::same_as<F, Binary>)
        if (c.binary_document)
            return c.binary_document->read_reference(s, c);
    if constexpr (requires { F::graph_reference_read(s, c); })
        return F::graph_reference_read(s, c);
    if (c.object_identity == ObjectIdentityEncoding::address32) {
        auto n = Codec<std::uint32_t, F>::read(s, c);
        return n ? std::to_string(n) : std::string{};
    }
    return Codec<std::string, F>::read(s, c);
}
} // namespace detail
namespace detail {
inline bool tree_headers(const Format& f) {
    return (f.tree_class_context_write && f.tree_class_context_read) ||
           (f.tree_class_write && f.tree_class_read);
}
inline void tree_header_write(std::ostream& out, const Format& f, std::string_view name,
                              const CClassInfo* declared, const Context& c) {
    if (f.type == typeid(Binary) && c.binary_document)
        c.binary_document->write_class(out, name, c);
    else if (f.tree_class_context_write)
        f.tree_class_context_write(out, name, declared, c);
    else
        f.tree_class_write(out, name, c);
}
inline std::string tree_header_read(std::istream& in, const Format& f, const CClassInfo* declared,
                                    const Context& c) {
    if (f.type == typeid(Binary) && c.binary_document)
        return c.binary_document->read_class(in, c);
    if (f.tree_class_context_read)
        return f.tree_class_context_read(in, declared, c);
    return f.tree_class_read(in, c);
}
inline void table_count_write(std::ostream& out, const Format& f, std::size_t count,
                              const Context& c) {
    if (f.type == typeid(Binary) && c.binary_document)
        c.binary_document->write_count(out, count);
    else
        f.sequence_begin_write(out, count);
}
inline std::size_t table_count_read(std::istream& in, const Format& f, const Context& c) {
    return f.type == typeid(Binary) && c.binary_document ? c.binary_document->read_count(in)
                                                         : f.sequence_begin_read(in);
}
} // namespace detail
} // namespace lo6rs::serialization
