/** @file
 * @brief Tree body hooks and unknown-class framing eligibility.
 */
#pragma once
#include <lo6rs/serialization.hpp>
#include <lo6rs/detail/unknown_class_policy.hpp>

namespace lo6rs::serialization::detail {
inline void write_tree_body(std::ostream& out, const CObject& object, const CFormat& f,
                            const CContext& c) {
    if (!f.m_pTreeBodyWrite)
        return write_object(out, object, f, c);
    reflected_body([&](const auto& next) { f.m_pTreeBodyWrite(out, object, c, next); },
                   [&] { write_object(out, object, f, c); });
    if (!out)
        throw CLegacyException("custom tree body write failed");
}
inline void read_tree_body(std::istream& in, CObject& object, const CFormat& f, const CContext& c) {
    if (!f.m_pTreeBodyRead)
        return read_object(in, object, f, c);
    reflected_body([&](const auto& next) { f.m_pTreeBodyRead(in, object, c, next); },
                   [&] { read_object(in, object, f, c); });
    if (in.bad() || in.fail())
        throw CLegacyException("custom tree body read failed");
}
// Unresolved classes can use ordinary named-field framing only. A custom
// construction/body contract may depend on the missing class's schema.
inline bool recoverable_tree_class(const CFormat& f) {
    return f.m_pNextField && f.m_pReadGeneric && f.m_pWriteGeneric && !f.m_pTreeParametersWrite &&
           !f.m_pTreeConstructRead && !f.m_pTreeEmbeddedParametersRead && !f.m_pTreeBodyWrite &&
           !f.m_pTreeBodyRead;
}
using TreeUnknownBases = memory::UnorderedMap<std::string, const CClassInfo*>;
inline void remember_tree_unknown_base(TreeUnknownBases& bases, std::string_view name,
                                       const CClassInfo& base) {
    auto [it, fresh] = bases.emplace(std::string(name), &base);
    if (!fresh && it->second != &base)
        throw CLegacyException("inconsistent unknown tree class base: " + std::string(name));
}
} // namespace lo6rs::serialization::detail
