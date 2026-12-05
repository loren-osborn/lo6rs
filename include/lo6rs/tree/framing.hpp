/** @file
 * @brief Tree body hooks and unknown-class framing eligibility.
 */
#pragma once
#include <lo6rs/serialization.hpp>
#include <lo6rs/detail/unknown_class_policy.hpp>

namespace lo6rs::serialization::detail {
inline void write_tree_body(std::ostream& out, const CObject& object, const CFormat& f,
                            const CContext& c) {
    if (!f.tree_body_write)
        return write_object(out, object, f, c);
    reflected_body([&](const auto& next) { f.tree_body_write(out, object, c, next); },
                   [&] { write_object(out, object, f, c); });
    if (!out)
        throw CError("custom tree body write failed");
}
inline void read_tree_body(std::istream& in, CObject& object, const CFormat& f, const CContext& c) {
    if (!f.tree_body_read)
        return read_object(in, object, f, c);
    reflected_body([&](const auto& next) { f.tree_body_read(in, object, c, next); },
                   [&] { read_object(in, object, f, c); });
    if (in.bad() || in.fail())
        throw CError("custom tree body read failed");
}
// Unresolved classes can use ordinary named-field framing only. A custom
// construction/body contract may depend on the missing class's schema.
inline bool recoverable_tree_class(const CFormat& f) {
    return f.next_field && f.read_generic && f.write_generic && !f.tree_parameters_write &&
           !f.tree_construct_read && !f.tree_embedded_parameters_read && !f.tree_body_write &&
           !f.tree_body_read;
}
using TreeUnknownBases = memory::UnorderedMap<std::string, const CClassInfo*>;
inline void remember_tree_unknown_base(TreeUnknownBases& bases, std::string_view name,
                                       const CClassInfo& base) {
    auto [it, fresh] = bases.emplace(std::string(name), &base);
    if (!fresh && it->second != &base)
        throw CError("inconsistent unknown tree class base: " + std::string(name));
}
} // namespace lo6rs::serialization::detail
